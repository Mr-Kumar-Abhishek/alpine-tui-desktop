# Alpine OS Desktop (`os-desktop`)

A native C11 full-OS terminal desktop environment for Alpine Linux built directly against **`ncurses-dev`** (`libncursesw` + `libpanelw`).

## Workspaces & Key Features
- **`[ Choose App ]` Button (`F8` / `A` / mouse-clickable in top bar, `c` in Overview, `o` in Files)** — Floating `libpanelw` Application Chooser dynamically detects installed applications in `PATH`, supports live `/` filtering, `m` to open man pages, and "Open With..." for any selected file in the File Manager.
1. **Overview** — Live OS dashboard (CPU load, memory/disk gauges, daemon status) and interactive app launcher (`bash`, `tmux`, `htop`, `btop`, `ncdu`, `iptraf-ng`, `iftop`, `nethogs`, `bandwhich`, `mitmproxy`, `msfconsole`, `r2`, `gdb -tui`, `bvi`).
2. **Files** — Full two-pane ncurses File Manager with permissions, live previews, clickable `[ o: Choose App ]` ("Open With..."), new file (`n`), mkdir (`M`), copy/cut/paste clipboard (`c`/`x`/`p`), rename (`R`), confirmed delete (`d`), filter (`/`), properties (`i`), shell-here (`t`), hidden toggle (`.`), directory jump (`b`/`~`), `vi`/`less`, and single-file ClamAV/rootkit scanning (`s`).
3. **SecTools** — Categorized launcher and documentation viewer for the installed Kali/Parrot CLI security toolkit (`sectools(7)`).
4. **ManPages** — Interactive `man-db` browser with section filters (`All`, `Custom/Local`, `1`, `5`, `7`, `8`), keyword search, live rendered preview, full-screen scrollable reader with `/` search, and `mandb` rebuild.
5. **Services** — Control center for `file-watch-scanner`, local `gitea`, `/var/quarantine`, `lynis`, `freshclam`, `rkhunter`, `chkrootkit`, and live logs.
6. **Packages** — Unified Alpine `apk` and `sectools-upgrade` / `apk-upgrade-all` manager, commit-hook toggle, repo search, and package installer.
7. **System** — Live host telemetry (uptime, disk usage, interfaces) and scrollable process viewer.
8. **Terminal** — Embedded POSIX PTY terminal emulator running a persistent interactive Bash shell with 16/256-color & 24-bit TrueColor SGR rendering (`COLORTERM=truecolor`), 6 selectable color schemes (`default`, `dracula`, `gruvbox`, `solarized`, `nord`, `cyber` via `--scheme`, `:scheme`, or `t` in Scroll mode), UTF-8 wide/block character rendering for CLI image & video apps (`chafa`, `timg`, `mpv --vo=tct`), 600-line UTF-8 scrollback (`Ctrl+]` to toggle scroll/command mode), automatic resize, File Manager `t` directory handoff, and automatic return to the previous TUI workspace on `exit` / `Ctrl+D` (`--no-pty-exit-return` to stay on `[EXITED]`).
9. **Help** — Interactive 12-topic user guide (`9:Help`, `--guide` / `--help-view`, or `:help` in Command Palette) with keyword filtering (`/`), scrollable topic guide (`J`/`K`), full-screen viewer (`Enter`/`Space`), combined quick-reference modal (`a` or `?`/`Ctrl+G`/`Alt+H`), and `os-desktop(1)` lookup (`m`).

## Keyboard Navigation
- **Arrows (`Up`/`Down`/`Left`/`Right`)**: Navigate lists, directories, categories, man sections, horizontal/vertical viewer scrolling, text-input cursors, and modal buttons.
- **Tab / Shift-Tab**: Cycle workspaces globally; cycle buttons/fields inside modals and `[ Choose App ]`.
- **Escape (`Esc`, 25ms fast delay)**: Close any modal/viewer immediately or clear active filters/clipboard.
- **Ctrl shortcuts**: `Ctrl+Left`/`Right`/`PgUp`/`PgDn` (workspaces), `Ctrl+N`/`P`/`D`/`U` (move/page), `Ctrl+A` (Choose App), `Ctrl+E` (Files), `Ctrl+F` (filter/search), `Ctrl+R` (refresh), `Ctrl+K` (command palette), `Ctrl+T` (Terminal), `Ctrl+B` (suspend to bash), `Ctrl+L` (redraw), `Ctrl+G` (help), `Ctrl+Q`/`X` (quit; XON/XOFF disabled).
- **Alt shortcuts**: `Alt+1`–`9` / `Alt+Left`/`Right` (workspaces), `Alt+Up`/`Down` (scroll preview), `Alt+A` (Choose App), `Alt+O`/`F`/`T`/`M`/`S`/`P`/`Y`/`B` (jump to workspace), `Alt+H` (help modal), `Alt+Q`/`X` (quit).

## Build & Install
```bash
make
sudo make install
sudo mandb -q
```

## Usage
```bash
os-desktop           # Launch desktop (or: desktop-tui)
os-desktop --resume  # Resume on the last active workspace tab
os-desktop --files   # Start directly in the built-in File Manager
os-desktop --man     # Start directly in the interactive man-db browser
os-desktop --term           # Start directly in the built-in PTY Terminal
os-desktop --guide          # Start directly in the 9:Help interactive user guide
os-desktop --scheme dracula # Use Dracula PTY color scheme (default|dracula|gruvbox|solarized|nord|cyber)
os-desktop --no-pty-exit-return  # Stay on Terminal [EXITED] on bash exit
tui                         # Return to TUI from bash (suspended, Tab 8 PTY, or top-level)
man os-desktop       # Read full manual page
```

## Engineering Metrics
See [COCOMO_REPORT.md](COCOMO_REPORT.md) for the SLOC breakdown and **COCOMO II.2000** (Nominal, Classical Calibrated, AI-Tools Calibrated) & COCOMO 81 effort, schedule, and USD/INR cost estimates (`4,859` code/build/test SLOC, `5,477` total SLOC).

## Author
Abhishek Kumar <mr.kumar.abhishek@outlook.in>
