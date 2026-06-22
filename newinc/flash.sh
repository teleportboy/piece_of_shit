#!/bin/bash
# Build + flash the stand to the LPC824 via J-Link, then run it.
#   ./flash.sh           build Release and flash
#   ./flash.sh Debug     build Debug and flash
set -e
cd "$(dirname "$0")"
./build.sh "${1:-Release}"
echo ">>> Flashing via J-Link (SWD)..."
JLinkExe -CommandFile tools/flash.jlink -ExitOnError 1 -NoGui 1 2>&1 \
    | grep -iE "programming|verify|o\.k\.|error|flash download" | tail -8
echo ">>> Done. View logs:  ./tools/rtt.sh   (RTT/JTAG)   or   tools/canet_read.py  (RS485)"
