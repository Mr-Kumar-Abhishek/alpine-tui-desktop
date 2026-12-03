# Alpine OS Desktop (`os-desktop`)

A native C11 full-OS terminal desktop environment for Alpine Linux built directly against **`ncurses-dev`** (`libncursesw` + `libpanelw`).

## Workspaces & Key Features
- **`[ Choose App ]` Button (`F8` / `A` / mouse-clickable in top bar, `c` in Overview, `o` in Files)** — Floating `libpanelw` Application Chooser dynamically detects installed applications in `PATH`, supports live `/` filtering, `m` to open man pages, and "Open With..." for any selected file in the File Manager.
1. **Overview** — Live OS dashboard (CPU load, memory/disk gauges, daemon status) and interactive app launcher (`bash`, `tmux`, `htop`, `btop`, `ncdu`, `iptraf-ng`, `iftop`, `nethogs`, `bandwhich`, `mitmproxy`, `msfconsole`, `r2`, `gdb -tui`, `bvi`).
2. **Files** — Two-pane ncurses file manager with live previews, `[ o: Choose App ]` ("Open With..."), hidden file toggle, directory jumps, `vi`/`less` integration, and single-file ClamAV/rootkit scanning (`file-watch-scanner --once`).
3. **SecTools** — Categorized launcher and documentation viewer for the installed Kali/Parrot CLI security toolkit (`sectools(7)`).
4. **ManPages** — Interactive `man-db` browser with section filters (`All`, `Custom/Local`, `1`, `5`, `7`, `8`), keyword search, live rendered preview, full-screen scrollable reader with `/` search, and `mandb` rebuild.
5. **Services** — Control center for `file-watch-scanner`, local `gitea`, `/var/quarantine`, `lynis`, `freshclam`, `rkhunter`, `chkrootkit`, and live logs.
6. **Packages** — Unified Alpine `apk` and `sectools-upgrade` / `apk-upgrade-all` manager, commit-hook toggle, repo search, and package installer.
7. **System** — Live host telemetry (uptime, disk usage, interfaces) and scrollable process viewer.

## Build & Install
```bash
make
sudo make install
sudo mandb -q
```

## Usage
```bash
os-desktop           # Launch desktop (or: desktop-tui)
os-desktop --tab 4   # Launch directly into the interactive man-db browser
man os-desktop       # Read full manual page
```

## Author
Abhishek Kumar <mr.kumar.abhishek@outlook.in>
