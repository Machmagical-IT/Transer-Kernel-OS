#include <stdint.h>
#include "task.h"
#include "timer.h"
#include "fs.h"
#include "elf.h"
#include "gdt.h"

#define MAX_TASKS       64
#define TASK_LIST_SIZE  50000
#define QUOTA_WINDOW    100
#define QUOTA_MAX_RUNS  5
#define TASK_STACK_SIZE 16384

static struct task task_table[MAX_TASKS];
static int task_real_time_list[TASK_LIST_SIZE];
static int task_run_counts[MAX_TASKS];
static int task_count;
static int quota_window_rounds;
static uint64_t scheduler_rsp;
static uint8_t systemd_stack[TASK_STACK_SIZE] __attribute__((aligned(16)));
static uint8_t systemd_elf_buf[65536] __attribute__((aligned(16)));
static uint8_t systemd_user_stack[65536] __attribute__((aligned(16)));

struct task *task;

static uint64_t init_task_stack(uint8_t *stack, uint64_t size, void (*entry)(void))
{
    uint64_t top = ((uint64_t)stack + size) & ~0xFULL;
    uint64_t *sp = (uint64_t *)(top - 64);

    sp[0] = 0;
    sp[1] = 0;
    sp[2] = 0;
    sp[3] = 0;
    sp[4] = 0;
    sp[5] = 0;
    sp[6] = (uint64_t)entry;
    sp[7] = 0;
    return (uint64_t)sp;
}

static void yield_to_scheduler(void)
{
    struct task *cur = current_task;

    if (!cur)
        return;
    context_switch(&cur->rsp, scheduler_rsp);
}

static void systemd_entry(void)
{
    uint32_t len = 0;
    uint64_t entry = 0;

    if (fs_read_file("bin/systemd.tapp", systemd_elf_buf,
                     sizeof(systemd_elf_buf), &len) == 0 &&
        elf_load(systemd_elf_buf, len, &entry) == 0) {
        uint64_t sp = ((uint64_t)(systemd_user_stack + sizeof(systemd_user_stack)))
                      & ~0xFULL;

        enter_user(entry, sp);
    }
    for (;;)
        yield_to_scheduler();
}

int sched_tick(void)
{
    return 1;
}

int run_systemd(void)
{
    struct task *t = &task_table[0];

    t->rsp = init_task_stack(systemd_stack, TASK_STACK_SIZE, systemd_entry);
    t->pid = 1;
    t->runtime_ns = 0;
    t->vruntime_ns = 0;
    t->slice_ns = 10000000ULL;
    t->wake_ns = 0;
    t->stack_base = (uint64_t)systemd_stack;
    t->stack_size = TASK_STACK_SIZE;
    t->state = TASK_STATE_READY;
    t->weight = TASK_WEIGHT_BASE;
    t->entry = systemd_entry;
    t->next = 0;

    task_count = 1;
    quota_window_rounds = 0;
    for (int i = 0; i < MAX_TASKS; i++)
        task_run_counts[i] = 0;
    current_task = t;
    task = t;
    return 0;
}

struct context save_context(void)
{
    struct context ctx;

    ctx.rsp = current_task ? current_task->rsp : 0;
    ctx.context = current_task;
    return ctx;
}

int *list_task_id_real_time(void)
{
    if (quota_window_rounds >= QUOTA_WINDOW) {
        quota_window_rounds = 0;
        for (int i = 0; i < MAX_TASKS; i++)
            task_run_counts[i] = 0;
    }
    quota_window_rounds++;

    for (int i = 0; i < TASK_LIST_SIZE; i++) {
        if (i < task_count && task_table[i].state != TASK_STATE_DEAD &&
            task_run_counts[i] < QUOTA_MAX_RUNS)
            task_real_time_list[i] = (int)(task_table[i].runtime_ns / TIMER_NS_PER_TICK);
        else
            task_real_time_list[i] = 0x7FFFFFFF;
    }
    return task_real_time_list;
}

void run_task(int task_id)
{
    if (task_id < 0 || task_id >= task_count)
        return;
    struct task *t = &task_table[task_id];
    if (t->state == TASK_STATE_DEAD || t->state == TASK_STATE_BLOCKED)
        return;
    if (task_run_counts[task_id] >= QUOTA_MAX_RUNS)
        return;
    if (!t->rsp)
        return;
    task_run_counts[task_id]++;
    if (current_task)
        current_task->state = TASK_STATE_READY;
    t->state = TASK_STATE_RUNNING;
    current_task = t;
    context_switch(&scheduler_rsp, t->rsp);
}
