#include <stdint.h>
#include "idt.h"

#define IDT_ENTRIES          256
#define TIMER_VECTOR         0x20
#define SYSCALL_VECTOR       0x80
#define KERNEL_CODE_SELECTOR 0x08
#define IDT_INTERRUPT_GATE   0x8E
#define IDT_SYSCALL_GATE     0xEE

struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

static struct idt_entry idt[IDT_ENTRIES];
static struct idt_ptr idtp;

extern void isr_timer(void);
extern void isr_syscall(void);

void idt_set_gate(uint8_t vector, uint64_t handler, uint16_t selector, uint8_t type_attr)
{
    idt[vector].offset_low = (uint16_t)(handler & 0xFFFF);
    idt[vector].selector = selector;
    idt[vector].ist = 0;
    idt[vector].type_attr = type_attr;
    idt[vector].offset_mid = (uint16_t)((handler >> 16) & 0xFFFF);
    idt[vector].offset_high = (uint32_t)((handler >> 32) & 0xFFFFFFFF);
    idt[vector].reserved = 0;
}

void idt_init(void)
{
    for (int i = 0; i < IDT_ENTRIES; i++) {
        idt[i].offset_low = 0;
        idt[i].selector = 0;
        idt[i].ist = 0;
        idt[i].type_attr = 0;
        idt[i].offset_mid = 0;
        idt[i].offset_high = 0;
        idt[i].reserved = 0;
    }
    idt_set_gate(TIMER_VECTOR, (uint64_t)isr_timer, KERNEL_CODE_SELECTOR, IDT_INTERRUPT_GATE);
    idt_set_gate(SYSCALL_VECTOR, (uint64_t)isr_syscall, KERNEL_CODE_SELECTOR, IDT_SYSCALL_GATE);
    idtp.limit = (uint16_t)(sizeof(idt) - 1);
    idtp.base = (uint64_t)&idt;
    __asm__ volatile("lidt %0" : : "m"(idtp));
}
