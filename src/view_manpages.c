#include "desktop.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
    char name[96];
    char section[16];
    char desc[192];
    bool is_custom;
} ManEntry;

static ManEntry *all_pages      = NULL;
static size_t    all_count      = 0;
static size_t    all_cap        = 0;
static size_t   *vis_idx        = NULL;
static size_t    vis_count      = 0;
static bool      loaded         = false;

static int       sec_filter     = 0; /* 0=All, 1=Custom(/usr/local), 2=1, 3=5, 4=7, 5=8 */
static const char *SEC_LABELS[] = { "All", "Custom/Local", "Sec 1", "Sec 5", "Sec 7", "Sec 8" };
static const int   SEC_COUNT    = 6;

static char      search_q[96]   = {0};
static int       selected       = 0;
static int       scroll_off     = 0;
static int       preview_scroll = 0;
static int       last_preview   = -1;
static LineBuf   preview_buf;

static bool is_custom_local_page(const char *name, const char *sec) {
    char path[256];
    snprintf(path, sizeof(path), "/usr/local/share/man/man%c/%s.%s", sec[0], name, sec);
    FILE *fp = fopen(path, "r");
    if (fp) {
        fclose(fp);
        return true;
    }
    return false;
}

static int cmp_man(const void *a, const void *b) {
    const ManEntry *ma = (const ManEntry *)a;
    const ManEntry *mb = (const ManEntry *)b;
    int c = strcasecmp(ma->name, mb->name);
    if (c != 0) return c;
    return strcmp(ma->section, mb->section);
}

static void rebuild_visible(void) {
    free(vis_idx);
    vis_idx = malloc((all_count ? all_count : 1) * sizeof(size_t));
    vis_count = 0;
    if (!vis_idx) return;

    for (size_t i = 0; i < all_count; i++) {
        const ManEntry *m = &all_pages[i];
        if (sec_filter == 1 && !m->is_custom) continue;
        if (sec_filter == 2 && m->section[0] != '1') continue;
        if (sec_filter == 3 && m->section[0] != '5') continue;
        if (sec_filter == 4 && m->section[0] != '7') continue;
        if (sec_filter == 5 && m->section[0] != '8') continue;

        if (search_q[0] != '\0') {
            if (!strcasestr(m->name, search_q) && !strcasestr(m->desc, search_q)) {
                continue;
            }
        }
        vis_idx[vis_count++] = i;
    }

    selected = 0;
    scroll_off = 0;
    preview_scroll = 0;
    last_preview = -1;
}

static void load_mandb_index(void) {
    all_count = 0;
    FILE *fp = popen("apropos -l . 2>/dev/null", "r");
    if (!fp) return;

    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        /* Format: name (sec) - description */
        char *lp = strchr(line, '(');
        if (!lp) continue;
        char *rp = strchr(lp, ')');
        if (!rp) continue;
        char *dash = strstr(rp, " - ");
        if (!dash) continue;

        /* Trim name */
        size_t nlen = (size_t)(lp - line);
        while (nlen > 0 && isspace((unsigned char)line[nlen - 1])) nlen--;
        if (nlen == 0) continue;

        if (all_count >= all_cap) {
            size_t nc = all_cap ? all_cap * 2 : 512;
            ManEntry *nm = realloc(all_pages, nc * sizeof(ManEntry));
            if (!nm) break;
            all_pages = nm;
            all_cap = nc;
        }

        ManEntry *e = &all_pages[all_count++];
        memset(e, 0, sizeof(*e));
        if (nlen >= sizeof(e->name)) nlen = sizeof(e->name) - 1;
        memcpy(e->name, line, nlen);
        e->name[nlen] = '\0';

        size_t slen = (size_t)(rp - lp - 1);
        if (slen >= sizeof(e->section)) slen = sizeof(e->section) - 1;
        memcpy(e->section, lp + 1, slen);
        e->section[slen] = '\0';

        char *d = dash + 3;
        char *nl = strpbrk(d, "\r\n");
        if (nl) *nl = '\0';
        snprintf(e->desc, sizeof(e->desc), "%s", d);

        e->is_custom = is_custom_local_page(e->name, e->section);
    }
    pclose(fp);

    if (all_count > 1) {
        qsort(all_pages, all_count, sizeof(ManEntry), cmp_man);
    }
    loaded = true;
    rebuild_visible();
}

