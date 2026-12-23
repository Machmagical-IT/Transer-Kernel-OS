#include "task.h"

struct task *current_task;

void task_time_account(struct task *t, uint64_t delta_ns)
{
    if (!t)
        return;
    if (t->weight == 0)
        t->weight = TASK_WEIGHT_BASE;
    t->runtime_ns += delta_ns;
    t->vruntime_ns += (delta_ns * TASK_WEIGHT_BASE) / t->weight;
}
