#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCHED_MAX_TASKS 8u

typedef void (*sched_task_fn_t)(void);

typedef struct {
    sched_task_fn_t fn;
    uint32_t        period_ms;
    uint32_t        next_run_ms;
    uint8_t         enabled;
} sched_task_t;

typedef struct {
    sched_task_t tasks[SCHED_MAX_TASKS];
    uint8_t      count;
    uint32_t     now_ms;
} scheduler_t;

/* 初始化调度器。now_ms 通过 sched_run 更新，用于新任务的首次到期计算。 */
void sched_init(scheduler_t *s);

/*
 * 注册一个周期任务，周期 period_ms（毫秒）。首次执行时间为 now_ms + period_ms。
 * 返回任务 id（>= 0）；任务表已满或 period_ms == 0 返回 -1。
 */
int  sched_add(scheduler_t *s, sched_task_fn_t fn, uint32_t period_ms);

/* 取消任务（按 id）。 */
void sched_cancel(scheduler_t *s, int task_id);

/*
 * 在主循环中调用：传入当前毫秒时基（SysTick 累加值即可），
 * 执行所有到期的任务，返回本次执行的任务数。
 * 内部用有符号差值比较时间，uint32 回绕（约 49.7 天）后仍然正确。
 */
uint32_t sched_run(scheduler_t *s, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* SCHEDULER_H */
