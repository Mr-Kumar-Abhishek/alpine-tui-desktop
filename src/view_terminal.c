#include "desktop.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>

#define TERM_MAX_ROWS   128
#define TERM_MAX_COLS   256
#define TERM_SCROLLBACK 600
#define PAIR_CACHE_BASE 32
#define PAIR_CACHE_MAX  1024

typedef struct {
    wchar_t wch;   /* Unicode codepoint (L' ' default; 0 = wide-char continuation) */
    short   fg;    /* -1 = scheme default fg, 0..15 = ANSI palette, 16..255 = xterm-256 */
    short   bg;    /* -1 = scheme default bg, 0..15 = ANSI palette, 16..255 = xterm-256 */
    int     attr;  /* A_BOLD, A_DIM, A_ITALIC, A_UNDERLINE, A_REVERSE */
} TermCell;

typedef struct {
    const char *name;
    short       def_fg;
    short       def_bg;
    short       ansi[16];
} PtyScheme;

static const PtyScheme SCHEMES[] = {
    {
        "default", -1, -1,
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 }
    },
    {
        "dracula", 255, 235,
        { 235, 203, 84, 228, 141, 212, 117, 255, 60, 210, 120, 229, 147, 218, 159, 231 }
    },
    {
        "gruvbox", 223, 235,
        { 235, 124, 106, 172, 66, 132, 72, 246, 245, 167, 142, 214, 109, 175, 108, 223 }
    },
    {
        "solarized", 244, 234,
        { 235, 160, 64, 136, 33, 125, 37, 254, 234, 166, 240, 241, 244, 61, 245, 230 }
    },
    {
        "nord", 253, 236,
        { 237, 131, 108, 222, 110, 139, 109, 254, 240, 174, 150, 223, 111, 176, 116, 255 }
    },
    {
        "cyber", 87, 233,
        { 233, 197, 48, 226, 39, 201, 51, 255, 240, 204, 84, 227, 45, 207, 123, 231 }
    }
};
#define SCHEME_COUNT ((int)(sizeof(SCHEMES) / sizeof(SCHEMES[0])))

static int cur_scheme = 0;

typedef struct {
    short fg;
    short bg;
} PairEntry;

static PairEntry pair_cache[PAIR_CACHE_MAX];
static int       pair_cache_count = 0;
static int       pair_cache_next  = 0;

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
static int      saved_r = 0;
static int      saved_c = 0;
static short    cur_fg = -1;
static short    cur_bg = -1;
static int      cur_attr = 0;
static bool     cursor_visible = true;

static TermCell grid[TERM_MAX_ROWS][TERM_MAX_COLS];
static LineBuf  scrollback;

/* ANSI / VT100 / xterm / DCS / APC escape parser state */
typedef enum {
    PS_TEXT = 0,
    PS_ESC  = 1,
    PS_CSI  = 2,
    PS_OSC  = 3,
    PS_DCS  = 4,
    PS_APC  = 5
} ParseState;

static ParseState pstate = PS_TEXT;
static bool       st_esc_seen = false;
static char       csi_buf[256];
static int        csi_len = 0;

static unsigned char utf8_buf[4];
static int           utf8_len = 0;
static int           utf8_expected = 0;

static void reset_pair_cache(void) {
    pair_cache_count = 0;
    pair_cache_next  = 0;
}

bool view_terminal_set_scheme(const char *name) {
    if (!name || !*name) return false;
    for (int i = 0; i < SCHEME_COUNT; i++) {
        if (strcasecmp(name, SCHEMES[i].name) == 0) {
            cur_scheme = i;
            reset_pair_cache();
            return true;
        }
    }
    return false;
}

void view_terminal_cycle_scheme(void) {
    cur_scheme = (cur_scheme + 1) % SCHEME_COUNT;
    reset_pair_cache();
}

const char *view_terminal_scheme_name(void) {
    return SCHEMES[cur_scheme].name;
}

