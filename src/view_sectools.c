#include "desktop.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
    const char *cat;
    const char *name;
    const char *summary;
    const char *default_args;
} SecTool;

static const SecTool TOOLS[] = {
    /* Recon & Network */
    { "Recon",    "nmap",              "Network exploration & port/service scanner",       "--help" },
    { "Recon",    "masscan",           "High-speed asynchronous TCP port scanner",         "--help" },
    { "Recon",    "naabu",             "Fast SYN/CONNECT port scanner (Go)",               "-h" },
    { "Recon",    "subfinder",         "Passive subdomain discovery (ProjectDiscovery)",   "-h" },
    { "Recon",    "amass",             "OWASP attack surface & external asset mapping",    "-h" },
    { "Recon",    "dnsx",              "Fast multi-purpose DNS toolkit & resolver",        "-h" },
    { "Recon",    "dnsrecon",          "DNS enumeration & zone transfer checker",          "-h" },
    { "Recon",    "recon-ng",          "Modular web reconnaissance framework",             "" },
    { "Recon",    "enum4linux-ng",     "Windows/Samba SMB, RPC & LDAP enumerator",         "-h" },
    { "Recon",    "sherlock",          "OSINT username search across social networks",     "--help" },
    { "Recon",    "holehe",            "OSINT email registration checker",                 "--help" },

    /* Web, API & TLS */
    { "Web/TLS",  "nuclei",            "Template-based vulnerability scanner (14k+ yaml)", "-h" },
    { "Web/TLS",  "httpx",             "Fast HTTP prober, title & tech detector",          "-h" },
    { "Web/TLS",  "ffuf",              "High-speed web directory/parameter fuzzer",        "-h" },
    { "Web/TLS",  "gobuster",          "Directory, DNS, vhost & S3 brute-forcer",          "-h" },
    { "Web/TLS",  "dirsearch",         "Web path & backup file scanner",                   "-h" },
    { "Web/TLS",  "sqlmap",            "Automatic SQL injection detection & takeover",     "-h" },
    { "Web/TLS",  "nikto",             "Web server vulnerability & misconfig scanner",     "-Help" },
    { "Web/TLS",  "katana",            "Next-gen web crawler & JS endpoint extractor",     "-h" },
    { "Web/TLS",  "dalfox",            "Parameter analysis & XSS vulnerability scanner",   "-h" },
    { "Web/TLS",  "wafw00f",           "Web Application Firewall (WAF) fingerprinter",     "-h" },
    { "Web/TLS",  "whatweb",           "Website technology & stack fingerprinter",         "-h" },
    { "Web/TLS",  "wpscan",            "WordPress security & plugin scanner",              "--help" },
    { "Web/TLS",  "testssl.sh",        "Comprehensive TLS/SSL cipher & vuln tester",       "--help" },
    { "Web/TLS",  "sslyze",            "Fast Python SSL/TLS server auditor",               "-h" },
    { "Web/TLS",  "jwt_tool",          "JSON Web Token auditor, decoder & tamper tool",    "-h" },

    /* Exploitation & AD */
    { "Exploit",  "msfconsole",        "Metasploit Framework interactive console",         "-q" },
    { "Exploit",  "searchsploit",      "Offline Exploit-DB archive search CLI",            "-h" },
    { "Exploit",  "responder",         "LLMNR/NBT-NS/mDNS poisoner & hash capture",        "-h" },
    { "Exploit",  "evil-winrm",        "WinRM post-exploitation shell",                    "-h" },
    { "Exploit",  "kerbrute",          "Kerberos pre-auth userenum & password spray",      "-h" },
    { "Exploit",  "certipy",           "ADCS enumeration & ESC1-ESC13 auditing",           "-h" },
    { "Exploit",  "coercer",           "Windows RPC authentication coercion scanner",      "-h" },
    { "Exploit",  "bloodhound-python", "Active Directory graph ingestor",                  "-h" },
    { "Exploit",  "secretsdump.py",    "Impacket SAM/LSA/NTDS credential dumper",          "-h" },

    /* Passwords & Hashes */
    { "Crypto",   "hydra",             "Fast network login brute-forcer",                  "-h" },
    { "Crypto",   "john",              "John the Ripper offline hash cracker",             "--help" },
    { "Crypto",   "nth",               "Name-That-Hash identifier (300+ formats)",         "-h" },
    { "Crypto",   "hashid",            "Cryptographic hash type identifier",               "-h" },

    /* Traffic & Proxy */
    { "Traffic",  "tshark",            "Terminal Wireshark packet protocol analyzer",      "-h" },
    { "Traffic",  "tcpdump",           "Classic CLI packet capture utility",               "--help" },
    { "Traffic",  "mitmproxy",         "Interactive TLS-capable HTTP/S proxy",             "" },
    { "Traffic",  "chisel",            "Fast TCP/UDP/SOCKS tunnel over HTTP/SSH",          "--help" },
    { "Traffic",  "proxychains4",      "Route TCP tools through SOCKS/HTTP chains",        "" },
    { "Traffic",  "iptraf-ng",         "Interactive ncurses IP LAN monitor",               "" },
    { "Traffic",  "iftop",             "Real-time ncurses bandwidth monitor",              "" },

    /* Reverse Engineering & Forensics */
    { "RE/For",   "radare2",           "Reverse engineering & disassembly framework",      "-h" },
    { "RE/For",   "gdb",               "GNU Debugger (launch with -tui for ncurses)",      "-tui" },
    { "RE/For",   "pwn",               "Pwntools CTF & exploit development CLI",           "--help" },
    { "RE/For",   "checksec",          "Inspect ELF security mitigations",                 "--help" },
    { "RE/For",   "ROPgadget",         "Search binaries for ROP/JOP gadgets",              "-h" },
    { "RE/For",   "yara",              "Pattern-matching malware classification engine",   "-h" },
    { "RE/For",   "vol",               "Volatility 3 RAM forensics CLI",                   "-h" },
    { "RE/For",   "exiftool",          "Read/strip file & image metadata",                 "-ver" },
    { "RE/For",   "bvi",               "Visual ncurses binary/hex editor",                 "" },

    /* Host Defense & Secrets */
    { "Defense",  "lynis",             "System security & hardening auditor",              "show version" },
    { "Defense",  "trivy",             "Vulnerability & secret scanner",                   "--version" },
    { "Defense",  "gitleaks",          "Detect hardcoded secrets in git & dirs",           "--help" },
    { "Defense",  "trufflehog",        "Find & verify leaked credentials",                 "--help" },
    { "Defense",  "bandit",            "Python SAST security linter",                      "-h" },
    { "Defense",  "clamscan",          "ClamAV antivirus file scanner",                    "--version" },
    { "Defense",  "rkhunter",          "Rootkit Hunter host integrity checker",            "--version" },
    { "Defense",  "chkrootkit",        "Local rootkit signature checker",                  "-V" },
    { "Defense",  "aide",              "Advanced Intrusion Detection Environment",         "--version" },
    { "Defense",  "file-watch-scanner","Real-time inotify malware/rootkit watchdog",       "--status" }
};

