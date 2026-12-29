#include "desktop.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

/* Strip backspace overstrikes (from groff/man) and ANSI CSI escapes */
static void sanitize_line(const char *src, char *dst, size_t dst_sz) {
    size_t out = 0;
    size_t i = 0;
    while (src[i] != '\0' && out + 1 < dst_sz) {
        unsigned char c = (unsigned char)src[i];
        if (c == '\r' || c == '\n') {
            i++;
            continue;
        }
        /* ANSI CSI sequence: ESC [ ... final_byte */
        if (c == 0x1b && src[i + 1] == '[') {
            i += 2;
            while (src[i] != '\0' && !((unsigned char)src[i] >= 0x40 && (unsigned char)src[i] <= 0x7e)) {
                i++;
            }
            if (src[i] != '\0') i++;
            continue;
        }
        /* Backspace overstrike (e.g. a\ba or _\ba from man) */
        if (c == '\b') {
            if (out > 0) out--;
            i++;
            continue;
        }
        if (c == '\t') {
            int spaces = 4 - (int)(out % 4);
            while (spaces-- > 0 && out + 1 < dst_sz) {
                dst[out++] = ' ';
            }
            i++;
            continue;
        }
        if (c < 0x20) {
            i++;
            continue;
        }
        dst[out++] = (char)c;
        i++;
    }
    dst[out] = '\0';
}

void linebuf_init(LineBuf *lb) {
    lb->lines = NULL;
    lb->count = 0;
    lb->cap   = 0;
}

void linebuf_clear(LineBuf *lb) {
    for (size_t i = 0; i < lb->count; i++) {
        free(lb->lines[i]);
    }
    lb->count = 0;
}

void linebuf_free(LineBuf *lb) {
    linebuf_clear(lb);
    free(lb->lines);
    lb->lines = NULL;
    lb->cap   = 0;
}

void linebuf_push(LineBuf *lb, const char *line) {
    if (lb->count >= lb->cap) {
        size_t new_cap = lb->cap ? lb->cap * 2 : 128;
        char **nl = realloc(lb->lines, new_cap * sizeof(char *));
        if (!nl) return;
        lb->lines = nl;
        lb->cap   = new_cap;
    }
    char clean[1024];
    sanitize_line(line ? line : "", clean, sizeof(clean));
    char *dup = strdup(clean);
    if (!dup) return;
    lb->lines[lb->count++] = dup;
}

void linebuf_load_file(LineBuf *lb, const char *path, size_t max_lines) {
    linebuf_clear(lb);
    FILE *fp = fopen(path, "r");
    if (!fp) {
        char msg[256];
        snprintf(msg, sizeof(msg), "[Unable to open: %s]", path);
        linebuf_push(lb, msg);
        return;
    }
    char buf[1024];
    while (fgets(buf, sizeof(buf), fp)) {
        linebuf_push(lb, buf);
        if (max_lines > 0 && lb->count >= max_lines) {
            linebuf_push(lb, "... [truncated] ...");
            break;
        }
    }
    fclose(fp);
    if (lb->count == 0) {
        linebuf_push(lb, "[Empty file]");
    }
}

