#ifndef TS_GDT_H
#define TS_GDT_H

#include <stdint.h>

void gdt_init(void);
uint64_t gdt_get_rsp0(void);
void gdt_set_rsp0(uint64_t rsp0);
void enter_user(uint64_t entry, uint64_t user_stack);
void return_to_kernel(void) __attribute__((noreturn));
void exec_switch(void *kern_stack, uint64_t kern_stack_size,
                 uint64_t entry, uint64_t user_sp);

#endif
