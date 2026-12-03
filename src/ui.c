#include "desktop.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/wait.h>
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
    char search[128] = {0};

    for (;;) {
        int inner_h = h - 3;
        int inner_w = w - 2;
        if (inner_h < 1) inner_h = 1;
        int max_scroll = (int)lb->count - inner_h;
        if (max_scroll < 0) max_scroll = 0;
        if (scroll > max_scroll) scroll = max_scroll;
        if (scroll < 0) scroll = 0;

        werase(win);
        ui_draw_box_title(win, title, true);
        ui_draw_linebuf(win, lb, scroll, 1, 1, inner_h, inner_w, search);

        wattron(win, COLOR_PAIR(CP_STATUS));
        mvwhline(win, h - 2, 1, ' ', inner_w);
        int pct = lb->count ? (int)(((scroll + inner_h) * 100) / (int)lb->count) : 100;
        if (pct > 100) pct = 100;
        if (search[0]) {
            mvwprintw(win, h - 2, 2,
                      "Line %d/%zu (%d%%) | Search:'%s' | j/k PgUp/Dn /search n/N q:Close",
                      scroll + 1, lb->count, pct, search);
        } else {
            mvwprintw(win, h - 2, 2,
                      "Line %d/%zu (%d%%) | Up/Dn/j/k PgUp/Dn g/G /Search q/Esc:Close",
                      scroll + 1, lb->count, pct);
        }
        wattroff(win, COLOR_PAIR(CP_STATUS));

        update_panels();
        doupdate();

        int ch = wgetch(win);
        if (ch == 'q' || ch == 'Q' || ch == 27) {
            break;
        } else if (ch == KEY_DOWN || ch == 'j') {
            scroll++;
        } else if (ch == KEY_UP || ch == 'k') {
            scroll--;
        } else if (ch == KEY_NPAGE || ch == ' ') {
            scroll += inner_h - 1;
        } else if (ch == KEY_PPAGE || ch == 'b') {
            scroll -= inner_h - 1;
        } else if (ch == 'g' || ch == KEY_HOME) {
            scroll = 0;
        } else if (ch == 'G' || ch == KEY_END) {
            scroll = max_scroll;
        } else if (ch == '/') {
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
    if (w > 72) w = 72;
    if (w < 30) w = cols - 2;
    int h = 7;
    int y0 = (rows - h) / 2;
    int x0 = (cols - w) / 2;

    WINDOW *win = newwin(h, w, y0, x0);
    PANEL  *pan = new_panel(win);
    keypad(win, TRUE);
    wbkgd(win, COLOR_PAIR(CP_MODAL));

    size_t len = strlen(out);
    if (len >= out_sz) len = out_sz - 1;
    out[len] = '\0';

    bool accepted = false;
    curs_set(1);

    for (;;) {
        werase(win);
        box(win, 0, 0);
        mvwprintw(win, 0, 2, " %s ", title);
        mvwprintw(win, 2, 2, "%.*s", w - 4, prompt);

        int field_w = w - 4;
        wattron(win, A_REVERSE);
        mvwhline(win, 3, 2, ' ', field_w);
        size_t start = 0;
        if ((int)len >= field_w) start = len - (size_t)field_w + 1;
        mvwaddnstr(win, 3, 2, out + start, field_w);
        wattroff(win, A_REVERSE);

        mvwprintw(win, 5, 2, "Enter: Confirm   Esc: Cancel");
        wmove(win, 3, 2 + (int)(len - start));

        update_panels();
        doupdate();

        int ch = wgetch(win);
        if (ch == 27) {
            accepted = false;
            break;
        } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
            accepted = true;
            break;
        } else if (ch == KEY_BACKSPACE || ch == 127 || ch == '\b') {
            if (len > 0) out[--len] = '\0';
        } else if (ch == 21) { /* Ctrl-U */
            len = 0;
            out[0] = '\0';
        } else if (ch >= 32 && ch < 127) {
            if (len + 1 < out_sz) {
                out[len++] = (char)ch;
                out[len]   = '\0';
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
    if (w > 64) w = 64;
    if (w < 30) w = cols - 2;
    int h = 7;
    int y0 = (rows - h) / 2;
    int x0 = (cols - w) / 2;

    WINDOW *win = newwin(h, w, y0, x0);
    PANEL  *pan = new_panel(win);
    keypad(win, TRUE);
    wbkgd(win, COLOR_PAIR(CP_MODAL));

    bool yes = false;
    for (;;) {
        werase(win);
        box(win, 0, 0);
        mvwprintw(win, 0, 2, " %s ", title);
        mvwprintw(win, 2, 2, "%.*s", w - 4, message);
        mvwprintw(win, 4, 2, "[y] Yes    [n / Esc] No");
        update_panels();
        doupdate();

        int ch = wgetch(win);
        if (ch == 'y' || ch == 'Y') {
            yes = true;
            break;
        } else if (ch == 'n' || ch == 'N' || ch == 27 || ch == 'q') {
            yes = false;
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
    linebuf_push(&lb, "ALPINE OS DESKTOP (" APP_VERSION ") - ncursesw/panelw Full-OS TUI");
    linebuf_push(&lb, "==================================================================");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "GLOBAL NAVIGATION:");
    linebuf_push(&lb, "  1 .. 7  or  F1 .. F7   Switch desktop workspaces:");
    linebuf_push(&lb, "    [1] Overview   - System dashboard & interactive app launcher");
    linebuf_push(&lb, "    [2] Files      - Built-in file manager, previewer & ClamAV scan");
    linebuf_push(&lb, "    [3] SecTools   - Categorized Kali/Parrot toolkit launcher");
    linebuf_push(&lb, "    [4] ManPages   - Interactive man-db browser & reader");
    linebuf_push(&lb, "    [5] Services   - file-watch-scanner, gitea, defense tools & logs");
    linebuf_push(&lb, "    [6] Packages   - apk & sectools-upgrade unified upgrade center");
    linebuf_push(&lb, "    [7] System     - Live CPU, memory, disks, network & processes");
    linebuf_push(&lb, "  Tab / Shift-Tab        Cycle workspaces");
    linebuf_push(&lb, "  F8 / A / Click Button  Open [ Choose App ] dialog (available OS apps)");
    linebuf_push(&lb, "  o (in Files)           Open [ Choose App ] to open selected file with any app");
    linebuf_push(&lb, "  :                      Command palette (run shell cmd or ':man <page>')");
    linebuf_push(&lb, "  !                      Drop to interactive bash shell (exit returns)");
    linebuf_push(&lb, "  ?                      Show this help overlay");
    linebuf_push(&lb, "  q / F10                Quit Alpine OS Desktop");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "WORKSPACE CONTROLS:");
    linebuf_push(&lb, "  Up/Down or j/k         Move selection");
    linebuf_push(&lb, "  Left/Right or h/l      Switch category/directory or scroll preview");
    linebuf_push(&lb, "  Enter                  Open / launch / view selected item");
    linebuf_push(&lb, "  /                      Filter / search in current workspace");
    linebuf_push(&lb, "  r                      Refresh data / run with custom args");
    linebuf_push(&lb, "  m                      Open man page for selected tool/item");
    linebuf_push(&lb, "");
    linebuf_push(&lb, "DOCUMENTATION:");
    linebuf_push(&lb, "  Run 'man os-desktop', 'man 7 sectools', 'man sectools-upgrade',");
    linebuf_push(&lb, "  'man file-watch-scanner', or 'man gitea' — or press [4] ManPages.");

    ui_show_viewer_modal("Help & Keybindings", &lb);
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
    curs_set(0);
    clearok(curscr, TRUE);
    refresh();
    return rc;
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