int linebuf_capture_cmd(LineBuf *lb, const char *cmd, size_t max_lines) {
    linebuf_clear(lb);
    FILE *fp = popen(cmd, "r");
    if (!fp) {
        linebuf_push(lb, "[Failed to execute command]");
        return -1;
    }
    char buf[1024];
    while (fgets(buf, sizeof(buf), fp)) {
        linebuf_push(lb, buf);
        if (max_lines > 0 && lb->count >= max_lines) {
            linebuf_push(lb, "... [output truncated] ...");
            break;
        }
    }
    int status = pclose(fp);
    if (lb->count == 0) {
        linebuf_push(lb, "[No output]");
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

void ui_shell_quote(const char *in, char *out, size_t out_sz) {
    size_t pos = 0;
    if (out_sz < 3) {
        if (out_sz > 0) out[0] = '\0';
        return;
    }
    out[pos++] = '\'';
    for (size_t i = 0; in && in[i] != '\0'; i++) {
        if (in[i] == '\'') {
            if (pos + 5 >= out_sz) break;
            out[pos++] = '\'';
            out[pos++] = '\\';
            out[pos++] = '\'';
            out[pos++] = '\'';
        } else {
            if (pos + 2 >= out_sz) break;
            out[pos++] = in[i];
        }
    }
    out[pos++] = '\'';
    out[pos]   = '\0';
}

void ui_init_colors(void) {
    if (!has_colors()) return;
    start_color();
    use_default_colors();

    init_pair(CP_DEFAULT,   COLOR_WHITE,  -1);
    init_pair(CP_TOPBAR,    COLOR_WHITE,  COLOR_BLUE);
    init_pair(CP_TAB_ACT,   COLOR_BLACK,  COLOR_CYAN);
    init_pair(CP_TAB_INACT, COLOR_WHITE,  COLOR_BLUE);
    init_pair(CP_BORDER,    COLOR_CYAN,   -1);
    init_pair(CP_BORDER_HI, COLOR_YELLOW, -1);
    init_pair(CP_SELECT,    COLOR_BLACK,  COLOR_CYAN);
    init_pair(CP_HEADER,    COLOR_CYAN,   -1);
    init_pair(CP_STATUS,    COLOR_BLACK,  COLOR_WHITE);
    init_pair(CP_OK,        COLOR_GREEN,  -1);
    init_pair(CP_WARN,      COLOR_YELLOW, -1);
    init_pair(CP_ERR,       COLOR_RED,    -1);
    init_pair(CP_DIM,       COLOR_WHITE,  -1);
    init_pair(CP_DIR,       COLOR_CYAN,   -1);
    init_pair(CP_EXEC,      COLOR_GREEN,  -1);
    init_pair(CP_MODAL,     COLOR_WHITE,  COLOR_BLUE);
    init_pair(CP_HOTKEY,    COLOR_YELLOW, COLOR_BLUE);
}

void ui_init_keys(void) {
    /* Fast Escape key recognition (25ms instead of ncurses 1000ms default) */
    set_escdelay(25);

    /* Disable XON/XOFF software flow control so Ctrl+Q and Ctrl+S reach the app */
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &t) == 0) {
        t.c_iflag &= (tcflag_t)~(IXON | IXOFF);
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
    }

    /* Register common xterm/rxvt/tmux Ctrl+Arrow and Alt+Arrow sequences */
    define_key("\033[1;5A", K_CTRL_UP);
    define_key("\033[1;5B", K_CTRL_DOWN);
    define_key("\033[1;5C", K_CTRL_RIGHT);
    define_key("\033[1;5D", K_CTRL_LEFT);
    define_key("\033[5A",   K_CTRL_UP);
    define_key("\033[5B",   K_CTRL_DOWN);
    define_key("\033[5C",   K_CTRL_RIGHT);
    define_key("\033[5D",   K_CTRL_LEFT);
    define_key("\033Oa",    K_CTRL_UP);
    define_key("\033Ob",    K_CTRL_DOWN);
    define_key("\033Oc",    K_CTRL_RIGHT);
    define_key("\033Od",    K_CTRL_LEFT);
    define_key("\033[5;5~", K_CTRL_PGUP);
    define_key("\033[6;5~", K_CTRL_PGDN);

    define_key("\033[1;3A", K_ALT_UP);
    define_key("\033[1;3B", K_ALT_DOWN);
    define_key("\033[1;3C", K_ALT_RIGHT);
    define_key("\033[1;3D", K_ALT_LEFT);
    define_key("\033[3A",   K_ALT_UP);
    define_key("\033[3B",   K_ALT_DOWN);
    define_key("\033[3C",   K_ALT_RIGHT);
    define_key("\033[3D",   K_ALT_LEFT);
    define_key("\033[5;3~", K_ALT_PGUP);
    define_key("\033[6;3~", K_ALT_PGDN);
}

static int g_stdscr_timeout_ms = 500;

void ui_set_timeout_ms(int ms) {
    g_stdscr_timeout_ms = ms;
    wtimeout(stdscr, ms);
}

