#include "desktop.h"

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    char   name[256];
    bool   is_dir;
    bool   is_exec;
    bool   is_link;
    off_t  size;
    mode_t mode;
} FileEntry;

static char       cwd[PATH_MAX] = "/home/userland";
static FileEntry *entries       = NULL;
static size_t     entry_count   = 0;
static size_t     entry_cap     = 0;
static int        selected      = 0;
static int        scroll_off    = 0;
static int        preview_scroll = 0;
static bool       show_hidden   = false;
static LineBuf    preview_buf;
static int        last_preview_idx = -1;

static int cmp_entries(const void *a, const void *b) {
    const FileEntry *ea = (const FileEntry *)a;
    const FileEntry *eb = (const FileEntry *)b;
    if (strcmp(ea->name, "..") == 0) return -1;
    if (strcmp(eb->name, "..") == 0) return 1;
    if (ea->is_dir != eb->is_dir) return ea->is_dir ? -1 : 1;
    return strcasecmp(ea->name, eb->name);
}

static void load_dir(const char *path) {
    char resolved[PATH_MAX];
    if (realpath(path, resolved)) {
        snprintf(cwd, sizeof(cwd), "%s", resolved);
    } else {
        snprintf(cwd, sizeof(cwd), "%s", path);
    }

    entry_count = 0;
    selected = 0;
    scroll_off = 0;
    preview_scroll = 0;
    last_preview_idx = -1;

    DIR *dir = opendir(cwd);
    if (!dir) {
        linebuf_clear(&preview_buf);
        linebuf_push(&preview_buf, "[Permission denied or unreadable directory]");
        return;
    }

    struct dirent *de;
    while ((de = readdir(dir)) != NULL) {
        if (strcmp(de->d_name, ".") == 0) continue;
        if (!show_hidden && de->d_name[0] == '.' && strcmp(de->d_name, "..") != 0) continue;
        if (strcmp(cwd, "/") == 0 && strcmp(de->d_name, "..") == 0) continue;

        if (entry_count >= entry_cap) {
            size_t nc = entry_cap ? entry_cap * 2 : 128;
            FileEntry *ne = realloc(entries, nc * sizeof(FileEntry));
            if (!ne) break;
            entries = ne;
            entry_cap = nc;
        }

        FileEntry *fe = &entries[entry_count++];
        memset(fe, 0, sizeof(*fe));
        snprintf(fe->name, sizeof(fe->name), "%s", de->d_name);

        char full[PATH_MAX];
        if (strcmp(cwd, "/") == 0) {
            snprintf(full, sizeof(full), "/%s", de->d_name);
        } else {
            snprintf(full, sizeof(full), "%s/%s", cwd, de->d_name);
        }

        struct stat st, lst;
        if (lstat(full, &lst) == 0 && S_ISLNK(lst.st_mode)) {
            fe->is_link = true;
        }
        if (stat(full, &st) == 0) {
            fe->is_dir  = S_ISDIR(st.st_mode);
            fe->is_exec = (!fe->is_dir && (st.st_mode & 0111) != 0);
            fe->size    = st.st_size;
            fe->mode    = st.st_mode;
        }
    }
    closedir(dir);

    if (entry_count > 1) {
        qsort(entries, entry_count, sizeof(FileEntry), cmp_entries);
    }
}

static void build_full_path(const char *name, char *out, size_t sz) {
    if (strcmp(cwd, "/") == 0) {
        snprintf(out, sz, "/%s", name);
    } else {
        snprintf(out, sz, "%s/%s", cwd, name);
    }
}

static void refresh_preview(void) {
    if (entry_count == 0 || selected < 0 || (size_t)selected >= entry_count) {
        linebuf_clear(&preview_buf);
        linebuf_push(&preview_buf, "[Empty directory]");
        return;
    }
    if (last_preview_idx == selected) return;
    last_preview_idx = selected;
    preview_scroll = 0;

    const FileEntry *fe = &entries[selected];
    char full[PATH_MAX];
    build_full_path(fe->name, full, sizeof(full));

    if (fe->is_dir) {
        char qpath[PATH_MAX * 2];
        char cmd[PATH_MAX * 2 + 64];
        ui_shell_quote(full, qpath, sizeof(qpath));
        snprintf(cmd, sizeof(cmd), "ls -la %s 2>&1", qpath);
        linebuf_capture_cmd(&preview_buf, cmd, 300);
    } else if (fe->size > 2 * 1024 * 1024) {
        linebuf_clear(&preview_buf);
        char msg[256];
        snprintf(msg, sizeof(msg), "Large file (%lld bytes) — press Enter to open in less or 'b' for bvi.",
                 (long long)fe->size);
        linebuf_push(&preview_buf, msg);
    } else {
        linebuf_load_file(&preview_buf, full, 400);
    }
}

