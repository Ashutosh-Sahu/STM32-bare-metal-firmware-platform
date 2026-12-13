/**
 * @file    console.h
 * @brief   Text console on the ST-LINK Virtual COM Port (USART2, PA2/PA3).
 *
 * Thin board-level layer over the USART driver: configures the VCP pins
 * and offers print helpers (string, decimal, hex) without printf.
 */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define CONSOLE_BAUD            115200U
#define CONSOLE_RX_BUFFER_SIZE  128U    /* power of 2; ~11 ms of data at 115200 */
#define CONSOLE_RX_IRQ_PRIORITY 1U      /* below SysTick (0), above EXTI (2) */

/** Receive-path statistics. */
typedef struct
{
    uint32_t buffered;      /**< Bytes waiting in the RX ring buffer now.      */
    uint32_t peak;          /**< Highest fill level seen.                       */
    uint32_t dropped;       /**< Bytes lost because the ring buffer was full.  */
} console_rx_stats_t;

/** @brief  Configure PA2/PA3 as USART2 (AF1), start 115200 8N1 and switch
 *          RX to interrupt mode with a CONSOLE_RX_BUFFER_SIZE ring buffer. */
fw_status_t console_init(void);

/** @brief  Print a string. */
void console_write(const char *str);

/** @brief  Print a string followed by CR LF. */
void console_writeln(const char *str);

/** @brief  Print an unsigned decimal number. */
void console_write_u32(uint32_t value);

/** @brief  Print signed hundredths as a decimal, e.g. -1234 -> "-12.34". */
void console_write_centi(int32_t centi);

/** @brief  Print a number as 0xXXXXXXXX. */
void console_write_hex(uint32_t value);

/** @brief  Print "label" + value + CR LF, e.g. ("SYSCLK [Hz]: ", 48000000). */
void console_write_kv(const char *label, uint32_t value);

/** @brief  Snapshot of the RX buffer statistics. */
console_rx_stats_t console_rx_stats(void);

/** @brief  Non-blocking read of one received character (from the buffer). */
bool console_read_char(char *c);

/** @brief  Send one raw character. */
void console_put_char(char c);

#endif /* CONSOLE_H */