int ui_read_key(WINDOW *win) {
    int ch = wgetch(win);
    if (ch != 27) return ch;

    /* Disambiguate bare Esc vs Alt+<key> (ESC immediately followed by byte/key) */
    int restore_timeout = (win == stdscr) ? g_stdscr_timeout_ms : -1;
    wtimeout(win, 25);
    int next = wgetch(win);
    wtimeout(win, restore_timeout);

    if (next == ERR) {
        return 27; /* Bare Escape key */
    }
    if (next == 27 || (next >= 0 && next < 32)) {
        /* Never swallow a queued ESC or Ctrl key */
        ungetch(next);
        return 27;
    }
    if (next == KEY_LEFT)  return K_ALT_LEFT;
    if (next == KEY_RIGHT) return K_ALT_RIGHT;
    if (next == KEY_UP)    return K_ALT_UP;
    if (next == KEY_DOWN)  return K_ALT_DOWN;
    if (next == KEY_PPAGE) return K_ALT_PGUP;
    if (next == KEY_NPAGE) return K_ALT_PGDN;
    if (next >= 32 && next < 127) {
        return ALT_KEY(tolower(next));
    }
    ungetch(next);
    return 27;
}

void ui_draw_box_title(WINDOW *win, const char *title, bool active) {
    int h, w;
    getmaxyx(win, h, w);
    (void)h;
    int cp = active ? CP_BORDER_HI : CP_BORDER;
    wattron(win, COLOR_PAIR(cp) | (active ? A_BOLD : 0));
    box(win, 0, 0);
    if (title && title[0] != '\0' && w > 6) {
        int max_t = w - 4;
        mvwprintw(win, 0, 2, " %.*s ", max_t, title);
    }
    wattroff(win, COLOR_PAIR(cp) | (active ? A_BOLD : 0));
}

static const char *strcasestr_local(const char *hay, const char *needle) {
    if (!needle || !*needle) return hay;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        if (strncasecmp(p, needle, nlen) == 0) return p;
    }
    return NULL;
}

void ui_draw_linebuf(WINDOW *win, const LineBuf *lb, int scroll, int y0, int x0,
                     int h, int w, const char *highlight_term) {
    if (h <= 0 || w <= 0) return;
    if (scroll < 0) scroll = 0;

    for (int r = 0; r < h; r++) {
        size_t idx = (size_t)(scroll + r);
        mvwhline(win, y0 + r, x0, ' ', w);
        if (idx >= lb->count) continue;
        const char *line = lb->lines[idx];
        bool matched = (highlight_term && highlight_term[0] != '\0' &&
                        strcasestr_local(line, highlight_term) != NULL);
        if (matched) wattron(win, COLOR_PAIR(CP_WARN) | A_BOLD);
        mvwaddnstr(win, y0 + r, x0, line, w);
        if (matched) wattroff(win, COLOR_PAIR(CP_WARN) | A_BOLD);
    }
}

