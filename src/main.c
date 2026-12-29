#include "desktop.h"

#include <locale.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t g_return_to_tui = 0;

static void handle_sigusr1(int sig) {
    (void)sig;
    g_return_to_tui = 1;
}

static void get_last_tab_path(char *buf, size_t sz) {
    snprintf(buf, sz, "/tmp/os-desktop-%lu.last-tab", (unsigned long)getuid());
}

static void save_last_tab(TabId tab) {
    char path[128];
    get_last_tab_path(path, sizeof(path));
    FILE *fp = fopen(path, "w");
    if (fp) {
        fprintf(fp, "%d\n", (int)tab + 1);
        fclose(fp);
    }
}

static TabId load_last_tab(void) {
    char path[128];
    get_last_tab_path(path, sizeof(path));
    FILE *fp = fopen(path, "r");
    if (!fp) return TAB_OVERVIEW;
    int t = 1;
    if (fscanf(fp, "%d", &t) != 1) t = 1;
    fclose(fp);
    if (t >= 1 && t <= TAB_COUNT) return (TabId)(t - 1);
    return TAB_OVERVIEW;
}

static const char *TAB_LABELS[TAB_COUNT] = {
    "1:Overview",
    "2:Files",
    "3:SecTools",
    "4:ManPages",
    "5:Services",
    "6:Packages",
    "7:System",
    "8:Terminal",
    "9:Help"
};

static int tab_strip_start_idx(const AppState *app, int max_tab_x) {
    int start = 0;
    while (start < (int)app->active_tab) {
        int x = 1;
        bool active_fits = false;
        for (int i = start; i < TAB_COUNT; i++) {
            int l = (int)strlen(TAB_LABELS[i]) + 2;
            if (x + l >= max_tab_x) break;
            if (i == (int)app->active_tab) {
                active_fits = true;
                break;
            }
            x += l + 1;
        }
        if (active_fits) break;
        start++;
    }
    return start;
}

