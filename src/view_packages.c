#include "desktop.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *label;
    const char *desc;
    const char *preview_cmd;
    const char *run_cmd;
    bool        confirm;
} PkgAction;

static const PkgAction ACTIONS[] = {
    {
        "Upgrade Status (sectools-upgrade status)",
        "Show Alpine version, 90-sectools-upgrade hook & all 14 manual layers",
        "sectools-upgrade status 2>&1",
        NULL,
        false
    },
    {
        "Upgrade ALL (apk-upgrade-all)",
        "Run apk update && apk upgrade + all 14 manual installation layers",
        "cat /etc/conf.d/sectools-upgrade 2>/dev/null || true",
        "apk-upgrade-all",
        true
    },
    {
        "Upgrade Manual Layers Only",
        "Upgrade lynis, trivy, aide, chkrootkit, rkhunter, go, python, ruby, msf, nuclei, man",
        "sectools-upgrade hook status 2>&1",
        "sectools-upgrade manual",
        true
    },
    {
        "Alpine apk Dry-Run (simulate)",
        "Preview pending Alpine apk upgrades without modifying packages",
        "sudo apk upgrade --simulate 2>&1",
        NULL,
        false
    },
    {
        "Toggle apk Hook: Enable",
        "Enable /etc/apk/commit_hooks.d/90-sectools-upgrade",
        "sectools-upgrade hook status 2>&1",
        "sectools-upgrade hook enable",
        true
    },
    {
        "Toggle apk Hook: Disable",
        "Disable /etc/apk/commit_hooks.d/90-sectools-upgrade",
        "sectools-upgrade hook status 2>&1",
        "sectools-upgrade hook disable",
        true
    },
    {
        "Upgrade Single Layer...",
        "Pick one layer (apk, lynis, trivy, aide, go, python, nuclei, etc.)",
        "sectools-upgrade --help 2>&1",
        "__PROMPT_LAYER__",
        false
    },
    {
        "Search Alpine apk Repo...",
        "Search available packages in Alpine main & community repos",
        "cat /etc/apk/repositories 2>/dev/null",
        "__PROMPT_SEARCH__",
        false
    },
    {
        "Install Alpine Package (+ -doc)...",
        "Install an apk package and update man-db",
        "cat /etc/apk/repositories 2>/dev/null",
        "__PROMPT_INSTALL__",
        false
    },
    {
        "Installed World Packages (/etc/apk/world)",
        "List all explicitly installed Alpine world packages",
        "nl -ba /etc/apk/world 2>&1",
        NULL,
        false
    },
    {
        "Release Versions Tracking",
        "View /opt/sectools/.release-versions GitHub tag cache",
        "cat /opt/sectools/.release-versions 2>&1 || echo '(not found)'",
        NULL,
        false
    }
};

static const int ACTION_COUNT = (int)(sizeof(ACTIONS) / sizeof(ACTIONS[0]));
static int     selected    = 0;
static int     scroll_off  = 0;
static int     out_scroll  = 0;
static int     last_loaded = -1;
static LineBuf out_buf;

static void load_preview(int idx, bool force) {
    if (!force && idx == last_loaded) return;
    last_loaded = idx;
    out_scroll = 0;
    if (idx < 0 || idx >= ACTION_COUNT) return;
    if (ACTIONS[idx].preview_cmd) {
        linebuf_capture_cmd(&out_buf, ACTIONS[idx].preview_cmd, 500);
    }
}

void view_packages_init(void) {
    linebuf_init(&out_buf);
    last_loaded = -1;
}

void view_packages_free(void) {
    linebuf_free(&out_buf);
}

