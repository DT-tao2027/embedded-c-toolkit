#ifndef PID_H
#define PID_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 位置式 PID 控制器（float 版本）。
 * 特性：
 *  - 输出限幅 out_min ~ out_max；
 *  - 积分限幅 + 条件积分（输出饱和且误差继续推向饱和时冻结积分，抗积分饱和）；
 *  - 首次调用用当前误差初始化微分项，避免上电瞬间的微分冲击。
 */
typedef struct {
    float kp;
    float ki;
    float kd;
    float out_min;
    float out_max;
    float integral_min;
    float integral_max;
    float integral;    /* 误差积分 ∫e dt */
    float prev_error;
    int   initialized;
} pid_t;

/* 初始化。积分限幅默认与输出限幅相同，可用 pid_set_integral_limits 单独设置。 */
void pid_init(pid_t *pid, float kp, float ki, float kd, float out_min, float out_max);

void pid_set_integral_limits(pid_t *pid, float imin, float imax);

/* 清零积分与历史误差（设定值突变、从手动切自动时调用）。 */
void pid_reset(pid_t *pid);

/* 计算一次输出。dt 单位为秒；dt <= 0 时返回 0 且不改变内部状态。 */
float pid_update(pid_t *pid, float setpoint, float measured, float dt);

#ifdef __cplusplus
}
#endif

#endif /* PID_H */
