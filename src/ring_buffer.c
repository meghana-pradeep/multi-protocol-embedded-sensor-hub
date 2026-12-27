/**
 * @file ring_buffer.c
 * @brief Single-producer / single-consumer byte ring buffer.
 */
#include "ring_buffer.h"

void ring_buffer_init(ring_buffer_t *rb)
{
    rb->head = 0;
    rb->tail = 0;
    rb->overflow_count = 0;
}

bool ring_buffer_is_empty(const ring_buffer_t *rb)
{
    return rb->head == rb->tail;
}

bool ring_buffer_is_full(const ring_buffer_t *rb)
{
    return ((rb->head + 1U) & RING_BUFFER_MASK) == rb->tail;
}

uint32_t ring_buffer_available(const ring_buffer_t *rb)
{
    return (rb->head - rb->tail) & RING_BUFFER_MASK;
}

uint32_t ring_buffer_free(const ring_buffer_t *rb)
{
    return (RING_BUFFER_SIZE - 1U) - ring_buffer_available(rb);
}

bool ring_buffer_push(ring_buffer_t *rb, uint8_t byte)
{
    uint32_t next = (rb->head + 1U) & RING_BUFFER_MASK;
    if (next == rb->tail) {
        rb->overflow_count++; /* drop newest, keep queued data intact */
        return false;
    }
    rb->data[rb->head] = byte;
    rb->head = next; /* publish after the data is in place */
    return true;
}

bool ring_buffer_pop(ring_buffer_t *rb, uint8_t *byte)
{
    if (ring_buffer_is_empty(rb)) {
        return false;
    }
    *byte = rb->data[rb->tail];
    rb->tail = (rb->tail + 1U) & RING_BUFFER_MASK;
    return true;
}
