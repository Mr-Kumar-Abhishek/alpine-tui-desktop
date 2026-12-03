#include "desktop.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    const char *desc;
    const char *status_cmd;
    const char *action_cmd;
    const char *man_name;
    bool        confirm_action;
} ServiceItem;

static const ServiceItem ITEMS[] = {
    {
        "file-watch-scanner (status)",
        "Check realtime malware/rootkit watcher daemon & logs",
        "file-watch-scanner --status 2>&1; echo ''; echo '--- Recent Scanner Log ---'; tail -n 30 /var/log/file-watch-scanner.log 2>/dev/null || echo '(no log yet)'",
        NULL,
        "file-watch-scanner",
        false
    },
    {
        "file-watch-scanner: Start",
        "Start /etc/init.d/file-watch-scanner daemon",
        "cat /etc/conf.d/file-watch-scanner 2>/dev/null || true",
        "sudo /etc/init.d/file-watch-scanner start && sudo /etc/init.d/file-watch-scanner status",
        "file-watch-scanner",
        true
    },
    {
        "file-watch-scanner: Stop",
        "Stop /etc/init.d/file-watch-scanner daemon",
        "file-watch-scanner --status 2>&1",
        "sudo /etc/init.d/file-watch-scanner stop",
        "file-watch-scanner",
        true
    },
    {
        "file-watch-scanner: Restart",
        "Restart /etc/init.d/file-watch-scanner daemon",
        "file-watch-scanner --status 2>&1",
        "sudo /etc/init.d/file-watch-scanner restart",
        "file-watch-scanner",
        true
    },
    {
        "gitea (status & config)",
        "Check local Gitea server status (stays stopped unless enabled)",
        "/etc/init.d/gitea status 2>&1; echo ''; echo '--- /etc/conf.d/gitea ---'; cat /etc/conf.d/gitea 2>/dev/null || true",
        NULL,
        "gitea",
        false
    },
    {
        "gitea: Start (if enabled)",
        "Attempt to start /etc/init.d/gitea (honors ENABLED in /etc/conf.d/gitea)",
        "/etc/init.d/gitea status 2>&1",
        "sudo /etc/init.d/gitea start",
        "gitea",
        true
    },
    {
        "gitea: Stop",
        "Stop local Gitea daemon",
        "/etc/init.d/gitea status 2>&1",
        "sudo /etc/init.d/gitea stop",
        "gitea",
        true
    },
    {
        "Quarantine Vault (/var/quarantine)",
        "Inspect files quarantined by ClamAV / file-watch-scanner",
        "sudo ls -la /var/quarantine 2>&1 || ls -la /var/quarantine 2>&1",
        NULL,
        "file-watch-scanner",
        false
    },
    {
        "Lynis System Audit (--quick)",
        "Run CISOfy Lynis security & hardening audit",
        "sudo lynis show version 2>/dev/null; echo 'Press Enter to launch sudo lynis audit system --quick'",
        "sudo lynis audit system --quick",
        "lynis",
        true
    },
    {
        "ClamAV Freshclam Update",
        "Update ClamAV antivirus signature databases",
        "clamscan --version 2>&1; ls -lh /var/lib/clamav 2>/dev/null || true",
        "sudo freshclam",
        "clamscan",
        true
    },
    {
        "rkhunter Quick Check",
        "Run Rootkit Hunter rootkits & malware sweep",
        "sudo rkhunter --version 2>&1 | head -n 5",
        "sudo rkhunter --check --enable rootkits,malware --skip-keypress --report-warnings-only",
        "rkhunter",
        true
    },
    {
        "chkrootkit Quick Sweep",
        "Run chkrootkit quiet rootkit scan (proot-safe tests)",
        "chkrootkit -V 2>&1 | head -n 3",
        "sudo chkrootkit -q aliens asp bindshell rexedcs sniffer w55808 scalper slapper",
        "chkrootkit",
        true
    },
    {
        "Log: file-watch-scanner.log",
        "View last 200 lines of /var/log/file-watch-scanner.log",
        "tail -n 200 /var/log/file-watch-scanner.log 2>&1",
        NULL,
        "file-watch-scanner",
        false
    },
    {
        "Log: sectools-upgrade.log",
        "View last 200 lines of /var/log/sectools-upgrade.log",
        "tail -n 200 /var/log/sectools-upgrade.log 2>&1",
        NULL,
        "sectools-upgrade",
        false
    }
};

static const int ITEM_COUNT = (int)(sizeof(ITEMS) / sizeof(ITEMS[0]));
static int     selected   = 0;
static int     scroll_off = 0;
static int     out_scroll = 0;
static int     last_loaded = -1;
static LineBuf out_buf;

