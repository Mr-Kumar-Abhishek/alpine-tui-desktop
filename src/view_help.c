#include "desktop.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *title;
    const char *summary;
    const char *const *lines;
    size_t line_count;
} HelpTopic;

static const char *const TOPIC_QUICKSTART[] = {
    "ALPINE OS DESKTOP (" APP_VERSION ") - Quick Start & Screen Layout",
    "================================================================",
    "",
    "SCREEN LAYOUT:",
    "  Row 0 (Top Bar)     OS name, architecture, 1m load, RAM usage,",
    "                      file-watch-scanner & gitea status, and clock.",
    "  Row 1 (Tab Strip)   Workspaces 1:Overview .. 9:Help + [ Choose App ].",
    "                      Click any tab or press 1..9 / Alt+1..9.",
    "  Center Workspace    Active workspace (single or two-pane ncurses view).",
    "  Bottom-1 (Status)   Context feedback, active filters, and confirmations.",
    "  Bottom-0 (Hotkeys)  Always-visible global keyboard shortcut strip.",
    "",
    "FIRST-TIME WORKFLOW:",
    "  1. Explore 1:Overview for live telemetry and quick-launch apps.",
    "  2. Press 2 (or Alt+2) for 2:Files to browse, preview, edit, or scan.",
    "  3. Press 3 for 3:SecTools or 4 for 4:ManPages offline docs.",
    "  4. Press 8 (or !) for 8:Terminal (live persistent bash PTY).",
    "  5. Press 9 (or Alt+9) anytime for this interactive guide, or ?",
    "     for the quick-reference modal.",
    "",
    "HOW TO USE THIS HELP WORKSPACE:",
    "  Up / Down (j / k)   Select a topic in the left pane.",
    "  J / K / PgDn / PgUp Scroll this guide pane.",
    "  / or Ctrl+F         Filter topics by keyword (Esc clears filter).",
    "  Space / Enter       Open current topic in full-screen viewer.",
    "  a                   Open full combined reference modal (? / Alt+H).",
    "  m                   Open os-desktop(1) manual page."
};

static const char *const TOPIC_NAVIGATION[] = {
    "Global Navigation, Mouse & Keyboard Shortcuts",
    "=============================================",
    "",
    "SWITCHING WORKSPACES:",
    "  1 .. 9 / Alt+1 .. Alt+9   Jump directly to workspace 1..9",
    "  F1 .. F8                  Jump directly to workspace 1..8",
    "  Tab / Shift+Tab           Cycle next / previous workspace",
    "  Ctrl+Left / Ctrl+Right    Cycle previous / next workspace",
    "  Alt+Left  / Alt+Right     Cycle previous / next workspace",
    "  Ctrl+PgUp / Ctrl+PgDn     Cycle previous / next workspace",
    "  Alt+O / Alt+F / Alt+T     Overview / Files / SecTools",
    "  Alt+M / Alt+S / Alt+P     ManPages / Services / Packages",
    "  Alt+Y / Alt+B / Alt+H     System / Terminal / Help Modal",
    "  Mouse Click               Click any tab or [ Choose App ] button",
    "",
    "SCROLLING & LISTS (ALL WORKSPACES & MODALS):",
    "  Up / Down  or  k / j      Move selection up / down",
    "  Ctrl+P     /   Ctrl+N     Move selection up / down",
    "  g / Home   and G / End    Jump to top / bottom",
    "  PgDn / J / Ctrl+D         Scroll down half-page (or preview pane)",
    "  PgUp / K / Ctrl+U         Scroll up half-page (or preview pane)",
    "  Alt+Down / Alt+Up         Scroll right-hand preview/output pane",
    "",
    "GLOBAL ACTIONS:",
    "  F9 / Ctrl+A / Alt+A / A   Open [ Choose App ] launcher dialog",
    "  :  / Ctrl+K               Open Command Palette",
    "  !  / Ctrl+T               Switch to 8:Terminal (Live PTY)",
    "  Ctrl+B                    Suspend TUI and drop to interactive bash",
    "  ?  / Ctrl+G / Alt+H       Open quick-reference Help modal",
    "  Ctrl+L                    Force full ncurses screen redraw",
    "  q  / Ctrl+Q / Alt+Q / F10 Quit Alpine OS Desktop (saves active tab)"
};

