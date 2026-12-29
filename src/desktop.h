#ifndef ALPINE_TUI_DESKTOP_H
#define ALPINE_TUI_DESKTOP_H

#define _XOPEN_SOURCE_EXTENDED 1

#include <ncurses.h>
#include <panel.h>
#include <stdbool.h>
#include <stddef.h>
#include <time.h>

#define APP_NAME    "ALPINE OS DESKTOP"
#define APP_VERSION "1.3.2"

/* Color pair IDs */
enum {
    CP_DEFAULT   = 1,
    CP_TOPBAR    = 2,
    CP_TAB_ACT   = 3,
    CP_TAB_INACT = 4,
    CP_BORDER    = 5,
    CP_BORDER_HI = 6,
    CP_SELECT    = 7,
    CP_HEADER    = 8,
    CP_STATUS    = 9,
    CP_OK        = 10,
    CP_WARN      = 11,
    CP_ERR       = 12,
    CP_DIM       = 13,
    CP_DIR       = 14,
    CP_EXEC      = 15,
    CP_MODAL     = 16,
    CP_HOTKEY    = 17
};

/* Desktop workspaces / tabs */
typedef enum {
    TAB_OVERVIEW = 0,
    TAB_FILES    = 1,
    TAB_SECTOOLS = 2,
    TAB_MANPAGES = 3,
    TAB_SERVICES = 4,
    TAB_PACKAGES = 5,
    TAB_SYSTEM   = 6,
    TAB_TERMINAL = 7,
    TAB_HELP     = 8,
    TAB_COUNT    = 9
} TabId;

/* Dynamic line buffer for previews, logs, man pages, command output */
typedef struct {
    char **lines;
    size_t count;
    size_t cap;
} LineBuf;

/* System telemetry snapshot */
typedef struct {
    char   os_name[64];
    char   hostname[64];
    char   arch[32];
    double load1;
    double load5;
    double load15;
    unsigned long mem_total_kb;
    unsigned long mem_avail_kb;
    unsigned long disk_total_mb;
    unsigned long disk_used_mb;
    unsigned long uptime_sec;
    bool   scanner_running;
    bool   gitea_running;
    time_t updated_at;
} SysInfo;

/* Global application state */
typedef struct {
    TabId   active_tab;
    TabId   last_non_term_tab;
    bool    pty_exit_returns_to_tui;
    bool    running;
    int     rows;
    int     cols;
    int     focus_pane; /* 0 = left, 1 = right */
    char    status_msg[256];
    SysInfo sys;
} AppState;

/* LineBuf utilities (ui.c) */
void linebuf_init(LineBuf *lb);
void linebuf_clear(LineBuf *lb);
void linebuf_free(LineBuf *lb);
void linebuf_push(LineBuf *lb, const char *line);
void linebuf_load_file(LineBuf *lb, const char *path, size_t max_lines);
int  linebuf_capture_cmd(LineBuf *lb, const char *cmd, size_t max_lines);

/* Extended virtual keycodes (beyond ncurses KEY_MAX) */
enum {
    K_CTRL_LEFT  = 0x2001,
    K_CTRL_RIGHT = 0x2002,
    K_CTRL_UP    = 0x2003,
    K_CTRL_DOWN  = 0x2004,
    K_CTRL_PGUP  = 0x2005,
    K_CTRL_PGDN  = 0x2006,
    K_ALT_LEFT   = 0x2011,
    K_ALT_RIGHT  = 0x2012,
    K_ALT_UP     = 0x2013,
    K_ALT_DOWN   = 0x2014,
    K_ALT_PGUP   = 0x2015,
    K_ALT_PGDN   = 0x2016,
    K_ALT_BASE   = 0x2100  /* Alt+<ch> = K_ALT_BASE + (unsigned char)tolower(ch) */
};

#define CTRL_KEY(c) ((c) & 0x1f)
#define ALT_KEY(c)  (K_ALT_BASE + (int)(unsigned char)(c))

/* UI / Panel utilities (ui.c) */
void ui_init_colors(void);
void ui_init_keys(void);
void ui_set_timeout_ms(int ms);
int  ui_read_key(WINDOW *win);
void ui_draw_box_title(WINDOW *win, const char *title, bool active);
void ui_draw_linebuf(WINDOW *win, const LineBuf *lb, int scroll, int y0, int x0,
                     int h, int w, const char *highlight_term);
void ui_show_viewer_modal(const char *title, const LineBuf *lb);
bool ui_prompt_input(const char *title, const char *prompt, char *out, size_t out_sz);
bool ui_prompt_confirm(const char *title, const char *message);
void ui_show_help_modal(void);
void ui_show_message_modal(const char *title, const char *message);
int  ui_run_external(const char *cmd, bool wait_for_key);
void ui_drop_to_bash(AppState *app);
void ui_open_manpage(const char *section, const char *name);
void ui_show_app_chooser(AppState *app, const char *target_file);
void ui_set_status(AppState *app, const char *fmt, ...);
void ui_shell_quote(const char *in, char *out, size_t out_sz);

/* System info (sysinfo.c) */
void sysinfo_init(SysInfo *si);
void sysinfo_refresh(SysInfo *si, bool force);
void sysinfo_format_uptime(unsigned long sec, char *buf, size_t sz);

/* Workspace views */
void view_overview_init(void);
void view_overview_draw(WINDOW *win, AppState *app);
void view_overview_input(int ch, AppState *app);

void view_files_init(void);
void view_files_free(void);
void view_files_draw(WINDOW *win, AppState *app);
void view_files_input(int ch, AppState *app);

void view_sectools_init(void);
void view_sectools_free(void);
void view_sectools_draw(WINDOW *win, AppState *app);
void view_sectools_input(int ch, AppState *app);

void view_manpages_init(void);
void view_manpages_free(void);
void view_manpages_draw(WINDOW *win, AppState *app);
void view_manpages_input(int ch, AppState *app);

void view_services_init(void);
void view_services_free(void);
void view_services_draw(WINDOW *win, AppState *app);
void view_services_input(int ch, AppState *app);

void view_packages_init(void);
void view_packages_free(void);
void view_packages_draw(WINDOW *win, AppState *app);
void view_packages_input(int ch, AppState *app);

void view_system_init(void);
void view_system_free(void);
void view_system_draw(WINDOW *win, AppState *app);
void view_system_input(int ch, AppState *app);

void view_terminal_init(void);
void view_terminal_free(void);
void view_terminal_poll(void);
void view_terminal_draw(WINDOW *win, AppState *app);
void view_terminal_input(int ch, AppState *app);
bool view_terminal_is_typing(void);
void view_terminal_cd(const char *dir);
bool view_terminal_consume_exited(void);
bool view_terminal_set_scheme(const char *name);
void view_terminal_cycle_scheme(void);
const char *view_terminal_scheme_name(void);

void view_help_init(void);
void view_help_free(void);
void view_help_draw(WINDOW *win, AppState *app);
void view_help_input(int ch, AppState *app);

#endif /* ALPINE_TUI_DESKTOP_H */
