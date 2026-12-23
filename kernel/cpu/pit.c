#include <stdint.h>
#include "pit.h"

#define PIT_FREQ 1193182u
#define PIT_CMD  0x43
#define PIT_CH0  0x40

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

void pit_init(uint32_t hz)
{
    uint32_t divisor = PIT_FREQ / hz;
    outb(PIT_CMD, 0x36);
    outb(PIT_CH0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CH0, (uint8_t)((divisor >> 8) & 0xFF));
}
