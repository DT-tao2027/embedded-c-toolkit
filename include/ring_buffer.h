#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 环形缓冲区（FIFO），面向"中断里写、主循环里读"的单生产者/单消费者场景。
 * - 不分配堆内存，存储区由调用方传入（通常是一个静态数组）；
 * - 用 count 记录元素个数，容量 N 的缓冲区可以存满 N 个元素，不浪费槽位。
 */
typedef struct {
    uint8_t *storage; /* 外部提供的存储区 */
    size_t   size;    /* 存储区容量（字节） */
    size_t   head;    /* 写指针：下一个写入位置 */
    size_t   tail;    /* 读指针：下一个读取位置 */
    size_t   count;   /* 当前已存字节数 */
} ring_buffer_t;

/* 绑定存储区并清空。size 为存储区字节数，size == 0 时缓冲区恒为空。 */
void rb_init(ring_buffer_t *rb, uint8_t *storage, size_t size);

/* 清空缓冲区（保留绑定的存储区）。 */
void rb_clear(ring_buffer_t *rb);

/* 写入一个字节。缓冲区已满返回 false。 */
bool rb_push(ring_buffer_t *rb, uint8_t byte);

/* 读出一个字节。缓冲区为空返回 false。 */
bool rb_pop(ring_buffer_t *rb, uint8_t *out);

/* 批量写入，返回实际写入的字节数（缓冲区满时可能小于 len）。 */
size_t rb_write(ring_buffer_t *rb, const uint8_t *data, size_t len);

/* 批量读出，返回实际读出的字节数。 */
size_t rb_read(ring_buffer_t *rb, uint8_t *out, size_t max_len);

/* 只查看不取出：从读指针开始拷贝最多 max_len 个字节，返回拷贝数量。 */
size_t rb_peek(const ring_buffer_t *rb, uint8_t *out, size_t max_len);

size_t rb_count(const ring_buffer_t *rb);
size_t rb_free(const ring_buffer_t *rb);
bool   rb_is_empty(const ring_buffer_t *rb);
bool   rb_is_full(const ring_buffer_t *rb);

#ifdef __cplusplus
}
#endif

#endif /* RING_BUFFER_H */
