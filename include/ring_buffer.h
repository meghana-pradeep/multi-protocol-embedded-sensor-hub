/**
 * @file ring_buffer.h
 * @brief Lock-free single-producer / single-consumer byte ring buffer.
 *
 * Size must be a power of two so indices wrap with a mask.  Designed
 * for the classic ISR-producer / main-loop-consumer (or the reverse)
 * pattern: head is written only by the producer, tail only by the
 * consumer, so no locks are needed on a Cortex-M provided the indices
 * are naturally aligned words.  One slot is kept empty to distinguish
 * "full" from "empty", so usable capacity is RING_BUFFER_SIZE - 1.
 * Bytes pushed into a full buffer are dropped and counted in
 * @c overflow_count instead of silently corrupting queued data.
 */
#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RING_BUFFER_SIZE 128U
#define RING_BUFFER_MASK (RING_BUFFER_SIZE - 1U)

typedef struct {
    uint8_t           data[RING_BUFFER_SIZE];
    volatile uint32_t head;           /* producer index */
    volatile uint32_t tail;           /* consumer index */
    volatile uint32_t overflow_count; /* bytes dropped because full */
} ring_buffer_t;

void     ring_buffer_init(ring_buffer_t *rb);
bool     ring_buffer_push(ring_buffer_t *rb, uint8_t byte); /* false if full */
bool     ring_buffer_pop(ring_buffer_t *rb, uint8_t *byte); /* false if empty */
bool     ring_buffer_is_empty(const ring_buffer_t *rb);
bool     ring_buffer_is_full(const ring_buffer_t *rb);
uint32_t ring_buffer_available(const ring_buffer_t *rb);    /* bytes queued */
uint32_t ring_buffer_free(const ring_buffer_t *rb);         /* slots left   */

#endif /* RING_BUFFER_H */
