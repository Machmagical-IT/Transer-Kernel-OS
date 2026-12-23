#include <stdint.h>
#include "timer.h"
#include "task.h"
#include "gdt.h"
#include "fs.h"

void pmm_init(void);

#define VGA_COLS 80
#define VGA_ATTR 0x0A
#define BOOTINFO_ADDR 0x5000
#define BOOTINFO_MAGIC 0x4F535542u

static volatile uint16_t *const vga = (volatile uint16_t *)0xB8000;

static int bar_row = 0;
static int bar_col = 1;

static void putc_at(int row, int col, char c)
{
    vga[row * VGA_COLS + col] = (uint16_t)((VGA_ATTR << 8) | (uint8_t)c);
}

static void print(int row, int col, const char *s)
{
    while (*s && col < VGA_COLS)
        putc_at(row, col++, *s++);
}

static void bar_tick(void)
{
    if (bar_col < VGA_COLS - 2)
        putc_at(bar_row, bar_col++, '#');
}

static void bar_done(void)
{
    putc_at(bar_row, bar_col, ']');
}

void kmain(uint64_t bootinfo)
{
    (void)bootinfo;
    putc_at(bar_row, 0, '[');

    if ((uint32_t)*(volatile uint32_t *)BOOTINFO_ADDR == BOOTINFO_MAGIC) {
        bar_tick();
    } else {
        putc_at(bar_row, bar_col, 'x');
        print(1, 0, "]E1 of 2 steps :(");
        for (;;) __asm__ volatile("hlt");
    }

    pmm_init();
    bar_tick();

    gdt_init();
    fs_init();

    timer_init();
    bar_tick();

    __asm__ volatile("sti");
    bar_tick();

    int time_real = realTimeInit();
    (void)time_real;
    bar_tick();

    bar_done();
    uint64_t start = time_real_ticks();
    while (time_real_ticks() - start < 1000u) {
        __asm__ volatile("hlt");
    }

    int i = 0;
    while (sched_tick()){
        if(i == 0){
            int task_id = run_systemd();
            (void)task_id;
        }
        else if(i == 49500)
            i = 1;
        else{
            struct context ctx = save_context();
            int *task_id_lists_real_time = list_task_id_real_time();
            int time_min = 0x7FFFFFFF;
            int task_id_min = -1;
            for(int j = 0; j < 50000; ++j){
                if(task_id_lists_real_time[j] < time_min){
                    time_min = task_id_lists_real_time[j];
                    task_id_min = j;
                }
                else{
                    continue;
                }
            }
            if(task_id_min >= 0){
                run_task(task_id_min);
                task = ctx.context;
            }
        }
        i++;
    }

    for (;;)
        __asm__ volatile("hlt");
}