static const char *const TOPIC_OVERVIEW[] = {
    "1:Overview Workspace - Dashboard & Quick Launcher",
    "=================================================",
    "",
    "PURPOSE:",
    "  Provides live host telemetry (OS, kernel/arch, uptime, load averages,",
    "  memory, disk, security daemon status) alongside a curated quick-launch",
    "  list of TUI/CLI engineering & security applications.",
    "",
    "CONTROLS:",
    "  Up / Down (j / k)         Select an application in the launcher",
    "  Enter                     Launch selected application in full terminal",
    "  c / C                     Open [ Choose App ] dialog",
    "  m / M                     View manual page for selected application",
    "  r / Ctrl+R                Force immediate telemetry refresh",
    "  PgUp / PgDn / Home / End  Jump through the application list"
};

static const char *const TOPIC_FILES[] = {
    "2:Files Workspace - Two-Pane File Manager & Previewer",
    "=====================================================",
    "",
    "NAVIGATION:",
    "  Up / Down (j / k)         Select file or directory",
    "  Enter / l / Right         Open directory, preview, or run",
    "  Backspace / h / Left      Go to parent directory",
    "  .                         Toggle hidden dotfiles (.*)",
    "  ~                         Jump to home directory ($HOME)",
    "  b                         Quick-jump bookmarks menu",
    "  / or Ctrl+F               Filter current directory by filename",
    "  Esc                       Clear active filename filter",
    "  r / Ctrl+R                Reload directory listing",
    "",
    "FILE OPERATIONS & CLIPBOARD:",
    "  n                         Create new empty file",
    "  M                         Create new directory (mkdir)",
    "  R                         Rename selected file or directory",
    "  d / Delete                Delete selected entry (with confirmation)",
    "  c / x / p                 Copy / Cut / Paste to current directory",
    "  i                         Show file permissions, size & timestamps",
    "",
    "VIEWING, EDITING, SCANNING & SHELL:",
    "  J / K / PgDn / PgUp       Scroll right-hand file preview pane",
    "  Space                     Open full-screen preview modal",
    "  v                         Edit selected file in vi",
    "  o / O                     Open selected file via [ Choose App ]",
    "  s                         Scan selected file with ClamAV / rootkit",
    "  t                         Open 8:Terminal cd'd into current directory",
    "  T                         Drop to external shell in current directory"
};

static const char *const TOPIC_SECTOOLS[] = {
    "3:SecTools Workspace - Kali/Parrot CLI Toolkit Launcher",
    "=======================================================",
    "",
    "PURPOSE:",
    "  Categorized browser for installed security tools across Reconnaissance,",
    "  Web/API, Exploitation, Passwords, Sniffing/Tunneling, RE/Forensics,",
    "  and Defense/Auditing.",
    "",
    "CONTROLS:",
    "  Left / Right (h / l)      Switch security tool category",
    "  Up / Down (j / k)         Select tool in the active category",
    "  / or Ctrl+F               Filter tools by name or description",
    "  Esc                       Clear active filter",
    "  Enter                     Run tool help / interactive launch",
    "  m / M                     Open selected tool's man page",
    "  o / O                     Open sectools(7) master overview man page",
    "  r / R                     Refresh tool installation status"
};

static const char *const TOPIC_MANPAGES[] = {
    "4:ManPages Workspace - Interactive man-db Browser",
    "=================================================",
    "",
    "PURPOSE:",
    "  Search and read system, -doc, and 97+ custom OS man pages offline.",
    "",
    "CONTROLS:",
    "  Left / Right (h / l)      Cycle section filter:",
    "                            All -> Custom/Local -> 1 -> 5 -> 7 -> 8",
    "  Up / Down (j / k)         Select man page (auto-renders preview)",
    "  J / K / PgDn / PgUp       Scroll rendered preview in right pane",
    "  Enter                     Open full-screen searchable man viewer",
    "  / or Ctrl+F               Filter man pages by name or summary",
    "  Esc                       Clear active search filter",
    "  u                         Rebuild man-db index (mandb)",
    "  r / Ctrl+R                Reload man page index"
};