static const int TOOL_COUNT = (int)(sizeof(TOOLS) / sizeof(TOOLS[0]));
static const char *CATS[] = { "All", "Recon", "Web/TLS", "Exploit", "Crypto", "Traffic", "RE/For", "Defense" };
static const int CAT_COUNT = (int)(sizeof(CATS) / sizeof(CATS[0]));

static int     cat_idx = 0;
static int     selected = 0;
static int     scroll_off = 0;
static char    tool_filter[64] = {0};
static int     filtered_idx[128];
static int     filtered_cnt = 0;
static int     last_detail_tool = -1;
static LineBuf detail_buf;

static void rebuild_filter(void) {
    filtered_cnt = 0;
    for (int i = 0; i < TOOL_COUNT; i++) {
        if (cat_idx > 0 && strcmp(TOOLS[i].cat, CATS[cat_idx]) != 0) continue;
        if (tool_filter[0] != '\0') {
            bool match = (strcasestr(TOOLS[i].name, tool_filter) != NULL) ||
                         (strcasestr(TOOLS[i].summary, tool_filter) != NULL) ||
                         (strcasestr(TOOLS[i].cat, tool_filter) != NULL);
            if (!match) continue;
        }
        filtered_idx[filtered_cnt++] = i;
    }
    if (selected >= filtered_cnt) selected = filtered_cnt > 0 ? filtered_cnt - 1 : 0;
    if (selected < 0) selected = 0;
    scroll_off = 0;
    last_detail_tool = -1;
}

