#!/usr/bin/env python3
"""Send commands to the IncV3 device via a USR-CANET200 (RS485<->TCP) bridge and
print whatever the device replies for a few seconds. Scripted smoke-test helper.

Reads command lines from stdin, sends them, then prints responses for --secs.

Usage:
    printf 'ping\\nget xl.odr\\nstream on 5\\n' | tools/canet_cmd.py [--host H] [--port P] [--secs N]
Defaults: host 10.11.12.19, port 20003, secs 6  (RS485 115200 8N1).
"""
import argparse
import select
import socket
import sys
import time

ap = argparse.ArgumentParser()
ap.add_argument("--host", default="10.11.12.19")
ap.add_argument("--port", type=int, default=20003)
ap.add_argument("--secs", type=float, default=6.0)
args = ap.parse_args()

payload = sys.stdin.buffer.read()
sock = socket.create_connection((args.host, args.port), timeout=5)
sock.sendall(payload)
sock.setblocking(False)

end = time.time() + args.secs
while time.time() < end:
    ready, _, _ = select.select([sock], [], [], 0.3)
    if not ready:
        continue
    try:
        chunk = sock.recv(4096)
    except BlockingIOError:
        continue
    except OSError:
        break
    if not chunk:
        break
    sys.stdout.write(chunk.decode("ascii", "replace"))
    sys.stdout.flush()
sock.close()
