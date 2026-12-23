#!/usr/bin/env python3
"""镜像构建工具: 把一个目录格式化为 TSFS v1 镜像.

磁盘布局 (块大小 4096):
  block 0                     超级块
  block 1..                   block 位图
  ...                         inode 位图
  ...                         inode 表 (inode 1 = 根目录)
  ...                         数据块区
  total_blocks - 1            备份超级块
"""

import argparse
import os
import stat
import struct
import sys
import time
import zlib

BLOCK_SIZE = 4096
INODE_SIZE = 128
MAGIC = 0x53465354
VERSION = 1
MAX_NAME = 255
DIRECT_BLOCKS = 12
PTRS_PER_BLOCK = BLOCK_SIZE // 4
ROOT_INODE = 1

FT_REG = 1
FT_DIR = 2
S_IFDIR = 0o040000
S_IFREG = 0o100000

SUPERBLOCK_FMT = "<18I"  # 18 个 uint32 = 72 字节, 与 tsfs.h 偏移一致
INODE_FMT = "<HHIIIIII15I"


def align4(n: int) -> int:
    return (n + 3) & ~3


class TsfsBuilder:
    def __init__(self, size_bytes: int, inode_count: int):
        if size_bytes % BLOCK_SIZE != 0:
            raise ValueError("镜像大小必须是 4096 的整数倍")
        self.block_count = size_bytes // BLOCK_SIZE
        self.inode_count = inode_count
        if self.block_count < 64:
            raise ValueError("镜像太小")
        if inode_count < 2:
            raise ValueError("inode 数量至少为 2")

        self.block_bitmap_blocks = (self.block_count + BLOCK_SIZE * 8 - 1) // (BLOCK_SIZE * 8)
        self.inode_bitmap_blocks = (inode_count + BLOCK_SIZE * 8 - 1) // (BLOCK_SIZE * 8)
        self.inode_table_blocks = (inode_count * INODE_SIZE + BLOCK_SIZE - 1) // BLOCK_SIZE

        self.block_bitmap_start = 1
        self.inode_bitmap_start = self.block_bitmap_start + self.block_bitmap_blocks
        self.inode_table_start = self.inode_bitmap_start + self.inode_bitmap_blocks
        self.data_start = self.inode_table_start + self.inode_table_blocks
        self.backup_superblock = self.block_count - 1

        if self.data_start >= self.backup_superblock:
            raise ValueError("元数据区超出镜像大小, 请增大镜像")

        self.image = bytearray(self.block_count * BLOCK_SIZE)
        self.inode_bitmap = bytearray(self.inode_bitmap_blocks * BLOCK_SIZE)
        self.block_bitmap = bytearray(self.block_bitmap_blocks * BLOCK_SIZE)
        self.inode_data = bytearray(self.inode_count * INODE_SIZE)

        self.free_blocks = self.block_count
        self.free_inodes = inode_count
        self.alloc_hint = self.data_start

        # 超级块、位图、inode 表、备份超级块均视为已占用
        for b in range(0, self.data_start):
            self._mark_block_used(b)
        self._mark_block_used(self.backup_superblock)

        self.inodes = []
        self.dir_nodes = []

    def _block_used(self, b: int) -> bool:
        return bool(self.block_bitmap[b >> 3] & (1 << (b & 7)))

    def _mark_block_used(self, b: int) -> None:
        if self._block_used(b):
            return
        self.block_bitmap[b >> 3] |= 1 << (b & 7)
        self.free_blocks -= 1

    def alloc_block(self) -> int:
        for b in range(self.alloc_hint, self.block_count):
            if b == self.backup_superblock:
                continue
            if not self._block_used(b):
                self._mark_block_used(b)
                self.alloc_hint = b + 1
                return b
        self.alloc_hint = self.data_start
        for b in range(self.data_start, self.block_count):
            if b == self.backup_superblock:
                continue
            if not self._block_used(b):
                self._mark_block_used(b)
                return b
        raise RuntimeError("磁盘空间不足")

    def alloc_inode(self) -> int:
        for idx in range(self.inode_count):
            if not (self.inode_bitmap[idx >> 3] & (1 << (idx & 7))):
                self.inode_bitmap[idx >> 3] |= 1 << (idx & 7)
                self.free_inodes -= 1
                return idx + 1
        raise RuntimeError("inode 数量不足, 请增大 --inodes")

    def _pack_inode(self, mode: int, size: int, links: int, blocks: list[int], ts: int) -> bytes:
        size_lo = size & 0xFFFFFFFF
        size_hi = (size >> 32) & 0xFFFFFFFF
        direct = blocks[:DIRECT_BLOCKS] + [0] * (DIRECT_BLOCKS - min(len(blocks), DIRECT_BLOCKS))
        indirect = 0
        double_indirect = 0

        rest = blocks[DIRECT_BLOCKS:]
        if rest:
            indirect_blk = self.alloc_block()
            indirect = indirect_blk
            entries = rest[:PTRS_PER_BLOCK]
            rest = rest[PTRS_PER_BLOCK:]
            self._write_indirect(indirect_blk, entries)

            if rest:
                double_blk = self.alloc_block()
                double_indirect = double_blk
                top_entries = []
                while rest:
                    indirect_blk = self.alloc_block()
                    top_entries.append(indirect_blk)
                    if len(top_entries) > PTRS_PER_BLOCK:
                        raise RuntimeError("单个文件过大")
                    chunk = rest[:PTRS_PER_BLOCK]
                    rest = rest[PTRS_PER_BLOCK:]
                    self._write_indirect(indirect_blk, chunk)
                self._write_indirect(double_blk, top_entries)

        packed = struct.pack(
            INODE_FMT,
            mode, 0, 0, size_lo, links, ts, ts, ts,
            *direct, indirect, double_indirect, size_hi,
        )
        return packed + b"\0" * (INODE_SIZE - len(packed))

    def _write_indirect(self, block: int, entries: list[int]) -> None:
        data = b"".join(struct.pack("<I", e) for e in entries)
        data = data.ljust(BLOCK_SIZE, b"\0")
        self._write_block(block, data[:BLOCK_SIZE])

    def _write_block(self, block: int, data: bytes) -> None:
        assert len(data) <= BLOCK_SIZE
        off = block * BLOCK_SIZE
        self.image[off:off + len(data)] = data

    def _write_inode(self, inode_num: int, raw: bytes) -> None:
        off = (inode_num - 1) * INODE_SIZE
        self.inode_data[off:off + INODE_SIZE] = raw
        self.inodes.append(inode_num)

    def write_file_data(self, data: bytes) -> tuple[list[int], int]:
        blocks = []
        for off in range(0, len(data), BLOCK_SIZE):
            b = self.alloc_block()
            blocks.append(b)
            chunk = data[off:off + BLOCK_SIZE]
            self._write_block(b, chunk)
        return blocks, len(data)

    def _dirent(self, inum: int, name: str, ftype: int) -> bytes:
        name_b = name.encode()
        if len(name_b) > MAX_NAME:
            raise ValueError(f"文件名过长: {name}")
        rec_len = align4(8 + len(name_b))
        head = struct.pack("<IHBB", inum, rec_len, len(name_b), ftype)
        return head + name_b + b"\0" * (rec_len - 8 - len(name_b))

    def build_dir_data(self, entries: list[tuple[int, str, int]]) -> bytes:
        """把目录项按块打包, 末项的 rec_len 延伸到块末 (ext2 约定)."""
        blocks = []
        cur = bytearray()
        last_off = 0

        def finish_block() -> None:
            if len(cur) < BLOCK_SIZE:
                struct.pack_into("<H", cur, last_off + 4, BLOCK_SIZE - last_off)
                cur.extend(b"\0" * (BLOCK_SIZE - len(cur)))
            blocks.append(bytes(cur))

        for inum, name, ftype in entries:
            ent = self._dirent(inum, name, ftype)
            if len(ent) > BLOCK_SIZE:
                raise ValueError(f"目录项过大: {name}")
            if len(cur) + len(ent) > BLOCK_SIZE:
                finish_block()
                cur = bytearray()
                last_off = 0
            last_off = len(cur)
            cur += ent
        if cur:
            finish_block()
        return b"".join(blocks)

    def add_directory(self, path: str, parent_inum: int,
                      entries_out: list[tuple[int, str, int]]) -> int:
        names = sorted(os.listdir(path))
        for name in names:
            if "/" in name or len(name.encode()) > MAX_NAME:
                raise ValueError(f"非法文件名: {name}")

        inode_num = self.alloc_inode()
        entries = [(inode_num, ".", FT_DIR), (parent_inum, "..", FT_DIR)]
        subdirs = 0
        for name in names:
            full = os.path.join(path, name)
            st = os.lstat(full)
            if stat.S_ISDIR(st.st_mode):
                child_entries: list[tuple[int, str, int]] = []
                child_inum = self.add_directory(full, inode_num, child_entries)
                entries.append((child_inum, name, FT_DIR))
                subdirs += 1
            elif stat.S_ISREG(st.st_mode):
                with open(full, "rb") as f:
                    data = f.read()
                blocks, size = self.write_file_data(data)
                ts = int(time.time())
                child_inum = self.alloc_inode()
                raw = self._pack_inode(S_IFREG | 0o644, size, 1, blocks, ts)
                self._write_inode(child_inum, raw)
                entries.append((child_inum, name, FT_REG))
            else:
                raise ValueError(f"不支持的文件类型: {full}")

        ts = int(time.time())
        dir_data = self.build_dir_data(entries)
        blocks, size = self.write_file_data(dir_data)
        raw = self._pack_inode(S_IFDIR | 0o755, size, 2 + subdirs, blocks, ts)
        self._write_inode(inode_num, raw)
        entries_out.extend(entries)
        return inode_num

    def finalize(self, root_inum: int) -> None:
        self._write_block(0, b"\0" * BLOCK_SIZE)
        bitmap_off = self.block_bitmap_start * BLOCK_SIZE
        self.image[bitmap_off:bitmap_off + len(self.block_bitmap)] = self.block_bitmap
        inode_bm_off = self.inode_bitmap_start * BLOCK_SIZE
        self.image[inode_bm_off:inode_bm_off + len(self.inode_bitmap)] = self.inode_bitmap
        inode_off = self.inode_table_start * BLOCK_SIZE
        self.image[inode_off:inode_off + len(self.inode_data)] = self.inode_data

        header = struct.pack(
            SUPERBLOCK_FMT,
            MAGIC, VERSION, BLOCK_SIZE,
            self.block_count, self.inode_count,
            self.free_blocks, self.free_inodes,
            self.block_bitmap_start, self.block_bitmap_blocks,
            self.inode_bitmap_start, self.inode_bitmap_blocks,
            self.inode_table_start, self.inode_table_blocks,
            self.data_start, root_inum, MAX_NAME,
            self.backup_superblock, 0,
        )
        sb = bytearray(header.ljust(BLOCK_SIZE, b"\0"))
        checksum = zlib.crc32(sb) & 0xFFFFFFFF
        header = struct.pack(
            SUPERBLOCK_FMT,
            MAGIC, VERSION, BLOCK_SIZE,
            self.block_count, self.inode_count,
            self.free_blocks, self.free_inodes,
            self.block_bitmap_start, self.block_bitmap_blocks,
            self.inode_bitmap_start, self.inode_bitmap_blocks,
            self.inode_table_start, self.inode_table_blocks,
            self.data_start, root_inum, MAX_NAME,
            self.backup_superblock, checksum,
        )
        sb = header.ljust(BLOCK_SIZE, b"\0")
        self._write_block(0, bytes(sb))
        self._write_block(self.backup_superblock, bytes(sb))


