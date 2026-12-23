#!/usr/bin/env python3
"""把引导扇区、内核与 TSFS 镜像合成为单盘 disk.img.

布局 (512 字节 LBA):
  LBA 0          引导扇区 (512B)
  LBA 1..32768   内核槽位, kernel.bin 补齐到 16MiB
  LBA 32776 起   TSFS 镜像 (4KiB 对齐)
"""

import argparse
import os
import sys

SECTOR_SIZE = 512
KERNEL_SLOT_SECTORS = 32768  # 内核槽位固定 16MiB
KERNEL_SECTORS_OFF = 0x1F0   # 引导扇区中 kernel_sectors 字段偏移
MAX_KERNEL_BYTES = 0x60000   # 与 tbtx64.s 中 0x10000 开始的暂存区一致
TSFS_START_LBA = 32776       # 与 tsfs.h 中 TSFS_START_LBA 一致


def read_file(path: str) -> bytes:
    with open(path, "rb") as f:
        return f.read()


def main() -> int:
    parser = argparse.ArgumentParser(description="Assemble bootable disk image")
    parser.add_argument("--boot", required=True, help="512-byte boot sector binary")
    parser.add_argument("--kernel", required=True, help="raw kernel binary")
    parser.add_argument("--tsfs", required=True, help="TSFS filesystem image")
    parser.add_argument("--output", required=True, help="output disk image")
    args = parser.parse_args()

    boot = read_file(args.boot)
    kernel = read_file(args.kernel)
    tsfs = read_file(args.tsfs)

    if len(boot) > SECTOR_SIZE:
        print(f"error: boot sector is {len(boot)} bytes (> {SECTOR_SIZE})", file=sys.stderr)
        return 1
    kernel_slot = KERNEL_SLOT_SECTORS * SECTOR_SIZE
    if len(kernel) > kernel_slot:
        print(f"error: kernel is {len(kernel)} bytes (> 16MiB slot)", file=sys.stderr)
        return 1
    if len(kernel) > MAX_KERNEL_BYTES:
        print(f"error: kernel is {len(kernel)} bytes (> {MAX_KERNEL_BYTES} staging buffer)", file=sys.stderr)
        return 1
    if len(kernel) == 0:
        print("error: kernel is empty", file=sys.stderr)
        return 1

    boot = bytearray(boot.ljust(SECTOR_SIZE, b"\0"))
    kernel_sectors = (len(kernel) + SECTOR_SIZE - 1) // SECTOR_SIZE
    boot[KERNEL_SECTORS_OFF:KERNEL_SECTORS_OFF + 2] = kernel_sectors.to_bytes(2, "little")

    image = bytearray()
    image += bytes(boot)
    image += kernel.ljust(kernel_slot, b"\0")

    tsfs_offset = TSFS_START_LBA * SECTOR_SIZE
    if len(image) > tsfs_offset:
        print("error: kernel slot overlaps TSFS start", file=sys.stderr)
        return 1
    image += b"\0" * (tsfs_offset - len(image))
    image += tsfs

    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
    with open(args.output, "wb") as f:
        f.write(image)
    print(f"disk image: {args.output} ({len(image)} bytes, TSFS @ LBA {TSFS_START_LBA})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
