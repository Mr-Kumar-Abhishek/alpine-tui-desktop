#include "desktop.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#define TERM_MAX_ROWS 128
#define TERM_MAX_COLS 256
#define TERM_SCROLLBACK 600

typedef struct {
    char ch;
    short pair;
    int attr;
} TermCell;

static int      pty_master = -1;
static pid_t    child_pid  = -1;
static bool     child_alive = false;
static bool     pty_exited_event = false;
static bool     scroll_mode = false;
static int      scroll_back_off = 0;

static int      grid_rows = 24;
static int      grid_cols = 80;
static int      cur_r = 0;
static int      cur_c = 0;
static short    cur_pair = CP_DEFAULT;
static int      cur_attr = 0;

static TermCell grid[TERM_MAX_ROWS][TERM_MAX_COLS];
static LineBuf  scrollback;

/* Minimal ANSI / VT100 escape parser state */
typedef enum {
    PS_TEXT = 0,
    PS_ESC  = 1,
    PS_CSI  = 2,
    PS_OSC  = 3
} ParseState;

static ParseState pstate = PS_TEXT;
static char       csi_buf[64];
static int        csi_len = 0;

static void clear_row(int r) {
    if (r < 0 || r >= TERM_MAX_ROWS) return;
    for (int c = 0; c < TERM_MAX_COLS; c++) {
        grid[r][c].ch   = ' ';
        grid[r][c].pair = CP_DEFAULT;
        grid[r][c].attr = 0;
    }
}

static void clear_screen(void) {
    for (int r = 0; r < TERM_MAX_ROWS; r++) clear_row(r);
    cur_r = 0;
    cur_c = 0;
}

static void push_row_to_scrollback(int r) {
    char line[TERM_MAX_COLS + 1];
    int last = -1;
    for (int c = 0; c < grid_cols && c < TERM_MAX_COLS; c++) {
        line[c] = grid[r][c].ch ? grid[r][c].ch : ' ';
        if (line[c] != ' ') last = c;
    }
    line[last + 1] = '\0';
    linebuf_push(&scrollback, line);
    if (scrollback.count > TERM_SCROLLBACK) {
        free(scrollback.lines[0]);
        memmove(scrollback.lines, scrollback.lines + 1,
                (scrollback.count - 1) * sizeof(char *));
        scrollback.count--;
    }
}

static void scroll_up_one(void) {
    push_row_to_scrollback(0);
    for (int r = 0; r < grid_rows - 1; r++) {
        memcpy(grid[r], grid[r + 1], sizeof(grid[0]));
    }
    clear_row(grid_rows - 1);
}

static void newline_feed(void) {
    cur_r++;
    if (cur_r >= grid_rows) {
        scroll_up_one();
        cur_r = grid_rows - 1;
    }
}

static void apply_sgr(const char *params) {
    if (!params || !*params) {
        cur_pair = CP_DEFAULT;
        cur_attr = 0;
        return;
    }
    char copy[64];
    snprintf(copy, sizeof(copy), "%s", params);
    char *save = NULL;
    for (char *tok = strtok_r(copy, ";", &save); tok; tok = strtok_r(NULL, ";", &save)) {
        int v = atoi(tok);
        if (v == 0) {
            cur_pair = CP_DEFAULT;
            cur_attr = 0;
        } else if (v == 1) {
            cur_attr |= A_BOLD;
        } else if (v == 4) {
            cur_attr |= A_UNDERLINE;
        } else if (v == 7) {
            cur_attr |= A_REVERSE;
        } else if (v == 22) {
            cur_attr &= ~A_BOLD;
        } else if (v == 31 || v == 91) {
            cur_pair = CP_ERR;
        } else if (v == 32 || v == 92) {
            cur_pair = CP_OK;
        } else if (v == 33 || v == 93) {
            cur_pair = CP_WARN;
        } else if (v == 34 || v == 36 || v == 94 || v == 96) {
            cur_pair = CP_DIR;
        } else if (v == 37 || v == 39 || v == 97) {
            cur_pair = CP_DEFAULT;
        }
    }
}