void ui_show_viewer_modal(const char *title, const LineBuf *lb) {
    int rows, cols;
    getmaxyx(stdscr, rows, cols);
    int h = rows - 2;
    int w = cols - 2;
    if (h < 8) h = rows;
    if (w < 20) w = cols;
    int y0 = (rows - h) / 2;
    int x0 = (cols - w) / 2;

    WINDOW *win = newwin(h, w, y0, x0);
    PANEL  *pan = new_panel(win);
    keypad(win, TRUE);

    int scroll = 0;
    int hscroll = 0;
    char search[128] = {0};

    for (;;) {
        int inner_h = h - 3;
        int inner_w = w - 2;
        if (inner_h < 1) inner_h = 1;
        int max_scroll = (int)lb->count - inner_h;
        if (max_scroll < 0) max_scroll = 0;
        if (scroll > max_scroll) scroll = max_scroll;
        if (scroll < 0) scroll = 0;
        if (hscroll < 0) hscroll = 0;

        werase(win);
        ui_draw_box_title(win, title, true);
        for (int r = 0; r < inner_h; r++) {
            size_t idx = (size_t)(scroll + r);
            mvwhline(win, 1 + r, 1, ' ', inner_w);
            if (idx >= lb->count) continue;
            const char *line = lb->lines[idx];
            size_t llen = strlen(line);
            const char *slice = ((size_t)hscroll < llen) ? (line + hscroll) : "";
            bool matched = (search[0] != '\0' && strcasestr_local(line, search) != NULL);
            if (matched) wattron(win, COLOR_PAIR(CP_WARN) | A_BOLD);
            mvwaddnstr(win, 1 + r, 1, slice, inner_w);
            if (matched) wattroff(win, COLOR_PAIR(CP_WARN) | A_BOLD);
        }

        wattron(win, COLOR_PAIR(CP_STATUS));
        mvwhline(win, h - 2, 1, ' ', inner_w);
        int pct = lb->count ? (int)(((scroll + inner_h) * 100) / (int)lb->count) : 100;
        if (pct > 100) pct = 100;
        if (search[0]) {
            mvwprintw(win, h - 2, 2,
                      "Line %d/%zu (%d%%) Col:%d | Search:'%s' | Arrows Ctrl-D/U /orCtrl-F n/N Esc:Close",
                      scroll + 1, lb->count, pct, hscroll + 1, search);
        } else {
            mvwprintw(win, h - 2, 2,
                      "Line %d/%zu (%d%%) Col:%d | Arrows PgUp/Dn Ctrl-D/U Ctrl-F:Search Esc/q:Close",
                      scroll + 1, lb->count, pct, hscroll + 1);
        }
        wattroff(win, COLOR_PAIR(CP_STATUS));

        update_panels();
        doupdate();

        int ch = ui_read_key(win);
        if (ch == 'q' || ch == 'Q' || ch == 27 || ch == CTRL_KEY('w') || ch == CTRL_KEY('q')) {
            break;
        } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
            scroll++;
        } else if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
            scroll--;
        } else if (ch == KEY_RIGHT || ch == 'l') {
            hscroll += 4;
        } else if (ch == KEY_LEFT || ch == 'h') {
            hscroll -= 4;
            if (hscroll < 0) hscroll = 0;
        } else if (ch == K_ALT_DOWN || ch == CTRL_KEY('d')) {
            scroll += (inner_h / 2 > 1) ? inner_h / 2 : 1;
        } else if (ch == K_ALT_UP || ch == CTRL_KEY('u')) {
            scroll -= (inner_h / 2 > 1) ? inner_h / 2 : 1;
        } else if (ch == KEY_NPAGE || ch == ' ') {
            scroll += inner_h - 1;
        } else if (ch == KEY_PPAGE || ch == 'b') {
            scroll -= inner_h - 1;
        } else if (ch == 'g' || ch == KEY_HOME || ch == CTRL_KEY('a')) {
            scroll = 0;
            hscroll = 0;
        } else if (ch == 'G' || ch == KEY_END || ch == CTRL_KEY('e')) {
            scroll = max_scroll;
        } else if (ch == '/' || ch == CTRL_KEY('f')) {
            char tmp[128] = {0};
            if (ui_prompt_input("Search Text", "Find:", tmp, sizeof(tmp))) {
                snprintf(search, sizeof(search), "%s", tmp);
                if (search[0]) {
                    for (size_t i = (size_t)scroll; i < lb->count; i++) {
                        if (strcasestr_local(lb->lines[i], search)) {
                            scroll = (int)i;
                            break;
                        }
                    }
                }
            }
        } else if (ch == 'n' && search[0]) {
            for (size_t i = (size_t)(scroll + 1); i < lb->count; i++) {
                if (strcasestr_local(lb->lines[i], search)) {
                    scroll = (int)i;
                    break;
                }
            }
        } else if (ch == 'N' && search[0]) {
            for (int i = scroll - 1; i >= 0; i--) {
                if (strcasestr_local(lb->lines[i], search)) {
                    scroll = i;
                    break;
                }
            }
        }
    }

    del_panel(pan);
    delwin(win);
    update_panels();
    doupdate();
}

