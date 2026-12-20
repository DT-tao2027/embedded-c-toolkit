/*
 * 示例：用环形缓冲区衔接"串口中断收字节"与"主循环解析数据帧"
 *
 * 帧格式（小端）：
 *   [0]     0xAA 帧头1
 *   [1]     0x55 帧头2
 *   [2]     CMD 命令字
 *   [3]     LEN 数据长度（0~32）
 *   [4..]   DATA
 *   [..]    CRC16/Modbus（低字节在前），校验范围：CMD、LEN、DATA
 *
 * 构建：make demo
 */
#include <stdio.h>
#include <string.h>

#include "crc.h"
#include "ring_buffer.h"

#define RX_RING_SIZE 32u
#define MAX_FRAME    48u

static uint8_t       g_rx_storage[RX_RING_SIZE];
static ring_buffer_t g_rx;

/* 模拟串口接收中断：每收到一个字节调用一次，只做入队，不做解析 */
static void uart_isr_on_rx(uint8_t byte)
{
    if (!rb_push(&g_rx, byte)) {
        /* 真实项目里：置溢出标志或计数，主循环里做丢帧统计 */
    }
}

static void uart_sim_feed(const uint8_t *data, size_t len)
{
    size_t i;

    for (i = 0u; i < len; i++) {
        uart_isr_on_rx(data[i]);
    }
    printf("[ISR ] 送入 %2u 字节 -> 环形缓冲区当前占用 %u 字节\n",
           (unsigned)len, (unsigned)rb_count(&g_rx));
}

static size_t make_frame(uint8_t cmd, const uint8_t *data, uint8_t len, uint8_t *out)
{
    size_t   n = 0u;
    uint8_t  i;
    uint16_t crc;

    out[n++] = 0xAAu;
    out[n++] = 0x55u;
    out[n++] = cmd;
    out[n++] = len;
    for (i = 0u; i < len; i++) {
        out[n++] = data[i];
    }
    crc = crc16_modbus(&out[2], (size_t)len + 2u);
    out[n++] = (uint8_t)(crc & 0xFFu);
    out[n++] = (uint8_t)(crc >> 8);
    return n;
}

static void print_hex(const uint8_t *data, uint8_t len)
{
    uint8_t i;

    for (i = 0u; i < len; i++) {
        printf("%02X ", data[i]);
    }
}

/* 主循环里的解析函数：非阻塞，只处理缓冲区里已收全的字节 */
static void poll_parser(void)
{
    static uint8_t  buf[MAX_FRAME];
    static size_t   buf_len = 0u;
    uint8_t         chunk[8];
    size_t          got;
    size_t          i;

    /* 1. 把环形缓冲区里已有的字节搬进解析缓冲区 */
    while ((got = rb_read(&g_rx, chunk, sizeof(chunk))) > 0u) {
        for (i = 0u; i < got && buf_len < MAX_FRAME; i++) {
            buf[buf_len++] = chunk[i];
        }
    }

    /* 2. 在字节流里找帧头并逐帧解析 */
    while (buf_len >= 4u) {
        size_t   data_len;
        size_t   total;
        uint16_t crc_calc;
        uint16_t crc_recv;

        if (buf[0] != 0xAAu || buf[1] != 0x55u) {
            memmove(buf, buf + 1, --buf_len); /* 丢弃 1 字节重新找帧头 */
            continue;
        }
        data_len = buf[3];
        total    = 4u + data_len + 2u;
        if (data_len > MAX_FRAME - 6u) {
            /* 长度字段非法，跳过这个假帧头 */
            memmove(buf, buf + 1, --buf_len);
            continue;
        }
        if (buf_len < total) {
            break; /* 帧还没收全，等下次再解析 */
        }
        crc_calc = crc16_modbus(&buf[2], data_len + 2u);
        crc_recv = (uint16_t)((uint16_t)buf[4u + data_len] | ((uint16_t)buf[5u + data_len] << 8));
        if (crc_calc == crc_recv) {
            printf("[MAIN] 解析到帧 cmd=0x%02X len=%u data=[", buf[2], (unsigned)data_len);
            print_hex(&buf[4], (uint8_t)data_len);
            printf("]\n");
        } else {
            printf("[MAIN] CRC 校验失败（calc=0x%04X recv=0x%04X），丢弃该帧\n",
                   (unsigned)crc_calc, (unsigned)crc_recv);
        }
        memmove(buf, buf + total, buf_len - total);
        buf_len -= total;
    }
}

int main(void)
{
    uint8_t frame[64];
    uint8_t data[8];
    size_t  len;

    rb_init(&g_rx, g_rx_storage, sizeof(g_rx_storage));

    /* 帧 1：完整到达 */
    memcpy(data, "hello", 5u);
    len = make_frame(0x10u, data, 5u, frame);
    uart_sim_feed(frame, len);
    poll_parser();

    /* 帧 2：前面掺 2 个噪声字节，再分两次（半包）到达 */
    {
        const uint8_t noise[2] = {0x00u, 0xFFu};
        uart_sim_feed(noise, 2u);
    }
    data[0] = 0x01u;
    data[1] = 0x02u;
    data[2] = 0x03u;
    data[3] = 0x04u;
    len = make_frame(0x02u, data, 4u, frame);
    uart_sim_feed(frame, 3u);
    poll_parser(); /* 只收到 3 字节，不会误解析 */
    uart_sim_feed(frame + 3, len - 3u);
    poll_parser();

    /* 帧 3：CRC 被破坏的坏帧，应被丢弃 */
    len = make_frame(0x33u, data, 2u, frame);
    frame[len - 1u] ^= 0xFFu;
    uart_sim_feed(frame, len);
    poll_parser();

    printf("[INFO] 演示结束，缓冲区剩余 %u 字节\n", (unsigned)rb_count(&g_rx));
    return 0;
}
