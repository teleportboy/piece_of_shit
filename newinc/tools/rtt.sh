#!/bin/bash
# Live-view SEGGER RTT (channel 0) from the running stand over J-Link/SWD.
#   ./tools/rtt.sh [logfile]
# Captures to a file and tails it. Ctrl-C to stop.
OUT=${1:-/tmp/incv3_rtt.log}
: > "$OUT"
JLinkRTTLogger -Device LPC824M201 -If SWD -Speed 4000 -RTTChannel 0 "$OUT" >/dev/null 2>&1 &
LP=$!
trap 'kill $LP 2>/dev/null' EXIT
sleep 1
echo "# RTT -> $OUT  (Ctrl-C to stop)"
tail -f "$OUT"
