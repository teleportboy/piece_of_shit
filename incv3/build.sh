#!/bin/bash
set -e

cd "$(dirname "$0")"

BUILD_DIR=build

if [ ! -f "$BUILD_DIR/Makefile" ]; then
    echo ">>> Конфигурация CMake..."
    mkdir -p "$BUILD_DIR"
    cd "$BUILD_DIR"
    cmake -DCMAKE_TOOLCHAIN_FILE=../arm-none-eabi-lpc824.cmake -DCMAKE_BUILD_TYPE=Release ..
else
    cd "$BUILD_DIR"
fi

echo ">>> Сборка..."
make -j$(nproc) VERBOSE=1 2>&1 | tail -40

echo ""
echo "========================================"
echo "  BOOT: $(stat -c%s boot/incv3_boot.bin) / 9216 байт ($(( $(stat -c%s boot/incv3_boot.bin) * 100 / 9216 ))%)"
echo "  APP:  $(stat -c%s app/incv3_app.bin) / 23040 байт ($(( $(stat -c%s app/incv3_app.bin) * 100 / 23040 ))%)"
echo "========================================"