static const char *const TOPIC_SERVICES[] = {
    "5:Services Workspace - Defense Daemons & Security Scans",
    "=======================================================",
    "",
    "PURPOSE:",
    "  Inspect and control file-watch-scanner, local offline Gitea forge,",
    "  /var/quarantine, Lynis audits, FreshClam, rkhunter, and chkrootkit.",
    "",
    "CONTROLS:",
    "  Up / Down (j / k)         Select service or security action",
    "  Enter                     Execute selected service/scan action",
    "  J / K / PgDn / PgUp       Scroll command output / log preview",
    "  Space                     Open output/log in full-screen modal",
    "  m / M                     View man page (e.g. file-watch-scanner(8))",
    "  r / R / Ctrl+R            Refresh service status & output"
};

static const char *const TOPIC_PACKAGES[] = {
    "6:Packages Workspace - Alpine apk & sectools-upgrade",
    "====================================================",
    "",
    "PURPOSE:",
    "  Unified management for Alpine Linux apk packages, Go/Python/Ruby/Git",
    "  tools via sectools-upgrade, and the 90-sectools-upgrade commit hook.",
    "",
    "CONTROLS:",
    "  Up / Down (j / k)         Select package / upgrade action",
    "  Enter                     Run action (search, install, update, hook)",
    "  J / K / PgDn / PgUp       Scroll output pane",
    "  Space                     Open full-screen output viewer",
    "  m / M                     View apk(8) / sectools-upgrade(8) man page",
    "  r / R / Ctrl+R            Refresh package summary"
};

static const char *const TOPIC_SYSTEM[] = {
    "7:System Workspace - Live Host Telemetry & Processes",
    "====================================================",
    "",
    "PURPOSE:",
    "  Shows CPU/memory/disk/network telemetry and a live process list.",
    "",
    "CONTROLS:",
    "  Up / Down (j / k)         Select process row",
    "  J / K / PgDn / PgUp       Scroll process list / details",
    "  h                         Launch htop",
    "  t                         Launch btop",
    "  K                         Send SIGTERM/SIGKILL to selected process",
    "  Space                     Open full-screen system report modal",
    "  r / R / Ctrl+R            Refresh telemetry & process table"
};

static const char *const TOPIC_TERMINAL[] = {
    "8:Terminal Workspace - Embedded POSIX PTY Bash",
    "==============================================",
    "",
    "LIVE PTY MODE (DEFAULT WHEN ENTERING TAB 8):",
    "  Runs an interactive Bash shell inside a real POSIX PTY with",
    "  COLORTERM=truecolor, 256/TrueColor SGR, and UTF-8 block rendering",
    "  for chafa, timg, and mpv --vo=tct.",
    "  exit / Ctrl+D             Exit PTY bash and return to previous tab",
    "  tui                       Send SIGUSR1 to return to previous TUI tab",
    "  Ctrl+]                    Toggle Scroll/Command Mode <-> Live PTY",
    "",
    "NON-CONFLICTING DESKTOP KEYS (WORK EVEN IN LIVE PTY):",
    "  Alt+1 .. Alt+9            Switch to any TUI tab (shell stays alive)",
    "  F1 .. F8                  Switch to tabs 1..8",
    "  F9 / Alt+A                Open [ Choose App ] dialog",
    "  Alt+H                     Open quick-reference Help modal",
    "  Alt+Q / Alt+X / F10       Quit Alpine OS Desktop",
    "",
    "SCROLL / COMMAND MODE (PRESS Ctrl+] TO ENTER):",
    "  Up / Down / PgUp / PgDn   Scroll 600-line PTY scrollback buffer",
    "  t / T                     Cycle 6 PTY color schemes:",
    "                            default, dracula, gruvbox, solarized,",
    "                            nord, cyber",
    "  r / R                     Restart bash PTY (or after --no-pty-exit-return)",
    "  c                         Clear terminal screen & scrollback",
    "  f                         Open scrollback buffer in full modal",
    "  i / Enter / Esc           Return to Live PTY typing mode"
};