static void load_item_output(int idx, bool force) {
    if (!force && idx == last_loaded) return;
    last_loaded = idx;
    out_scroll = 0;
    if (idx < 0 || idx >= ITEM_COUNT) return;
    if (ITEMS[idx].status_cmd) {
        linebuf_capture_cmd(&out_buf, ITEMS[idx].status_cmd, 400);
    } else {
        linebuf_clear(&out_buf);
        linebuf_push(&out_buf, ITEMS[idx].desc);
    }
}

void view_services_init(void) {
    linebuf_init(&out_buf);
    last_loaded = -1;
}

void view_services_free(void) {
    linebuf_free(&out_buf);
}

void view_services_draw(WINDOW *win, AppState *app) {
    (void)app;
    load_item_output(selected, false);

    int h, w;
    getmaxyx(win, h, w);
    int left_w = (w * 42) / 100;
    if (left_w < 28) left_w = w / 2;
    int right_w = w - left_w;

    WINDOW *lw = derwin(win, h, left_w, 0, 0);
    WINDOW *rw = derwin(win, h, right_w, 0, left_w);

    ui_draw_box_title(lw, "Services & Host Defense (Enter:Run  r:Refresh)", true);

    int list_h = h - 3;
    if (list_h < 1) list_h = 1;
    if (selected < scroll_off) scroll_off = selected;
    if (selected >= scroll_off + list_h) scroll_off = selected - list_h + 1;

    for (int i = 0; i < list_h && (scroll_off + i) < ITEM_COUNT; i++) {
        int idx = scroll_off + i;
        if (idx == selected) {
            wattron(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
            mvwhline(lw, 1 + i, 1, ' ', left_w - 2);
            mvwprintw(lw, 1 + i, 2, "> %-*.*s", left_w - 5, left_w - 5, ITEMS[idx].name);
            wattroff(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
        } else {
            mvwprintw(lw, 1 + i, 2, "  %-*.*s", left_w - 5, left_w - 5, ITEMS[idx].name);
        }
    }
    wattron(lw, COLOR_PAIR(CP_DIM));
    mvwprintw(lw, h - 2, 2, "%.*s", left_w - 4, ITEMS[selected].desc);
    wattroff(lw, COLOR_PAIR(CP_DIM));

    ui_draw_box_title(rw, "Status / Log Output (J/K:Scroll  Space:Full  m:Man)", false);
    ui_draw_linebuf(rw, &out_buf, out_scroll, 1, 1, h - 2, right_w - 2, NULL);

    delwin(lw);
    delwin(rw);
}

void view_services_input(int ch, AppState *app) {
    if (ch == 27) {
        out_scroll = 0;
        ui_set_status(app, "Reset output scroll");
    } else if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
        if (selected > 0) selected--;
    } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
        if (selected + 1 < ITEM_COUNT) selected++;
    } else if (ch == KEY_LEFT) {
        app->active_tab = (TabId)((app->active_tab + TAB_COUNT - 1) % TAB_COUNT);
    } else if (ch == KEY_RIGHT) {
        app->active_tab = (TabId)((app->active_tab + 1) % TAB_COUNT);
    } else if (ch == 'J' || ch == KEY_NPAGE || ch == CTRL_KEY('d') || ch == K_ALT_DOWN) {
        out_scroll += 10;
    } else if (ch == 'K' || ch == KEY_PPAGE || ch == CTRL_KEY('u') || ch == K_ALT_UP) {
        out_scroll -= 10;
        if (out_scroll < 0) out_scroll = 0;
    } else if (ch == 'r' || ch == 'R' || ch == CTRL_KEY('r')) {
        load_item_output(selected, true);
        sysinfo_refresh(&app->sys, true);
        ui_set_status(app, "Refreshed %s", ITEMS[selected].name);
    } else if (ch == ' ') {
        ui_show_viewer_modal(ITEMS[selected].name, &out_buf);
    } else if (ch == 'm' || ch == 'M') {
        if (ITEMS[selected].man_name) {
            ui_open_manpage(NULL, ITEMS[selected].man_name);
        }
    } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
        const ServiceItem *it = &ITEMS[selected];
        if (!it->action_cmd) {
            ui_show_viewer_modal(it->name, &out_buf);
            return;
        }
        if (it->confirm_action) {
            char msg[160];
            snprintf(msg, sizeof(msg), "Execute: %s?", it->name);
            if (!ui_prompt_confirm("Confirm Service Action", msg)) return;
        }
        ui_run_external(it->action_cmd, true);
        sysinfo_refresh(&app->sys, true);
        load_item_output(selected, true);
        ui_set_status(app, "Completed: %s", it->name);
    }
}
