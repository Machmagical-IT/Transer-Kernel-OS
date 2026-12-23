#ifndef TS_ELF_H
#define TS_ELF_H

#include <stdint.h>

int elf_load(const void *data, uint32_t size, uint64_t *entry_out);

#endif
