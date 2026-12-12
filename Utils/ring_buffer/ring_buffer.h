/**
 * @file    ring_buffer.h
 * @brief   Lock-free single-producer / single-consumer byte ring buffer.
 *
 * Typical use: a UART RX interrupt pushes bytes, the main loop pops them.
 *
 * Design
 *  - head and tail are free-running 32-bit counters, never reset on wrap.
 *    count = head - tail (unsigned arithmetic, correct across wraparound).
 *    The array index is counter & (size - 1), so size must be a power of 2.
 *    Because full (count == size) and empty (count == 0) are different
 *    numbers, every slot is usable; no "one empty slot" trick is needed.
 *  - Only the producer writes head, overflow and peak; only the consumer
 *    writes tail. Each is an aligned 32-bit word, so a single load/store
 *    on Cortex-M0: no interrupt masking is needed.
 *  - The producer stores the data byte BEFORE publishing the new head, and
 *    the consumer reads the byte BEFORE publishing the new tail. A compiler
 *    barrier keeps that order (Cortex-M0 is single-core and in-order).
 *
 * rb_reset() is the exception: call it only while the producer is stopped
 * (e.g. with the RX interrupt disabled).
 */
#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

typedef struct
{
    uint8_t          *storage;   /**< Caller-provided array.                  */
    uint32_t          size;      /**< Capacity in bytes (power of 2).         */
    uint32_t          mask;      /**< size - 1.                               */
    volatile uint32_t head;      /**< Total bytes pushed (producer only).     */
    volatile uint32_t tail;      /**< Total bytes popped (consumer only).     */
    volatile uint32_t overflow;  /**< Bytes dropped because full (producer).  */
    volatile uint32_t peak;      /**< Highest fill level seen (producer).     */
} ring_buffer_t;

/**
 * @brief  Attach storage and empty the buffer.
 * @return FW_ERR_PARAM if a pointer is NULL or @p size is not a power of
 *         two in the range 2..2^31.
 */
fw_status_t rb_init(ring_buffer_t *rb, uint8_t *storage, uint32_t size);

/** @brief  Producer: append a byte. Returns false (and counts an overflow) if full. */
bool rb_push(ring_buffer_t *rb, uint8_t byte);

/** @brief  Consumer: remove the oldest byte. Returns false if empty. */
bool rb_pop(ring_buffer_t *rb, uint8_t *byte);

/** @brief  Bytes currently stored. */
uint32_t rb_count(const ring_buffer_t *rb);

/** @brief  Bytes that can still be pushed. */
uint32_t rb_free(const ring_buffer_t *rb);

bool rb_is_empty(const ring_buffer_t *rb);
bool rb_is_full(const ring_buffer_t *rb);

/** @brief  Total bytes dropped since init/reset because the buffer was full. */
uint32_t rb_overflow_count(const ring_buffer_t *rb);

/** @brief  Highest fill level since init/reset (sizing aid). */
uint32_t rb_peak(const ring_buffer_t *rb);

/** @brief  Discard contents and statistics. Producer must be stopped. */
void rb_reset(ring_buffer_t *rb);

#endif /* RING_BUFFER_H */
