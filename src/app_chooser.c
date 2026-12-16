#include "desktop.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

typedef struct {
    const char *name;
    const char *category;
    const char *binary;
    const char *desc;
    const char *launch_cmd;   /* Used when no target file is supplied */
    const char *file_cmd_fmt; /* printf format with %s = quoted file path; NULL if not file-oriented */
    const char *man_name;
    bool        wait_after;
} AvailableApp;

static const AvailableApp CATALOG[] = {
    /* Built-in Desktop Apps */
    { "Terminal (Built-in PTY)", "Shell",   "__BUILTIN__", "Persistent embedded interactive Bash PTY terminal",     "__TAB_TERM__",    NULL, "os-desktop", false },
    { "File Manager (Built-in)", "Files",   "__BUILTIN__", "Full ncurses file manager (CRUD, copy/paste, preview)", "__TAB_FILES__",   NULL, "os-desktop", false },
    { "ManPages (man-db TUI)",   "Docs",    "__BUILTIN__", "Interactive man-db index browser & reader",             "__TAB_MAN__",     NULL, "os-desktop", false },

    /* Editors & Viewers */
    { "less (Pager)",           "Viewer",   "less",       "Scrollable text file viewer",                     "less --help",                "less %s",                          "less",       false },
    { "vi (Text Editor)",       "Editor",   "vi",         "Visual terminal text editor",                     "vi",                         "vi %s",                            "vi",         false },
    { "bvi (Hex Editor)",       "Editor",   "bvi",        "Visual ncurses binary/hex editor",                "bvi",                        "bvi %s",                           "bvi",        false },
    { "xxd (Hex Dump)",         "Viewer",   "xxd",        "Inspect hexadecimal & ASCII dump",                "xxd -h",                     "xxd %s | less",                    "xxd",        false },
    { "file (Type Info)",       "Viewer",   "file",       "Identify file format & ELF/MIME metadata",        "file --version",             "file %s",                          "file",       true  },
    { "exiftool (Metadata)",    "Forensic", "exiftool",   "Inspect EXIF/PDF/document metadata",              "exiftool -ver",              "exiftool %s",                      "exiftool",   true  },

    /* Media & Graphics Viewers */
    { "chafa (Image View)",     "Media",    "chafa",      "Render images & GIFs in terminal (TrueColor/blocks)", "chafa --version",          "chafa --animate=on %s",            "chafa",      true  },
    { "timg (Image/Video)",     "Media",    "timg",       "Render images & videos in terminal (TrueColor/blocks)", "timg --version",         "timg -p h %s",                     "timg",       true  },
    { "mpv (CLI Video)",        "Media",    "mpv",        "Play videos in terminal using TrueColor half-blocks", "mpv --version",            "mpv --vo=tct --really-quiet %s",   "mpv",        false },

    /* Shells & Multiplexers */
    { "bash (Login Shell)",     "Shell",    "bash",       "Interactive GNU Bash login shell",                "exec bash -l",               "bash %s",                          "bash",       false },
    { "tmux (Multiplexer)",     "Shell",    "tmux",       "Attach or create tmux workspace session",         "tmux new -A -s desktop",     NULL,                               "tmux",       false },
    { "screen (Multiplexer)",   "Shell",    "screen",     "Attach or create GNU Screen session",           "screen -DR desktop",         NULL,                               "screen",     false },
    { "python3 (REPL/Run)",     "Dev",      "python3",    "Interactive Python 3 interpreter or run script",  "python3",                    "python3 %s",                       "python3",    true  },

    /* System & Disk TUIs */
    { "htop (Processes)",       "System",   "htop",       "Interactive ncurses CPU & process viewer",        "htop",                       NULL,                               "htop",       false },
    { "btop (Resources)",       "System",   "btop",       "Rich CPU, RAM, disk & network dashboard",         "btop",                       NULL,                               "btop",       false },
    { "ncdu (Disk Usage)",      "Disk",     "ncdu",       "Interactive ncurses directory disk analyzer",     "ncdu /home/userland",        "ncdu %s",                          "ncdu",       false },
    { "testdisk (Recovery)",    "Disk",     "testdisk",   "Interactive ncurses partition/data recovery",     "sudo testdisk",              "testdisk %s",                      "testdisk",   false },
    { "cfdisk (Partitions)",    "Disk",     "cfdisk",     "Interactive ncurses disk partition table editor", "sudo cfdisk",                "sudo cfdisk %s",                   "cfdisk",     false },

    /* Network & Traffic TUIs */
    { "iptraf-ng (LAN Mon)",    "Network",  "iptraf-ng",  "Interactive ncurses IP LAN traffic monitor",      "sudo iptraf-ng",             NULL,                               "iptraf-ng",  false },
    { "iftop (Bandwidth)",      "Network",  "iftop",      "Real-time ncurses bandwidth monitor",             "sudo iftop",                 NULL,                               "iftop",      false },
    { "nethogs (Net/Proc)",     "Network",  "nethogs",    "Per-process ncurses network usage monitor",       "sudo nethogs",               NULL,                               "nethogs",    false },
    { "bandwhich (Sockets)",    "Network",  "bandwhich",  "Live bandwidth monitor by process & host",        "sudo bandwhich",             NULL,                               "bandwhich",  false },
    { "mtr (Traceroute)",       "Network",  "mtr",        "Interactive ncurses ping + traceroute",           "mtr 1.1.1.1",                NULL,                               "mtr",        false },
    { "mitmproxy (Proxy)",      "Network",  "mitmproxy",  "Interactive TLS/HTTP intercepting proxy",         "mitmproxy",                  "mitmproxy -r %s",                  "mitmproxy",  false },
    { "tshark (Packet Cap)",    "Network",  "tshark",     "Terminal Wireshark packet analyzer",              "tshark --version",           "tshark -r %s | less",              "tshark",     false },

    /* Reverse Engineering & Debugging */
    { "radare2 (r2 Shell)",     "RE/Debug", "r2",         "Reverse engineering & disassembly shell",         "r2 -",                       "r2 %s",                            "radare2",    false },
    { "gdb -tui (Debugger)",    "RE/Debug", "gdb",        "GNU Debugger in ncurses TUI layout",              "gdb -tui",                   "gdb -tui %s",                      "gdb",        false },
    { "checksec (ELF Sec)",     "RE/Debug", "checksec",   "Check ELF RELRO, Canary, NX & PIE hardening",     "checksec --help",            "checksec %s",                      "checksec",   true  },

    /* Security & Defense */
    { "msfconsole (Metasploit)","Security", "msfconsole", "Metasploit Framework interactive console",        "msfconsole -q",              NULL,                               "msfconsole", false },
    { "recon-ng (OSINT)",       "Security", "recon-ng",   "Modular web reconnaissance framework",            "recon-ng",                   NULL,                               "recon-ng",   false },
    { "file-watch-scanner",     "Defense",  "file-watch-scanner", "Real-time ClamAV & rootkit file scanner", "file-watch-scanner --status","sudo file-watch-scanner --once %s","file-watch-scanner", true },
    { "clamscan (Antivirus)",   "Defense",  "clamscan",   "ClamAV malware signature scanner",                "clamscan --version",         "clamscan --infected %s",           "clamscan",   true  },
    { "trivy (Vuln/Secret)",    "Defense",  "trivy",      "Scan filesystems/targets for CVEs & secrets",     "trivy --version",            "trivy fs --scanners vuln,secret %s","trivy",     true  },
    { "lynis (Host Audit)",     "Defense",  "lynis",      "CISOfy Linux security & hardening audit",         "sudo lynis audit system --quick", NULL,                          "lynis",      true  },
    { "sectools-upgrade",       "System",   "sectools-upgrade", "Upgrade Alpine apk + all 14 manual layers", "sectools-upgrade status",    NULL,                               "sectools-upgrade", true }
};