static void refresh_preview(int pane_w) {
    if (vis_count == 0 || selected < 0 || (size_t)selected >= vis_count) {
        linebuf_clear(&preview_buf);
        linebuf_push(&preview_buf, "[No matching man pages]");
        return;
    }
    int real_idx = (int)vis_idx[selected];
    if (last_preview == real_idx) return;
    last_preview = real_idx;
    preview_scroll = 0;

    const ManEntry *m = &all_pages[real_idx];
    int width = pane_w > 30 ? pane_w - 4 : 60;
    char qname[192], qsec[32], cmd[384];
    ui_shell_quote(m->name, qname, sizeof(qname));
    ui_shell_quote(m->section, qsec, sizeof(qsec));
    snprintf(cmd, sizeof(cmd),
             "MANPAGER=cat MANWIDTH=%d man %s %s 2>&1", width, qsec, qname);
    linebuf_capture_cmd(&preview_buf, cmd, 500);
}

void view_manpages_init(void) {
    linebuf_init(&preview_buf);
    loaded = false;
}

void view_manpages_free(void) {
    free(all_pages);
    free(vis_idx);
    all_pages = NULL;
    vis_idx = NULL;
    all_count = all_cap = vis_count = 0;
    linebuf_free(&preview_buf);
}

void view_manpages_draw(WINDOW *win, AppState *app) {
    if (!loaded) {
        ui_set_status(app, "Loading man-db index...");
        load_mandb_index();
        ui_set_status(app, "Loaded %zu man pages from man-db (Press / to search, Enter to read)", all_count);
    }

    int h, w;
    getmaxyx(win, h, w);

    /* Section filter bar */
    mvwhline(win, 0, 0, ' ', w);
    int x = 1;
    for (int i = 0; i < SEC_COUNT; i++) {
        int l = (int)strlen(SEC_LABELS[i]) + 2;
        if (x + l >= w) break;
        if (i == sec_filter) {
            wattron(win, COLOR_PAIR(CP_SELECT) | A_BOLD);
            mvwprintw(win, 0, x, " %s ", SEC_LABELS[i]);
            wattroff(win, COLOR_PAIR(CP_SELECT) | A_BOLD);
        } else {
            mvwprintw(win, 0, x, " %s ", SEC_LABELS[i]);
        }
        x += l + 1;
    }
    if (search_q[0] && x + 12 < w) {
        wattron(win, COLOR_PAIR(CP_WARN) | A_BOLD);
        mvwprintw(win, 0, x + 1, "Search:'%s'", search_q);
        wattroff(win, COLOR_PAIR(CP_WARN) | A_BOLD);
    }

    int body_h = h - 1;
    int left_w = (w * 42) / 100;
    if (left_w < 26) left_w = w / 2;
    int right_w = w - left_w;

    refresh_preview(right_w);

    WINDOW *lw = derwin(win, body_h, left_w, 1, 0);
    WINDOW *rw = derwin(win, body_h, right_w, 1, left_w);

    char ltitle[96];
    snprintf(ltitle, sizeof(ltitle), "man-db (%zu/%zu) [/:Search  </>:Sec]", vis_count, all_count);
    ui_draw_box_title(lw, ltitle, true);

    int list_h = body_h - 3;
    if (list_h < 1) list_h = 1;
    if (selected < scroll_off) scroll_off = selected;
    if (selected >= scroll_off + list_h) scroll_off = selected - list_h + 1;

    for (int i = 0; i < list_h && (size_t)(scroll_off + i) < vis_count; i++) {
        int v = scroll_off + i;
        const ManEntry *m = &all_pages[vis_idx[v]];
        char label[128];
        snprintf(label, sizeof(label), "%s(%s)%s", m->name, m->section, m->is_custom ? " *" : "");
        if (v == selected) {
            wattron(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
            mvwhline(lw, 1 + i, 1, ' ', left_w - 2);
            mvwprintw(lw, 1 + i, 2, "%-*.*s", left_w - 4, left_w - 4, label);
            wattroff(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
        } else {
            if (m->is_custom) wattron(lw, COLOR_PAIR(CP_OK));
            mvwprintw(lw, 1 + i, 2, "%-*.*s", left_w - 4, left_w - 4, label);
            if (m->is_custom) wattroff(lw, COLOR_PAIR(CP_OK));
        }
    }

    if (vis_count > 0) {
        const ManEntry *cur = &all_pages[vis_idx[selected]];
        wattron(lw, COLOR_PAIR(CP_DIM));
        mvwprintw(lw, body_h - 2, 2, "%.*s", left_w - 4, cur->desc);
        wattroff(lw, COLOR_PAIR(CP_DIM));
    }

    char rtitle[160] = "Man Page Preview";
    if (vis_count > 0) {
        const ManEntry *cur = &all_pages[vis_idx[selected]];
        snprintf(rtitle, sizeof(rtitle), "%s(%s) [Enter:Full Reader  J/K:Scroll  u:Rebuild mandb]",
                 cur->name, cur->section);
    }
    ui_draw_box_title(rw, rtitle, false);
    ui_draw_linebuf(rw, &preview_buf, preview_scroll, 1, 1, body_h - 2, right_w - 2, search_q);

    delwin(lw);
    delwin(rw);
}

void view_manpages_input(int ch, AppState *app) {
    if (ch == 27) {
        if (search_q[0] != '\0' || sec_filter != 0) {
            search_q[0] = '\0';
            sec_filter = 0;
            rebuild_visible();
            ui_set_status(app, "Cleared man-db search & section filter (%zu pages)", vis_count);
        }
    } else if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
        if (selected > 0) selected--;
    } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
        if ((size_t)(selected + 1) < vis_count) selected++;
    } else if (ch == 'g' || ch == KEY_HOME) {
        selected = 0;
    } else if (ch == 'G' || ch == KEY_END) {
        if (vis_count > 0) selected = (int)vis_count - 1;
    } else if (ch == 'J' || ch == KEY_NPAGE || ch == CTRL_KEY('d') || ch == K_ALT_DOWN) {
        preview_scroll += 12;
    } else if (ch == 'K' || ch == KEY_PPAGE || ch == CTRL_KEY('u') || ch == K_ALT_UP) {
        preview_scroll -= 12;
        if (preview_scroll < 0) preview_scroll = 0;
    } else if (ch == KEY_LEFT || ch == 'h') {
        sec_filter = (sec_filter + SEC_COUNT - 1) % SEC_COUNT;
        rebuild_visible();
        ui_set_status(app, "Man section filter: %s (%zu pages)", SEC_LABELS[sec_filter], vis_count);
    } else if (ch == KEY_RIGHT || ch == 'l') {
        sec_filter = (sec_filter + 1) % SEC_COUNT;
        rebuild_visible();
        ui_set_status(app, "Man section filter: %s (%zu pages)", SEC_LABELS[sec_filter], vis_count);
    } else if (ch == '/' || ch == CTRL_KEY('f')) {
        if (ui_prompt_input("Search man-db", "Keyword or command name (empty resets):",
                            search_q, sizeof(search_q))) {
            rebuild_visible();
            ui_set_status(app, "man-db search '%s': %zu matches", search_q, vis_count);
        }
    } else if (ch == 'r' || ch == CTRL_KEY('r')) {
        load_mandb_index();
        ui_set_status(app, "Reloaded %zu pages from man-db", all_count);
    } else if (ch == 'u') {
        if (ui_prompt_confirm("Rebuild man-db", "Run 'sudo mandb -q' to refresh man-db index?")) {
            ui_run_external("sudo mandb -q && echo 'man-db rebuilt cleanly.'", true);
            load_mandb_index();
            ui_set_status(app, "Rebuilt man-db (%zu pages indexed)", all_count);
        }
    } else if ((ch == '\n' || ch == '\r' || ch == KEY_ENTER) && vis_count > 0) {
        const ManEntry *m = &all_pages[vis_idx[selected]];
        ui_open_manpage(m->section, m->name);
        ui_set_status(app, "Read man page: %s(%s)", m->name, m->section);
    }
}