static void draw_topbar(WINDOW *win, const AppState *app) {
    int cols = app->cols;
    werase(win);
    wbkgd(win, COLOR_PAIR(CP_TOPBAR));

    /* Line 0: OS Desktop Title + Live Telemetry + Clock */
    wattron(win, COLOR_PAIR(CP_TOPBAR) | A_BOLD);
    mvwprintw(win, 0, 1, "%s", APP_NAME);
    wattroff(win, A_BOLD);
    wprintw(win, " | %s (%s)", app->sys.os_name, app->sys.arch);

    char tbuf[32];
    time_t now = time(NULL);
    struct tm *tmv = localtime(&now);
    strftime(tbuf, sizeof(tbuf), "%H:%M:%S", tmv);

    unsigned long mem_used_mb = 0, mem_tot_mb = 0;
    if (app->sys.mem_total_kb > 0) {
        mem_tot_mb  = app->sys.mem_total_kb / 1024;
        mem_used_mb = (app->sys.mem_total_kb > app->sys.mem_avail_kb)
                          ? (app->sys.mem_total_kb - app->sys.mem_avail_kb) / 1024
                          : 0;
    }

    char right[160];
    snprintf(right, sizeof(right),
             "Load:%.2f | Mem:%lu/%luM | Scan:%s | Git:%s | %s ",
             app->sys.load1, mem_used_mb, mem_tot_mb,
             app->sys.scanner_running ? "UP" : "OFF",
             app->sys.gitea_running ? "UP" : "OFF",
             tbuf);
    int rlen = (int)strlen(right);
    if (cols - rlen > 30) {
        mvwprintw(win, 0, cols - rlen, "%s", right);
    } else if (cols > 12) {
        mvwprintw(win, 0, cols - 10, " %s ", tbuf);
    }

    /* Line 1: Workspace Tab Strip + prominent [ Choose App ] button */
    mvwhline(win, 1, 0, ' ', cols);
    int x = 1;
    const char *choose_btn = " [ Choose App ] ";
    int btn_len = (int)strlen(choose_btn);
    int max_tab_x = cols - btn_len - 2;
    int start_idx = tab_strip_start_idx(app, max_tab_x);

    for (int i = start_idx; i < TAB_COUNT; i++) {
        int l = (int)strlen(TAB_LABELS[i]) + 2;
        if (x + l >= max_tab_x) break;
        if (i == (int)app->active_tab) {
            wattron(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
            mvwprintw(win, 1, x, " %s ", TAB_LABELS[i]);
            wattroff(win, COLOR_PAIR(CP_TAB_ACT) | A_BOLD);
        } else {
            wattron(win, COLOR_PAIR(CP_TAB_INACT));
            mvwprintw(win, 1, x, " %s ", TAB_LABELS[i]);
            wattroff(win, COLOR_PAIR(CP_TAB_INACT));
        }
        x += l + 1;
    }
    if (cols > btn_len + 4) {
        wattron(win, COLOR_PAIR(CP_HOTKEY) | A_BOLD | A_REVERSE);
        mvwprintw(win, 1, cols - btn_len - 1, "%s", choose_btn);
        wattroff(win, COLOR_PAIR(CP_HOTKEY) | A_BOLD | A_REVERSE);
    }
    wattroff(win, COLOR_PAIR(CP_TOPBAR));
}

static void draw_bottombar(WINDOW *win, const AppState *app) {
    int cols = app->cols;
    werase(win);

    /* Line 0: status message */
    wattron(win, COLOR_PAIR(CP_STATUS));
    mvwhline(win, 0, 0, ' ', cols);
    mvwprintw(win, 0, 1, "%.*s", cols - 2,
              app->status_msg[0] ? app->status_msg : "Ready");
    wattroff(win, COLOR_PAIR(CP_STATUS));

    /* Line 1: global hotkeys */
    wattron(win, COLOR_PAIR(CP_TOPBAR));
    mvwhline(win, 1, 0, ' ', cols);
    const char *keys =
        " 1-9/Alt+1-9:Tabs  F9/Ctrl+A:ChooseApp  Ctrl+B:Bash  8:Terminal  9/?:Help  Ctrl+Q:Quit ";
    mvwprintw(win, 1, 0, "%.*s", cols, keys);
    wattroff(win, COLOR_PAIR(CP_TOPBAR));
}

static void handle_command_palette(AppState *app) {
    char cmd[256] = {0};
    if (!ui_prompt_input("Command Palette",
                         "Run shell command, ':man <topic>', ':help', or 'tab <1-9>':",
                         cmd, sizeof(cmd))) {
        return;
    }
    if (cmd[0] == '\0') return;

    if (strncmp(cmd, "man ", 4) == 0 || strncmp(cmd, ":man ", 5) == 0) {
        const char *topic = (cmd[0] == ':') ? cmd + 5 : cmd + 4;
        while (*topic == ' ') topic++;
        ui_open_manpage(NULL, topic);
        ui_set_status(app, "Viewed man page: %s", topic);
        return;
    }
    if (strncmp(cmd, "tab ", 4) == 0) {
        int t = atoi(cmd + 4);
        if (t >= 1 && t <= TAB_COUNT) {
            app->active_tab = (TabId)(t - 1);
            ui_set_status(app, "Switched to %s", TAB_LABELS[app->active_tab]);
        }
        return;
    }
    if (strcmp(cmd, "help") == 0 || strcmp(cmd, ":help") == 0) {
        app->active_tab = TAB_HELP;
        ui_set_status(app, "Workspace: %s", TAB_LABELS[app->active_tab]);
        return;
    }
    if (strcmp(cmd, "quit") == 0 || strcmp(cmd, "exit") == 0) {
        app->running = false;
        return;
    }
    if (strcmp(cmd, "bash") == 0 || strcmp(cmd, ":bash") == 0 || strcmp(cmd, "shell") == 0) {
        ui_drop_to_bash(app);
        return;
    }
    if (strncmp(cmd, "scheme ", 7) == 0 || strncmp(cmd, ":scheme ", 8) == 0) {
        const char *sc = (cmd[0] == ':') ? cmd + 8 : cmd + 7;
        while (*sc == ' ') sc++;
        if (view_terminal_set_scheme(sc)) {
            ui_set_status(app, "PTY color scheme: %s", view_terminal_scheme_name());
        } else {
            ui_set_status(app, "Unknown scheme '%s' (use: default, dracula, gruvbox, solarized, nord, cyber)", sc);
        }
        return;
    }
    if (strcmp(cmd, "scheme") == 0 || strcmp(cmd, ":scheme") == 0) {
        view_terminal_cycle_scheme();
        ui_set_status(app, "PTY color scheme: %s", view_terminal_scheme_name());
        return;
    }

    ui_run_external(cmd, true);
    ui_set_status(app, "Executed: %s", cmd);
}

static void handle_mouse_click(AppState *app, MEVENT *ev) {
    if (ev->y == 2 && app->active_tab == TAB_FILES && ev->x >= 1 && ev->x < 20) {
        view_files_input('o', app);
        return;
    }
    if (ev->y == 1) {
        const char *choose_btn = " [ Choose App ] ";
        int btn_len = (int)strlen(choose_btn);
        int btn_x = app->cols - btn_len - 1;
        if (ev->x >= btn_x && ev->x < btn_x + btn_len) {
            ui_show_app_chooser(app, NULL);
            return;
        }
        int max_tab_x = app->cols - btn_len - 2;
        int start_idx = tab_strip_start_idx(app, max_tab_x);
        int x = 1;
        for (int i = start_idx; i < TAB_COUNT; i++) {
            int l = (int)strlen(TAB_LABELS[i]) + 2;
            if (x + l >= max_tab_x) break;
            if (ev->x >= x && ev->x < x + l) {
                app->active_tab = (TabId)i;
                ui_set_status(app, "Workspace: %s", TAB_LABELS[i]);
                return;
            }
            x += l + 1;
        }
    }
}

static void print_cli_help(const char *prog) {
    printf("Usage: %s [--resume | --no-pty-exit-return | --scheme <name> | --version | --help | --files | --man | --term | --guide | --tab <1-9>]\n\n", prog);
    printf("%s %s - Full-OS ncursesw/panelw Desktop Environment for Alpine Linux\n",
           APP_NAME, APP_VERSION);
    printf("Options:\n");
    printf("  --resume              Restore the last active workspace tab\n");
    printf("  --no-pty-exit-return  Stay on Terminal [EXITED] when Tab 8 PTY bash exits\n");
    printf("  --scheme <name>       PTY color scheme (default|dracula|gruvbox|solarized|nord|cyber)\n");
    printf("  --guide, --help-view  Start in 9:Help interactive user guide\n");
    printf("  Ctrl+B                Suspend TUI and drop to bash (type 'tui' or 'exit' to return)\n\n");
    printf("Workspaces:\n");
    printf("  1  Overview & App Launcher\n");
    printf("  2  File Manager & Previewer\n");
    printf("  3  Kali/Parrot Security Tools Launcher\n");
    printf("  4  Interactive man-db Browser\n");
    printf("  5  Services, Defense Daemons & Logs\n");
    printf("  6  Alpine apk & sectools-upgrade Manager\n");
    printf("  7  System & Process Monitor\n");
    printf("  8  Built-in PTY Terminal Application\n");
    printf("  9  Interactive Help & User Guide\n");
}

int main(int argc, char **argv) {
    TabId start_tab = TAB_OVERVIEW;
    bool explicit_tab = false;
    bool resume_tab = false;
    bool pty_exit_returns = true;
    const char *stay_env = getenv("OS_DESKTOP_PTY_EXIT_STAY");
    if (stay_env && strcmp(stay_env, "1") == 0) {
        pty_exit_returns = false;
    }
    const char *scheme_env = getenv("PTY_SCHEME");
    if (!scheme_env || !*scheme_env) scheme_env = getenv("OS_DESKTOP_PTY_SCHEME");
    if (scheme_env && *scheme_env) {
        view_terminal_set_scheme(scheme_env);
    }

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-v") == 0) {
            printf("%s %s (ncursesw/panelw)\n", APP_NAME, APP_VERSION);
            return 0;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_cli_help(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--resume") == 0) {
            resume_tab = true;
        } else if (strcmp(argv[i], "--no-pty-exit-return") == 0) {
            pty_exit_returns = false;
        } else if (strcmp(argv[i], "--scheme") == 0 && i + 1 < argc) {
            view_terminal_set_scheme(argv[++i]);
        } else if (strcmp(argv[i], "--files") == 0) {
            start_tab = TAB_FILES;
            explicit_tab = true;
        } else if (strcmp(argv[i], "--man") == 0) {
            start_tab = TAB_MANPAGES;
            explicit_tab = true;
        } else if (strcmp(argv[i], "--term") == 0 || strcmp(argv[i], "--terminal") == 0) {
            start_tab = TAB_TERMINAL;
            explicit_tab = true;
        } else if (strcmp(argv[i], "--guide") == 0 || strcmp(argv[i], "--help-view") == 0) {
            start_tab = TAB_HELP;
            explicit_tab = true;
        } else if (strcmp(argv[i], "--tab") == 0 && i + 1 < argc) {
            int t = atoi(argv[++i]);
            if (t >= 1 && t <= TAB_COUNT) {
                start_tab = (TabId)(t - 1);
                explicit_tab = true;
            }
        }
    }
    if (resume_tab && !explicit_tab) {
        start_tab = load_last_tab();
    }

    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        fprintf(stderr, "%s requires an interactive terminal (TTY).\n", argv[0]);
        return 1;
    }

    /* Prevent nested login shells / embedded PTY terminal from re-launching os-desktop */
    setenv("OS_DESKTOP_ACTIVE", "1", 1);
    char pidbuf[32];
    snprintf(pidbuf, sizeof(pidbuf), "%ld", (long)getpid());
    setenv("OS_DESKTOP_PID", pidbuf, 1);

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigusr1;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGUSR1, &sa, NULL);

    setlocale(LC_ALL, "");

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    ui_init_keys();
    curs_set(0);
    ui_set_timeout_ms(500);
    mousemask(BUTTON1_CLICKED | BUTTON1_PRESSED, NULL);
    ui_init_colors();

    AppState app;
    memset(&app, 0, sizeof(app));
    app.active_tab = start_tab;
    app.last_non_term_tab = (start_tab == TAB_TERMINAL) ? TAB_OVERVIEW : start_tab;
    app.pty_exit_returns_to_tui = pty_exit_returns;
    app.running    = true;
    getmaxyx(stdscr, app.rows, app.cols);
    sysinfo_init(&app.sys);
    ui_set_status(&app, "Welcome to %s v%s — Press 9 or ? for guide, 1-9 to switch workspaces",
                  APP_NAME, APP_VERSION);

    view_overview_init();
    view_files_init();
    view_sectools_init();
    view_manpages_init();
    view_services_init();
    view_packages_init();
    view_system_init();
    view_terminal_init();
    view_help_init();

    WINDOW *top_win  = newwin(2, app.cols, 0, 0);
    WINDOW *main_win = newwin(app.rows - 4, app.cols, 2, 0);
    WINDOW *bot_win  = newwin(2, app.cols, app.rows - 2, 0);
    PANEL  *p_top    = new_panel(top_win);
    PANEL  *p_main   = new_panel(main_win);
    PANEL  *p_bot    = new_panel(bot_win);

    while (app.running) {
        if (g_return_to_tui) {
            g_return_to_tui = 0;
            app.active_tab = (app.last_non_term_tab != TAB_TERMINAL && app.last_non_term_tab < TAB_COUNT)
                                 ? app.last_non_term_tab
                                 : TAB_OVERVIEW;
            clearok(curscr, TRUE);
            ui_set_status(&app, "Returned to TUI from bash");
        }
        if (app.active_tab != TAB_TERMINAL) {
            app.last_non_term_tab = app.active_tab;
        }

        int r, c;
        getmaxyx(stdscr, r, c);
        if (r != app.rows || c != app.cols) {
            app.rows = r;
            app.cols = c;
            if (r >= 8 && c >= 30) {
                wresize(top_win, 2, c);
                mvwin(top_win, 0, 0);
                wresize(main_win, r - 4, c);
                mvwin(main_win, 2, 0);
                wresize(bot_win, 2, c);
                mvwin(bot_win, r - 2, 0);
                replace_panel(p_top, top_win);
                replace_panel(p_main, main_win);
                replace_panel(p_bot, bot_win);
            }
            clearok(curscr, TRUE);
        }

        sysinfo_refresh(&app.sys, false);
        ui_set_timeout_ms(app.active_tab == TAB_TERMINAL ? 40 : 500);

        if (app.rows < 10 || app.cols < 40) {
            werase(stdscr);
            mvprintw(0, 0, "Terminal too small (%dx%d). Need >= 40x10.", app.cols, app.rows);
            refresh();
        } else {
            draw_topbar(top_win, &app);
            werase(main_win);
            switch (app.active_tab) {
                case TAB_OVERVIEW: view_overview_draw(main_win, &app); break;
                case TAB_FILES:    view_files_draw(main_win, &app);    break;
                case TAB_SECTOOLS: view_sectools_draw(main_win, &app); break;
                case TAB_MANPAGES: view_manpages_draw(main_win, &app); break;
                case TAB_SERVICES: view_services_draw(main_win, &app); break;
                case TAB_PACKAGES: view_packages_draw(main_win, &app); break;
                case TAB_SYSTEM:   view_system_draw(main_win, &app);   break;
                case TAB_TERMINAL: view_terminal_draw(main_win, &app); break;
                case TAB_HELP:     view_help_draw(main_win, &app);     break;
                default: break;
            }
            if (app.active_tab == TAB_TERMINAL && app.pty_exit_returns_to_tui &&
                view_terminal_consume_exited()) {
                app.active_tab = (app.last_non_term_tab != TAB_TERMINAL && app.last_non_term_tab < TAB_COUNT)
                                     ? app.last_non_term_tab
                                     : TAB_OVERVIEW;
                clearok(curscr, TRUE);
                ui_set_status(&app, "PTY bash exited — returned to %s", TAB_LABELS[app.active_tab]);
                continue;
            }
            draw_bottombar(bot_win, &app);
            update_panels();
            doupdate();
        }

        int ch = ui_read_key(stdscr);
        if (ch == ERR) continue;
        if (ch == KEY_RESIZE) continue;

        if (ch == KEY_MOUSE) {
            MEVENT ev;
            if (getmouse(&ev) == OK) {
                handle_mouse_click(&app, &ev);
            }
            continue;
        }

        /* Non-conflicting desktop shortcuts that ALWAYS work even in Live PTY Terminal */
        if (ch == KEY_F(10) || ch == ALT_KEY('q') || ch == ALT_KEY('x')) {
            app.running = false;
            continue;
        } else if (ch == ALT_KEY('h')) {
            ui_show_help_modal();
            continue;
        } else if (ch == KEY_F(9) || ch == ALT_KEY('a')) {
            ui_show_app_chooser(&app, NULL);
            continue;
        } else if (ch == K_CTRL_RIGHT || ch == K_ALT_RIGHT ||
                   ch == K_CTRL_PGDN || ch == K_ALT_PGDN) {
            app.active_tab = (TabId)((app.active_tab + 1) % TAB_COUNT);
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == K_CTRL_LEFT || ch == K_ALT_LEFT ||
                   ch == K_CTRL_PGUP || ch == K_ALT_PGUP) {
            app.active_tab = (TabId)((app.active_tab + TAB_COUNT - 1) % TAB_COUNT);
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch >= ALT_KEY('1') && ch <= ALT_KEY('9')) {
            app.active_tab = (TabId)(ch - ALT_KEY('1'));
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch >= KEY_F(1) && ch <= KEY_F(8)) {
            app.active_tab = (TabId)(ch - KEY_F(1));
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == ALT_KEY('o')) {
            app.active_tab = TAB_OVERVIEW;
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == ALT_KEY('f')) {
            app.active_tab = TAB_FILES;
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == ALT_KEY('t')) {
            app.active_tab = TAB_SECTOOLS;
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == ALT_KEY('m')) {
            app.active_tab = TAB_MANPAGES;
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == ALT_KEY('s')) {
            app.active_tab = TAB_SERVICES;
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == ALT_KEY('p')) {
            app.active_tab = TAB_PACKAGES;
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == ALT_KEY('y')) {
            app.active_tab = TAB_SYSTEM;
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == ALT_KEY('b')) {
            app.active_tab = TAB_TERMINAL;
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        }

        /* When typing inside the live PTY Terminal, forward all normal/Ctrl/Tab/Arrow keys to bash */
        if (app.active_tab == TAB_TERMINAL && view_terminal_is_typing()) {
            view_terminal_input(ch, &app);
            continue;
        }

        /* Global shortcuts for all non-typing workspaces */
        if (ch == 'q' || ch == 'Q' || ch == CTRL_KEY('q') || ch == CTRL_KEY('x')) {
            app.running = false;
            continue;
        } else if (ch == '?' || ch == CTRL_KEY('g')) {
            ui_show_help_modal();
            continue;
        } else if (ch == 'A' || ch == CTRL_KEY('a')) {
            ui_show_app_chooser(&app, NULL);
            continue;
        } else if (ch == ':' || ch == CTRL_KEY('k')) {
            handle_command_palette(&app);
            continue;
        } else if (ch == '!' || ch == CTRL_KEY('t')) {
            app.active_tab = TAB_TERMINAL;
            ui_set_status(&app, "Workspace: %s (Built-in PTY Terminal)", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == CTRL_KEY('l')) {
            clearok(curscr, TRUE);
            ui_set_status(&app, "Screen redrawn");
            continue;
        } else if (ch == '\t') {
            app.active_tab = (TabId)((app.active_tab + 1) % TAB_COUNT);
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == KEY_BTAB) {
            app.active_tab = (TabId)((app.active_tab + TAB_COUNT - 1) % TAB_COUNT);
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch >= '1' && ch <= '9') {
            app.active_tab = (TabId)(ch - '1');
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == CTRL_KEY('e')) {
            app.active_tab = TAB_FILES;
            ui_set_status(&app, "Workspace: %s", TAB_LABELS[app.active_tab]);
            continue;
        } else if (ch == CTRL_KEY('b')) {
            ui_drop_to_bash(&app);
            continue;
        }

        /* Route remaining input to active workspace */
        switch (app.active_tab) {
            case TAB_OVERVIEW: view_overview_input(ch, &app); break;
            case TAB_FILES:    view_files_input(ch, &app);    break;
            case TAB_SECTOOLS: view_sectools_input(ch, &app); break;
            case TAB_MANPAGES: view_manpages_input(ch, &app); break;
            case TAB_SERVICES: view_services_input(ch, &app); break;
            case TAB_PACKAGES: view_packages_input(ch, &app); break;
            case TAB_SYSTEM:   view_system_input(ch, &app);   break;
            case TAB_TERMINAL: view_terminal_input(ch, &app); break;
            case TAB_HELP:     view_help_input(ch, &app);     break;
            default: break;
        }
    }

    del_panel(p_bot);
    del_panel(p_main);
    del_panel(p_top);
    delwin(bot_win);
    delwin(main_win);
    delwin(top_win);

    view_files_free();
    view_sectools_free();
    view_manpages_free();
    view_services_free();
    view_packages_free();
    view_system_free();
    view_terminal_free();
    view_help_free();

    endwin();
    save_last_tab(app.active_tab);
    printf("Exited %s. Type 'tui' (or press Alt+T) in bash to return.\n", APP_NAME);
    return 0;
}
