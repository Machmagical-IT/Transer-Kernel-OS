#include <stdint.h>
#include "gdt.h"
#include "kstring.h"

struct tss {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
} __attribute__((packed));

struct gdt_ptr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

static uint64_t gdt[7] __attribute__((aligned(16)));
static struct tss tss __attribute__((aligned(16)));
static uint8_t syscall_stack[16384] __attribute__((aligned(16)));

static uint64_t make_desc(uint64_t base, uint32_t limit, uint8_t access, uint8_t flags)
{
    return (limit & 0xFFFFu) |
           ((base & 0xFFFFFFu) << 16) |
           ((uint64_t)access << 40) |
           (((uint64_t)(limit >> 16) & 0xFu) << 48) |
           ((uint64_t)flags << 52) |
           (((base >> 24) & 0xFFu) << 56);
}

uint64_t gdt_get_rsp0(void)
{
    return tss.rsp0;
}

void gdt_set_rsp0(uint64_t rsp0)
{
    tss.rsp0 = rsp0;
}

void gdt_init(void)
{
    struct gdt_ptr gdtr;

    memset(&tss, 0, sizeof(tss));
    tss.rsp0 = ((uint64_t)(syscall_stack + sizeof(syscall_stack))) & ~0xFULL;
    tss.iomap_base = (uint16_t)sizeof(tss);

    gdt[0] = 0;
    gdt[1] = make_desc(0, 0xFFFFF, 0x9A, 0xA);
    gdt[2] = make_desc(0, 0xFFFFF, 0x92, 0xC);
    gdt[3] = make_desc(0, 0xFFFFF, 0xF2, 0xC);
    gdt[4] = make_desc(0, 0xFFFFF, 0xFA, 0xA);
    gdt[5] = make_desc((uint64_t)(uintptr_t)&tss, sizeof(tss) - 1, 0x89, 0);
    gdt[6] = (uint64_t)(uintptr_t)&tss >> 32;

    gdtr.limit = (uint16_t)(sizeof(gdt) - 1);
    gdtr.base = (uint64_t)(uintptr_t)gdt;

    __asm__ volatile(
        "lgdt %0\n\t"
        "movw $0x28, %%ax\n\t"
        "ltr %%ax\n\t"
        "pushq $0x08\n\t"
        "leaq 1f(%%rip), %%rax\n\t"
        "pushq %%rax\n\t"
        "lretq\n\t"
        "1:\n\t"
        "movw $0x10, %%ax\n\t"
        "movw %%ax, %%ds\n\t"
        "movw %%ax, %%es\n\t"
        "movw %%ax, %%fs\n\t"
        "movw %%ax, %%gs\n\t"
        "movw %%ax, %%ss\n\t"
        :
        : "m"(gdtr)
        : "rax", "memory");
}
