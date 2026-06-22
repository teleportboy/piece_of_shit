#!/bin/bash
# Build the IncV3 ISM330DLC register-dump stand.
#   ./build.sh           -> Release build
#   ./build.sh Debug     -> Debug build
set -e
cd "$(dirname "$0")"

BUILD_DIR=build
BUILD_TYPE=${1:-Release}

cmake -S . -B "$BUILD_DIR" \
    -DCMAKE_TOOLCHAIN_FILE=arm-none-eabi-lpc824.cmake \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" >/dev/null

# portable CPU count (Linux: nproc, macOS: sysctl, fallback: 4)
JOBS=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
cmake --build "$BUILD_DIR" -j"$JOBS"

echo ""
echo "==================================================="
BIN="$BUILD_DIR/incv3stand.bin"
if [ -f "$BIN" ]; then
    SZ=$(stat -c%s "$BIN" 2>/dev/null || stat -f%z "$BIN")  # GNU stat || BSD/macOS stat
    echo "  incv3stand.bin = ${SZ} bytes  (flash limit 32768)"
    echo "  -> $BIN"
fi
echo "==================================================="