static const char *const TOPIC_PALETTE_APPS[] = {
    "Command Palette (:) & [ Choose App ] Launcher",
    "=============================================",
    "",
    "COMMAND PALETTE (PRESS : OR Ctrl+K):",
    "  :man <topic>  (or man ..) Open man page in modal viewer",
    "  tab <1-9>                 Jump directly to workspace 1..9",
    "  :help / help              Switch to 9:Help interactive guide",
    "  :bash / bash / shell      Suspend TUI and drop to bash (Ctrl+B)",
    "  :scheme [name]            Set or cycle Tab 8 PTY color scheme",
    "  quit / exit               Exit Alpine OS Desktop",
    "  <any shell command>       Run external command and wait for Enter",
    "",
    "[ CHOOSE APP ] LAUNCHER (F9 / Ctrl+A / Alt+A / A / o in Files):",
    "  Left / Right / Tab        Switch application category",
    "  Up / Down (j / k)         Select application",
    "  / or Ctrl+F               Filter applications by name",
    "  Enter                     Launch app (passes selected file if from 2:Files)",
    "  m                         Open app's manual page",
    "  c                         Run custom command against selected file",
    "  Esc / q                   Close [ Choose App ] dialog"
};

static const char *const TOPIC_BASH_CONFIG[] = {
    "Return to TUI from Bash, CLI Flags & Configuration",
    "==================================================",
    "",
    "THREE SEAMLESS RETURN-TO-TUI CONTEXTS:",
    "  1. Suspended Bash (Ctrl+B or :bash):",
    "     Type 'tui' or 'exit' to resume ncurses on the same workspace.",
    "  2. Inside Tab 8 Embedded PTY:",
    "     Type 'tui' (sends SIGUSR1), or 'exit' / Ctrl+D to auto-return.",
    "  3. Top-level Login Bash (after quitting with q / Ctrl+Q / F10):",
    "     Type 'tui', 'back-tui', press Alt+T, or run 'os-desktop --resume'",
    "     to reopen on the last saved workspace (/tmp/os-desktop-<uid>.last-tab).",
    "",
    "CLI OPTIONS:",
    "  os-desktop --resume             Restore last active workspace tab",
    "  os-desktop --tab <1-9>          Start on specific workspace tab",
    "  os-desktop --files / --man      Start in 2:Files or 4:ManPages",
    "  os-desktop --term               Start in 8:Terminal (Live PTY)",
    "  os-desktop --guide              Start in 9:Help interactive guide",
    "  os-desktop --scheme <name>      Set PTY scheme (dracula, nord, etc.)",
    "  os-desktop --no-pty-exit-return Stay on [EXITED] when Tab 8 bash exits",
    "",
    "SHELL & LOCKOUT GUARDS (~/.config/os-desktop.conf, os-desktop.conf(5)):",
    "  NO_DESKTOP=1 or ~/.no-desktop   Disable login autostart in bash",
    "  OS_DESKTOP_PTY_SCHEME=<name>    Default Tab 8 color scheme",
    "  OS_DESKTOP_PTY_EXIT_STAY=1      Same as --no-pty-exit-return"
};

#define TOPIC_ENTRY(t, s, arr) \
    { (t), (s), (arr), sizeof(arr) / sizeof((arr)[0]) }

