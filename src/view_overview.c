#include "desktop.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    const char *desc;
    const char *cmd;
    const char *man_name;
    bool        wait_after;
} LauncherApp;

static const LauncherApp APPS[] = {
    { "Terminal (Built-in PTY)",   "Persistent embedded interactive Bash PTY terminal",   "__TAB_TERM__",          "os-desktop",  false },
    { "File Manager (Built-in)",   "Browse, create, copy, move, rename, delete, preview", "__TAB_FILES__",         "os-desktop",  false },
    { "Choose Application...",     "Pick from all available installed OS applications",   "__APP_CHOOSER__",       "os-desktop",  false },
    { "bash (Interactive Shell)",  "Open a full login Bash shell",                    "exec bash -l",                "bash",        false },
    { "tmux (Multiplexer)",        "Attach or start a tmux terminal session",         "tmux new -A -s desktop",      "tmux",        false },
    { "htop (Process Viewer)",     "Interactive ncurses process & CPU monitor",       "htop",                        "htop",        false },
    { "btop (Resource Monitor)",   "Rich CPU/memory/disk/network monitor",            "btop",                        "btop",        false },
    { "ncdu (Disk Usage)",         "Interactive ncurses disk usage analyzer (~)",     "ncdu /home/userland",         "ncdu",        false },
    { "iptraf-ng (Net Monitor)",   "Interactive ncurses IP LAN traffic monitor",      "sudo iptraf-ng",              "iptraf-ng",   false },
    { "iftop (Bandwidth)",         "Real-time ncurses interface bandwidth usage",     "sudo iftop",                  "iftop",       false },
    { "nethogs (Per-Process Net)", "Group live network bandwidth by process",         "sudo nethogs",                "nethogs",     false },
    { "bandwhich (Sockets)",       "Terminal bandwidth monitor by process/host",      "sudo bandwhich",              "bandwhich",   false },
    { "mitmproxy (HTTP/S Proxy)",  "Interactive intercepting TLS/HTTP proxy",         "mitmproxy",                   "mitmproxy",   false },
    { "msfconsole (Metasploit)",   "Metasploit Framework interactive console",        "msfconsole -q",               "msfconsole",  false },
    { "radare2 (r2 Shell)",        "Open radare2 reverse-engineering prompt",         "r2 -",                        "radare2",     false },
    { "gdb -tui (Debugger)",       "GNU Debugger in ncurses TUI layout",              "gdb -tui",                    "gdb",         false },
    { "bvi (Hex Editor)",          "Visual ncurses binary/hex file editor",           "bvi",                         "bvi",         false },
    { "sectools (Overview Man)",   "Open sectools(7) complete toolkit manual",         NULL,                          "sectools",    false },
    { "sectools-upgrade status",   "Audit Alpine + all 14 manual upgrade layers",     "sectools-upgrade status",     "sectools-upgrade", true },
    { "file-watch-scanner status", "Check realtime malware/rootkit watcher health",   "file-watch-scanner --status", "file-watch-scanner", true },
    { "gitea status",              "Check local Gitea server daemon status",          "/etc/init.d/gitea status",    "gitea",       true  }
};

static const int APP_COUNT = (int)(sizeof(APPS) / sizeof(APPS[0]));
static int selected = 0;
static int scroll_off = 0;

void view_overview_init(void) {
    selected = 0;
    scroll_off = 0;
}

static void draw_bar(WINDOW *win, int y, int x, int w, double ratio, int cp) {
    if (w < 4) return;
    if (ratio < 0.0) ratio = 0.0;
    if (ratio > 1.0) ratio = 1.0;
    int inner = w - 2;
    int fill = (int)(ratio * inner + 0.5);
    mvwaddch(win, y, x, '[');
    wattron(win, COLOR_PAIR(cp) | A_BOLD);
    for (int i = 0; i < inner; i++) {
        waddch(win, i < fill ? '#' : '-');
    }
    wattroff(win, COLOR_PAIR(cp) | A_BOLD);
    waddch(win, ']');
}

