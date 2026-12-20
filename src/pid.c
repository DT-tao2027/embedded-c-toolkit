#include "pid.h"

static float clampf(float v, float lo, float hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

void pid_init(pid_t *pid, float kp, float ki, float kd, float out_min, float out_max)
{
    pid->kp            = kp;
    pid->ki            = ki;
    pid->kd            = kd;
    pid->out_min       = out_min;
    pid->out_max       = out_max;
    pid->integral_min  = out_min;
    pid->integral_max  = out_max;
    pid->integral      = 0.0f;
    pid->prev_error    = 0.0f;
    pid->initialized   = 0;
}

void pid_set_integral_limits(pid_t *pid, float imin, float imax)
{
    pid->integral_min = imin;
    pid->integral_max = imax;
}

void pid_reset(pid_t *pid)
{
    pid->integral    = 0.0f;
    pid->prev_error  = 0.0f;
    pid->initialized = 0;
}

float pid_update(pid_t *pid, float setpoint, float measured, float dt)
{
    float error;
    float p_term;
    float d_term;
    float next_integral;
    float out;

    if (dt <= 0.0f) {
        return 0.0f;
    }

    error = setpoint - measured;
    if (pid->initialized == 0) {
        pid->prev_error  = error; /* 第一次不产生微分冲击 */
        pid->initialized = 1;
    }

    p_term = pid->kp * error;
    d_term = pid->kd * (error - pid->prev_error) / dt;

    next_integral = clampf(pid->integral + error * dt, pid->integral_min, pid->integral_max);
    out = p_term + pid->ki * next_integral + d_term;

    /* 条件积分：输出饱和且误差还在往饱和方向推时，冻结积分防止积分饱和 */
    if (out > pid->out_max || out < pid->out_min) {
        if ((out > pid->out_max && error > 0.0f) || (out < pid->out_min && error < 0.0f)) {
            next_integral = pid->integral;
            out = p_term + pid->ki * next_integral + d_term;
        }
    }

    pid->integral   = next_integral;
    pid->prev_error = error;
    return clampf(out, pid->out_min, pid->out_max);
}