static const HelpTopic HELP_TOPICS[] = {
    TOPIC_ENTRY("Quick Start & Overview",  "Layout & first-time workflow",   TOPIC_QUICKSTART),
    TOPIC_ENTRY("Navigation & Shortcuts",  "Tabs, arrows, Alt/Ctrl keys",    TOPIC_NAVIGATION),
    TOPIC_ENTRY("1:Overview Workspace",    "Telemetry & quick launcher",     TOPIC_OVERVIEW),
    TOPIC_ENTRY("2:Files (File Manager)",  "Browse, CRUD, preview, scan",    TOPIC_FILES),
    TOPIC_ENTRY("3:SecTools Workspace",    "Pentest & security categories",  TOPIC_SECTOOLS),
    TOPIC_ENTRY("4:ManPages Browser",      "Offline man-db & search",        TOPIC_MANPAGES),
    TOPIC_ENTRY("5:Services & Defense",    "Scanner, Gitea, AV, rootkits",   TOPIC_SERVICES),
    TOPIC_ENTRY("6:Packages & Upgrades",   "apk & sectools-upgrade",         TOPIC_PACKAGES),
    TOPIC_ENTRY("7:System Monitor",        "Telemetry & process control",    TOPIC_SYSTEM),
    TOPIC_ENTRY("8:Terminal (Live PTY)",   "PTY bash, schemes, scrollback",  TOPIC_TERMINAL),
    TOPIC_ENTRY("Command Palette & Apps",  ": commands & [ Choose App ]",    TOPIC_PALETTE_APPS),
    TOPIC_ENTRY("Bash Return & Config",    "tui, CLI flags, os-desktop.conf", TOPIC_BASH_CONFIG),
};

#define HELP_TOPIC_COUNT ((int)(sizeof(HELP_TOPICS) / sizeof(HELP_TOPICS[0])))

static int  vis_indices[HELP_TOPIC_COUNT];
static int  vis_count     = 0;
static int  selected      = 0;
static int  topic_scroll  = 0;
static int  right_scroll  = 0;
static char search_filter[128] = {0};
static LineBuf guide_buf;

static bool ci_contains(const char *haystack, const char *needle) {
    if (!needle || !*needle) return true;
    if (!haystack) return false;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i] &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) return true;
    }
    return false;
}

static bool topic_matches(const HelpTopic *t, const char *filter) {
    if (!filter || !*filter) return true;
    if (ci_contains(t->title, filter) || ci_contains(t->summary, filter)) {
        return true;
    }
    for (size_t i = 0; i < t->line_count; i++) {
        if (ci_contains(t->lines[i], filter)) return true;
    }
    return false;
}

static void load_selected_topic(void) {
    linebuf_clear(&guide_buf);
    right_scroll = 0;
    if (vis_count <= 0 || selected < 0 || selected >= vis_count) {
        linebuf_push(&guide_buf, "No help topics match the active search filter.");
        linebuf_push(&guide_buf, "Press Esc to clear the filter or / to search again.");
        return;
    }
    const HelpTopic *t = &HELP_TOPICS[vis_indices[selected]];
    for (size_t i = 0; i < t->line_count; i++) {
        linebuf_push(&guide_buf, t->lines[i]);
    }
}

static void rebuild_visible_topics(void) {
    vis_count = 0;
    for (int i = 0; i < HELP_TOPIC_COUNT; i++) {
        if (topic_matches(&HELP_TOPICS[i], search_filter)) {
            vis_indices[vis_count++] = i;
        }
    }
    if (selected >= vis_count) selected = vis_count > 0 ? vis_count - 1 : 0;
    if (selected < 0) selected = 0;
    topic_scroll = 0;
    load_selected_topic();
}

void view_help_init(void) {
    linebuf_init(&guide_buf);
    search_filter[0] = '\0';
    selected = 0;
    rebuild_visible_topics();
}

void view_help_free(void) {
    linebuf_free(&guide_buf);
}

