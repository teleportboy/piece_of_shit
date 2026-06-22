#!/usr/bin/env python3
"""Render a full-screen TUI snapshot.

Spawns a curses/ratatui-style full-screen program inside a pseudo-terminal, lets it
draw against whatever it talks to, emulates the terminal with pyte, then prints the
resulting screen as plain text. Sends Ctrl-C to quit the child at the end.

Usage:
    tui_snapshot.py <cols> <rows> <seconds> -- <cmd> [args...]
"""
import os
import sys
import time

import pexpect
import pyte


def main() -> int:
    cols = int(sys.argv[1])
    rows = int(sys.argv[2])
    secs = float(sys.argv[3])
    if sys.argv[4] != "--":
        print("expected -- before the command", file=sys.stderr)
        return 2
    cmd = sys.argv[5]
    args = sys.argv[6:]

    screen = pyte.Screen(cols, rows)
    stream = pyte.ByteStream(screen)

    env = {**os.environ, "TERM": "xterm-256color", "COLUMNS": str(cols), "LINES": str(rows)}
    child = pexpect.spawn(cmd, args, dimensions=(rows, cols), encoding=None, env=env)

    end = time.time() + secs
    while time.time() < end:
        try:
            data = child.read_nonblocking(size=8192, timeout=0.2)
            if data:
                stream.feed(data)
        except pexpect.TIMEOUT:
            continue
        except pexpect.EOF:
            break

    try:
        child.sendcontrol("c")
        time.sleep(0.4)
        child.terminate(force=True)
    except Exception:
        pass

    for line in screen.display:
        print(line.rstrip())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
