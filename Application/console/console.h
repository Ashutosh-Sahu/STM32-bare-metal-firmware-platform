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

#define CONSOLE_BAUD    115200U

/** @brief  Configure PA2/PA3 as USART2 (AF1) and start USART2 at 115200 8N1. */
fw_status_t console_init(void);

/** @brief  Print a string. */
void console_write(const char *str);

/** @brief  Print a string followed by CR LF. */
void console_writeln(const char *str);

/** @brief  Print an unsigned decimal number. */
void console_write_u32(uint32_t value);

/** @brief  Print a number as 0xXXXXXXXX. */
void console_write_hex(uint32_t value);

/** @brief  Print "label" + value + CR LF, e.g. ("SYSCLK [Hz]: ", 48000000). */
void console_write_kv(const char *label, uint32_t value);

/** @brief  Non-blocking read of one received character. */
bool console_read_char(char *c);

/** @brief  Send one raw character. */
void console_put_char(char c);

#endif /* CONSOLE_H */