static void handle_csi(char final) {
    csi_buf[csi_len] = '\0';
    int p1 = 0, p2 = 0;
    const char *p = csi_buf;
    if (*p == '?') {
        /* DEC private modes (cursor show/hide, bracketed paste, etc.) - ignore safely */
        return;
    }
    int n = sscanf(p, "%d;%d", &p1, &p2);

    switch (final) {
        case 'm':
            apply_sgr(p);
            break;
        case 'H':
        case 'f': {
            int rr = (n >= 1 && p1 > 0) ? p1 - 1 : 0;
            int cc = (n >= 2 && p2 > 0) ? p2 - 1 : 0;
            if (rr >= grid_rows) rr = grid_rows - 1;
            if (cc >= grid_cols) cc = grid_cols - 1;
            cur_r = rr;
            cur_c = cc;
            break;
        }
        case 'A': {
            int d = (n >= 1 && p1 > 0) ? p1 : 1;
            cur_r -= d;
            if (cur_r < 0) cur_r = 0;
            break;
        }
        case 'B': {
            int d = (n >= 1 && p1 > 0) ? p1 : 1;
            cur_r += d;
            if (cur_r >= grid_rows) cur_r = grid_rows - 1;
            break;
        }
        case 'C': {
            int d = (n >= 1 && p1 > 0) ? p1 : 1;
            cur_c += d;
            if (cur_c >= grid_cols) cur_c = grid_cols - 1;
            break;
        }
        case 'D': {
            int d = (n >= 1 && p1 > 0) ? p1 : 1;
            cur_c -= d;
            if (cur_c < 0) cur_c = 0;
            break;
        }
        case 'G': {
            int cc = (n >= 1 && p1 > 0) ? p1 - 1 : 0;
            if (cc >= grid_cols) cc = grid_cols - 1;
            cur_c = cc;
            break;
        }
        case 'J': {
            int mode = (n >= 1) ? p1 : 0;
            if (mode == 2 || mode == 3) {
                clear_screen();
            } else if (mode == 0) {
                for (int c = cur_c; c < grid_cols; c++) {
                    grid[cur_r][c].ch = ' ';
                    grid[cur_r][c].pair = CP_DEFAULT;
                    grid[cur_r][c].attr = 0;
                }
                for (int r = cur_r + 1; r < grid_rows; r++) clear_row(r);
            }
            break;
        }
        case 'K': {
            int mode = (n >= 1) ? p1 : 0;
            if (mode == 0) {
                for (int c = cur_c; c < grid_cols; c++) {
                    grid[cur_r][c].ch = ' ';
                    grid[cur_r][c].pair = CP_DEFAULT;
                    grid[cur_r][c].attr = 0;
                }
            } else if (mode == 1) {
                for (int c = 0; c <= cur_c && c < grid_cols; c++) {
                    grid[cur_r][c].ch = ' ';
                    grid[cur_r][c].pair = CP_DEFAULT;
                    grid[cur_r][c].attr = 0;
                }
            } else if (mode == 2) {
                clear_row(cur_r);
            }
            break;
        }
        default:
            break;
    }
}

static void feed_bytes(const unsigned char *buf, ssize_t n) {
    for (ssize_t i = 0; i < n; i++) {
        unsigned char c = buf[i];
        if (pstate == PS_OSC) {
            if (c == 0x07 || c == '\\') pstate = PS_TEXT;
            continue;
        }
        if (pstate == PS_ESC) {
            if (c == '[') {
                pstate = PS_CSI;
                csi_len = 0;
            } else if (c == ']') {
                pstate = PS_OSC;
            } else {
                pstate = PS_TEXT;
            }
            continue;
        }
        if (pstate == PS_CSI) {
            if (c >= 0x40 && c <= 0x7e) {
                handle_csi((char)c);
                pstate = PS_TEXT;
            } else if (csi_len + 1 < (int)sizeof(csi_buf)) {
                csi_buf[csi_len++] = (char)c;
            }
            continue;
        }

        if (c == 0x1b) {
            pstate = PS_ESC;
        } else if (c == '\r') {
            cur_c = 0;
        } else if (c == '\n') {
            newline_feed();
        } else if (c == '\b') {
            if (cur_c > 0) cur_c--;
        } else if (c == '\t') {
            int next = (cur_c + 8) & ~7;
            if (next >= grid_cols) next = grid_cols - 1;
            while (cur_c < next) {
                grid[cur_r][cur_c].ch = ' ';
                cur_c++;
            }
        } else if (c == 0x07) {
            /* bell - ignore */
        } else if (c >= 0x20 && c < 0x7f) {
            if (cur_c >= grid_cols) {
                cur_c = 0;
                newline_feed();
            }
            grid[cur_r][cur_c].ch   = (char)c;
            grid[cur_r][cur_c].pair = cur_pair;
            grid[cur_r][cur_c].attr = cur_attr;
            cur_c++;
        }
    }
}