def main() -> int:
    parser = argparse.ArgumentParser(description="Create a TSFS v1 filesystem image")
    parser.add_argument("--root", required=True, help="source root directory")
    parser.add_argument("--output", required=True, help="output image path")
    parser.add_argument("--size-mb", type=int, default=16, help="image size in MiB")
    parser.add_argument("--inodes", type=int, default=1024, help="total inode count")
    args = parser.parse_args()

    if not os.path.isdir(args.root):
        print(f"error: root directory not found: {args.root}", file=sys.stderr)
        return 1
    if args.size_mb <= 0:
        print("error: --size-mb must be positive", file=sys.stderr)
        return 1

    try:
        builder = TsfsBuilder(args.size_mb * 1024 * 1024, args.inodes)
        root_inum = builder.add_directory(args.root, ROOT_INODE, [])
        if root_inum != ROOT_INODE:
            raise RuntimeError("根目录 inode 分配异常")
        builder.finalize(ROOT_INODE)
        os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
        with open(args.output, "wb") as f:
            f.write(builder.image)
    except (ValueError, RuntimeError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1

    used = builder.block_count - builder.free_blocks
    print(f"TSFS image: {args.output} "
          f"({builder.block_count} blocks, {builder.block_count * BLOCK_SIZE // 1024} KiB, "
          f"used {used} blocks, inodes used {builder.inode_count - builder.free_inodes}/{builder.inode_count})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
