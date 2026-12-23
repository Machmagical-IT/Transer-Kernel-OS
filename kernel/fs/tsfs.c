#include <stdint.h>
#include "tsfs.h"
#include "fs.h"
#include "ata.h"
#include "kstring.h"

#define TSFS_SECTORS_PER_BLOCK (TSFS_BLOCK_SIZE / 512u)

static tsfs_superblock_t sb;
static int mounted;

static uint8_t inode_blk[TSFS_BLOCK_SIZE];
static uint8_t ind_buf[TSFS_BLOCK_SIZE];
static uint8_t dind_buf[TSFS_BLOCK_SIZE];
static uint8_t dir_blk[TSFS_BLOCK_SIZE];
static uint8_t file_blk[TSFS_BLOCK_SIZE];

static int tsfs_read_block(uint32_t block, void *buf)
{
    uint32_t lba = TSFS_START_LBA + block * TSFS_SECTORS_PER_BLOCK;

    return ata_read_sectors(lba, TSFS_SECTORS_PER_BLOCK, buf);
}

int fs_init(void)
{
    uint8_t *raw = inode_blk;

    if (mounted)
        return 0;
    if (tsfs_read_block(0, raw) != 0)
        return -1;
    memcpy(&sb, raw, sizeof(sb));

    if (sb.magic != TSFS_MAGIC || sb.version != TSFS_VERSION ||
        sb.block_size != TSFS_BLOCK_SIZE || sb.root_inode == 0)
        return -1;

    mounted = 1;
    return 0;
}

static int tsfs_read_inode(uint32_t inum, tsfs_inode_t *out)
{
    uint64_t off;
    uint32_t block;
    uint32_t boff;

    if (!mounted && fs_init() != 0)
        return -1;
    if (inum == 0 || inum > sb.total_inodes)
        return -1;

    off = (uint64_t)(inum - 1) * TSFS_INODE_SIZE;
    block = sb.inode_table_start + (uint32_t)(off / TSFS_BLOCK_SIZE);
    boff = (uint32_t)(off % TSFS_BLOCK_SIZE);

    if (tsfs_read_block(block, inode_blk) != 0)
        return -1;
    memcpy(out, inode_blk + boff, sizeof(*out));
    return 0;
}

static uint64_t inode_size(const tsfs_inode_t *inode)
{
    return (uint64_t)inode->size_lo | ((uint64_t)inode->size_hi << 32);
}

static uint32_t tsfs_inode_block(const tsfs_inode_t *inode, uint32_t index)
{
    uint32_t ptrs = TSFS_PTRS_PER_BLOCK;

    if (index < TSFS_DIRECT_BLOCKS)
        return inode->blocks[index];

    index -= TSFS_DIRECT_BLOCKS;
    if (index < ptrs) {
        if (!inode->indirect)
            return 0;
        if (tsfs_read_block(inode->indirect, ind_buf) != 0)
            return 0;
        return ((uint32_t *)ind_buf)[index];
    }

    index -= ptrs;
    if (index >= ptrs * ptrs)
        return 0;
    if (!inode->double_indirect)
        return 0;
    if (tsfs_read_block(inode->double_indirect, dind_buf) != 0)
        return 0;

    uint32_t ind = ((uint32_t *)dind_buf)[index / ptrs];
    if (!ind)
        return 0;
    if (tsfs_read_block(ind, ind_buf) != 0)
        return 0;
    return ((uint32_t *)ind_buf)[index % ptrs];
}

static int tsfs_find_in_dir(uint32_t dir_inum, const char *name, uint32_t name_len,
                            uint32_t *out_inum, uint8_t *out_type)
{
    tsfs_inode_t dir;
    uint64_t size;
    uint32_t blocks;

    if (tsfs_read_inode(dir_inum, &dir) != 0)
        return -1;
    if ((dir.mode & TSFS_S_IFMT) != TSFS_S_IFDIR)
        return -1;

    size = inode_size(&dir);
    blocks = (uint32_t)((size + TSFS_BLOCK_SIZE - 1) / TSFS_BLOCK_SIZE);

    for (uint32_t i = 0; i < blocks; i++) {
        uint32_t blk = tsfs_inode_block(&dir, i);
        uint32_t chunk = (uint32_t)(size - (uint64_t)i * TSFS_BLOCK_SIZE);
        uint32_t pos = 0;

        if (chunk > TSFS_BLOCK_SIZE)
            chunk = TSFS_BLOCK_SIZE;
        if (!blk || tsfs_read_block(blk, dir_blk) != 0)
            return -1;

        while (pos + 8 <= chunk) {
            tsfs_dirent_t *de = (tsfs_dirent_t *)(dir_blk + pos);

            if (de->rec_len < 8 || pos + de->rec_len > chunk)
                break;
            if (de->name_len == name_len &&
                memcmp(de->name, name, name_len) == 0) {
                *out_inum = de->inode;
                if (out_type)
                    *out_type = de->file_type;
                return 0;
            }
            pos += de->rec_len;
        }
    }
    return -1;
}