static void format_size(off_t sz, char *buf, size_t len) {
    if (sz < 1024) snprintf(buf, len, "%4lldB", (long long)sz);
    else if (sz < 1024 * 1024) snprintf(buf, len, "%4.1fK", (double)sz / 1024.0);
    else if (sz < 1024LL * 1024 * 1024) snprintf(buf, len, "%4.1fM", (double)sz / (1024.0 * 1024.0));
    else snprintf(buf, len, "%4.1fG", (double)sz / (1024.0 * 1024.0 * 1024.0));
}

void view_files_init(void) {
    linebuf_init(&preview_buf);
    const char *home = getenv("HOME");
    load_dir((home && *home) ? home : "/home/userland");
}

void view_files_free(void) {
    free(entries);
    entries = NULL;
    entry_count = entry_cap = 0;
    linebuf_free(&preview_buf);
}

void view_files_draw(WINDOW *win, AppState *app) {
    (void)app;
    refresh_preview();

    int h, w;
    getmaxyx(win, h, w);
    int left_w = (w * 45) / 100;
    if (left_w < 26) left_w = w / 2;
    int right_w = w - left_w;

    WINDOW *lw = derwin(win, h, left_w, 0, 0);
    WINDOW *rw = derwin(win, h, right_w, 0, left_w);

    char ltitle[PATH_MAX + 32];
    snprintf(ltitle, sizeof(ltitle), "Files: %s", cwd);
    ui_draw_box_title(lw, ltitle, true);

    int list_h = h - 3;
    if (list_h < 1) list_h = 1;
    if (selected < scroll_off) scroll_off = selected;
    if (selected >= scroll_off + list_h) scroll_off = selected - list_h + 1;

    for (int i = 0; i < list_h && (size_t)(scroll_off + i) < entry_count; i++) {
        int idx = scroll_off + i;
        const FileEntry *fe = &entries[idx];
        char sbuf[16];
        if (fe->is_dir) snprintf(sbuf, sizeof(sbuf), " <DIR>");
        else format_size(fe->size, sbuf, sizeof(sbuf));

        int name_w = left_w - 11;
        if (name_w < 8) name_w = 8;

        if (idx == selected) {
            wattron(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
            mvwhline(lw, 1 + i, 1, ' ', left_w - 2);
            mvwprintw(lw, 1 + i, 2, "%-*.*s %6s", name_w, name_w, fe->name, sbuf);
            wattroff(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
        } else {
            int cp = CP_DEFAULT;
            int attr = 0;
            if (fe->is_dir)       { cp = CP_DIR;  attr = A_BOLD; }
            else if (fe->is_exec) { cp = CP_EXEC; attr = A_BOLD; }
            wattron(lw, COLOR_PAIR(cp) | attr);
            mvwprintw(lw, 1 + i, 2, "%-*.*s", name_w, name_w, fe->name);
            wattroff(lw, COLOR_PAIR(cp) | attr);
            mvwprintw(lw, 1 + i, 2 + name_w + 1, "%6s", sbuf);
        }
    }

    /* Action button row inside File Manager */
    wattron(lw, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
    mvwprintw(lw, h - 2, 2, " [ o: Choose App ] ");
    wattroff(lw, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
    wattron(lw, COLOR_PAIR(CP_DIM));
    if (left_w > 24) {
        mvwprintw(lw, h - 2, 22, "%.*s", left_w - 24,
                  ".:Hidden v:Vi s:Scan b:Jump");
    }
    wattroff(lw, COLOR_PAIR(CP_DIM));

    /* Right Pane: Preview */
    char rtitle[256] = "Preview";
    if (entry_count > 0 && selected < (int)entry_count) {
        snprintf(rtitle, sizeof(rtitle), "Preview: %s (J/K:Scroll  Space:Full)", entries[selected].name);
    }
    ui_draw_box_title(rw, rtitle, false);
    ui_draw_linebuf(rw, &preview_buf, preview_scroll, 1, 1, h - 2, right_w - 2, NULL);

    delwin(lw);
    delwin(rw);
}

void view_files_input(int ch, AppState *app) {
    if (ch == KEY_UP || ch == 'k') {
        if (selected > 0) selected--;
    } else if (ch == KEY_DOWN || ch == 'j') {
        if ((size_t)(selected + 1) < entry_count) selected++;
    } else if (ch == 'J' || ch == KEY_NPAGE) {
        preview_scroll += 10;
    } else if (ch == 'K' || ch == KEY_PPAGE) {
        preview_scroll -= 10;
        if (preview_scroll < 0) preview_scroll = 0;
    } else if (ch == '.') {
        show_hidden = !show_hidden;
        load_dir(cwd);
        ui_set_status(app, "Hidden files: %s", show_hidden ? "SHOWN" : "HIDDEN");
    } else if (ch == KEY_BACKSPACE || ch == 127 || ch == 'h' || ch == KEY_LEFT) {
        char parent[PATH_MAX];
        snprintf(parent, sizeof(parent), "%s/..", cwd);
        load_dir(parent);
        ui_set_status(app, "Directory: %s", cwd);
    } else if (ch == 'r') {
        load_dir(cwd);
        ui_set_status(app, "Refreshed %s", cwd);
    } else if (ch == 'b') {
        char dest[PATH_MAX] = "/home/userland/projects";
        if (ui_prompt_input("Jump to Directory",
                            "Path (e.g. /home/userland/projects, /opt/sectools, /var/log):",
                            dest, sizeof(dest))) {
            load_dir(dest);
            ui_set_status(app, "Jumped to %s", cwd);
        }
    } else if (ch == ' ') {
        if (entry_count > 0) {
            ui_show_viewer_modal(entries[selected].name, &preview_buf);
        }
    } else if ((ch == '\n' || ch == '\r' || ch == KEY_ENTER || ch == KEY_RIGHT || ch == 'l') && entry_count > 0) {
        const FileEntry *fe = &entries[selected];
        char full[PATH_MAX];
        build_full_path(fe->name, full, sizeof(full));
        if (fe->is_dir) {
            load_dir(full);
            ui_set_status(app, "Directory: %s", cwd);
        } else {
            char qfull[PATH_MAX * 2];
            char cmd[PATH_MAX * 2 + 32];
            ui_shell_quote(full, qfull, sizeof(qfull));
            snprintf(cmd, sizeof(cmd), "less %s", qfull);
            ui_run_external(cmd, false);
        }
    } else if (ch == 'v' && entry_count > 0) {
        const FileEntry *fe = &entries[selected];
        if (!fe->is_dir) {
            char full[PATH_MAX], qfull[PATH_MAX * 2], cmd[PATH_MAX * 2 + 32];
            build_full_path(fe->name, full, sizeof(full));
            ui_shell_quote(full, qfull, sizeof(qfull));
            snprintf(cmd, sizeof(cmd), "vi %s", qfull);
            ui_run_external(cmd, false);
            last_preview_idx = -1;
        }
    } else if (ch == 'o' || ch == 'O') {
        if (entry_count > 0 && !entries[selected].is_dir) {
            char full[PATH_MAX];
            build_full_path(entries[selected].name, full, sizeof(full));
            ui_show_app_chooser(app, full);
        } else {
            ui_show_app_chooser(app, NULL);
        }
    } else if (ch == 's' && entry_count > 0) {
        const FileEntry *fe = &entries[selected];
        if (!fe->is_dir) {
            char full[PATH_MAX], qfull[PATH_MAX * 2], cmd[PATH_MAX * 2 + 64];
            build_full_path(fe->name, full, sizeof(full));
            ui_shell_quote(full, qfull, sizeof(qfull));
            snprintf(cmd, sizeof(cmd), "sudo file-watch-scanner --once %s", qfull);
            ui_run_external(cmd, true);
            ui_set_status(app, "Scanned %s with file-watch-scanner", fe->name);
        }
    }
}