void view_overview_draw(WINDOW *win, AppState *app) {
    int h, w;
    getmaxyx(win, h, w);
    int left_w = (w * 46) / 100;
    if (left_w < 30) left_w = w / 2;
    int right_w = w - left_w;

    WINDOW *lw = derwin(win, h, left_w, 0, 0);
    WINDOW *rw = derwin(win, h, right_w, 0, left_w);

    /* Left Pane: App Launcher */
    ui_draw_box_title(lw, "Desktop App Launcher (Enter:Launch  m:Man)", true);
    int list_h = h - 3;
    if (list_h < 1) list_h = 1;
    if (selected < scroll_off) scroll_off = selected;
    if (selected >= scroll_off + list_h) scroll_off = selected - list_h + 1;

    for (int i = 0; i < list_h && (scroll_off + i) < APP_COUNT; i++) {
        int idx = scroll_off + i;
        if (idx == selected) {
            wattron(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
            mvwhline(lw, 1 + i, 1, ' ', left_w - 2);
            mvwprintw(lw, 1 + i, 2, "> %-*.*s", left_w - 5, left_w - 5, APPS[idx].name);
            wattroff(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
        } else {
            mvwprintw(lw, 1 + i, 2, "  %-*.*s", left_w - 5, left_w - 5, APPS[idx].name);
        }
    }
    wattron(lw, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
    mvwprintw(lw, h - 2, 2, " [ c: Choose App ] ");
    wattroff(lw, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
    wattron(lw, COLOR_PAIR(CP_DIM));
    if (left_w > 24) {
        mvwprintw(lw, h - 2, 22, "%.*s", left_w - 24, APPS[selected].desc);
    }
    wattroff(lw, COLOR_PAIR(CP_DIM));

    /* Right Pane: Live OS Dashboard */
    ui_draw_box_title(rw, "Alpine Linux OS Dashboard", false);
    int y = 2;
    char upbuf[64];
    sysinfo_format_uptime(app->sys.uptime_sec, upbuf, sizeof(upbuf));

    wattron(rw, COLOR_PAIR(CP_HEADER) | A_BOLD);
    mvwprintw(rw, y++, 2, "System Summary");
    wattroff(rw, COLOR_PAIR(CP_HEADER) | A_BOLD);
    mvwprintw(rw, y++, 2, "  OS      : %.*s", right_w - 15, app->sys.os_name);
    mvwprintw(rw, y++, 2, "  Host    : %.*s (%s)", right_w - 24, app->sys.hostname, app->sys.arch);
    mvwprintw(rw, y++, 2, "  Uptime  : %s", upbuf);
    mvwprintw(rw, y++, 2, "  LoadAvg : %.2f, %.2f, %.2f",
              app->sys.load1, app->sys.load5, app->sys.load15);

    y++;
    /* Memory gauge */
    unsigned long mem_tot = app->sys.mem_total_kb / 1024;
    unsigned long mem_use = (app->sys.mem_total_kb > app->sys.mem_avail_kb)
                                ? (app->sys.mem_total_kb - app->sys.mem_avail_kb) / 1024
                                : 0;
    double mem_r = mem_tot ? (double)mem_use / (double)mem_tot : 0.0;
    if (y + 2 < h - 1) {
        mvwprintw(rw, y++, 2, "Memory: %lu / %lu MiB (%.0f%%)", mem_use, mem_tot, mem_r * 100.0);
        int bw = right_w - 6;
        if (bw > 44) bw = 44;
        draw_bar(rw, y++, 2, bw, mem_r, mem_r > 0.85 ? CP_ERR : (mem_r > 0.65 ? CP_WARN : CP_OK));
    }

    y++;
    /* Disk gauge */
    double disk_r = app->sys.disk_total_mb
                        ? (double)app->sys.disk_used_mb / (double)app->sys.disk_total_mb
                        : 0.0;
    if (y + 2 < h - 1) {
        mvwprintw(rw, y++, 2, "Disk /: %lu / %lu MiB (%.0f%%)",
                  app->sys.disk_used_mb, app->sys.disk_total_mb, disk_r * 100.0);
        int bw = right_w - 6;
        if (bw > 44) bw = 44;
        draw_bar(rw, y++, 2, bw, disk_r, disk_r > 0.90 ? CP_ERR : (disk_r > 0.75 ? CP_WARN : CP_OK));
    }

    y++;
    if (y + 4 < h - 1) {
        wattron(rw, COLOR_PAIR(CP_HEADER) | A_BOLD);
        mvwprintw(rw, y++, 2, "Local Services");
        wattroff(rw, COLOR_PAIR(CP_HEADER) | A_BOLD);

        mvwprintw(rw, y, 2, "  file-watch-scanner : ");
        wattron(rw, COLOR_PAIR(app->sys.scanner_running ? CP_OK : CP_WARN) | A_BOLD);
        wprintw(rw, "%s", app->sys.scanner_running ? "RUNNING" : "STOPPED");
        wattroff(rw, COLOR_PAIR(app->sys.scanner_running ? CP_OK : CP_WARN) | A_BOLD);
        y++;

        mvwprintw(rw, y, 2, "  gitea (local git)  : ");
        wattron(rw, COLOR_PAIR(app->sys.gitea_running ? CP_OK : CP_DIM) | A_BOLD);
        wprintw(rw, "%s", app->sys.gitea_running ? "RUNNING" : "STOPPED (disabled)");
        wattroff(rw, COLOR_PAIR(app->sys.gitea_running ? CP_OK : CP_DIM) | A_BOLD);
        y += 2;
    }

    if (y + 5 < h - 1) {
        wattron(rw, COLOR_PAIR(CP_HEADER) | A_BOLD);
        mvwprintw(rw, y++, 2, "Quick Workspaces");
        wattroff(rw, COLOR_PAIR(CP_HEADER) | A_BOLD);
        mvwprintw(rw, y++, 2, "  [2] Files     Browse /home, /opt/sectools, /etc");
        mvwprintw(rw, y++, 2, "  [3] SecTools  Kali/Parrot CLI security suite");
        mvwprintw(rw, y++, 2, "  [4] ManPages  Full man-db index & reader");
        mvwprintw(rw, y++, 2, "  [5] Services  Scanner, Gitea, Lynis, logs");
        mvwprintw(rw, y++, 2, "  [6] Packages  apk + sectools-upgrade center");
        mvwprintw(rw, y++, 2, "  [7] System    Live processes & interfaces");
        if (y < h - 1) {
            mvwprintw(rw, y++, 2, "  [8] Terminal  Built-in live Bash PTY shell");
        }
    }

    delwin(lw);
    delwin(rw);
}

void view_overview_input(int ch, AppState *app) {
    if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
        if (selected > 0) selected--;
    } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
        if (selected + 1 < APP_COUNT) selected++;
    } else if (ch == KEY_PPAGE || ch == CTRL_KEY('u')) {
        selected -= 8;
        if (selected < 0) selected = 0;
    } else if (ch == KEY_NPAGE || ch == CTRL_KEY('d')) {
        selected += 8;
        if (selected >= APP_COUNT) selected = APP_COUNT - 1;
    } else if (ch == KEY_LEFT) {
        app->active_tab = (TabId)((app->active_tab + TAB_COUNT - 1) % TAB_COUNT);
    } else if (ch == KEY_RIGHT) {
        app->active_tab = (TabId)((app->active_tab + 1) % TAB_COUNT);
    } else if (ch == 'g' || ch == KEY_HOME) {
        selected = 0;
    } else if (ch == 'G' || ch == KEY_END) {
        selected = APP_COUNT - 1;
    } else if (ch == 'r' || ch == CTRL_KEY('r')) {
        sysinfo_refresh(&app->sys, true);
        ui_set_status(app, "Refreshed OS dashboard telemetry");
    } else if (ch == 'c' || ch == 'C') {
        ui_show_app_chooser(app, NULL);
    } else if (ch == 'm' || ch == 'M') {
        if (APPS[selected].man_name) {
            ui_open_manpage(NULL, APPS[selected].man_name);
        }
    } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
        const LauncherApp *a = &APPS[selected];
        if (a->cmd && strcmp(a->cmd, "__TAB_TERM__") == 0) {
            app->active_tab = TAB_TERMINAL;
            ui_set_status(app, "Workspace: 8:Terminal (Built-in PTY)");
        } else if (a->cmd && strcmp(a->cmd, "__TAB_FILES__") == 0) {
            app->active_tab = TAB_FILES;
            ui_set_status(app, "Workspace: 2:Files (File Manager)");
        } else if (a->cmd && strcmp(a->cmd, "__APP_CHOOSER__") == 0) {
            ui_show_app_chooser(app, NULL);
        } else if (!a->cmd && a->man_name) {
            ui_open_manpage("7", a->man_name);
            ui_set_status(app, "Opened man page: %s", a->man_name);
        } else if (a->cmd) {
            ui_run_external(a->cmd, a->wait_after);
            sysinfo_refresh(&app->sys, true);
            ui_set_status(app, "Returned from %s", a->name);
        }
    }
}
