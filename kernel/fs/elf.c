#include <stdint.h>
#include "elf.h"
#include "kstring.h"

#define ELF_MAGIC 0x464C457Fu
#define PT_LOAD   1u

struct elf64_ehdr {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} __attribute__((packed));

struct elf64_phdr {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} __attribute__((packed));

int elf_load(const void *data, uint32_t size, uint64_t *entry_out)
{
    const uint8_t *raw = data;
    const struct elf64_ehdr *eh;
    const uint8_t *ph;

    if (!data || size < sizeof(struct elf64_ehdr))
        return -1;
    eh = (const struct elf64_ehdr *)data;

    if (*(const uint32_t *)raw != ELF_MAGIC)
        return -1;
    if (raw[4] != 2 || raw[5] != 1)
        return -1;
    if (eh->e_machine != 0x3Eu || eh->e_type != 2)
        return -1;
    if (eh->e_phentsize != sizeof(struct elf64_phdr))
        return -1;
    if (eh->e_phoff + (uint64_t)eh->e_phnum * eh->e_phentsize > size)
        return -1;

    ph = raw + eh->e_phoff;
    for (uint16_t i = 0; i < eh->e_phnum; i++) {
        const struct elf64_phdr *p =
            (const struct elf64_phdr *)(ph + (uint64_t)i * eh->e_phentsize);

        if (p->p_type != PT_LOAD)
            continue;
        if (p->p_offset + p->p_filesz > size)
            return -1;
        if (p->p_filesz > p->p_memsz)
            return -1;
        if (p->p_vaddr < 0x200000u ||
            p->p_vaddr + p->p_memsz > 0x40000000u)
            return -1;

        memcpy((void *)(uintptr_t)p->p_vaddr, raw + p->p_offset, p->p_filesz);
        if (p->p_memsz > p->p_filesz)
            memset((void *)(uintptr_t)(p->p_vaddr + p->p_filesz), 0,
                   p->p_memsz - p->p_filesz);
    }

    if (entry_out)
        *entry_out = eh->e_entry;
    return 0;
}
