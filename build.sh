#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

BUILD=build
APP_SRC=application/systemd/src
APP_CFLAGS="-m64 -ffreestanding -fno-pie -fno-stack-protector -mno-red-zone \
-mgeneral-regs-only -fno-asynchronous-unwind-tables -O2 -Wall -Wextra -I $APP_SRC"

for tool in nasm gcc ld objcopy python3 make; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "error: $tool not found" >&2
        exit 1
    fi
done

make clean
mkdir -p "$BUILD" rootfs/bin

gcc $APP_CFLAGS -c "$APP_SRC/main.c" -o "$BUILD/systemd_main.o"
gcc $APP_CFLAGS -c "$APP_SRC/lib.c" -o "$BUILD/systemd_lib.o"
gcc $APP_CFLAGS -c "$APP_SRC/start.s" -o "$BUILD/systemd_start.o"
ld -nostdlib -static -Ttext=0x400000 -e _start -o "$BUILD/systemd.elf" \
    "$BUILD/systemd_start.o" "$BUILD/systemd_main.o" "$BUILD/systemd_lib.o"
cp "$BUILD/systemd.elf" rootfs/bin/systemd.tapp

HELLO_SRC=application/hello/src
gcc $APP_CFLAGS -c "$HELLO_SRC/hello.c" -o "$BUILD/hello.o"
gcc $APP_CFLAGS -c "$HELLO_SRC/start.s" -o "$BUILD/hello_start.o"
ld -nostdlib -static -Ttext=0x400000 -e _start -o "$BUILD/hello.elf" \
    "$BUILD/hello_start.o" "$BUILD/hello.o"
cp "$BUILD/hello.elf" rootfs/bin/hello.tapp

COMD_SRC=application/comd/src
gcc $APP_CFLAGS -c "$COMD_SRC/main.c" -o "$BUILD/comd_main.o"
gcc $APP_CFLAGS -c "$COMD_SRC/lib.c" -o "$BUILD/comd_lib.o"
gcc $APP_CFLAGS -c "$COMD_SRC/start.s" -o "$BUILD/comd_start.o"
ld -nostdlib -static -Ttext=0x400000 -e _start -o "$BUILD/comd.elf" \
    "$BUILD/comd_start.o" "$BUILD/comd_main.o" "$BUILD/comd_lib.o"
cp "$BUILD/comd.elf" rootfs/bin/comd.tapp

make image

echo "build ok: $BUILD/disk.img"
