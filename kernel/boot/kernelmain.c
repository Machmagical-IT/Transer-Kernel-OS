#include <stdint.h>
#include "timer.h"
#include "task.h"

#define VGA_COLS 80
#define VGA_ATTR 0x0A //color: black on green background
#define BOOTINFO_ADDR 0x5000
#define BOOTINFO_MAGIC 0x4F535542u

static volatile uint16_t *const vga = (volatile uint16_t *)0xB8000;

static void putc_at(int row, int col, char c)
{
    vga[row * VGA_COLS + col] = (uint16_t)((VGA_ATTR << 8) | (uint8_t)c);
}

static void print(int row, int col, const char *s)
{
    while (*s && col < VGA_COLS)
        putc_at(row, col++, *s++);
}

static void print_hex(int row, int col, uint64_t value)
{
    static const char digits[] = "0123456789ABCDEF";

    print(row, col, "0x");
    for (int i = 60; i >= 0; i -= 4)
        putc_at(row, col + 2 + (60 - i) / 4, digits[(value >> i) & 0xF]);
}

void kmain(uint64_t bootinfo)
{
    print(0, 0, "[######");

    if ((uint32_t)*(volatile uint32_t *)BOOTINFO_ADDR == BOOTINFO_MAGIC) {
        print(1, 0, "#######]");
        print_hex(1, 15, bootinfo);
    } else {
        print(1, 0, "x]E1 of 2 steps :(");
    }

    timer_init();
    __asm__ volatile("sti");

    int i = 0;
    int time_real = realTimeInit();
    (void)time_real;
    while (sched_tick()){
        //调度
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
