import fcntl
import os
import pty
import select
import struct
import subprocess
import termios
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BIN = str(ROOT / "os-desktop")
TUI_SH = str(ROOT / "scripts" / "tui")


def run_in_pty(argv, interactions, env_extra=None, timeout=10.0):
    """Spawn argv in a real PTY, execute (wait_substr, send_bytes) steps, return (rc, output)."""
    master_fd, slave_fd = pty.openpty()
    fcntl.ioctl(slave_fd, termios.TIOCSWINSZ, struct.pack("HHHH", 30, 110, 0, 0))
    env = os.environ.copy()
    env["TERM"] = "xterm-256color"
    env.pop("OS_DESKTOP_ACTIVE", None)
    env.pop("OS_DESKTOP_PID", None)
    env.pop("OS_DESKTOP_SUSPENDED", None)
    if env_extra:
        env.update(env_extra)

    proc = subprocess.Popen(
        argv,
        stdin=slave_fd,
        stdout=slave_fd,
        stderr=slave_fd,
        env=env,
        close_fds=True,
        start_new_session=True,
    )
    os.close(slave_fd)

    buf = bytearray()
    step_idx = 0
    deadline = time.monotonic() + timeout

    try:
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise AssertionError(
                    f"PTY timed out at step {step_idx}/{len(interactions)}. "
                    f"Last output tail: {bytes(buf[-800:]).decode('utf-8', 'replace')!r}"
                )
            rlist, _, _ = select.select([master_fd], [], [], min(0.1, remaining))
            eof = False
            if rlist:
                try:
                    chunk = os.read(master_fd, 4096)
                except OSError:
                    chunk = b""
                if chunk:
                    buf.extend(chunk)
                else:
                    eof = True

            if step_idx < len(interactions):
                wait_for, send_bytes = interactions[step_idx]
                decoded = bytes(buf).decode("utf-8", "replace")
                if wait_for in decoded:
                    if send_bytes:
                        os.write(master_fd, send_bytes)
                    step_idx += 1
                    continue

            if eof or (proc.poll() is not None and not rlist):
                break
    finally:
        try:
            os.close(master_fd)
        except OSError:
            pass
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=3)

    return proc.returncode, bytes(buf).decode("utf-8", "replace")


