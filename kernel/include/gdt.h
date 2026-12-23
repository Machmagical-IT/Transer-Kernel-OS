#ifndef TS_GDT_H
#define TS_GDT_H

#include <stdint.h>

void gdt_init(void);
void enter_user(uint64_t entry, uint64_t user_stack);
void return_to_kernel(void) __attribute__((noreturn));

#endif
