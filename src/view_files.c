#include "desktop.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pwd.h>
#include <grp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    char   name[256];
    bool   is_dir;
    bool   is_exec;
    bool   is_link;
    off_t  size;
    mode_t mode;
    time_t mtime;
} FileEntry;

typedef enum {
    CLIP_NONE = 0,
    CLIP_COPY = 1,
    CLIP_CUT  = 2
} ClipMode;

static char       cwd[PATH_MAX] = "/home/userland";
static FileEntry *entries       = NULL;
static size_t     entry_count   = 0;
static size_t     entry_cap     = 0;
static int        selected      = 0;
static int        scroll_off    = 0;
static int        preview_scroll = 0;
static bool       show_hidden   = false;
static char       name_filter[64] = {0};
static LineBuf    preview_buf;
static int        last_preview_idx = -1;

static ClipMode   clip_mode = CLIP_NONE;
static char       clip_path[PATH_MAX] = {0};

static int cmp_entries(const void *a, const void *b) {
    const FileEntry *ea = (const FileEntry *)a;
    const FileEntry *eb = (const FileEntry *)b;
    if (strcmp(ea->name, "..") == 0) return -1;
    if (strcmp(eb->name, "..") == 0) return 1;
    if (ea->is_dir != eb->is_dir) return ea->is_dir ? -1 : 1;
    return strcasecmp(ea->name, eb->name);
}

static void build_full_path(const char *name, char *out, size_t sz) {
    if (strcmp(cwd, "/") == 0) {
        snprintf(out, sz, "/%s", name);
    } else {
        snprintf(out, sz, "%s/%s", cwd, name);
    }
}

