#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v nasm >/dev/null 2>&1; then
    echo "error: nasm not found" >&2
    exit 1
fi

if ! command -v qemu-system-x86_64 >/dev/null 2>&1; then
    echo "error: qemu-system-x86_64 not found" >&2
    exit 1
fi

make image

exec qemu-system-x86_64 \
    -drive format=raw,file=build/disk.img,if=ide \
    -m 256M \
    -no-reboot \
    -no-shutdown \
    "$@"
