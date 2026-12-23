#ifndef TS_TIMER_H
#define TS_TIMER_H

#include <stdint.h>

#define TIMER_HZ          1000u
#define TIMER_NS_PER_TICK (1000000000ULL / TIMER_HZ)

extern volatile uint64_t real_ticks;
extern volatile uint64_t real_ns;

void timer_init(void);
void timer_irq_handler(void);
uint64_t time_real_ticks(void);
uint64_t time_real_ns(void);
int realTimeInit(void);
int sched_tick(void);

#endif