static void load_tool_detail(int tidx) {
    if (tidx == last_detail_tool) return;
    last_detail_tool = tidx;
    linebuf_clear(&detail_buf);
    if (tidx < 0 || tidx >= TOOL_COUNT) return;

    const SecTool *t = &TOOLS[tidx];
    char line[256];
    snprintf(line, sizeof(line), "Tool     : %s", t->name);
    linebuf_push(&detail_buf, line);
    snprintf(line, sizeof(line), "Category : %s", t->cat);
    linebuf_push(&detail_buf, line);
    snprintf(line, sizeof(line), "Summary  : %s", t->summary);
    linebuf_push(&detail_buf, line);

    char qname[128], cmd[256];
    ui_shell_quote(t->name, qname, sizeof(qname));
    snprintf(cmd, sizeof(cmd), "command -v %s 2>/dev/null || echo '(not in PATH)'", qname);
    LineBuf tmp;
    linebuf_init(&tmp);
    linebuf_capture_cmd(&tmp, cmd, 4);
    snprintf(line, sizeof(line), "Binary   : %s", tmp.count ? tmp.lines[0] : "unknown");
    linebuf_push(&detail_buf, line);

    snprintf(cmd, sizeof(cmd), "whatis %s 2>/dev/null | head -n 2", qname);
    linebuf_capture_cmd(&tmp, cmd, 4);
    linebuf_push(&detail_buf, "");
    linebuf_push(&detail_buf, "--- man-db Entry ---");
    for (size_t i = 0; i < tmp.count; i++) {
        linebuf_push(&detail_buf, tmp.lines[i]);
    }
    linebuf_free(&tmp);

    linebuf_push(&detail_buf, "");
    linebuf_push(&detail_buf, "--- Quick Actions ---");
    linebuf_push(&detail_buf, "  [m]      Open full man page in built-in reader");
    linebuf_push(&detail_buf, "  [Enter]  Run tool (interactive or default help/status)");
    linebuf_push(&detail_buf, "  [r]      Run tool with custom arguments");
    linebuf_push(&detail_buf, "  [o]      Open sectools(7) master overview man page");
    linebuf_push(&detail_buf, "  [Left/Right] Switch category  [/] Filter tools");
}

void view_sectools_init(void) {
    linebuf_init(&detail_buf);
    rebuild_filter();
}

void view_sectools_free(void) {
    linebuf_free(&detail_buf);
}

