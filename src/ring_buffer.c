#include "ring_buffer.h"

void rb_init(ring_buffer_t *rb, uint8_t *storage, size_t size)
{
    rb->storage = storage;
    rb->size    = (storage != NULL) ? size : 0u;
    rb->head    = 0u;
    rb->tail    = 0u;
    rb->count   = 0u;
}

void rb_clear(ring_buffer_t *rb)
{
    rb->head  = 0u;
    rb->tail  = 0u;
    rb->count = 0u;
}

bool rb_push(ring_buffer_t *rb, uint8_t byte)
{
    if (rb->count >= rb->size) {
        return false;
    }
    rb->storage[rb->head] = byte;
    rb->head++;
    if (rb->head >= rb->size) {
        rb->head = 0u;
    }
    rb->count++;
    return true;
}

bool rb_pop(ring_buffer_t *rb, uint8_t *out)
{
    if (rb->count == 0u) {
        return false;
    }
    if (out != NULL) {
        *out = rb->storage[rb->tail];
    }
    rb->tail++;
    if (rb->tail >= rb->size) {
        rb->tail = 0u;
    }
    rb->count--;
    return true;
}

size_t rb_write(ring_buffer_t *rb, const uint8_t *data, size_t len)
{
    size_t written = 0u;

    if (data == NULL) {
        return 0u;
    }
    while (written < len && rb->count < rb->size) {
        rb->storage[rb->head] = data[written];
        written++;
        rb->head++;
        if (rb->head >= rb->size) {
            rb->head = 0u;
        }
        rb->count++;
    }
    return written;
}

size_t rb_read(ring_buffer_t *rb, uint8_t *out, size_t max_len)
{
    size_t n = 0u;

    if (out == NULL) {
        return 0u;
    }
    while (n < max_len && rb->count > 0u) {
        out[n] = rb->storage[rb->tail];
        n++;
        rb->tail++;
        if (rb->tail >= rb->size) {
            rb->tail = 0u;
        }
        rb->count--;
    }
    return n;
}

size_t rb_peek(const ring_buffer_t *rb, uint8_t *out, size_t max_len)
{
    size_t n = 0u;
    size_t pos;

    if (out == NULL) {
        return 0u;
    }
    pos = rb->tail;
    while (n < max_len && n < rb->count) {
        out[n] = rb->storage[pos];
        n++;
        pos++;
        if (pos >= rb->size) {
            pos = 0u;
        }
    }
    return n;
}

size_t rb_count(const ring_buffer_t *rb)
{
    return rb->count;
}

size_t rb_free(const ring_buffer_t *rb)
{
    return rb->size - rb->count;
}

bool rb_is_empty(const ring_buffer_t *rb)
{
    return rb->count == 0u;
}

bool rb_is_full(const ring_buffer_t *rb)
{
    return rb->count >= rb->size;
}
