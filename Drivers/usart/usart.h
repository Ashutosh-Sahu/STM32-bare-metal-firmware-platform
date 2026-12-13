/**
 * @file    usart.h
 * @brief   Register-level USART driver for STM32F030x8 (USART1, USART2).
 *
 * Frame format: 8 data bits, no parity, 1 stop bit (8N1), 16x oversampling.
 * Kernel clock: PCLK for both instances (USART1SW is left at its reset
 * value "PCLK"; USART2 has no clock selector on this device). RM0360,
 * "Universal synchronous asynchronous receiver transmitter (USART)".
 *
 * This driver only touches the USART peripheral. Pin muxing (GPIO AF) is
 * board-specific and is done by the caller before usart_init().
 *
 * TX is polled. RX can be polled, or interrupt-driven into a ring buffer
 * (usart_rx_irq_enable): the ISR moves each byte from RDR into the buffer
 * and usart_read_byte() then pops from the buffer instead of reading RDR.
 */
#ifndef USART_H
#define USART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "stm32f0xx.h"
#include "fw_status.h"
#include "ring_buffer.h"

/** Receive-error counters, updated whenever the driver sees an error flag. */
typedef struct
{
    uint32_t overrun;   /**< ORE: a byte arrived before the previous one was read. */
    uint32_t framing;   /**< FE: stop bit missing (baud mismatch, noise, break).   */
    uint32_t noise;     /**< NE: samples within a bit disagreed.                   */
    uint32_t parity;    /**< PE: parity mismatch (only if parity is enabled).      */
} usart_errors_t;

/**
 * @brief  Enable the clock and configure 8N1 at @p baud, TX and RX enabled.
 * @return FW_ERR_PARAM for an unsupported instance or an unreachable baud.
 */
fw_status_t usart_init(USART_TypeDef *usart, uint32_t baud);

/** @brief  Baud rate actually produced after rounding BRR. */
uint32_t usart_get_actual_baud(const USART_TypeDef *usart);

/** @brief  Send one byte (waits for TXE, bounded by a timeout). */
fw_status_t usart_write_byte(USART_TypeDef *usart, uint8_t byte);

/** @brief  Send @p len bytes. Stops at the first error. */
fw_status_t usart_write(USART_TypeDef *usart, const uint8_t *data, size_t len);

/** @brief  Send a NUL-terminated string. */
fw_status_t usart_write_str(USART_TypeDef *usart, const char *str);

/** @brief  Wait until the last byte has left the shift register (TC). */
fw_status_t usart_flush(const USART_TypeDef *usart);

/**
 * @brief  Non-blocking receive. Also detects, counts and clears RX errors.
 * @return true and stores the byte if one was available.
 */
bool usart_read_byte(USART_TypeDef *usart, uint8_t *byte);

/**
 * @brief  Switch RX to interrupt mode: every received byte is pushed into
 *         @p rx_buffer by the USART ISR. Bytes that arrive while the
 *         buffer is full are dropped and counted (rb_overflow_count).
 * @param  rx_buffer      Initialised ring buffer; must outlive the USART.
 * @param  nvic_priority  0 (most urgent) .. 3.
 */
fw_status_t usart_rx_irq_enable(USART_TypeDef *usart, ring_buffer_t *rx_buffer,
                                uint8_t nvic_priority);

/** @brief  Back to polled RX: disable the RX interrupt (buffer is kept). */
void usart_rx_irq_disable(USART_TypeDef *usart);

/** @brief  Copy of the error counters for @p usart (zeros if unsupported). */
usart_errors_t usart_get_errors(const USART_TypeDef *usart);

#endif /* USART_H */