static void stop_pty(void) {
    if (pty_master >= 0) {
        close(pty_master);
        pty_master = -1;
    }
    if (child_pid > 0) {
        kill(child_pid, SIGHUP);
        int st = 0;
        waitpid(child_pid, &st, WNOHANG);
        child_pid = -1;
    }
    child_alive = false;
}

static void resize_pty(int rows, int cols) {
    if (rows < 4) rows = 4;
    if (cols < 20) cols = 20;
    if (rows > TERM_MAX_ROWS) rows = TERM_MAX_ROWS;
    if (cols > TERM_MAX_COLS) cols = TERM_MAX_COLS;

    if (rows == grid_rows && cols == grid_cols) return;
    grid_rows = rows;
    grid_cols = cols;
    if (cur_r >= grid_rows) cur_r = grid_rows - 1;
    if (cur_c >= grid_cols) cur_c = grid_cols - 1;

    if (pty_master >= 0) {
        struct winsize ws;
        memset(&ws, 0, sizeof(ws));
        ws.ws_row = (unsigned short)grid_rows;
        ws.ws_col = (unsigned short)grid_cols;
        ioctl(pty_master, TIOCSWINSZ, &ws);
    }
}

static void start_pty(int rows, int cols) {
    stop_pty();
    clear_screen();
    linebuf_clear(&scrollback);
    scroll_mode = false;
    scroll_back_off = 0;
    pstate = PS_TEXT;

    if (rows < 4) rows = 20;
    if (cols < 20) cols = 80;
    if (rows > TERM_MAX_ROWS) rows = TERM_MAX_ROWS;
    if (cols > TERM_MAX_COLS) cols = TERM_MAX_COLS;
    grid_rows = rows;
    grid_cols = cols;

    int mfd = posix_openpt(O_RDWR | O_NOCTTY);
    if (mfd < 0) return;
    if (grantpt(mfd) != 0 || unlockpt(mfd) != 0) {
        close(mfd);
        return;
    }
    char *sname = ptsname(mfd);
    if (!sname) {
        close(mfd);
        return;
    }

    struct winsize ws;
    memset(&ws, 0, sizeof(ws));
    ws.ws_row = (unsigned short)grid_rows;
    ws.ws_col = (unsigned short)grid_cols;
    ioctl(mfd, TIOCSWINSZ, &ws);

    pid_t pid = fork();
    if (pid < 0) {
        close(mfd);
        return;
    }
    if (pid == 0) {
        close(mfd);
        setsid();
        int sfd = open(sname, O_RDWR);
        if (sfd < 0) _exit(127);
        ioctl(sfd, TIOCSCTTY, 0);
        dup2(sfd, STDIN_FILENO);
        dup2(sfd, STDOUT_FILENO);
        dup2(sfd, STDERR_FILENO);
        if (sfd > 2) close(sfd);

        setenv("TERM", "xterm-256color", 1);
        setenv("PS1", "\\u@\\h:\\w\\$ ", 1);
        const char *shell = "/bin/bash";
        if (access(shell, X_OK) != 0) shell = "/bin/sh";
        execl(shell, shell, "-i", (char *)NULL);
        _exit(127);
    }

    int flags = fcntl(mfd, F_GETFL, 0);
    if (flags >= 0) fcntl(mfd, F_SETFL, flags | O_NONBLOCK);
    pty_master = mfd;
    child_pid = pid;
    child_alive = true;
    pty_exited_event = false;
}

void view_terminal_poll(void) {
    if (pty_master < 0) return;

    bool was_alive = child_alive;
    unsigned char buf[4096];
    for (int iter = 0; iter < 16; iter++) {
        struct pollfd pfd;
        pfd.fd = pty_master;
        pfd.events = POLLIN;
        pfd.revents = 0;
        if (poll(&pfd, 1, 0) <= 0) break;
        ssize_t n = read(pty_master, buf, sizeof(buf));
        if (n > 0) {
            feed_bytes(buf, n);
        } else {
            if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
                child_alive = false;
            }
            break;
        }
    }

    if (child_pid > 0) {
        int st = 0;
        if (waitpid(child_pid, &st, WNOHANG) == child_pid) {
            child_alive = false;
            child_pid = -1;
        }
    }

    if (was_alive && !child_alive) {
        pty_exited_event = true;
    }
}