void view_help_draw(WINDOW *win, AppState *app) {
    (void)app;
    int h, w;
    getmaxyx(win, h, w);

    int left_w = (w * 30) / 100;
    if (left_w < 24) left_w = 24;
    if (left_w > 34) left_w = 34;
    if (w < 60) left_w = w / 2;
    int right_w = w - left_w;

    WINDOW *lw = derwin(win, h, left_w, 0, 0);
    WINDOW *rw = derwin(win, h, right_w, 0, left_w);

    char ltitle[128];
    if (search_filter[0]) {
        snprintf(ltitle, sizeof(ltitle), "Topics (%d/%d) [%s]",
                 vis_count, HELP_TOPIC_COUNT, search_filter);
    } else {
        snprintf(ltitle, sizeof(ltitle), "Topics (%d/%d)",
                 vis_count, HELP_TOPIC_COUNT);
    }
    ui_draw_box_title(lw, ltitle, true);

    int list_h = h - 3;
    if (list_h < 1) list_h = 1;
    if (selected < topic_scroll) topic_scroll = selected;
    if (selected >= topic_scroll + list_h) topic_scroll = selected - list_h + 1;

    for (int i = 0; i < list_h && (topic_scroll + i) < vis_count; i++) {
        int idx = topic_scroll + i;
        const HelpTopic *t = &HELP_TOPICS[vis_indices[idx]];
        bool sel = (idx == selected);
        if (sel) wattron(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
        mvwprintw(lw, 1 + i, 1, " %2d. %-*.*s",
                  vis_indices[idx] + 1,
                  left_w - 7, left_w - 7, t->title);
        if (sel) wattroff(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
    }

    wattron(lw, COLOR_PAIR(CP_DIM));
    mvwprintw(lw, h - 2, 2, "%.*s", left_w - 4,
              "Up/Down:Topic  /:Search  Enter:Full");
    wattroff(lw, COLOR_PAIR(CP_DIM));

    char rtitle[256] = "User Guide";
    if (vis_count > 0 && selected < vis_count) {
        snprintf(rtitle, sizeof(rtitle),
                 "Help: %s (J/K:Scroll  a:All  m:Man)",
                 HELP_TOPICS[vis_indices[selected]].title);
    }
    ui_draw_box_title(rw, rtitle, false);
    ui_draw_linebuf(rw, &guide_buf, right_scroll, 1, 1, h - 2, right_w - 2, search_filter);

    delwin(lw);
    delwin(rw);
}

void view_help_input(int ch, AppState *app) {
    if (ch == 27) {
        if (search_filter[0]) {
            search_filter[0] = '\0';
            rebuild_visible_topics();
            ui_set_status(app, "Cleared help search filter");
        }
        return;
    }

    if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
        if (selected > 0) {
            selected--;
            load_selected_topic();
        }
    } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
        if (selected + 1 < vis_count) {
            selected++;
            load_selected_topic();
        }
    } else if (ch == 'g' || ch == KEY_HOME) {
        if (selected != 0) {
            selected = 0;
            load_selected_topic();
        }
    } else if (ch == 'G' || ch == KEY_END) {
        int last = vis_count > 0 ? vis_count - 1 : 0;
        if (selected != last) {
            selected = last;
            load_selected_topic();
        }
    } else if (ch == 'J' || ch == KEY_NPAGE || ch == CTRL_KEY('d') || ch == K_ALT_DOWN) {
        int max_sc = (int)guide_buf.count > 5 ? (int)guide_buf.count - 5 : 0;
        right_scroll += 10;
        if (right_scroll > max_sc) right_scroll = max_sc;
    } else if (ch == 'K' || ch == KEY_PPAGE || ch == CTRL_KEY('u') || ch == K_ALT_UP) {
        right_scroll -= 10;
        if (right_scroll < 0) right_scroll = 0;
    } else if (ch == '/' || ch == CTRL_KEY('f')) {
        char q[128];
        snprintf(q, sizeof(q), "%s", search_filter);
        if (ui_prompt_input("Search Help Guide", "Filter topics & content (empty clears):", q, sizeof(q))) {
            snprintf(search_filter, sizeof(search_filter), "%s", q);
            rebuild_visible_topics();
            ui_set_status(app, "Help filter '%s': %d topic(s)", search_filter, vis_count);
        }
    } else if (ch == ' ' || ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
        if (vis_count > 0 && selected < vis_count) {
            char title[192];
            snprintf(title, sizeof(title), "Help: %s",
                     HELP_TOPICS[vis_indices[selected]].title);
            ui_show_viewer_modal(title, &guide_buf);
        }
    } else if (ch == 'a' || ch == 'A') {
        ui_show_help_modal();
    } else if (ch == 'm' || ch == 'M') {
        ui_open_manpage("1", "os-desktop");
    }
}