static void load_dir(const char *path, const char *select_name) {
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
        if (name_filter[0] != '\0' && strcmp(de->d_name, "..") != 0 &&
            !strcasestr(de->d_name, name_filter)) {
            continue;
        }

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
        build_full_path(de->d_name, full, sizeof(full));

        struct stat st, lst;
        if (lstat(full, &lst) == 0 && S_ISLNK(lst.st_mode)) {
            fe->is_link = true;
        }
        if (stat(full, &st) == 0) {
            fe->is_dir  = S_ISDIR(st.st_mode);
            fe->is_exec = (!fe->is_dir && (st.st_mode & 0111) != 0);
            fe->size    = st.st_size;
            fe->mode    = st.st_mode;
            fe->mtime   = st.st_mtime;
        }
    }
    closedir(dir);

    if (entry_count > 1) {
        qsort(entries, entry_count, sizeof(FileEntry), cmp_entries);
    }

    if (select_name && *select_name) {
        for (size_t i = 0; i < entry_count; i++) {
            if (strcmp(entries[i].name, select_name) == 0) {
                selected = (int)i;
                break;
            }
        }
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
        snprintf(msg, sizeof(msg),
                 "Large file (%lld bytes) — press Enter for less or 'o' to Choose App (bvi/xxd/etc.).",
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

static void format_perms(mode_t m, char out[11]) {
    out[0] = S_ISDIR(m) ? 'd' : (S_ISLNK(m) ? 'l' : '-');
    out[1] = (m & S_IRUSR) ? 'r' : '-';
    out[2] = (m & S_IWUSR) ? 'w' : '-';
    out[3] = (m & S_IXUSR) ? 'x' : '-';
    out[4] = (m & S_IRGRP) ? 'r' : '-';
    out[5] = (m & S_IWGRP) ? 'w' : '-';
    out[6] = (m & S_IXGRP) ? 'x' : '-';
    out[7] = (m & S_IROTH) ? 'r' : '-';
    out[8] = (m & S_IWOTH) ? 'w' : '-';
    out[9] = (m & S_IXOTH) ? 'x' : '-';
    out[10] = '\0';
}

static void show_file_properties(const FileEntry *fe) {
    char full[PATH_MAX];
    build_full_path(fe->name, full, sizeof(full));

    struct stat st;
    if (lstat(full, &st) != 0) {
        ui_show_message_modal("Properties", "Unable to stat selected entry.");
        return;
    }

    char perms[11], tbuf[64], line[512];
    format_perms(st.st_mode, perms);
    struct tm *tmv = localtime(&st.st_mtime);
    strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", tmv);
    struct passwd *pw = getpwuid(st.st_uid);
    struct group  *gr = getgrgid(st.st_gid);

    LineBuf lb;
    linebuf_init(&lb);
    snprintf(line, sizeof(line), "Name        : %s", fe->name);
    linebuf_push(&lb, line);
    snprintf(line, sizeof(line), "Full Path   : %s", full);
    linebuf_push(&lb, line);
    snprintf(line, sizeof(line), "Type        : %s%s",
             fe->is_dir ? "Directory" : "Regular File",
             fe->is_link ? " (symlink)" : "");
    linebuf_push(&lb, line);
    snprintf(line, sizeof(line), "Permissions : %s (0%03o)", perms, (unsigned)(st.st_mode & 0777));
    linebuf_push(&lb, line);
    snprintf(line, sizeof(line), "Owner/Group : %s:%s (%u:%u)",
             pw ? pw->pw_name : "?", gr ? gr->gr_name : "?",
             (unsigned)st.st_uid, (unsigned)st.st_gid);
    linebuf_push(&lb, line);
    snprintf(line, sizeof(line), "Size        : %lld bytes", (long long)st.st_size);
    linebuf_push(&lb, line);
    snprintf(line, sizeof(line), "Modified    : %s", tbuf);
    linebuf_push(&lb, line);

    char qf[PATH_MAX * 2], cmd[PATH_MAX * 2 + 32];
    ui_shell_quote(full, qf, sizeof(qf));
    snprintf(cmd, sizeof(cmd), "file %s 2>&1", qf);
    LineBuf ftype;
    linebuf_init(&ftype);
    linebuf_capture_cmd(&ftype, cmd, 5);
    linebuf_push(&lb, "");
    linebuf_push(&lb, "--- file(1) Detection ---");
    for (size_t i = 0; i < ftype.count; i++) linebuf_push(&lb, ftype.lines[i]);
    linebuf_free(&ftype);

    ui_show_viewer_modal("File Properties", &lb);
    linebuf_free(&lb);
}

void view_files_init(void) {
    linebuf_init(&preview_buf);
    const char *home = getenv("HOME");
    load_dir((home && *home) ? home : "/home/userland", NULL);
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

    /* Top File Manager Toolbar (row 0) */
    mvwhline(win, 0, 0, ' ', w);
    wattron(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
    mvwprintw(win, 0, 1, " [ o: Choose App ] ");
    wattroff(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);

    wattron(win, COLOR_PAIR(CP_TOPBAR));
    int tx = 21;
    const char *ops = " n:NewFile  M:Mkdir  c:Copy  x:Cut  p:Paste  R:Rename  d:Del  /:Filter  i:Info  s:Scan ";
    if (w > tx + 4) {
        mvwprintw(win, 0, tx, "%.*s", w - tx - 1, ops);
    }
    wattroff(win, COLOR_PAIR(CP_TOPBAR));

    int body_h = h - 1;
    int left_w = (w * 48) / 100;
    if (left_w < 30) left_w = w / 2;
    int right_w = w - left_w;

    WINDOW *lw = derwin(win, body_h, left_w, 1, 0);
    WINDOW *rw = derwin(win, body_h, right_w, 1, left_w);

    char ltitle[PATH_MAX + 64];
    if (name_filter[0]) {
        snprintf(ltitle, sizeof(ltitle), "File Manager: %s [Filter:%s]", cwd, name_filter);
    } else {
        snprintf(ltitle, sizeof(ltitle), "File Manager: %s (%zu items)", cwd, entry_count);
    }
    ui_draw_box_title(lw, ltitle, true);

    int list_h = body_h - 3;
    if (list_h < 1) list_h = 1;
    if (selected < scroll_off) scroll_off = selected;
    if (selected >= scroll_off + list_h) scroll_off = selected - list_h + 1;

    for (int i = 0; i < list_h && (size_t)(scroll_off + i) < entry_count; i++) {
        int idx = scroll_off + i;
        const FileEntry *fe = &entries[idx];
        char sbuf[16];
        if (fe->is_dir) snprintf(sbuf, sizeof(sbuf), " <DIR>");
        else format_size(fe->size, sbuf, sizeof(sbuf));

        char perms[11];
        format_perms(fe->mode, perms);
        bool show_perms = (left_w >= 46);
        int name_w = left_w - (show_perms ? 22 : 11);
        if (name_w < 8) name_w = 8;

        if (idx == selected) {
            wattron(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
            mvwhline(lw, 1 + i, 1, ' ', left_w - 2);
            if (show_perms) {
                mvwprintw(lw, 1 + i, 2, "%s %-*.*s %6s", perms, name_w, name_w, fe->name, sbuf);
            } else {
                mvwprintw(lw, 1 + i, 2, "%-*.*s %6s", name_w, name_w, fe->name, sbuf);
            }
            wattroff(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
        } else {
            int cp = CP_DEFAULT;
            int attr = 0;
            if (fe->is_dir)       { cp = CP_DIR;  attr = A_BOLD; }
            else if (fe->is_exec) { cp = CP_EXEC; attr = A_BOLD; }

            int nx = 2;
            if (show_perms) {
                wattron(lw, COLOR_PAIR(CP_DIM));
                mvwprintw(lw, 1 + i, 2, "%s ", perms);
                wattroff(lw, COLOR_PAIR(CP_DIM));
                nx = 13;
            }
            wattron(lw, COLOR_PAIR(cp) | attr);
            mvwprintw(lw, 1 + i, nx, "%-*.*s", name_w, name_w, fe->name);
            wattroff(lw, COLOR_PAIR(cp) | attr);
            mvwprintw(lw, 1 + i, nx + name_w + 1, "%6s", sbuf);
        }
    }

    /* Footer inside left pane: clipboard or navigation hints */
    if (clip_mode != CLIP_NONE && clip_path[0]) {
        const char *base = strrchr(clip_path, '/');
        wattron(lw, COLOR_PAIR(CP_WARN) | A_BOLD);
        mvwprintw(lw, body_h - 2, 2, "Clipboard [%s]: %.*s (p:Paste)",
                  clip_mode == CLIP_COPY ? "COPY" : "CUT",
                  left_w - 28, base ? base + 1 : clip_path);
        wattroff(lw, COLOR_PAIR(CP_WARN) | A_BOLD);
    } else {
        wattron(lw, COLOR_PAIR(CP_DIM));
        mvwprintw(lw, body_h - 2, 2, "%.*s", left_w - 4,
                  "Enter:Open  .:Hidden  ~:Home  b:Jump  t:TermHere  v:Vi");
        wattroff(lw, COLOR_PAIR(CP_DIM));
    }

    /* Right Pane: Preview */
    char rtitle[256] = "Preview";
    if (entry_count > 0 && selected < (int)entry_count) {
        snprintf(rtitle, sizeof(rtitle), "Preview: %s (J/K:Scroll  Space:Full)", entries[selected].name);
    }
    ui_draw_box_title(rw, rtitle, false);
    ui_draw_linebuf(rw, &preview_buf, preview_scroll, 1, 1, body_h - 2, right_w - 2, name_filter);

    delwin(lw);
    delwin(rw);
}

void view_files_input(int ch, AppState *app) {
    if (ch == 27) {
        if (name_filter[0] != '\0') {
            name_filter[0] = '\0';
            load_dir(cwd, NULL);
            ui_set_status(app, "Cleared file filter");
        } else if (clip_mode != CLIP_NONE) {
            clip_mode = CLIP_NONE;
            clip_path[0] = '\0';
            ui_set_status(app, "Cleared clipboard");
        } else {
            preview_scroll = 0;
            ui_set_status(app, "File Manager ready (Esc cleared scroll)");
        }
    } else if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
        if (selected > 0) selected--;
    } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
        if ((size_t)(selected + 1) < entry_count) selected++;
    } else if (ch == 'g' || ch == KEY_HOME) {
        selected = 0;
    } else if (ch == 'G' || ch == KEY_END) {
        if (entry_count > 0) selected = (int)entry_count - 1;
    } else if (ch == 'J' || ch == KEY_NPAGE || ch == CTRL_KEY('d') || ch == K_ALT_DOWN) {
        preview_scroll += 10;
    } else if (ch == 'K' || ch == KEY_PPAGE || ch == CTRL_KEY('u') || ch == K_ALT_UP) {
        preview_scroll -= 10;
        if (preview_scroll < 0) preview_scroll = 0;
    } else if (ch == '.') {
        show_hidden = !show_hidden;
        load_dir(cwd, NULL);
        ui_set_status(app, "Hidden files: %s", show_hidden ? "SHOWN" : "HIDDEN");
    } else if (ch == '~') {
        const char *home = getenv("HOME");
        load_dir((home && *home) ? home : "/home/userland", NULL);
        ui_set_status(app, "Directory: %s", cwd);
    } else if (ch == '/' || ch == CTRL_KEY('f')) {
        if (ui_prompt_input("Filter Files", "Filename substring (empty clears):",
                            name_filter, sizeof(name_filter))) {
            load_dir(cwd, NULL);
            ui_set_status(app, "File filter: '%s' (%zu items)", name_filter, entry_count);
        }
    } else if (ch == KEY_BACKSPACE || ch == 127 || ch == 'h' || ch == KEY_LEFT) {
        char parent[PATH_MAX];
        snprintf(parent, sizeof(parent), "%s/..", cwd);
        name_filter[0] = '\0';
        load_dir(parent, NULL);
        ui_set_status(app, "Directory: %s", cwd);
    } else if (ch == 'r' || ch == CTRL_KEY('r')) {
        load_dir(cwd, (entry_count > 0) ? entries[selected].name : NULL);
        ui_set_status(app, "Refreshed %s", cwd);
    } else if (ch == 'b') {
        char dest[PATH_MAX] = "/home/userland/projects";
        if (ui_prompt_input("Jump to Directory",
                            "Path (/home/userland/projects, /opt/sectools, /etc, /var/log):",
                            dest, sizeof(dest))) {
            name_filter[0] = '\0';
            load_dir(dest, NULL);
            ui_set_status(app, "Jumped to %s", cwd);
        }
    } else if (ch == 't') {
        app->active_tab = TAB_TERMINAL;
        view_terminal_cd(cwd);
        ui_set_status(app, "Opened built-in Terminal in %s", cwd);
    } else if (ch == 'T') {
        char qcwd[PATH_MAX * 2], cmd[PATH_MAX * 2 + 64];
        ui_shell_quote(cwd, qcwd, sizeof(qcwd));
        snprintf(cmd, sizeof(cmd), "cd %s && exec bash -l", qcwd);
        ui_run_external(cmd, false);
        load_dir(cwd, NULL);
        ui_set_status(app, "Returned from full-screen shell in %s", cwd);
    } else if (ch == 'n') {
        char fname[256] = {0};
        if (ui_prompt_input("Create New File", "Filename:", fname, sizeof(fname)) && fname[0]) {
            if (strchr(fname, '/')) {
                ui_set_status(app, "Filename cannot contain '/'");
                return;
            }
            char full[PATH_MAX];
            build_full_path(fname, full, sizeof(full));
            int fd = open(full, O_CREAT | O_EXCL | O_WRONLY, 0644);
            if (fd >= 0) {
                close(fd);
                load_dir(cwd, fname);
                ui_set_status(app, "Created file: %s", fname);
            } else {
                ui_set_status(app, "Failed to create '%s': %s", fname, strerror(errno));
            }
        }
    } else if (ch == 'M') {
        char dname[256] = {0};
        if (ui_prompt_input("Create New Directory", "Directory name:", dname, sizeof(dname)) && dname[0]) {
            if (strchr(dname, '/')) {
                ui_set_status(app, "Directory name cannot contain '/'");
                return;
            }
            char full[PATH_MAX];
            build_full_path(dname, full, sizeof(full));
            if (mkdir(full, 0755) == 0) {
                load_dir(cwd, dname);
                ui_set_status(app, "Created directory: %s", dname);
            } else {
                ui_set_status(app, "mkdir failed for '%s': %s", dname, strerror(errno));
            }
        }
    } else if (ch == 'c' && entry_count > 0) {
        const FileEntry *fe = &entries[selected];
        if (strcmp(fe->name, "..") != 0) {
            build_full_path(fe->name, clip_path, sizeof(clip_path));
            clip_mode = CLIP_COPY;
            ui_set_status(app, "Copied '%s' to clipboard (press p in target dir to paste)", fe->name);
        }
    } else if (ch == 'x' && entry_count > 0) {
        const FileEntry *fe = &entries[selected];
        if (strcmp(fe->name, "..") != 0) {
            build_full_path(fe->name, clip_path, sizeof(clip_path));
            clip_mode = CLIP_CUT;
            ui_set_status(app, "Cut '%s' to clipboard (press p in target dir to move)", fe->name);
        }
    } else if (ch == 'p') {
        if (clip_mode == CLIP_NONE || !clip_path[0]) {
            ui_set_status(app, "Clipboard is empty (press c to Copy or x to Cut first)");
            return;
        }
        char qsrc[PATH_MAX * 2], qdst[PATH_MAX * 2], cmd[PATH_MAX * 4 + 64];
        ui_shell_quote(clip_path, qsrc, sizeof(qsrc));
        ui_shell_quote(cwd, qdst, sizeof(qdst));
        if (clip_mode == CLIP_COPY) {
            snprintf(cmd, sizeof(cmd), "cp -a %s %s/ 2>&1", qsrc, qdst);
        } else {
            snprintf(cmd, sizeof(cmd), "mv %s %s/ 2>&1", qsrc, qdst);
        }
        LineBuf res;
        linebuf_init(&res);
        int rc = linebuf_capture_cmd(&res, cmd, 20);
        if (rc == 0) {
            const char *base = strrchr(clip_path, '/');
            char pasted[256];
            snprintf(pasted, sizeof(pasted), "%s", base ? base + 1 : clip_path);
            if (clip_mode == CLIP_CUT) {
                clip_mode = CLIP_NONE;
                clip_path[0] = '\0';
            }
            load_dir(cwd, pasted);
            ui_set_status(app, "Pasted '%s' into %s", pasted, cwd);
        } else {
            ui_show_viewer_modal("Paste Error", &res);
        }
        linebuf_free(&res);
    } else if (ch == 'R' && entry_count > 0) {
        const FileEntry *fe = &entries[selected];
        if (strcmp(fe->name, "..") == 0) return;
        char newname[256];
        snprintf(newname, sizeof(newname), "%s", fe->name);
        if (ui_prompt_input("Rename Entry", "New name:", newname, sizeof(newname)) &&
            newname[0] && strcmp(newname, fe->name) != 0) {
            if (strchr(newname, '/')) {
                ui_set_status(app, "New name cannot contain '/'");
                return;
            }
            char oldp[PATH_MAX], newp[PATH_MAX];
            build_full_path(fe->name, oldp, sizeof(oldp));
            build_full_path(newname, newp, sizeof(newp));
            if (rename(oldp, newp) == 0) {
                load_dir(cwd, newname);
                ui_set_status(app, "Renamed to '%s'", newname);
            } else {
                ui_set_status(app, "Rename failed: %s", strerror(errno));
            }
        }
    } else if ((ch == 'd' || ch == KEY_DC) && entry_count > 0) {
        const FileEntry *fe = &entries[selected];
        if (strcmp(fe->name, "..") == 0) return;
        char msg[320];
        snprintf(msg, sizeof(msg), "Permanently delete %s '%s'?",
                 fe->is_dir ? "directory" : "file", fe->name);
        if (ui_prompt_confirm("Confirm Delete", msg)) {
            char full[PATH_MAX], qf[PATH_MAX * 2], cmd[PATH_MAX * 2 + 32];
            build_full_path(fe->name, full, sizeof(full));
            ui_shell_quote(full, qf, sizeof(qf));
            snprintf(cmd, sizeof(cmd), "rm -rf %s 2>&1", qf);
            LineBuf res;
            linebuf_init(&res);
            int rc = linebuf_capture_cmd(&res, cmd, 20);
            if (rc == 0) {
                load_dir(cwd, NULL);
                ui_set_status(app, "Deleted '%s'", fe->name);
            } else {
                ui_show_viewer_modal("Delete Error", &res);
            }
            linebuf_free(&res);
        }
    } else if (ch == 'i' && entry_count > 0) {
        show_file_properties(&entries[selected]);
    } else if (ch == ' ') {
        if (entry_count > 0) {
            ui_show_viewer_modal(entries[selected].name, &preview_buf);
        }
    } else if ((ch == '\n' || ch == '\r' || ch == KEY_ENTER || ch == KEY_RIGHT || ch == 'l') && entry_count > 0) {
        const FileEntry *fe = &entries[selected];
        char full[PATH_MAX];
        build_full_path(fe->name, full, sizeof(full));
        if (fe->is_dir) {
            name_filter[0] = '\0';
            load_dir(full, NULL);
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
