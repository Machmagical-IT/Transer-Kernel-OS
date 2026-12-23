#ifndef TS_TASK_H
#define TS_TASK_H

#include <stdint.h>

#define TASK_STATE_READY   0
#define TASK_STATE_RUNNING 1
#define TASK_STATE_BLOCKED 2
#define TASK_STATE_DEAD    3

#define TASK_WEIGHT_BASE   1024u

struct task {
    uint64_t rsp;
    uint64_t pid;
    uint64_t runtime_ns;
    uint64_t vruntime_ns;
    uint64_t slice_ns;
    uint64_t wake_ns;
    uint64_t stack_base;
    uint64_t stack_size;
    uint32_t state;
    uint32_t weight;
    void (*entry)(void);
    struct task *next;
};

struct context {
    uint64_t rsp;
    struct task *context;
};

extern struct task *current_task;
extern struct task *task;

void task_time_account(struct task *t, uint64_t delta_ns);
int run_systemd(void);
struct context save_context(void);
int *list_task_id_real_time(void);
void run_task(int task_id);
void context_switch(uint64_t *old_rsp, uint64_t new_rsp);

#endif