void view_terminal_init(void) {
    linebuf_init(&scrollback);
    clear_screen();
    pty_master = -1;
    child_pid = -1;
    child_alive = false;
    pty_exited_event = false;
    scroll_mode = false;
}

void view_terminal_free(void) {
    stop_pty();
    linebuf_free(&scrollback);
}

bool view_terminal_is_typing(void) {
    return child_alive && !scroll_mode;
}

bool view_terminal_consume_exited(void) {
    if (!pty_exited_event) return false;
    pty_exited_event = false;
    stop_pty();
    scroll_mode = false;
    scroll_back_off = 0;
    return true;
}

void view_terminal_cd(const char *dir) {
    if (!dir || !*dir) return;
    if (!child_alive) {
        start_pty(grid_rows, grid_cols);
    }
    if (pty_master >= 0) {
        char qdir[1024], cmd[1100];
        ui_shell_quote(dir, qdir, sizeof(qdir));
        snprintf(cmd, sizeof(cmd), "cd %s\n", qdir);
        ssize_t unused = write(pty_master, cmd, strlen(cmd));
        (void)unused;
    }
}

void view_terminal_draw(WINDOW *win, AppState *app) {
    int h, w;
    getmaxyx(win, h, w);
    int inner_h = h - 3;
    int inner_w = w - 2;
    if (inner_h < 4) inner_h = 4;
    if (inner_w < 20) inner_w = 20;

    if (pty_master < 0) {
        start_pty(inner_h, inner_w);
        ui_set_status(app, "Embedded PTY Terminal started (Alt+1-8/F1-F8:Switch Tabs  Ctrl+]:ScrollMode)");
    } else {
        resize_pty(inner_h, inner_w);
    }

    view_terminal_poll();

    char title[160];
    if (!child_alive) {
        snprintf(title, sizeof(title), "Terminal [EXITED] (r:Restart Shell  Alt+1-8:Switch Tab)");
    } else if (scroll_mode) {
        snprintf(title, sizeof(title),
                 "Terminal [SCROLL MODE +%d/%zu] (Arrows/PgUp/PgDn:Scroll  i/Enter/Esc:Resume Typing  r:Restart)",
                 scroll_back_off, scrollback.count);
    } else {
        snprintf(title, sizeof(title),
                 "Terminal [LIVE PTY bash] (exit/Ctrl+D:Back to TUI  Ctrl+]:ScrollMode  Alt+1-8:Tabs)");
    }
    ui_draw_box_title(win, title, !scroll_mode);

    if (scroll_mode && scroll_back_off > 0) {
        /* Render combined scrollback + live grid view */
        int total_lines = (int)scrollback.count + grid_rows;
        int top = total_lines - grid_rows - scroll_back_off;
        if (top < 0) top = 0;
        for (int r = 0; r < inner_h; r++) {
            int line_idx = top + r;
            mvwhline(win, 1 + r, 1, ' ', inner_w);
            if (line_idx < (int)scrollback.count) {
                mvwaddnstr(win, 1 + r, 1, scrollback.lines[line_idx], inner_w);
            } else {
                int gr = line_idx - (int)scrollback.count;
                if (gr >= 0 && gr < grid_rows) {
                    for (int c = 0; c < inner_w && c < grid_cols; c++) {
                        TermCell *cell = &grid[gr][c];
                        wattron(win, COLOR_PAIR(cell->pair) | cell->attr);
                        mvwaddch(win, 1 + r, 1 + c, (unsigned char)(cell->ch ? cell->ch : ' '));
                        wattroff(win, COLOR_PAIR(cell->pair) | cell->attr);
                    }
                }
            }
        }
    } else {
        for (int r = 0; r < inner_h && r < grid_rows; r++) {
            for (int c = 0; c < inner_w && c < grid_cols; c++) {
                TermCell *cell = &grid[r][c];
                bool is_cursor = (child_alive && !scroll_mode && r == cur_r && c == cur_c);
                int attr = cell->attr | (is_cursor ? A_REVERSE : 0);
                wattron(win, COLOR_PAIR(cell->pair) | attr);
                mvwaddch(win, 1 + r, 1 + c, (unsigned char)(cell->ch ? cell->ch : ' '));
                wattroff(win, COLOR_PAIR(cell->pair) | attr);
            }
        }
    }

    /* Bottom toolbar inside terminal window */
    wattron(win, COLOR_PAIR(scroll_mode ? CP_WARN : CP_TAB_ACT) | A_BOLD);
    mvwprintw(win, h - 2, 2, scroll_mode ? " [ SCROLL ] " : " [ LIVE PTY ] ");
    wattroff(win, COLOR_PAIR(scroll_mode ? CP_WARN : CP_TAB_ACT) | A_BOLD);
    wattron(win, COLOR_PAIR(CP_DIM));
    if (w > 20) {
        mvwprintw(win, h - 2, 17, "%.*s", w - 19,
                  "exit/Ctrl+D:Back to TUI  Ctrl+]:ScrollMode  Alt+1-8/F1-F7:Workspaces  F10/Alt+Q:Quit");
    }
    wattroff(win, COLOR_PAIR(CP_DIM));
}

