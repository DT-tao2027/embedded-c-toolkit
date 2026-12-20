#include "scheduler.h"

void sched_init(scheduler_t *s)
{
    uint8_t i;

    for (i = 0u; i < SCHED_MAX_TASKS; i++) {
        s->tasks[i].fn          = 0;
        s->tasks[i].period_ms   = 0u;
        s->tasks[i].next_run_ms = 0u;
        s->tasks[i].enabled     = 0u;
    }
    s->count  = 0u;
    s->now_ms = 0u;
}

int sched_add(scheduler_t *s, sched_task_fn_t fn, uint32_t period_ms)
{
    uint8_t id;

    if (fn == 0 || period_ms == 0u) {
        return -1;
    }
    for (id = 0u; id < SCHED_MAX_TASKS; id++) {
        if (s->tasks[id].enabled == 0u) {
            s->tasks[id].fn          = fn;
            s->tasks[id].period_ms   = period_ms;
            s->tasks[id].next_run_ms = s->now_ms + period_ms;
            s->tasks[id].enabled     = 1u;
            if ((uint8_t)(id + 1u) > s->count) {
                s->count = (uint8_t)(id + 1u);
            }
            return (int)id;
        }
    }
    return -1;
}

void sched_cancel(scheduler_t *s, int task_id)
{
    if (task_id >= 0 && task_id < (int)SCHED_MAX_TASKS) {
        s->tasks[task_id].enabled = 0u;
    }
}

uint32_t sched_run(scheduler_t *s, uint32_t now_ms)
{
    uint8_t  i;
    uint32_t executed = 0u;

    s->now_ms = now_ms;
    for (i = 0u; i < s->count; i++) {
        sched_task_t *t = &s->tasks[i];
        if (t->enabled == 0u || t->fn == 0) {
            continue;
        }
        if ((int32_t)(now_ms - t->next_run_ms) >= 0) {
            t->fn();
            executed++;
            t->next_run_ms += t->period_ms;
            /* 若已经落后超过一个周期（例如被长任务阻塞），跳过错过的节拍，避免连发 */
            if ((int32_t)(now_ms - t->next_run_ms) >= 0) {
                t->next_run_ms = now_ms + t->period_ms;
            }
        }
    }
    return executed;
}