bool ui_prompt_input(const char *title, const char *prompt, char *out, size_t out_sz) {
    int rows, cols;
    getmaxyx(stdscr, rows, cols);
    int w = cols - 10;
    if (w > 74) w = 74;
    if (w < 34) w = cols - 2;
    int h = 8;
    int y0 = (rows - h) / 2;
    int x0 = (cols - w) / 2;

    WINDOW *win = newwin(h, w, y0, x0);
    PANEL  *pan = new_panel(win);
    keypad(win, TRUE);
    wbkgd(win, COLOR_PAIR(CP_MODAL));

    size_t len = strlen(out);
    if (len >= out_sz) len = out_sz - 1;
    out[len] = '\0';
    size_t cur = len;

    int focus = 0; /* 0 = Input field, 1 = [ OK ], 2 = [ Cancel ] */
    bool accepted = false;

    for (;;) {
        werase(win);
        box(win, 0, 0);
        mvwprintw(win, 0, 2, " %s ", title);
        mvwprintw(win, 2, 2, "%.*s", w - 4, prompt);

        int field_w = w - 4;
        wattron(win, focus == 0 ? (A_REVERSE | A_BOLD) : A_REVERSE);
        mvwhline(win, 3, 2, ' ', field_w);
        size_t start = 0;
        if ((int)cur >= field_w) start = cur - (size_t)field_w + 1;
        mvwaddnstr(win, 3, 2, out + start, field_w);
        wattroff(win, focus == 0 ? (A_REVERSE | A_BOLD) : A_REVERSE);

        /* Focusable OK / Cancel buttons */
        if (focus == 1) wattron(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
        mvwprintw(win, 5, 2, " [ OK ] ");
        if (focus == 1) wattroff(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);

        if (focus == 2) wattron(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
        mvwprintw(win, 5, 13, " [ Cancel ] ");
        if (focus == 2) wattroff(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);

        mvwprintw(win, 6, 2, "%.*s", w - 4,
                  "Tab:Buttons  Left/Right:Move  Ctrl-A/E/U/W/K  Esc:Cancel");

        if (focus == 0) {
            curs_set(1);
            wmove(win, 3, 2 + (int)(cur - start));
        } else {
            curs_set(0);
        }

        update_panels();
        doupdate();

        int ch = ui_read_key(win);
        if (ch == 27 || ch == CTRL_KEY('g')) {
            accepted = false;
            break;
        } else if (ch == '\t') {
            focus = (focus + 1) % 3;
        } else if (ch == KEY_BTAB) {
            focus = (focus + 2) % 3;
        } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
            accepted = (focus != 2);
            break;
        } else if (focus != 0) {
            if (ch == KEY_LEFT || ch == 'h') {
                focus = (focus == 2) ? 1 : 0;
            } else if (ch == KEY_RIGHT || ch == 'l') {
                focus = (focus == 1) ? 2 : 1;
            } else if (ch == KEY_UP) {
                focus = 0;
            } else if (ch == ' ') {
                accepted = (focus == 1);
                break;
            }
        } else {
            /* Input field editing */
            if (ch == KEY_LEFT) {
                if (cur > 0) cur--;
            } else if (ch == KEY_RIGHT) {
                if (cur < len) cur++;
            } else if (ch == KEY_DOWN) {
                focus = 1;
            } else if (ch == KEY_HOME || ch == CTRL_KEY('a')) {
                cur = 0;
            } else if (ch == KEY_END || ch == CTRL_KEY('e')) {
                cur = len;
            } else if (ch == KEY_BACKSPACE || ch == 127 || ch == '\b') {
                if (cur > 0) {
                    memmove(out + cur - 1, out + cur, len - cur + 1);
                    cur--;
                    len--;
                }
            } else if (ch == KEY_DC) {
                if (cur < len) {
                    memmove(out + cur, out + cur + 1, len - cur);
                    len--;
                }
            } else if (ch == CTRL_KEY('u')) {
                len = cur = 0;
                out[0] = '\0';
            } else if (ch == CTRL_KEY('k')) {
                out[cur] = '\0';
                len = cur;
            } else if (ch == CTRL_KEY('w')) {
                size_t orig = cur;
                while (cur > 0 && out[cur - 1] == ' ') cur--;
                while (cur > 0 && out[cur - 1] != ' ') cur--;
                memmove(out + cur, out + orig, len - orig + 1);
                len -= (orig - cur);
            } else if (ch >= 32 && ch < 127) {
                if (len + 1 < out_sz) {
                    memmove(out + cur + 1, out + cur, len - cur + 1);
                    out[cur++] = (char)ch;
                    len++;
                }
            }
        }
    }

    curs_set(0);
    del_panel(pan);
    delwin(win);
    update_panels();
    doupdate();
    return accepted;
}

bool ui_prompt_confirm(const char *title, const char *message) {
    int rows, cols;
    getmaxyx(stdscr, rows, cols);
    int w = cols - 10;
    if (w > 66) w = 66;
    if (w < 34) w = cols - 2;
    int h = 8;
    int y0 = (rows - h) / 2;
    int x0 = (cols - w) / 2;

    WINDOW *win = newwin(h, w, y0, x0);
    PANEL  *pan = new_panel(win);
    keypad(win, TRUE);
    wbkgd(win, COLOR_PAIR(CP_MODAL));

    int btn = 1; /* 0 = Yes, 1 = No (safe default) */
    bool yes = false;

    for (;;) {
        werase(win);
        box(win, 0, 0);
        mvwprintw(win, 0, 2, " %s ", title);
        mvwprintw(win, 2, 2, "%.*s", w - 4, message);

        if (btn == 0) wattron(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
        mvwprintw(win, 4, 4, " [ Yes (y) ] ");
        if (btn == 0) wattroff(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);

        if (btn == 1) wattron(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
        mvwprintw(win, 4, 20, " [ No (n) ] ");
        if (btn == 1) wattroff(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);

        mvwprintw(win, 6, 2, "Left/Right/Tab: Select   Enter: Confirm   Esc: Cancel");
        update_panels();
        doupdate();

        int ch = ui_read_key(win);
        if (ch == 'y' || ch == 'Y') {
            yes = true;
            break;
        } else if (ch == 'n' || ch == 'N' || ch == 27 || ch == 'q' || ch == CTRL_KEY('g')) {
            yes = false;
            break;
        } else if (ch == KEY_LEFT || ch == KEY_RIGHT || ch == '\t' || ch == KEY_BTAB || ch == 'h' || ch == 'l') {
            btn = 1 - btn;
        } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER || ch == ' ') {
            yes = (btn == 0);
            break;
        }
    }

    del_panel(pan);
    delwin(win);
    update_panels();
    doupdate();
    return yes;
}

void ui_show_message_modal(const char *title, const char *message) {
    LineBuf lb;
    linebuf_init(&lb);
    char copy[2048];
    snprintf(copy, sizeof(copy), "%s", message ? message : "");
    char *save = NULL;
    for (char *tok = strtok_r(copy, "\n", &save); tok; tok = strtok_r(NULL, "\n", &save)) {
        linebuf_push(&lb, tok);
    }
    ui_show_viewer_modal(title, &lb);
    linebuf_free(&lb);
}

void ui_show_help_modal(void) {
    LineBuf lb;
    linebuf_init(&lb);
    linebuf_push(&lb, "ALPINE OS DESKTOP (" APP_VERSION ") - Detailed Guide & Keyboard Reference");
    linebuf_push(&lb, "=====================================================================");
    linebuf_push(&lb, "Tip: Press '/' inside this modal to search, or open Tab 9 (9 / Alt+9)");
    linebuf_push(&lb, "     for the interactive topic-by-topic Help & User Guide workspace.");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "QUICK START & SCREEN LAYOUT:");
    linebuf_push(&lb, "  Top Bar      OS/arch, load, RAM, scanner & gitea status, clock");
    linebuf_push(&lb, "  Tab Strip    1:Overview .. 9:Help + [ Choose App ] (clickable)");
    linebuf_push(&lb, "  Bottom Bars  Status messages + always-visible global hotkey hints");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "WORKSPACES (HOW TO USE EACH TAB):");
    linebuf_push(&lb, "  1:Overview   Telemetry + app launcher (Enter:Run c:Apps m:Man r:Refresh)");
    linebuf_push(&lb, "  2:Files      Two-pane file manager (Enter/l:Open h:Up .:Hidden ~:Home");
    linebuf_push(&lb, "               b:Bookmarks n:New M:Mkdir R:Rename d:Del c/x/p:Copy/Cut/Paste");
    linebuf_push(&lb, "               i:Info v:Vi o:OpenWith s:Scan t:TermHere T:Shell Space:Full)");
    linebuf_push(&lb, "  3:SecTools   Pentest toolkit (Left/Right:Category /:Filter Enter:Run m:Man)");
    linebuf_push(&lb, "  4:ManPages   Offline man-db (Left/Right:Section /:Search Enter:Full u:mandb)");
    linebuf_push(&lb, "  5:Services   file-watch-scanner, Gitea, AV/rootkits (Enter:Run Space:Log)");
    linebuf_push(&lb, "  6:Packages   apk & sectools-upgrade (Enter:Run Space:Full m:Man r:Refresh)");
    linebuf_push(&lb, "  7:System     Processes & telemetry (h:htop t:btop K:Kill Space:Full)");
    linebuf_push(&lb, "  8:Terminal   Live POSIX PTY bash (exit/Ctrl+D:Back Ctrl+]:Scroll/Scheme)");
    linebuf_push(&lb, "  9:Help       Interactive 12-topic user guide (Up/Down:Topic /:Search a:All)");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "ARROW, TAB & ESCAPE NAVIGATION:");
    linebuf_push(&lb, "  Up / Down              Move selection (lists, menus, modals)");
    linebuf_push(&lb, "  Left / Right           Switch dirs/categories/sections/modal buttons");
    linebuf_push(&lb, "  Tab / Shift-Tab        Cycle workspaces (or cycle modal buttons)");
    linebuf_push(&lb, "  Esc                    Close any modal/dialog or clear active filter");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "ALT SHORTCUTS (WORK EVEN IN LIVE PTY TERMINAL):");
    linebuf_push(&lb, "  Alt+1 .. Alt+9         Jump directly to workspace 1..9 (8=Term, 9=Help)");
    linebuf_push(&lb, "  Alt+Left / Alt+Right   Previous / Next workspace tab");
    linebuf_push(&lb, "  Alt+Up / Alt+Down      Scroll preview / output pane up/down");
    linebuf_push(&lb, "  Alt+A / F9             Open [ Choose App ] dialog");
    linebuf_push(&lb, "  Alt+O / Alt+F / Alt+T  Jump to Overview / Files / SecTools");
    linebuf_push(&lb, "  Alt+M / Alt+S / Alt+P  Jump to ManPages / Services / Packages");
    linebuf_push(&lb, "  Alt+Y / Alt+B          Jump to System / Built-in PTY Terminal");
    linebuf_push(&lb, "  Alt+H                  Show this Help overlay");
    linebuf_push(&lb, "  Alt+Q / Alt+X / F10    Quit Alpine OS Desktop");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "EMBEDDED TERMINAL ([8] Terminal):");
    linebuf_push(&lb, "  Runs a persistent interactive Bash shell in a live POSIX PTY.");
    linebuf_push(&lb, "  exit / Ctrl+D          Exit PTY bash and return to previous TUI tab");
    linebuf_push(&lb, "  Ctrl+]                 Toggle Scrollback/Command mode vs Live PTY");
    linebuf_push(&lb, "  t (in Scroll mode)     Cycle 6 schemes (default/dracula/gruvbox/...)");
    linebuf_push(&lb, "  r / c / f (Scroll)     Restart bash / Clear buffer / Full scrollback");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "COMMAND PALETTE (: or Ctrl+K):");
    linebuf_push(&lb, "  :man <topic>           Open man page in modal viewer");
    linebuf_push(&lb, "  tab <1-9>              Jump to workspace 1..9");
    linebuf_push(&lb, "  :help                  Switch to 9:Help interactive guide");
    linebuf_push(&lb, "  :bash                  Suspend TUI & drop to bash (same as Ctrl+B)");
    linebuf_push(&lb, "  :scheme [name]         Set or cycle Tab 8 PTY color scheme");
    linebuf_push(&lb, "  <command>              Run any shell command and wait for Enter");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "CTRL SHORTCUTS:");
    linebuf_push(&lb, "  Ctrl+Left / Ctrl+Right Previous / Next workspace tab");
    linebuf_push(&lb, "  Ctrl+PgUp / Ctrl+PgDn  Previous / Next workspace tab");
    linebuf_push(&lb, "  Ctrl+N / Ctrl+P        Move Down / Up in lists and viewers");
    linebuf_push(&lb, "  Ctrl+D / Ctrl+U        Scroll Down / Up half-page");
    linebuf_push(&lb, "  Ctrl+A                 Open [ Choose App ] (or line start in inputs)");
    linebuf_push(&lb, "  Ctrl+E                 Jump to File Manager (or line end in inputs)");
    linebuf_push(&lb, "  Ctrl+F                 Search / filter in current workspace or viewer");
    linebuf_push(&lb, "  Ctrl+R                 Refresh current workspace");
    linebuf_push(&lb, "  Ctrl+K                 Open Command Palette (same as ':')");
    linebuf_push(&lb, "  Ctrl+T                 Switch to Embedded Terminal (same as '!')");
    linebuf_push(&lb, "  Ctrl+B                 Suspend TUI & drop to interactive bash ('tui' returns)");
    linebuf_push(&lb, "  Ctrl+L                 Force full screen redraw");
    linebuf_push(&lb, "  Ctrl+G                 Show Help overlay (same as '?')");
    linebuf_push(&lb, "  Ctrl+Q / Ctrl+X        Quit Alpine OS Desktop (saves tab for --resume)");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "RETURN TO TUI FROM BASH & CLI OPTIONS:");
    linebuf_push(&lb, "  tui / back-tui / Alt+T Resume suspended TUI, switch from Tab 8, or relaunch");
    linebuf_push(&lb, "  os-desktop --resume    Reopen on last saved workspace tab");
    linebuf_push(&lb, "  os-desktop --guide     Start directly in 9:Help interactive guide");

    ui_show_viewer_modal("Help & Detailed User Guide", &lb);
    linebuf_free(&lb);
}