static void send_str(const char *s) {
    if (pty_master < 0 || !child_alive) return;
    ssize_t unused = write(pty_master, s, strlen(s));
    (void)unused;
}

void view_terminal_input(int ch, AppState *app) {
    /* Ctrl+] (0x1d) toggles Scroll/Command mode vs Live PTY typing */
    if (ch == 0x1d) {
        scroll_mode = !scroll_mode;
        if (!scroll_mode) scroll_back_off = 0;
        ui_set_status(app, "Terminal: %s",
                      scroll_mode ? "SCROLL/CMD MODE (Arrows:Scroll  i/Enter:Resume  r:Restart)"
                                  : "LIVE PTY MODE (Keys sent directly to bash)");
        return;
    }

    if (!child_alive || scroll_mode) {
        if (ch == 'i' || ch == '\n' || ch == '\r' || ch == KEY_ENTER || ch == 27) {
            if (!child_alive) {
                start_pty(grid_rows, grid_cols);
                ui_set_status(app, "Restarted embedded PTY Bash shell");
            } else {
                scroll_mode = false;
                scroll_back_off = 0;
                ui_set_status(app, "Resumed LIVE PTY typing");
            }
        } else if (ch == 'r' || ch == 'R') {
            start_pty(grid_rows, grid_cols);
            ui_set_status(app, "Restarted embedded PTY Bash shell");
        } else if (ch == 'c') {
            clear_screen();
            scroll_back_off = 0;
        } else if (ch == 'f') {
            ui_run_external("exec bash -l", false);
        } else if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
            if ((size_t)scroll_back_off < scrollback.count) scroll_back_off++;
        } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
            if (scroll_back_off > 0) scroll_back_off--;
        } else if (ch == KEY_PPAGE || ch == CTRL_KEY('u')) {
            scroll_back_off += 10;
            if ((size_t)scroll_back_off > scrollback.count) scroll_back_off = (int)scrollback.count;
        } else if (ch == KEY_NPAGE || ch == CTRL_KEY('d')) {
            scroll_back_off -= 10;
            if (scroll_back_off < 0) scroll_back_off = 0;
        }
        return;
    }

    /* LIVE PTY MODE: Forward keys directly to the child bash PTY */
    scroll_back_off = 0;
    if (ch == KEY_UP)            send_str("\033[A");
    else if (ch == KEY_DOWN)     send_str("\033[B");
    else if (ch == KEY_RIGHT)    send_str("\033[C");
    else if (ch == KEY_LEFT)     send_str("\033[D");
    else if (ch == KEY_HOME)     send_str("\033[H");
    else if (ch == KEY_END)      send_str("\033[F");
    else if (ch == KEY_DC)       send_str("\033[3~");
    else if (ch == KEY_PPAGE)    send_str("\033[5~");
    else if (ch == KEY_NPAGE)    send_str("\033[6~");
    else if (ch == KEY_BACKSPACE || ch == 127 || ch == '\b') {
        char bs = 0x7f;
        ssize_t unused = write(pty_master, &bs, 1);
        (void)unused;
    } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
        char cr = '\r';
        ssize_t unused = write(pty_master, &cr, 1);
        (void)unused;
    } else if (ch >= 1 && ch < 127) {
        char c = (char)ch;
        ssize_t unused = write(pty_master, &c, 1);
        (void)unused;
    }
}
