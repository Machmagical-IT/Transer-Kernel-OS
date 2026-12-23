#include <stdint.h>
#include "timer.h"
#include "task.h"
#include "idt.h"
#include "pic.h"
#include "pit.h"

volatile uint64_t real_ticks;
volatile uint64_t real_ns;

__attribute__((weak)) int sched_tick(void)
{
    return 0;
}

void timer_irq_handler(void)
{
    real_ticks++;
    real_ns += TIMER_NS_PER_TICK;
    task_time_account(current_task, TIMER_NS_PER_TICK);
    pic_send_eoi(0);
    sched_tick();
}

void timer_init(void)
{
    real_ticks = 0;
    real_ns = 0;
    current_task = 0;
    pic_remap();
    pit_init(TIMER_HZ);
    idt_init();
}

uint64_t time_real_ticks(void)
{
    return real_ticks;
}

uint64_t time_real_ns(void)
{
    return real_ns;
}

int realTimeInit(void)
{
    real_ticks = 0;
    real_ns = 0;
    return (int)real_ticks;
}