class TestReturnToTuiFromBash(unittest.TestCase):
    def test_version_and_help_include_resume(self):
        ver = subprocess.check_output([BIN, "--version"], text=True)
        self.assertIn("1.3.2", ver)
        hlp = subprocess.check_output([BIN, "--help"], text=True)
        self.assertIn("--resume", hlp)
        self.assertIn("--no-pty-exit-return", hlp)
        self.assertIn("--scheme", hlp)
        self.assertIn("--guide", hlp)
        self.assertIn("9  Interactive Help", hlp)
        self.assertIn("Ctrl+B", hlp)

    def test_ctrl_b_suspend_to_bash_and_return_with_tui_function(self):
        # Load the tui() function from ~/.bashrc inside the suspended bash, then run tui to return
        rc, out = run_in_pty(
            [BIN],
            [
                ("ALPINE OS DESKTOP", b"\x02"),  # Ctrl+B -> suspend to bash
                ("Dropped to interactive bash", b"source ~/.bashrc >/dev/null 2>&1; tui\n"),
                ("Resumed ALPINE OS DESKTOP from bash", b"\x11"),  # Ctrl+Q -> quit
            ],
            timeout=12.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("Exited ALPINE OS DESKTOP", out)
        last_tab_file = Path(f"/tmp/os-desktop-{os.getuid()}.last-tab")
        self.assertTrue(last_tab_file.is_file())
        self.assertEqual(last_tab_file.read_text().strip(), "1")

    def test_embedded_pty_terminal_tui_command_returns_via_sigusr1(self):
        rc, out = run_in_pty(
            [BIN, "--term"],
            [
                ("8:Terminal", f"{TUI_SH}\n".encode()),
                ("Returned to TUI from bash", b"\x11"),  # Ctrl+Q -> quit
            ],
            timeout=12.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("Returned to TUI from bash", out)

    def test_resume_flag_restores_saved_tab(self):
        last_tab_file = Path(f"/tmp/os-desktop-{os.getuid()}.last-tab")
        last_tab_file.write_text("2\n", encoding="utf-8")
        rc, out = run_in_pty(
            [BIN, "--resume"],
            [
                ("ALPINE OS DESKTOP", b"\x11"),  # Ctrl+Q -> quit
            ],
            timeout=10.0,
        )
        self.assertEqual(rc, 0)
        self.assertEqual(last_tab_file.read_text().strip(), "2")

    def test_pty_bash_exit_returns_to_tui(self):
        rc, out = run_in_pty(
            [BIN, "--term"],
            [
                ("LIVE PTY bash", b"exit\n"),
                ("PTY bash exited", b"\x11"),  # Ctrl+Q -> quit
            ],
            timeout=12.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("PTY bash exited", out)
        self.assertNotIn("Terminal [EXITED]", out)

    def test_pty_bash_ctrld_returns_to_tui(self):
        rc, out = run_in_pty(
            [BIN, "--term"],
            [
                ("$ ", b"\x04"),  # Ctrl+D at bash prompt -> EOF -> return to TUI
                ("PTY bash exited", b"\x11"),  # Ctrl+Q -> quit
            ],
            timeout=12.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("PTY bash exited", out)

    def test_pty_bash_reopen_after_exit(self):
        rc, out = run_in_pty(
            [BIN, "--term"],
            [
                ("LIVE PTY bash", b"exit\n"),
                ("PTY bash exited", b"8"),  # Reopen Tab 8 -> fresh bash PTY
                ("LIVE PTY bash", b"echo REOPEN_OK_123\n"),
                ("REOPEN_OK_123", b"\x1bq"),  # Alt+Q -> quit from live PTY
            ],
            timeout=12.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("REOPEN_OK_123", out)

    def test_pty_bash_no_exit_return_flag(self):
        rc, out = run_in_pty(
            [BIN, "--term", "--no-pty-exit-return"],
            [
                ("LIVE PTY bash", b"exit\n"),
                ("EXITED] (r:Restart", b"\x1bq"),  # Alt+Q -> quit
            ],
            timeout=12.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("EXITED] (r:Restart", out)

    def test_pty_scheme_flag_and_cycle(self):
        rc, out = run_in_pty(
            [BIN, "--term", "--scheme", "dracula"],
            [
                ("[dracula]", b"\x1d"),                    # Ctrl+] -> Scroll/Cmd mode
                ("SCROLL/CMD MODE", b"t"),                  # t -> cycle to gruvbox
                ("PTY color scheme: gruvbox", b"\x1bq"),    # Alt+Q -> quit
            ],
            timeout=12.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("[dracula]", out)
        self.assertIn("PTY color scheme: gruvbox", out)

    def test_pty_truecolor_and_utf8_halfblock(self):
        cmd = (
            "printf 'CT=%s ' \"$COLORTERM\"; "
            "printf '\\033[38;2;255;100;0m\\033[48;2;0;120;255m\\xe2\\x96\\x80\\033[0m'; "
            "echo ' HALF_OK'\n"
        ).encode()
        rc, out = run_in_pty(
            [BIN, "--term"],
            [
                ("LIVE PTY bash", cmd),
                ("HALF_OK", b"\x1bq"),
            ],
            timeout=12.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("CT=truecolor", out)
        self.assertIn("▀", out)
        self.assertIn("HALF_OK", out)

    def test_pty_chafa_renders_png(self):
        import struct, tempfile, zlib
        def make_png(path):
            def chunk(tag, data):
                return struct.pack("!I", len(data)) + tag + data + struct.pack("!I", zlib.crc32(tag + data) & 0xffffffff)
            ihdr = struct.pack("!IIBBBBB", 2, 2, 8, 2, 0, 0, 0)
            raw = (b"\x00\xff\x00\x00\x00\xff\x00"
                   b"\x00\x00\x00\xff\xff\xff\x00")
            idat = zlib.compress(raw)
            with open(path, "wb") as f:
                f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b""))

        with tempfile.NamedTemporaryFile(suffix=".png", delete=False) as tf:
            png_path = tf.name
        try:
            make_png(png_path)
            cmd = f"chafa -f symbols --symbols=half -s 8x4 {png_path} && echo CHAFA_DONE\n".encode()
            rc, out = run_in_pty(
                [BIN, "--term"],
                [
                    ("LIVE PTY bash", cmd),
                    ("CHAFA_DONE", b"\x1bq"),
                ],
                timeout=12.0,
            )
            self.assertEqual(rc, 0)
            self.assertIn("CHAFA_DONE", out)
            self.assertTrue(
                any(ch in out for ch in ("█", "▀", "▄", "▌", "▐", "░", "▒", "▓"))
                or "\x1b[48;5;" in out
            )
        finally:
            if os.path.exists(png_path):
                os.remove(png_path)

    def test_help_workspace_tab9_and_topic_navigation(self):
        rc, out = run_in_pty(
            [BIN, "--guide"],
            [
                ("Quick Start & Overview", b"j"),
                ("Global Navigation, Mouse & Keyboard Shortcuts", b"\x11"),  # Ctrl+Q -> quit
            ],
            timeout=10.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("9:Help", out)
        self.assertIn("Quick Start & Screen Layout", out)
        self.assertIn("Global Navigation, Mouse & Keyboard Shortcuts", out)

    def test_help_modal_detailed_guide(self):
        rc, out = run_in_pty(
            [BIN],
            [
                ("ALPINE OS DESKTOP", b"?"),
                ("WORKSPACES (HOW TO USE EACH TAB)", b"\x1b"),  # Esc -> close modal
                ("9/?:Help", b"\x11"),  # Ctrl+Q -> quit
            ],
            timeout=10.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("Help & Detailed User Guide", out)

    def test_command_palette_help_opens_tab9(self):
        rc, out = run_in_pty(
            [BIN],
            [
                ("ALPINE OS DESKTOP", b":"),
                ("Command Palette", b"help\n"),
                ("Quick Start & Screen Layout", b"\x11"),  # Ctrl+Q -> quit
            ],
            timeout=10.0,
        )
        self.assertEqual(rc, 0)
        self.assertIn("9:Help", out)


if __name__ == "__main__":
    unittest.main()