static short rgb_to_xterm256(int r, int g, int b) {
    if (r < 0) r = 0;
    if (r > 255) r = 255;
    if (g < 0) g = 0;
    if (g > 255) g = 255;
    if (b < 0) b = 0;
    if (b > 255) b = 255;

    if (COLORS < 256) {
        short idx = 0;
        if (r >= 128) idx |= 1;
        if (g >= 128) idx |= 2;
        if (b >= 128) idx |= 4;
        return idx;
    }

    static const int levels[6] = { 0, 95, 135, 175, 215, 255 };
    int ri = 0, gi = 0, bi = 0;
    int best_r = 1000000, best_g = 1000000, best_b = 1000000;
    for (int i = 0; i < 6; i++) {
        int dr = r - levels[i];
        int dg = g - levels[i];
        int db = b - levels[i];
        if (dr * dr < best_r) { best_r = dr * dr; ri = i; }
        if (dg * dg < best_g) { best_g = dg * dg; gi = i; }
        if (db * db < best_b) { best_b = db * db; bi = i; }
    }
    int cube_err = best_r + best_g + best_b;
    short cube_idx = (short)(16 + 36 * ri + 6 * gi + bi);

    int avg = (r + g + b) / 3;
    int k = (avg - 8 + 5) / 10;
    if (k < 0) k = 0;
    if (k > 23) k = 23;
    int gv = 8 + 10 * k;
    int gray_err = (r - gv) * (r - gv) + (g - gv) * (g - gv) + (b - gv) * (b - gv);
    short gray_idx = (short)(232 + k);

    return (gray_err < cube_err) ? gray_idx : cube_idx;
}

static short resolve_scheme_color(short c) {
    if (c < 0) return -1;
    if (c < 16) c = SCHEMES[cur_scheme].ansi[c];
    if (COLORS > 0 && c >= COLORS) {
        c = (short)(c % COLORS);
    }
    return c;
}

static short get_term_pair(short fg, short bg) {
    const PtyScheme *sc = &SCHEMES[cur_scheme];
    short eff_fg = (fg < 0) ? sc->def_fg : resolve_scheme_color(fg);
    short eff_bg = (bg < 0) ? sc->def_bg : resolve_scheme_color(bg);

    if (COLORS > 0 && eff_fg >= COLORS) eff_fg = (short)(eff_fg % COLORS);
    if (COLORS > 0 && eff_bg >= COLORS) eff_bg = (short)(eff_bg % COLORS);

    if (eff_fg == -1 && eff_bg == -1) return CP_DEFAULT;

    int max_slots = PAIR_CACHE_MAX;
    if (COLOR_PAIRS > PAIR_CACHE_BASE) {
        int avail = COLOR_PAIRS - PAIR_CACHE_BASE;
        if (avail < max_slots) max_slots = avail;
    } else {
        return CP_DEFAULT;
    }
    if (max_slots <= 0) return CP_DEFAULT;

    for (int i = 0; i < pair_cache_count; i++) {
        if (pair_cache[i].fg == eff_fg && pair_cache[i].bg == eff_bg) {
            return (short)(PAIR_CACHE_BASE + i);
        }
    }

    int slot = (pair_cache_count < max_slots) ? pair_cache_count++ : pair_cache_next;
    pair_cache_next = (slot + 1) % max_slots;
    pair_cache[slot].fg = eff_fg;
    pair_cache[slot].bg = eff_bg;
    init_pair((short)(PAIR_CACHE_BASE + slot), eff_fg, eff_bg);
    return (short)(PAIR_CACHE_BASE + slot);
}

static void clear_cell(TermCell *cell) {
    cell->wch  = L' ';
    cell->fg   = cur_fg;
    cell->bg   = cur_bg;
    cell->attr = 0;
}

static void clear_row(int r) {
    if (r < 0 || r >= TERM_MAX_ROWS) return;
    for (int c = 0; c < TERM_MAX_COLS; c++) {
        grid[r][c].wch  = L' ';
        grid[r][c].fg   = -1;
        grid[r][c].bg   = -1;
        grid[r][c].attr = 0;
    }
}

