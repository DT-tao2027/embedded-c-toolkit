/*
 * 单元测试：ring_buffer / crc / pid / scheduler
 * 构建：make test        （GCC / Clang）
 *       MSVC 见 README.md
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "crc.h"
#include "pid.h"
#include "ring_buffer.h"
#include "scheduler.h"

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        g_checks++;                                                          \
        if (!(cond)) {                                                       \
            g_failures++;                                                    \
            printf("  [FAIL] %s:%d  %s\n", __FILE__, __LINE__, #cond);       \
        }                                                                    \
    } while (0)

/* ------------------------------------------------------------------ */
static void test_ring_buffer(void)
{
    uint8_t       storage[8];
    uint8_t       out[8];
    ring_buffer_t rb;
    ring_buffer_t zero;
    size_t        i;

    rb_init(&rb, storage, sizeof(storage));
    CHECK(rb_is_empty(&rb));
    CHECK(rb_count(&rb) == 0u);
    CHECK(rb_free(&rb) == 8u);

    /* 单字节入队 / 出队 */
    CHECK(rb_push(&rb, 0x11u));
    CHECK(!rb_is_empty(&rb));
    CHECK(rb_count(&rb) == 1u);
    CHECK(rb_pop(&rb, &out[0]) && out[0] == 0x11u);
    CHECK(!rb_pop(&rb, &out[0])); /* 空队列出队失败 */
    CHECK(rb_is_empty(&rb));

    /* 写满：容量 N 的缓冲区可以存 N 个元素（count 法不浪费槽位） */
    for (i = 0u; i < 8u; i++) {
        CHECK(rb_push(&rb, (uint8_t)(0xA0u + i)));
    }
    CHECK(rb_is_full(&rb));
    CHECK(rb_free(&rb) == 0u);
    CHECK(!rb_push(&rb, 0xFFu));

    /* peek 不消费数据 */
    CHECK(rb_peek(&rb, out, 8u) == 8u);
    CHECK(out[0] == 0xA0u && out[7] == 0xA7u);
    CHECK(rb_count(&rb) == 8u);

    /* 顺序读出 */
    CHECK(rb_read(&rb, out, 8u) == 8u);
    for (i = 0u; i < 8u; i++) {
        CHECK(out[i] == (uint8_t)(0xA0u + i));
    }
    CHECK(rb_is_empty(&rb));

    /* 回绕：写 6 读 4 再写 5，读写指针跨过末尾 */
    for (i = 0u; i < 6u; i++) {
        CHECK(rb_push(&rb, (uint8_t)(1u + i)));
    }
    CHECK(rb_read(&rb, out, 4u) == 4u);
    CHECK(out[0] == 1u && out[3] == 4u);
    {
        const uint8_t more[5] = {7u, 8u, 9u, 10u, 11u};
        CHECK(rb_write(&rb, more, 5u) == 5u);
        CHECK(rb_count(&rb) == 7u);
        CHECK(rb_read(&rb, out, 7u) == 7u);
        for (i = 0u; i < 7u; i++) {
            CHECK(out[i] == (uint8_t)(5u + i));
        }

        /* 批量写入：空间不足时只写入能放下的部分 */
        rb_clear(&rb);
        CHECK(rb_write(&rb, more, 5u) == 5u);
        CHECK(rb_write(&rb, more, 5u) == 3u);
        CHECK(rb_count(&rb) == 8u);
    }

    /* 边界：容量为 0 / storage 为 NULL */
    rb_init(&zero, NULL, 0u);
    CHECK(rb_is_empty(&zero));
    CHECK(rb_is_full(&zero));
    CHECK(!rb_push(&zero, 1u));
    CHECK(!rb_pop(&zero, &out[0]));
    CHECK(rb_free(&zero) == 0u);
    CHECK(rb_write(&zero, (const uint8_t *)"abc", 3u) == 0u);
}

/* ------------------------------------------------------------------ */
static void test_crc(void)
{
    const uint8_t *s = (const uint8_t *)"123456789";
    uint16_t       c = 0xFFFFu;
    size_t         i;

    /* 标准测试向量 "123456789" */
    CHECK(crc8(s, 9u) == 0xF4u);
    CHECK(crc16_modbus(s, 9u) == 0x4B37u);
    CHECK(crc32(s, 9u) == 0xCBF43926u);

    /* 流式更新与一次性计算一致 */
    for (i = 0u; i < 9u; i++) {
        c = crc16_modbus_update(c, s[i]);
    }
    CHECK(c == crc16_modbus(s, 9u));

    /* 空数据 */
    CHECK(crc8(s, 0u) == 0x00u);
    CHECK(crc16_modbus(s, 0u) == 0xFFFFu);
    CHECK(crc32(s, 0u) == 0x00000000u);
}

