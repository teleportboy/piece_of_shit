#!/usr/bin/env python3
"""Read the stand's RS485 text output via a USR-CANET200 (RS485<->Ethernet) bridge.

The stand sends human-readable log lines over UART0 / RS485 at 115200 8N1.
The CANET200 forwards the RS485 serial port to a TCP socket.

Usage:
    tools/canet_read.py [host] [port]

Defaults: host=10.11.12.19  port=20003   (override to match YOUR CANET200).
Configure the CANET200 serial side as 115200, 8, None, 1; socket as TCP server.
"""
import socket
import sys

host = sys.argv[1] if len(sys.argv) > 1 else "10.11.12.19"
port = int(sys.argv[2]) if len(sys.argv) > 2 else 20003

print(f"# connecting to CANET200 {host}:{port} (RS485 @ 115200 8N1)...", file=sys.stderr)
sock = socket.create_connection((host, port), timeout=10)
print("# connected — reading RS485 text (Ctrl-C to stop)", file=sys.stderr)
try:
    while True:
        data = sock.recv(4096)
        if not data:
            print("# connection closed", file=sys.stderr)
            break
        sys.stdout.write(data.decode("ascii", "replace"))
        sys.stdout.flush()
except KeyboardInterrupt:
    pass
finally:
    sock.close()
