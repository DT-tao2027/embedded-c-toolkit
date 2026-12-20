# embedded-c-toolkit

嵌入式 C 常用基础组件，纯 C99、零依赖、不使用动态内存，可直接拷进 STM32 / 51 / ESP32 等裸机工程。
每个模块都在 PC 上带单元测试，`make test` 一条命令验证。

## 模块一览

| 模块 | 文件 | 作用 |
| --- | --- | --- |
| 环形缓冲区 | `ring_buffer.c/.h` | 串口中断收字节、主循环取数据，容量 N 可存满 N 字节 |
| CRC 校验 | `crc.c/.h` | CRC-8 / CRC-16(Modbus) / CRC-32，按位计算不占查表 Flash |
| PID 控制器 | `pid.c/.h` | 位置式 PID，输出限幅 + 条件积分抗饱和 + 首帧微分抑制 |
| 时间片调度 | `scheduler.c/.h` | 协作式周期任务调度，uint32 毫秒时基回绕安全 |

## 目录结构

```
embedded-c-toolkit/
├── include/            头文件
├── src/                实现
├── examples/
│   └── demo_uart_ringbuf.c   串口中断 + 主循环组帧解析演示
├── tests/
│   └── test_all.c      93 项断言，覆盖回绕 / 边界 / 饱和 / 时基回绕
├── Makefile
└── README.md
```

## 快速开始

### GCC / Clang / MinGW

```bash
make test    # 编译并运行单元测试
make demo    # 编译并运行串口环形缓冲区演示
```

### MSVC（Visual Studio 2022 开发者命令行）

```bat
cl /nologo /utf-8 /std:c11 /W4 /Iinclude src\*.c tests\test_all.c /Fe:build\test_all.exe /Fo:build\
cl /nologo /utf-8 /std:c11 /W4 /Iinclude src\*.c examples\demo_uart_ringbuf.c /Fe:build\demo_uart.exe /Fo:build\
```

### 测试输出

```
==== embedded-c-toolkit tests ====
[1/4] ring_buffer ...
[2/4] crc ...
[3/4] pid ...
[4/4] scheduler ...
----
checks: 93, failures: 0
ALL TESTS PASSED
```

演示输出（`demo_uart_ringbuf.c`）：

```
[ISR ] 送入 11 字节 -> 环形缓冲区当前占用 11 字节
[MAIN] 解析到帧 cmd=0x10 len=5 data=[68 65 6C 6C 6F ]
[ISR ] 送入  2 字节 -> 环形缓冲区当前占用 2 字节
[ISR ] 送入  3 字节 -> 环形缓冲区当前占用 5 字节
[ISR ] 送入  7 字节 -> 环形缓冲区当前占用 7 字节
[MAIN] 解析到帧 cmd=0x02 len=4 data=[01 02 03 04 ]
[ISR ] 送入  8 字节 -> 环形缓冲区当前占用 8 字节
[MAIN] CRC 校验失败（calc=0xF12E recv=0x0E2E），丢弃该帧
[INFO] 演示结束，缓冲区剩余 0 字节
```

## 在单片机里怎么用

### 1. 串口中断只做入队，解析放主循环

```c
#include "ring_buffer.h"

static uint8_t       rx_storage[128];
static ring_buffer_t rx_buf;

void usart1_init(void) { rb_init(&rx_buf, rx_storage, sizeof(rx_storage)); }

/* 串口接收中断：每收到 1 字节进一次 */
void USART1_IRQHandler(void)
{
    if (USART1->SR & USART_SR_RXNE) {
        uint8_t b = (uint8_t)USART1->DR;      /* 读 DR 同时清标志 */
        (void)rb_push(&rx_buf, b);            /* 满了直接丢，不阻塞中断 */
    }
}

/* 主循环：每次取一批字节喂给协议解析器 */
void main_loop(void)
{
    uint8_t chunk[16];
    size_t  n = rb_read(&rx_buf, chunk, sizeof(chunk));
    for (size_t i = 0; i < n; i++) {
        protocol_feed(chunk[i]);
    }
}
```

注意点：

- `storage` 用静态数组（放 `.bss`），不要放在栈上；`rb_init` 之后不要在中断里再做初始化。
- 单生产者（中断写）/单消费者（主循环读）场景下，`head`、`tail`、`count` 都是 `size_t` 对齐读写，Cortex-M0+/M3/M4 上 32 位对齐访问是原子的；如果 MCU 是 8 位机（如 51），主循环读 `count` 时建议短暂关中断，或在移植时把类型改成 `uint8_t` 并保证 `size <= 255`。
- 容量按"最坏情况一帧长度 × 2"取，给中断留够余量。

### 2. 协议帧 CRC 用流式接口

```c
uint16_t crc = 0xFFFFu;
crc = crc16_modbus_update(crc, len);
crc = crc16_modbus_update(crc, cmd);
for (uint8_t i = 0; i < len; i++) crc = crc16_modbus_update(crc, payload[i]);
/* 帧尾按小端追加 crc & 0xFF, crc >> 8 */
```

### 3. PID 放在 10ms 定时中断或周期任务里

```c
static pid_t pid;
/* kp=2.0 ki=20.0 kd=0.01，输出 0~100（例如 PWM 占空比） */
pid_init(&pid, 2.0f, 20.0f, 0.01f, 0.0f, 100.0f);
uint8_t pwm = (uint8_t)pid_update(&pid, target, measured, 0.01f);
```

### 4. 调度器替换 `delay_ms` 大循环

```c
static scheduler_t sched;
sched_init(&sched);
sched_add(&sched, task_sample, 50);    /* 50ms 采样 */
sched_add(&sched, task_report, 1000);  /* 1s 上报 */

while (1) {
    sched_run(&sched, systick_ms());   /* systick_ms() 返回开机至今的毫秒数 */
    if (uart_rx_ready) { /* 有数据就解析 */ }
}
```

## 设计说明

- **环形缓冲区用 count 计数**：相比"留一个空槽区分空满"的写法，容量 N 可以存满 N 个字节，小 RAM 场景更划算；`rb_peek` 支持"先看帧长再决定取不取"。
- **CRC 按位计算**：256 项查表会多占 512B~1KB Flash，按位实现代码体积小，适合 Flash 紧张的 MCU；两者结果一致，可按需替换。
- **PID 抗积分饱和**：输出饱和且误差继续朝饱和方向增长时冻结积分，避免退饱和时长时间"拉不回来"；首次调用把 `prev_error` 初始化为当前误差，避免上电微分冲击。
- **调度器时基回绕**：判断到期用 `(int32_t)(now_ms - next_run_ms) >= 0`，`uint32_t` 毫秒计数约 49.7 天回绕一次也不会错；任务被长操作阻塞后跳过错过的节拍，不会连发补跑。

## 测试覆盖

- `ring_buffer`：空/满、容量 N 写满、回绕读写、批量部分写入、`peek` 不消费、容量为 0 与 `NULL` 边界。
- `crc`：标准向量 `"123456789"` 下 CRC-8=0xF4、CRC-16/Modbus=0x4B37、CRC-32=0xCBF43926，流式更新与一次性计算一致。
- `pid`：比例项数值校验、一阶惯性对象闭环跟踪（稳态误差 < 2%）、输出饱和与积分限幅、`dt<=0`、reset、首帧无微分冲击。
- `scheduler`：周期任务次数精确匹配、取消任务、任务表满、`0xFFFFFFFF` 毫秒回绕。

## License

MIT