/* ------------------------------------------------------------------ */
static void test_pid(void)
{
    pid_t pid;
    float y = 0.0f;
    float u;
    float dt = 0.01f;
    int   k;
    int   out_of_range = 0;
    float max_seen = 0.0f;
    int   negative = 0;

    /* 纯比例：kp = 2，误差 0.75 -> 输出 1.5 */
    pid_init(&pid, 2.0f, 0.0f, 0.0f, -100.0f, 100.0f);
    u = pid_update(&pid, 1.0f, 0.25f, 0.1f);
    CHECK(fabsf(u - 1.5f) < 1e-5f);

    /* 无效 dt：返回 0 且不改变状态 */
    CHECK(pid_update(&pid, 1.0f, 0.0f, 0.0f) == 0.0f);
    CHECK(pid_update(&pid, 1.0f, 0.0f, -0.5f) == 0.0f);

    /* 一阶惯性对象（tau = 0.1 s）闭环跟踪阶跃目标 1.0 */
    pid_init(&pid, 2.0f, 20.0f, 0.01f, 0.0f, 12.0f);
    for (k = 0; k < 3000; k++) {
        u = pid_update(&pid, 1.0f, y, dt);
        if (u < 0.0f || u > 12.0f) {
            out_of_range = 1;
        }
        y = y + (u - y) * dt / 0.1f;
    }
    CHECK(!out_of_range);
    CHECK(fabsf(y - 1.0f) < 0.02f); /* 稳态误差小于 2% */

    /* 饱和场景：目标 10，输出上限 5，永远到不了目标 */
    pid_init(&pid, 5.0f, 50.0f, 0.0f, 0.0f, 5.0f);
    y = 0.0f;
    for (k = 0; k < 2000; k++) {
        u = pid_update(&pid, 10.0f, y, dt);
        if (u > max_seen) {
            max_seen = u;
        }
        if (u < 0.0f) {
            negative = 1;
        }
        y = y + (u - y) * dt / 0.1f;
    }
    CHECK(max_seen <= 5.0f);
    CHECK(!negative);
    CHECK(pid.integral <= pid.integral_max + 1e-4f); /* 积分限幅生效 */

    /* reset 后状态清零 */
    pid_reset(&pid);
    CHECK(pid.integral == 0.0f && pid.prev_error == 0.0f && pid.initialized == 0);

    /* 首次调用不产生微分冲击：偏差很大时输出也不会因微分项超限 */
    pid_init(&pid, 0.0f, 0.0f, 100.0f, -10.0f, 10.0f);
    u = pid_update(&pid, 100.0f, 0.0f, 0.01f);
    CHECK(fabsf(u) < 1e-5f);
}

/* ------------------------------------------------------------------ */
static int g_task_a_runs = 0;
static int g_task_b_runs = 0;

static void task_a(void)
{
    g_task_a_runs++;
}

static void task_b(void)
{
    g_task_b_runs++;
}

static void test_scheduler(void)
{
    scheduler_t s;
    int         id_a;
    int         id_b;
    uint32_t    t;
    int         i;
    int         all_ok;

    sched_init(&s);
    CHECK(sched_add(&s, task_a, 0u) == -1); /* 周期为 0 不合法 */
    CHECK(sched_add(&s, NULL, 10u) == -1);

    id_a = sched_add(&s, task_a, 10u);
    id_b = sched_add(&s, task_b, 25u);
    CHECK(id_a >= 0 && id_b >= 0 && id_a != id_b);

    g_task_a_runs = 0;
    g_task_b_runs = 0;
    for (t = 0u; t <= 100u; t++) {
        (void)sched_run(&s, t);
    }
    CHECK(g_task_a_runs == 10); /* t = 10,20,...,100 */
    CHECK(g_task_b_runs == 4);  /* t = 25,50,75,100 */

    /* 取消任务 B 后不再执行 */
    sched_cancel(&s, id_b);
    g_task_a_runs = 0;
    g_task_b_runs = 0;
    for (t = 101u; t <= 130u; t++) {
        (void)sched_run(&s, t);
    }
    CHECK(g_task_a_runs == 3); /* 110,120,130 */
    CHECK(g_task_b_runs == 0);

    /* 任务表满后再注册应失败 */
    sched_init(&s);
    all_ok = 1;
    for (i = 0; i < (int)SCHED_MAX_TASKS; i++) {
        if (sched_add(&s, task_a, 1000u) < 0) {
            all_ok = 0;
        }
    }
    CHECK(all_ok == 1);
    CHECK(sched_add(&s, task_a, 1000u) == -1);

    /* uint32 毫秒回绕：到期时刻跨过 0xFFFFFFFF 后依然按时触发 */
    sched_init(&s);
    (void)sched_run(&s, 0xFFFFFFF0u);
    g_task_a_runs = 0;
    CHECK(sched_add(&s, task_a, 0x30u) >= 0); /* 到期时刻 = 0x20（回绕） */
    CHECK(sched_run(&s, 0x00000010u) == 0u);
    CHECK(g_task_a_runs == 0);
    CHECK(sched_run(&s, 0x00000020u) == 1u);
    CHECK(g_task_a_runs == 1);
    CHECK(sched_run(&s, 0x00000050u) == 1u);
    CHECK(g_task_a_runs == 2);
}

/* ------------------------------------------------------------------ */
int main(void)
{
    printf("==== embedded-c-toolkit tests ====\n");
    printf("[1/4] ring_buffer ...\n");
    test_ring_buffer();
    printf("[2/4] crc ...\n");
    test_crc();
    printf("[3/4] pid ...\n");
    test_pid();
    printf("[4/4] scheduler ...\n");
    test_scheduler();

    printf("----\n");
    printf("checks: %d, failures: %d\n", g_checks, g_failures);
    if (g_failures == 0) {
        printf("ALL TESTS PASSED\n");
        return 0;
    }
    printf("TESTS FAILED\n");
    return 1;
}