static void clear_screen(void) {
    for (int r = 0; r < TERM_MAX_ROWS; r++) clear_row(r);
    cur_r = 0;
    cur_c = 0;
}

static void push_row_to_scrollback(int r) {
    char line[TERM_MAX_COLS * 4 + 1];
    int pos = 0;
    int last_non_space = 0;
    mbstate_t st;
    memset(&st, 0, sizeof(st));

    for (int c = 0; c < grid_cols && c < TERM_MAX_COLS; c++) {
        wchar_t wc = grid[r][c].wch;
        if (wc == 0) continue;
        if (wc == 0) wc = L' ';
        char mb[MB_LEN_MAX + 1];
        size_t len = wcrtomb(mb, wc, &st);
        if (len == (size_t)-1 || len == 0) {
            mb[0] = (wc >= 0x20 && wc < 0x7f) ? (char)wc : ' ';
            len = 1;
            memset(&st, 0, sizeof(st));
        }
        if (pos + (int)len >= (int)sizeof(line)) break;
        memcpy(line + pos, mb, len);
        pos += (int)len;
        if (wc != L' ') last_non_space = pos;
    }
    line[last_non_space] = '\0';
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

static void scroll_down_one(void) {
    for (int r = grid_rows - 1; r > 0; r--) {
        memcpy(grid[r], grid[r - 1], sizeof(grid[0]));
    }
    clear_row(0);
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
        cur_fg = -1;
        cur_bg = -1;
        cur_attr = 0;
        return;
    }
    int vals[64];
    int nvals = 0;
    const char *p = params;
    while (*p && nvals < 64) {
        if (*p == ';' || *p == ':') {
            vals[nvals++] = 0;
            p++;
            continue;
        }
        char *end = NULL;
        long v = strtol(p, &end, 10);
        if (end == p) {
            p++;
            continue;
        }
        vals[nvals++] = (int)v;
        p = end;
        if (*p == ';' || *p == ':') p++;
    }
    if (nvals == 0) {
        cur_fg = -1;
        cur_bg = -1;
        cur_attr = 0;
        return;
    }

    for (int i = 0; i < nvals; i++) {
        int v = vals[i];
        if (v == 0) {
            cur_fg = -1;
            cur_bg = -1;
            cur_attr = 0;
        } else if (v == 1) {
            cur_attr |= A_BOLD;
        } else if (v == 2) {
            cur_attr |= A_DIM;
        } else if (v == 3) {
#ifdef A_ITALIC
            cur_attr |= A_ITALIC;
#endif
        } else if (v == 4) {
            cur_attr |= A_UNDERLINE;
        } else if (v == 7) {
            cur_attr |= A_REVERSE;
        } else if (v == 22) {
            cur_attr &= ~(A_BOLD | A_DIM);
        } else if (v == 23) {
#ifdef A_ITALIC
            cur_attr &= ~A_ITALIC;
#endif
        } else if (v == 24) {
            cur_attr &= ~A_UNDERLINE;
        } else if (v == 27) {
            cur_attr &= ~A_REVERSE;
        } else if (v >= 30 && v <= 37) {
            cur_fg = (short)(v - 30);
        } else if (v >= 90 && v <= 97) {
            cur_fg = (short)(8 + (v - 90));
        } else if (v == 39) {
            cur_fg = -1;
        } else if (v >= 40 && v <= 47) {
            cur_bg = (short)(v - 40);
        } else if (v >= 100 && v <= 107) {
            cur_bg = (short)(8 + (v - 100));
        } else if (v == 49) {
            cur_bg = -1;
        } else if ((v == 38 || v == 48) && i + 1 < nvals) {
            bool is_fg = (v == 38);
            int mode = vals[i + 1];
            if (mode == 5 && i + 2 < nvals) {
                int idx = vals[i + 2];
                if (idx < 0) idx = 0;
                if (idx > 255) idx = 255;
                if (is_fg) cur_fg = (short)idx;
                else       cur_bg = (short)idx;
                i += 2;
            } else if (mode == 2) {
                /* Support both 38;2;r;g;b and 38:2:colorspace:r:g:b */
                if (i + 5 < nvals && strchr(params, ':')) {
                    short c = rgb_to_xterm256(vals[i + 3], vals[i + 4], vals[i + 5]);
                    if (is_fg) cur_fg = c;
                    else       cur_bg = c;
                    i += 5;
                } else if (i + 4 < nvals) {
                    short c = rgb_to_xterm256(vals[i + 2], vals[i + 3], vals[i + 4]);
                    if (is_fg) cur_fg = c;
                    else       cur_bg = c;
                    i += 4;
                }
            }
        }
    }
}