static const int CATALOG_COUNT = (int)(sizeof(CATALOG) / sizeof(CATALOG[0]));

static bool binary_exists_in_path(const char *bin) {
    if (!bin || !*bin) return false;
    if (strcmp(bin, "__BUILTIN__") == 0) return true;
    if (strchr(bin, '/')) return access(bin, X_OK) == 0;
    const char *path = getenv("PATH");
    if (!path) path = "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin";
    char copy[2048];
    snprintf(copy, sizeof(copy), "%s", path);
    char *save = NULL;
    for (char *dir = strtok_r(copy, ":", &save); dir; dir = strtok_r(NULL, ":", &save)) {
        char full[PATH_MAX];
        snprintf(full, sizeof(full), "%s/%s", dir, bin);
        if (access(full, X_OK) == 0) return true;
    }
    return false;
}

void ui_show_app_chooser(AppState *app, const char *target_file) {
    int rows, cols;
    getmaxyx(stdscr, rows, cols);
    int h = rows - 4;
    int w = cols - 8;
    if (h > 26) h = 26;
    if (w > 88) w = 88;
    if (h < 12) h = rows - 2;
    if (w < 44) w = cols - 2;
    int y0 = (rows - h) / 2;
    int x0 = (cols - w) / 2;

    WINDOW *win = newwin(h, w, y0, x0);
    PANEL  *pan = new_panel(win);
    keypad(win, TRUE);

    bool avail[64];
    for (int i = 0; i < CATALOG_COUNT && i < 64; i++) {
        avail[i] = binary_exists_in_path(CATALOG[i].binary);
    }

    char app_filter[64] = {0};
    int  visible[64];
    int  vis_cnt = 0;
    int  sel = 0;
    int  scroll = 0;
    int  btn_focus = 0; /* 0=Choose/Launch, 1=Filter, 2=Man, 3=Custom, 4=Cancel */
    static const char *BTNS[5] = {
        " [ Choose & Launch ] ",
        " [ Filter ] ",
        " [ Man ] ",
        " [ Custom ] ",
        " [ Cancel ] "
    };

    for (;;) {
        vis_cnt = 0;
        for (int i = 0; i < CATALOG_COUNT; i++) {
            if (!avail[i]) continue;
            if (target_file && !CATALOG[i].file_cmd_fmt) continue;
            if (app_filter[0] != '\0') {
                if (!strcasestr(CATALOG[i].name, app_filter) &&
                    !strcasestr(CATALOG[i].category, app_filter) &&
                    !strcasestr(CATALOG[i].desc, app_filter)) {
                    continue;
                }
            }
            visible[vis_cnt++] = i;
        }
        if (sel >= vis_cnt) sel = vis_cnt > 0 ? vis_cnt - 1 : 0;
        if (sel < 0) sel = 0;

        int list_h = h - 6;
        if (list_h < 2) list_h = 2;
        if (sel < scroll) scroll = sel;
        if (sel >= scroll + list_h) scroll = sel - list_h + 1;

        werase(win);
        char title[160];
        if (target_file) {
            const char *base = strrchr(target_file, '/');
            snprintf(title, sizeof(title), "Choose Application for: %s (%d available)",
                     base ? base + 1 : target_file, vis_cnt);
        } else {
            snprintf(title, sizeof(title), "Choose Application (%d installed apps available)", vis_cnt);
        }
        ui_draw_box_title(win, title, true);

        /* Header line */
        wattron(win, COLOR_PAIR(CP_HEADER) | A_BOLD);
        mvwprintw(win, 1, 2, "%-24s %-9s %s", "Application", "Category", "Description");
        wattroff(win, COLOR_PAIR(CP_HEADER) | A_BOLD);
        if (app_filter[0]) {
            wattron(win, COLOR_PAIR(CP_WARN) | A_BOLD);
            mvwprintw(win, 1, w - (int)strlen(app_filter) - 11, "[Filter:%s]", app_filter);
            wattroff(win, COLOR_PAIR(CP_WARN) | A_BOLD);
        }

        for (int i = 0; i < list_h && (scroll + i) < vis_cnt; i++) {
            int v = scroll + i;
            const AvailableApp *a = &CATALOG[visible[v]];
            int desc_w = w - 41;
            if (desc_w < 8) desc_w = 8;
            if (v == sel) {
                wattron(win, COLOR_PAIR(CP_SELECT) | A_BOLD);
                mvwhline(win, 2 + i, 1, ' ', w - 2);
                mvwprintw(win, 2 + i, 2, "> %-24.24s [%-7.7s] %.*s",
                          a->name, a->category, desc_w, a->desc);
                wattroff(win, COLOR_PAIR(CP_SELECT) | A_BOLD);
            } else {
                mvwprintw(win, 2 + i, 2, "  %-24.24s [%-7.7s] %.*s",
                          a->name, a->category, desc_w, a->desc);
            }
        }

        if (vis_cnt == 0) {
            mvwprintw(win, 3, 4, "No matching applications. Press / or Esc to clear filter.");
        }

        /* Focusable action buttons row (Tab / Shift-Tab / Left / Right) */
        int btn_y = h - 3;
        mvwhline(win, btn_y - 1, 1, ACS_HLINE, w - 2);
        int bx = 2;
        for (int b = 0; b < 5; b++) {
            int bl = (int)strlen(BTNS[b]);
            if (bx + bl >= w - 1) break;
            if (b == btn_focus) {
                wattron(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
                mvwprintw(win, btn_y, bx, "%s", BTNS[b]);
                wattroff(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
            } else {
                wattron(win, COLOR_PAIR(CP_TOPBAR));
                mvwprintw(win, btn_y, bx, "%s", BTNS[b]);
                wattroff(win, COLOR_PAIR(CP_TOPBAR));
            }
            bx += bl + 1;
        }

        wattron(win, COLOR_PAIR(CP_DIM));
        mvwprintw(win, h - 2, 2, "%.*s", w - 4,
                  "Up/Dn:App  Left/Right/Tab:Buttons  Enter:Activate  Ctrl-F/:Filter  Esc:Close");
        wattroff(win, COLOR_PAIR(CP_DIM));

        update_panels();
        doupdate();

        int ch = ui_read_key(win);
        if (ch == 27 || ch == 'q' || ch == 'Q' || ch == CTRL_KEY('w') || ch == CTRL_KEY('q')) {
            if (ch == 27 && app_filter[0] != '\0') {
                app_filter[0] = '\0';
                continue;
            }
            break;
        } else if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
            if (sel > 0) sel--;
        } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
            if (sel + 1 < vis_cnt) sel++;
        } else if (ch == KEY_HOME || ch == 'g' || ch == CTRL_KEY('a')) {
            sel = 0;
        } else if (ch == KEY_END || ch == 'G' || ch == CTRL_KEY('e')) {
            if (vis_cnt > 0) sel = vis_cnt - 1;
        } else if (ch == KEY_PPAGE || ch == CTRL_KEY('u')) {
            sel -= list_h;
            if (sel < 0) sel = 0;
        } else if (ch == KEY_NPAGE || ch == CTRL_KEY('d')) {
            sel += list_h;
            if (sel >= vis_cnt) sel = vis_cnt > 0 ? vis_cnt - 1 : 0;
        } else if (ch == '\t' || ch == KEY_RIGHT || ch == 'l') {
            btn_focus = (btn_focus + 1) % 5;
        } else if (ch == KEY_BTAB || ch == KEY_LEFT || ch == 'h') {
            btn_focus = (btn_focus + 4) % 5;
        } else if (ch == '/' || ch == CTRL_KEY('f')) {
            ui_prompt_input("Filter Applications", "Search app name/category (empty clears):",
                            app_filter, sizeof(app_filter));
            btn_focus = 0;
        } else if (ch == 'm' && vis_cnt > 0) {
            const AvailableApp *a = &CATALOG[visible[sel]];
            if (a->man_name) ui_open_manpage(NULL, a->man_name);
        } else if (ch == 'c') {
            btn_focus = 3;
            goto run_button;
        } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
        run_button:
            if (btn_focus == 4) {
                break; /* Cancel */
            } else if (btn_focus == 1) {
                ui_prompt_input("Filter Applications", "Search app name/category (empty clears):",
                                app_filter, sizeof(app_filter));
                btn_focus = 0;
                continue;
            } else if (btn_focus == 2) {
                if (vis_cnt > 0 && CATALOG[visible[sel]].man_name) {
                    ui_open_manpage(NULL, CATALOG[visible[sel]].man_name);
                }
                continue;
            } else if (btn_focus == 3) {
                char custom[256] = {0};
                if (ui_prompt_input("Custom Application",
                                    target_file ? "Command (target file will be appended):" : "Command to launch:",
                                    custom, sizeof(custom)) && custom[0]) {
                    char cmd[PATH_MAX * 2 + 256];
                    if (target_file) {
                        char qf[PATH_MAX * 2];
                        ui_shell_quote(target_file, qf, sizeof(qf));
                        snprintf(cmd, sizeof(cmd), "%s %s", custom, qf);
                    } else {
                        snprintf(cmd, sizeof(cmd), "%s", custom);
                    }
                    del_panel(pan);
                    delwin(win);
                    update_panels();
                    doupdate();
                    ui_run_external(cmd, true);
                    ui_set_status(app, "Ran custom app: %s", custom);
                    return;
                }
                continue;
            } else if (vis_cnt > 0) {
                const AvailableApp *a = &CATALOG[visible[sel]];
                if (!target_file && strcmp(a->launch_cmd, "__TAB_TERM__") == 0) {
                    app->active_tab = TAB_TERMINAL;
                    ui_set_status(app, "Opened built-in PTY Terminal");
                    break;
                }
                if (!target_file && strcmp(a->launch_cmd, "__TAB_FILES__") == 0) {
                    app->active_tab = TAB_FILES;
                    ui_set_status(app, "Opened built-in File Manager");
                    break;
                }
                if (!target_file && strcmp(a->launch_cmd, "__TAB_MAN__") == 0) {
                    app->active_tab = TAB_MANPAGES;
                    ui_set_status(app, "Opened built-in ManPages browser");
                    break;
                }
                char cmd[PATH_MAX * 2 + 128];
                if (target_file && a->file_cmd_fmt) {
                    char qf[PATH_MAX * 2];
                    ui_shell_quote(target_file, qf, sizeof(qf));
                    snprintf(cmd, sizeof(cmd), a->file_cmd_fmt, qf);
                } else {
                    snprintf(cmd, sizeof(cmd), "%s", a->launch_cmd);
                }
                bool wait_after = a->wait_after;
                const char *app_name = a->name;

                del_panel(pan);
                delwin(win);
                update_panels();
                doupdate();

                ui_run_external(cmd, wait_after);
                sysinfo_refresh(&app->sys, true);
                ui_set_status(app, "Launched %s", app_name);
                return;
            }
        }
    }

    del_panel(pan);
    delwin(win);
    update_panels();
    doupdate();
}
