#ifndef TSFS_H
#define TSFS_H

#include <stdint.h>

//TSFS

#define TSFS_MAGIC          0x53465354u
#define TSFS_VERSION        1u
#define TSFS_BLOCK_SIZE     4096u
#define TSFS_INODE_SIZE     128u
#define TSFS_MAX_NAME       255u
#define TSFS_DIRECT_BLOCKS  12u
#define TSFS_PTRS_PER_BLOCK (TSFS_BLOCK_SIZE / sizeof(uint32_t))
#define TSFS_ROOT_INODE     1u

#define TSFS_START_LBA      32776u

#define TSFS_FT_UNKNOWN     0
#define TSFS_FT_REG         1
#define TSFS_FT_DIR         2
#define TSFS_FT_SYMLINK     3

#define TSFS_S_IFMT         0170000
#define TSFS_S_IFDIR        0040000
#define TSFS_S_IFREG        0100000
#define TSFS_S_IFLNK        0120000

typedef struct __attribute__((packed)) tsfs_superblock {
    uint32_t magic;
    uint32_t version;
    uint32_t block_size;
    uint32_t total_blocks;
    uint32_t total_inodes;
    uint32_t free_blocks;
    uint32_t free_inodes;
    uint32_t block_bitmap_start;
    uint32_t block_bitmap_blocks;
    uint32_t inode_bitmap_start;
    uint32_t inode_bitmap_blocks;
    uint32_t inode_table_start;
    uint32_t inode_table_blocks;
    uint32_t data_start;
    uint32_t root_inode;
    uint32_t max_name_len;
    uint32_t backup_superblock;
    uint32_t checksum; /* CRC32, 计算时本字段视为 0, 覆盖整个 4KiB 超级块 */
    uint8_t  reserved[TSFS_BLOCK_SIZE - 72];
} tsfs_superblock_t;

typedef struct __attribute__((packed)) tsfs_inode {
    uint16_t mode;
    uint16_t uid;
    uint32_t gid;
    uint32_t size_lo;
    uint32_t links_count;
    uint32_t atime;
    uint32_t mtime;
    uint32_t ctime;
    uint32_t blocks[TSFS_DIRECT_BLOCKS];
    uint32_t indirect;
    uint32_t double_indirect;
    uint32_t size_hi;
    uint8_t  reserved[40];
} tsfs_inode_t;

typedef struct __attribute__((packed)) tsfs_dirent {
    uint32_t inode;
    uint16_t rec_len;
    uint8_t  name_len;
    uint8_t  file_type;
    char     name[];
} tsfs_dirent_t;

#endif