static int tsfs_lookup(const char *path, tsfs_inode_t *out)
{
    uint32_t cur;
    const char *p;

    if (!mounted && fs_init() != 0)
        return -1;
    if (!path)
        return -1;

    cur = sb.root_inode;
    p = path;
    while (*p == '/')
        p++;

    while (*p) {
        const char *start = p;
        uint32_t len;
        uint32_t next;

        while (*p && *p != '/')
            p++;
        len = (uint32_t)(p - start);
        if (len > 0) {
            if (len == 1 && start[0] == '.') {
            } else if (len == 2 && start[0] == '.' && start[1] == '.') {
            } else {
                if (tsfs_find_in_dir(cur, start, len, &next, NULL) != 0)
                    return -1;
                cur = next;
            }
        }
        while (*p == '/')
            p++;
    }
    return tsfs_read_inode(cur, out);
}

int fs_read_file(const char *path, void *buf, uint32_t cap, uint32_t *out_len)
{
    tsfs_inode_t inode;
    uint64_t size;
    uint32_t blocks;
    uint32_t copied = 0;
    uint8_t *dst = buf;

    if (!mounted && fs_init() != 0)
        return -1;
    if (!path || !buf)
        return -1;
    if (tsfs_lookup(path, &inode) != 0)
        return -1;
    if ((inode.mode & TSFS_S_IFMT) != TSFS_S_IFREG)
        return -1;

    size = inode_size(&inode);
    if (size > cap)
        size = cap;
    blocks = (uint32_t)((size + TSFS_BLOCK_SIZE - 1) / TSFS_BLOCK_SIZE);

    for (uint32_t i = 0; i < blocks; i++) {
        uint32_t blk = tsfs_inode_block(&inode, i);
        uint32_t chunk = (uint32_t)(size - (uint64_t)i * TSFS_BLOCK_SIZE);

        if (chunk > TSFS_BLOCK_SIZE)
            chunk = TSFS_BLOCK_SIZE;
        if (!blk || tsfs_read_block(blk, file_blk) != 0)
            return -1;
        memcpy(dst + copied, file_blk, chunk);
        copied += chunk;
    }
    if (out_len)
        *out_len = copied;
    return 0;
}

int fs_list_dir(const char *path, char *name_buf, uint32_t name_cap,
                char **ptrs, int max_ptrs)
{
    tsfs_inode_t dir;
    uint64_t size;
    uint32_t blocks;
    uint32_t used = 0;
    int count = 0;

    if (!mounted && fs_init() != 0)
        return -1;
    if (!path)
        path = "/";
    if (tsfs_lookup(path, &dir) != 0)
        return -1;
    if ((dir.mode & TSFS_S_IFMT) != TSFS_S_IFDIR)
        return -1;

    size = inode_size(&dir);
    blocks = (uint32_t)((size + TSFS_BLOCK_SIZE - 1) / TSFS_BLOCK_SIZE);

    for (uint32_t i = 0; i < blocks; i++) {
        uint32_t blk = tsfs_inode_block(&dir, i);
        uint32_t chunk = (uint32_t)(size - (uint64_t)i * TSFS_BLOCK_SIZE);
        uint32_t pos = 0;

        if (chunk > TSFS_BLOCK_SIZE)
            chunk = TSFS_BLOCK_SIZE;
        if (!blk || tsfs_read_block(blk, dir_blk) != 0)
            return -1;

        while (pos + 8 <= chunk) {
            tsfs_dirent_t *de = (tsfs_dirent_t *)(dir_blk + pos);

            if (de->rec_len < 8 || pos + de->rec_len > chunk)
                break;
            if (de->name_len > 0 &&
                !(de->name_len == 1 && de->name[0] == '.') &&
                !(de->name_len == 2 && de->name[0] == '.' && de->name[1] == '.')) {
                if (count < max_ptrs &&
                    used + de->name_len + 1 <= name_cap) {
                    char *dst = name_buf + used;

                    memcpy(dst, de->name, de->name_len);
                    dst[de->name_len] = '\0';
                    ptrs[count] = dst;
                    used += de->name_len + 1;
                    count++;
                }
            }
            pos += de->rec_len;
        }
    }
    if (count < max_ptrs)
        ptrs[count] = 0;
    return count;
}
