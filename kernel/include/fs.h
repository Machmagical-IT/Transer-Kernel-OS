#ifndef TS_FS_H
#define TS_FS_H

#include <stdint.h>

int fs_init(void);
int fs_read_file(const char *path, void *buf, uint32_t cap, uint32_t *out_len);
int fs_list_dir(const char *path, char *name_buf, uint32_t name_cap,
                char **ptrs, int max_ptrs);

#endif
