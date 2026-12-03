#include "desktop.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static LineBuf proc_buf;
static LineBuf net_buf;
static int     proc_scroll = 0;
static time_t  last_refresh = 0;

static void refresh_system_data(bool force) {
    time_t now = time(NULL);
    if (!force && (now - last_refresh) < 3) return;
    last_refresh = now;

    linebuf_capture_cmd(&proc_buf, "ps -ef 2>/dev/null || ps aux 2>/dev/null", 300);
    linebuf_capture_cmd(&net_buf,
                        "echo '=== Disk Usage ==='; df -h 2>/dev/null; "
                        "echo ''; echo '=== Network Interfaces ==='; ip -br addr 2>/dev/null || ifconfig 2>/dev/null; "
                        "echo ''; echo '=== Kernel & Architecture ==='; uname -a",
                        200);
}

void view_system_init(void) {
    linebuf_init(&proc_buf);
    linebuf_init(&net_buf);
    last_refresh = 0;
}

void view_system_free(void) {
    linebuf_free(&proc_buf);
    linebuf_free(&net_buf);
}

void view_system_draw(WINDOW *win, AppState *app) {
    refresh_system_data(false);

    int h, w;
    getmaxyx(win, h, w);
    int top_h = (h * 45) / 100;
    if (top_h < 8) top_h = h / 2;
    int bot_h = h - top_h;

    WINDOW *tw = derwin(win, top_h, w, 0, 0);
    WINDOW *bw = derwin(win, bot_h, w, top_h, 0);

    char title[128];
    char upbuf[64];
    sysinfo_format_uptime(app->sys.uptime_sec, upbuf, sizeof(upbuf));
    snprintf(title, sizeof(title),
             "Host Telemetry | Up: %s | Load: %.2f %.2f %.2f (r:Refresh  h:htop  t:btop)",
             upbuf, app->sys.load1, app->sys.load5, app->sys.load15);
    ui_draw_box_title(tw, title, false);
    ui_draw_linebuf(tw, &net_buf, 0, 1, 1, top_h - 2, w - 2, NULL);

    ui_draw_box_title(bw, "Running Processes (j/k:Scroll  Space:Full  k:Kill PID)", true);
    ui_draw_linebuf(bw, &proc_buf, proc_scroll, 1, 1, bot_h - 2, w - 2, NULL);

    delwin(tw);
    delwin(bw);
}

void view_system_input(int ch, AppState *app) {
    if (ch == 27) {
        proc_scroll = 0;
        ui_set_status(app, "Scrolled to top of process list");
    } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
        proc_scroll++;
        if (proc_scroll >= (int)proc_buf.count) proc_scroll = (int)proc_buf.count - 1;
        if (proc_scroll < 0) proc_scroll = 0;
    } else if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
        proc_scroll--;
        if (proc_scroll < 0) proc_scroll = 0;
    } else if (ch == KEY_LEFT) {
        app->active_tab = (TabId)((app->active_tab + TAB_COUNT - 1) % TAB_COUNT);
    } else if (ch == KEY_RIGHT) {
        app->active_tab = (TabId)((app->active_tab + 1) % TAB_COUNT);
    } else if (ch == KEY_NPAGE || ch == CTRL_KEY('d') || ch == K_ALT_DOWN) {
        proc_scroll += 10;
    } else if (ch == KEY_PPAGE || ch == CTRL_KEY('u') || ch == K_ALT_UP) {
        proc_scroll -= 10;
        if (proc_scroll < 0) proc_scroll = 0;
    } else if (ch == 'r' || ch == 'R' || ch == CTRL_KEY('r')) {
        sysinfo_refresh(&app->sys, true);
        refresh_system_data(true);
        ui_set_status(app, "Refreshed live system & process telemetry");
    } else if (ch == 'h') {
        ui_run_external("htop", false);
        refresh_system_data(true);
    } else if (ch == 't') {
        ui_run_external("btop", false);
        refresh_system_data(true);
    } else if (ch == ' ') {
        ui_show_viewer_modal("Running Processes", &proc_buf);
    } else if (ch == 'K') {
        char pid_s[32] = {0};
        if (ui_prompt_input("Send SIGTERM to PID", "Process ID:", pid_s, sizeof(pid_s)) && pid_s[0]) {
            int pid = atoi(pid_s);
            if (pid > 1) {
                char msg[96];
                snprintf(msg, sizeof(msg), "Send SIGTERM to PID %d?", pid);
                if (ui_prompt_confirm("Confirm Signal", msg)) {
                    char cmd[64];
                    snprintf(cmd, sizeof(cmd), "kill %d 2>&1", pid);
                    ui_run_external(cmd, true);
                    refresh_system_data(true);
                }
            }
        }
    }
}