static void handle_csi(char final) {
    csi_buf[csi_len] = '\0';
    int p1 = 0, p2 = 0;
    const char *p = csi_buf;
    if (*p == '?') {
        int mode = atoi(p + 1);
        if (mode == 25) {
            cursor_visible = (final == 'h');
        } else if (mode == 1049 || mode == 47 || mode == 1047) {
            clear_screen();
        }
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
        case 'd': {
            int rr = (n >= 1 && p1 > 0) ? p1 - 1 : 0;
            if (rr >= grid_rows) rr = grid_rows - 1;
            cur_r = rr;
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
        case 's':
            saved_r = cur_r;
            saved_c = cur_c;
            break;
        case 'u':
            cur_r = saved_r;
            cur_c = saved_c;
            if (cur_r >= grid_rows) cur_r = grid_rows - 1;
            if (cur_c >= grid_cols) cur_c = grid_cols - 1;
            break;
        case 'L': {
            int d = (n >= 1 && p1 > 0) ? p1 : 1;
            for (int k = 0; k < d; k++) {
                for (int r = grid_rows - 1; r > cur_r; r--) {
                    memcpy(grid[r], grid[r - 1], sizeof(grid[0]));
                }
                clear_row(cur_r);
            }
            break;
        }
        case 'M': {
            int d = (n >= 1 && p1 > 0) ? p1 : 1;
            for (int k = 0; k < d; k++) {
                for (int r = cur_r; r < grid_rows - 1; r++) {
                    memcpy(grid[r], grid[r + 1], sizeof(grid[0]));
                }
                clear_row(grid_rows - 1);
            }
            break;
        }
        case 'J': {
            int mode = (n >= 1) ? p1 : 0;
            if (mode == 2 || mode == 3) {
                clear_screen();
            } else if (mode == 0) {
                for (int c = cur_c; c < grid_cols; c++) clear_cell(&grid[cur_r][c]);
                for (int r = cur_r + 1; r < grid_rows; r++) clear_row(r);
            } else if (mode == 1) {
                for (int r = 0; r < cur_r; r++) clear_row(r);
                for (int c = 0; c <= cur_c && c < grid_cols; c++) clear_cell(&grid[cur_r][c]);
            }
            break;
        }
        case 'K': {
            int mode = (n >= 1) ? p1 : 0;
            if (mode == 0) {
                for (int c = cur_c; c < grid_cols; c++) clear_cell(&grid[cur_r][c]);
            } else if (mode == 1) {
                for (int c = 0; c <= cur_c && c < grid_cols; c++) clear_cell(&grid[cur_r][c]);
            } else if (mode == 2) {
                clear_row(cur_r);
            }
            break;
        }
        default:
            break;
    }
}

static void put_wchar(wchar_t wc) {
    int cw = wcwidth(wc);
    if (cw < 1) cw = 1;
    if (cur_c + cw > grid_cols) {
        cur_c = 0;
        newline_feed();
    }
    grid[cur_r][cur_c].wch  = wc;
    grid[cur_r][cur_c].fg   = cur_fg;
    grid[cur_r][cur_c].bg   = cur_bg;
    grid[cur_r][cur_c].attr = cur_attr;
    if (cw == 2 && cur_c + 1 < grid_cols) {
        grid[cur_r][cur_c + 1].wch  = 0;
        grid[cur_r][cur_c + 1].fg   = cur_fg;
        grid[cur_r][cur_c + 1].bg   = cur_bg;
        grid[cur_r][cur_c + 1].attr = cur_attr;
    }
    cur_c += cw;
}

static void feed_bytes(const unsigned char *buf, ssize_t n) {
    for (ssize_t i = 0; i < n; i++) {
        unsigned char c = buf[i];
        if (pstate == PS_OSC) {
            if (c == 0x07 || (st_esc_seen && c == '\\')) {
                pstate = PS_TEXT;
                st_esc_seen = false;
            } else {
                st_esc_seen = (c == 0x1b);
            }
            continue;
        }
        if (pstate == PS_DCS || pstate == PS_APC) {
            if (st_esc_seen && c == '\\') {
                pstate = PS_TEXT;
                st_esc_seen = false;
            } else {
                st_esc_seen = (c == 0x1b);
            }
            continue;
        }
        if (pstate == PS_ESC) {
            st_esc_seen = false;
            if (c == '[') {
                pstate = PS_CSI;
                csi_len = 0;
            } else if (c == ']') {
                pstate = PS_OSC;
            } else if (c == 'P') {
                pstate = PS_DCS;
            } else if (c == '_') {
                pstate = PS_APC;
            } else if (c == '7') {
                saved_r = cur_r;
                saved_c = cur_c;
                pstate = PS_TEXT;
            } else if (c == '8') {
                cur_r = saved_r;
                cur_c = saved_c;
                pstate = PS_TEXT;
            } else if (c == 'M') {
                if (cur_r > 0) cur_r--;
                else scroll_down_one();
                pstate = PS_TEXT;
            } else if (c == 'c') {
                cur_fg = -1;
                cur_bg = -1;
                cur_attr = 0;
                cursor_visible = true;
                clear_screen();
                pstate = PS_TEXT;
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

        if (utf8_expected > 0) {
            if ((c & 0xC0) == 0x80) {
                utf8_buf[utf8_len++] = c;
                if (utf8_len == utf8_expected) {
                    wchar_t wc = L' ';
                    if (utf8_expected == 2) {
                        wc = ((wchar_t)(utf8_buf[0] & 0x1F) << 6) |
                             (wchar_t)(utf8_buf[1] & 0x3F);
                    } else if (utf8_expected == 3) {
                        wc = ((wchar_t)(utf8_buf[0] & 0x0F) << 12) |
                             ((wchar_t)(utf8_buf[1] & 0x3F) << 6) |
                             (wchar_t)(utf8_buf[2] & 0x3F);
                    } else if (utf8_expected == 4) {
                        wc = ((wchar_t)(utf8_buf[0] & 0x07) << 18) |
                             ((wchar_t)(utf8_buf[1] & 0x3F) << 12) |
                             ((wchar_t)(utf8_buf[2] & 0x3F) << 6) |
                             (wchar_t)(utf8_buf[3] & 0x3F);
                    }
                    utf8_expected = 0;
                    utf8_len = 0;
                    put_wchar(wc);
                }
                continue;
            }
            utf8_expected = 0;
            utf8_len = 0;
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
                clear_cell(&grid[cur_r][cur_c]);
                cur_c++;
            }
        } else if (c == 0x07) {
            /* bell - ignore */
        } else if (c >= 0x20 && c < 0x7f) {
            put_wchar((wchar_t)c);
        } else if (c >= 0xC2 && c <= 0xDF) {
            utf8_buf[0] = c;
            utf8_len = 1;
            utf8_expected = 2;
        } else if (c >= 0xE0 && c <= 0xEF) {
            utf8_buf[0] = c;
            utf8_len = 1;
            utf8_expected = 3;
        } else if (c >= 0xF0 && c <= 0xF4) {
            utf8_buf[0] = c;
            utf8_len = 1;
            utf8_expected = 4;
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
    st_esc_seen = false;
    utf8_expected = 0;
    utf8_len = 0;
    cursor_visible = true;
    cur_fg = -1;
    cur_bg = -1;
    cur_attr = 0;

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
        setenv("COLORTERM", "truecolor", 1);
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

static void draw_term_cell(WINDOW *win, int y, int x, const TermCell *cell, bool is_cursor) {
    if (cell->wch == 0) return;
    short pair = get_term_pair(cell->fg, cell->bg);
    attr_t attr = (attr_t)cell->attr | (is_cursor ? A_REVERSE : 0);
    cchar_t cc;
    wchar_t ws[2] = { cell->wch ? cell->wch : L' ', L'\0' };
    setcchar(&cc, ws, attr, pair, NULL);
    mvwadd_wch(win, y, x, &cc);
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
        ui_set_status(app, "Embedded PTY Terminal started (Scheme:%s  Ctrl+]:ScrollMode  t:CycleScheme)",
                      view_terminal_scheme_name());
    } else {
        resize_pty(inner_h, inner_w);
    }

    view_terminal_poll();

    char title[180];
    if (!child_alive) {
        snprintf(title, sizeof(title),
                 "Terminal [EXITED] (r:Restart  t:Scheme[%s]  Alt+1-8:Tabs)",
                 view_terminal_scheme_name());
    } else if (scroll_mode) {
        snprintf(title, sizeof(title),
                 "Terminal [SCROLL +%d/%zu | %s] (Arrows:Scroll  t:Scheme  i/Esc:Resume  r:Restart)",
                 scroll_back_off, scrollback.count, view_terminal_scheme_name());
    } else {
        snprintf(title, sizeof(title),
                 "Terminal [LIVE PTY bash | %s] (exit/Ctrl+D:Back  Ctrl+]:Scroll/Scheme  Alt+1-8:Tabs)",
                 view_terminal_scheme_name());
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
                        draw_term_cell(win, 1 + r, 1 + c, &grid[gr][c], false);
                    }
                }
            }
        }
    } else {
        for (int r = 0; r < inner_h && r < grid_rows; r++) {
            for (int c = 0; c < inner_w && c < grid_cols; c++) {
                bool is_cursor = (cursor_visible && child_alive && !scroll_mode &&
                                  r == cur_r && c == cur_c);
                draw_term_cell(win, 1 + r, 1 + c, &grid[r][c], is_cursor);
            }
        }
    }

    /* Bottom toolbar inside terminal window */
    wattron(win, COLOR_PAIR(scroll_mode ? CP_WARN : CP_TAB_ACT) | A_BOLD);
    mvwprintw(win, h - 2, 2, scroll_mode ? " [ SCROLL ] " : " [ LIVE PTY ] ");
    wattroff(win, COLOR_PAIR(scroll_mode ? CP_WARN : CP_TAB_ACT) | A_BOLD);
    wattron(win, COLOR_PAIR(CP_OK) | A_BOLD);
    mvwprintw(win, h - 2, 15, " [%s] ", view_terminal_scheme_name());
    wattroff(win, COLOR_PAIR(CP_OK) | A_BOLD);
    wattron(win, COLOR_PAIR(CP_DIM));
    int hint_x = 18 + (int)strlen(view_terminal_scheme_name()) + 1;
    if (w > hint_x + 4) {
        mvwprintw(win, h - 2, hint_x, "%.*s", w - hint_x - 2,
                  "exit/Ctrl+D:Back  Ctrl+]:Scroll(t:Scheme)  chafa/timg/mpv:Media  F10:Quit");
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
                      scroll_mode ? "SCROLL/CMD MODE (Arrows:Scroll  t:CycleScheme  i/Enter:Resume  r:Restart)"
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
        } else if (ch == 't' || ch == 'T') {
            view_terminal_cycle_scheme();
            ui_set_status(app, "PTY color scheme: %s", view_terminal_scheme_name());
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