int ui_run_external(const char *cmd, bool wait_for_key) {
    def_prog_mode();
    endwin();

    printf("\033[2J\033[H");
    fflush(stdout);

    int rc = system(cmd);

    if (wait_for_key) {
        printf("\n\033[1;36m[Press Enter to return to %s...]\033[0m", APP_NAME);
        fflush(stdout);
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {
            /* drain until newline */
        }
    }

    reset_prog_mode();
    ui_init_keys();
    curs_set(0);
    clearok(curscr, TRUE);
    refresh();
    return rc;
}

void ui_drop_to_bash(AppState *app) {
    def_prog_mode();
    endwin();

    printf("\033[2J\033[H");
    printf("\033[1;36m[%s suspended]\033[0m Dropped to interactive bash. Type \033[1;33m'tui'\033[0m or \033[1;33m'exit'\033[0m to return to TUI.\n\n",
           APP_NAME);
    fflush(stdout);

    int rc = system("OS_DESKTOP_SUSPENDED=1 bash -i");
    (void)rc;

    reset_prog_mode();
    ui_init_keys();
    curs_set(0);
    clearok(curscr, TRUE);
    refresh();
    if (app) {
        ui_set_status(app, "Resumed %s from bash", APP_NAME);
    }
}

void ui_open_manpage(const char *section, const char *name) {
    if (!name || !*name) return;
    int cols = COLS > 40 ? COLS - 6 : 76;
    char qname[256], qsec[64];
    ui_shell_quote(name, qname, sizeof(qname));

    char cmd[512];
    if (section && *section) {
        ui_shell_quote(section, qsec, sizeof(qsec));
        snprintf(cmd, sizeof(cmd),
                 "MANPAGER=cat MANWIDTH=%d man %s %s 2>&1", cols, qsec, qname);
    } else {
        snprintf(cmd, sizeof(cmd),
                 "MANPAGER=cat MANWIDTH=%d man %s 2>&1", cols, qname);
    }

    LineBuf lb;
    linebuf_init(&lb);
    linebuf_capture_cmd(&lb, cmd, 8000);

    char title[256];
    if (section && *section) {
        snprintf(title, sizeof(title), "Man Page: %s(%s)", name, section);
    } else {
        snprintf(title, sizeof(title), "Man Page: %s", name);
    }
    ui_show_viewer_modal(title, &lb);
    linebuf_free(&lb);
}

void ui_set_status(AppState *app, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(app->status_msg, sizeof(app->status_msg), fmt, ap);
    va_end(ap);
}
