/**
 * @file    ring_buffer.c
 * @brief   SPSC byte ring buffer implementation (see ring_buffer.h).
 */
#include "ring_buffer.h"

/* Stops the compiler moving memory accesses across this point. No CPU
 * barrier is needed on single-core, in-order Cortex-M0. GCC/Clang syntax,
 * so it also works in the host unit tests. */
#define RB_COMPILER_BARRIER()   __asm__ volatile ("" ::: "memory")

fw_status_t rb_init(ring_buffer_t *rb, uint8_t *storage, uint32_t size)
{
    if ((rb == 0) || (storage == 0) || (size < 2U) || (size > 0x80000000UL) ||
        ((size & (size - 1U)) != 0U))
    {
        return FW_ERR_PARAM;
    }
    rb->storage  = storage;
    rb->size     = size;
    rb->mask     = size - 1U;
    rb->head     = 0U;
    rb->tail     = 0U;
    rb->overflow = 0U;
    rb->peak     = 0U;
    return FW_OK;
}

bool rb_push(ring_buffer_t *rb, uint8_t byte)
{
    const uint32_t head  = rb->head;        /* own index: no race */
    const uint32_t count = head - rb->tail; /* tail may only grow: count can only shrink */

    if (count >= rb->size)
    {
        rb->overflow++;
        return false;
    }

    rb->storage[head & rb->mask] = byte;
    RB_COMPILER_BARRIER();                  /* data visible before index */
    rb->head = head + 1U;

    if ((count + 1U) > rb->peak)
    {
        rb->peak = count + 1U;
    }
    return true;
}

bool rb_pop(ring_buffer_t *rb, uint8_t *byte)
{
    const uint32_t tail = rb->tail;         /* own index: no race */

    if (rb->head == tail)
    {
        return false;
    }

    *byte = rb->storage[tail & rb->mask];
    RB_COMPILER_BARRIER();                  /* read data before freeing slot */
    rb->tail = tail + 1U;
    return true;
}

uint32_t rb_count(const ring_buffer_t *rb)
{
    /* Each index is read once (single atomic load). If the other context
     * moves its index in between, the result is still a count that was
     * true at one of the two instants: a valid snapshot, never garbage. */
    const uint32_t tail = rb->tail;
    return rb->head - tail;
}

uint32_t rb_free(const ring_buffer_t *rb)
{
    return rb->size - rb_count(rb);
}

bool rb_is_empty(const ring_buffer_t *rb)
{
    return rb_count(rb) == 0U;
}

bool rb_is_full(const ring_buffer_t *rb)
{
    return rb_count(rb) >= rb->size;
}

uint32_t rb_overflow_count(const ring_buffer_t *rb)
{
    return rb->overflow;
}

uint32_t rb_peak(const ring_buffer_t *rb)
{
    return rb->peak;
}

void rb_reset(ring_buffer_t *rb)
{
    rb->head     = 0U;
    rb->tail     = 0U;
    rb->overflow = 0U;
    rb->peak     = 0U;
}