void view_packages_draw(WINDOW *win, AppState *app) {
    (void)app;
    load_preview(selected, false);

    int h, w;
    getmaxyx(win, h, w);
    int left_w = (w * 42) / 100;
    if (left_w < 28) left_w = w / 2;
    int right_w = w - left_w;

    WINDOW *lw = derwin(win, h, left_w, 0, 0);
    WINDOW *rw = derwin(win, h, right_w, 0, left_w);

    ui_draw_box_title(lw, "Packages & Upgrades (Enter:Run  r:Refresh)", true);

    int list_h = h - 3;
    if (list_h < 1) list_h = 1;
    if (selected < scroll_off) scroll_off = selected;
    if (selected >= scroll_off + list_h) scroll_off = selected - list_h + 1;

    for (int i = 0; i < list_h && (scroll_off + i) < ACTION_COUNT; i++) {
        int idx = scroll_off + i;
        if (idx == selected) {
            wattron(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
            mvwhline(lw, 1 + i, 1, ' ', left_w - 2);
            mvwprintw(lw, 1 + i, 2, "> %-*.*s", left_w - 5, left_w - 5, ACTIONS[idx].label);
            wattroff(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
        } else {
            mvwprintw(lw, 1 + i, 2, "  %-*.*s", left_w - 5, left_w - 5, ACTIONS[idx].label);
        }
    }
    wattron(lw, COLOR_PAIR(CP_DIM));
    mvwprintw(lw, h - 2, 2, "%.*s", left_w - 4, ACTIONS[selected].desc);
    wattroff(lw, COLOR_PAIR(CP_DIM));

    ui_draw_box_title(rw, "Package / Upgrade Output (J/K:Scroll  Space:Full  m:Man)", false);
    ui_draw_linebuf(rw, &out_buf, out_scroll, 1, 1, h - 2, right_w - 2, NULL);

    delwin(lw);
    delwin(rw);
}

void view_packages_input(int ch, AppState *app) {
    if (ch == 27) {
        out_scroll = 0;
        ui_set_status(app, "Reset package output scroll");
    } else if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
        if (selected > 0) selected--;
    } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
        if (selected + 1 < ACTION_COUNT) selected++;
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
        load_preview(selected, true);
        ui_set_status(app, "Refreshed package/upgrade view");
    } else if (ch == ' ') {
        ui_show_viewer_modal(ACTIONS[selected].label, &out_buf);
    } else if (ch == 'm' || ch == 'M') {
        ui_open_manpage("8", "sectools-upgrade");
    } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
        const PkgAction *a = &ACTIONS[selected];
        if (!a->run_cmd) {
            ui_show_viewer_modal(a->label, &out_buf);
            return;
        }
        if (strcmp(a->run_cmd, "__PROMPT_LAYER__") == 0) {
            char layer[128] = "lynis trivy";
            if (ui_prompt_input("Upgrade Specific Layer(s)",
                                "Layers (apk lynis trivy aide chkrootkit rkhunter clamav git go python ruby metasploit nuclei man):",
                                layer, sizeof(layer)) && layer[0]) {
                char cmd[256];
                snprintf(cmd, sizeof(cmd), "sectools-upgrade %s", layer);
                ui_run_external(cmd, true);
                load_preview(selected, true);
            }
            return;
        }
        if (strcmp(a->run_cmd, "__PROMPT_SEARCH__") == 0) {
            char term[96] = {0};
            if (ui_prompt_input("Search Alpine apk", "Package keyword:", term, sizeof(term)) && term[0]) {
                char qterm[192], cmd[320];
                ui_shell_quote(term, qterm, sizeof(qterm));
                snprintf(cmd, sizeof(cmd), "apk search -v %s 2>&1", qterm);
                linebuf_capture_cmd(&out_buf, cmd, 500);
                out_scroll = 0;
                ui_set_status(app, "apk search '%s': %zu results", term, out_buf.count);
            }
            return;
        }
        if (strcmp(a->run_cmd, "__PROMPT_INSTALL__") == 0) {
            char pkg[96] = {0};
            if (ui_prompt_input("Install Alpine Package", "Package name (e.g. qman qman-doc):", pkg, sizeof(pkg)) && pkg[0]) {
                char msg[160];
                snprintf(msg, sizeof(msg), "Install '%s' via sudo apk add & rebuild mandb?", pkg);
                if (ui_prompt_confirm("Confirm Install", msg)) {
                    char cmd[256];
                    snprintf(cmd, sizeof(cmd), "sudo apk add %s && sudo mandb -q", pkg);
                    ui_run_external(cmd, true);
                    ui_set_status(app, "Installed package(s): %s", pkg);
                }
            }
            return;
        }

        if (a->confirm) {
            char msg[160];
            snprintf(msg, sizeof(msg), "Run '%s'?", a->run_cmd);
            if (!ui_prompt_confirm("Confirm Upgrade Action", msg)) return;
        }
        ui_run_external(a->run_cmd, true);
        load_preview(selected, true);
        ui_set_status(app, "Completed: %s", a->label);
    }
}