void view_sectools_draw(WINDOW *win, AppState *app) {
    (void)app;
    int h, w;
    getmaxyx(win, h, w);

    /* Category bar on row 0 */
    mvwhline(win, 0, 0, ' ', w);
    int x = 1;
    for (int i = 0; i < CAT_COUNT; i++) {
        int l = (int)strlen(CATS[i]) + 2;
        if (x + l >= w) break;
        if (i == cat_idx) {
            wattron(win, COLOR_PAIR(CP_SELECT) | A_BOLD);
            mvwprintw(win, 0, x, " %s ", CATS[i]);
            wattroff(win, COLOR_PAIR(CP_SELECT) | A_BOLD);
        } else {
            mvwprintw(win, 0, x, " %s ", CATS[i]);
        }
        x += l + 1;
    }
    if (tool_filter[0] && x + 12 < w) {
        wattron(win, COLOR_PAIR(CP_WARN) | A_BOLD);
        mvwprintw(win, 0, x + 1, "Filter:'%s'", tool_filter);
        wattroff(win, COLOR_PAIR(CP_WARN) | A_BOLD);
    }

    int body_h = h - 1;
    int left_w = (w * 42) / 100;
    if (left_w < 24) left_w = w / 2;
    int right_w = w - left_w;

    WINDOW *lw = derwin(win, body_h, left_w, 1, 0);
    WINDOW *rw = derwin(win, body_h, right_w, 1, left_w);

    char ltitle[64];
    snprintf(ltitle, sizeof(ltitle), "SecTools (%d) [</>:Cat /:Filter]", filtered_cnt);
    ui_draw_box_title(lw, ltitle, true);

    int list_h = body_h - 2;
    if (list_h < 1) list_h = 1;
    if (selected < scroll_off) scroll_off = selected;
    if (selected >= scroll_off + list_h) scroll_off = selected - list_h + 1;

    for (int i = 0; i < list_h && (scroll_off + i) < filtered_cnt; i++) {
        int f = scroll_off + i;
        const SecTool *t = &TOOLS[filtered_idx[f]];
        if (f == selected) {
            wattron(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
            mvwhline(lw, 1 + i, 1, ' ', left_w - 2);
            mvwprintw(lw, 1 + i, 2, "%-16.16s [%-7.7s]", t->name, t->cat);
            wattroff(lw, COLOR_PAIR(CP_SELECT) | A_BOLD);
        } else {
            mvwprintw(lw, 1 + i, 2, "%-16.16s", t->name);
            if (left_w > 28) {
                wattron(lw, COLOR_PAIR(CP_DIM));
                mvwprintw(lw, 1 + i, 19, "[%-7.7s]", t->cat);
                wattroff(lw, COLOR_PAIR(CP_DIM));
            }
        }
    }

    if (filtered_cnt > 0) {
        load_tool_detail(filtered_idx[selected]);
    } else {
        linebuf_clear(&detail_buf);
        linebuf_push(&detail_buf, "[No tools match current filter. Press / to clear.]");
    }

    ui_draw_box_title(rw, "Tool Details & Actions (m:Man  r:RunArgs  o:sectools(7))", false);
    ui_draw_linebuf(rw, &detail_buf, 0, 1, 1, body_h - 2, right_w - 2, NULL);

    delwin(lw);
    delwin(rw);
}

void view_sectools_input(int ch, AppState *app) {
    if (ch == 27) {
        if (tool_filter[0] != '\0' || cat_idx != 0) {
            tool_filter[0] = '\0';
            cat_idx = 0;
            rebuild_filter();
            ui_set_status(app, "Reset SecTools category and filter");
        }
    } else if (ch == KEY_UP || ch == 'k' || ch == CTRL_KEY('p')) {
        if (selected > 0) selected--;
    } else if (ch == KEY_DOWN || ch == 'j' || ch == CTRL_KEY('n')) {
        if (selected + 1 < filtered_cnt) selected++;
    } else if (ch == KEY_PPAGE || ch == CTRL_KEY('u')) {
        selected -= 10;
        if (selected < 0) selected = 0;
    } else if (ch == KEY_NPAGE || ch == CTRL_KEY('d')) {
        selected += 10;
        if (selected >= filtered_cnt) selected = filtered_cnt > 0 ? filtered_cnt - 1 : 0;
    } else if (ch == KEY_HOME || ch == 'g') {
        selected = 0;
    } else if (ch == KEY_END || ch == 'G') {
        if (filtered_cnt > 0) selected = filtered_cnt - 1;
    } else if (ch == KEY_LEFT || ch == 'h') {
        cat_idx = (cat_idx + CAT_COUNT - 1) % CAT_COUNT;
        rebuild_filter();
    } else if (ch == KEY_RIGHT || ch == 'l') {
        cat_idx = (cat_idx + 1) % CAT_COUNT;
        rebuild_filter();
    } else if (ch == '/' || ch == CTRL_KEY('f')) {
        if (ui_prompt_input("Filter Security Tools", "Keyword (empty clears filter):",
                            tool_filter, sizeof(tool_filter))) {
            rebuild_filter();
            ui_set_status(app, "SecTools filter: '%s' (%d matches)", tool_filter, filtered_cnt);
        }
    } else if (ch == 'o' || ch == 'O') {
        ui_open_manpage("7", "sectools");
    } else if (filtered_cnt == 0) {
        return;
    } else if (ch == 'm' || ch == 'M') {
        const SecTool *t = &TOOLS[filtered_idx[selected]];
        ui_open_manpage(NULL, t->name);
        ui_set_status(app, "Viewed man page: %s", t->name);
    } else if (ch == 'r' || ch == 'R') {
        const SecTool *t = &TOOLS[filtered_idx[selected]];
        char args[256] = {0};
        snprintf(args, sizeof(args), "%s", t->default_args);
        char prompt[128];
        snprintf(prompt, sizeof(prompt), "Arguments for '%s':", t->name);
        if (ui_prompt_input("Run Security Tool", prompt, args, sizeof(args))) {
            char cmd[512];
            snprintf(cmd, sizeof(cmd), "%s %s", t->name, args);
            ui_run_external(cmd, true);
            ui_set_status(app, "Ran: %s", cmd);
        }
    } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
        const SecTool *t = &TOOLS[filtered_idx[selected]];
        bool interactive = (t->default_args[0] == '\0' ||
                            strcmp(t->name, "msfconsole") == 0 ||
                            strcmp(t->name, "gdb") == 0);
        char cmd[256];
        if (t->default_args[0]) {
            snprintf(cmd, sizeof(cmd), "%s %s", t->name, t->default_args);
        } else {
            snprintf(cmd, sizeof(cmd), "%s", t->name);
        }
        ui_run_external(cmd, !interactive);
        ui_set_status(app, "Ran: %s", cmd);
    }
}
