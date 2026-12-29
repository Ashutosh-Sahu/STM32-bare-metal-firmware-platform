/**
 * @file    console.h
 * @brief   Text console on the ST-LINK virtual COM port (USART2, 115200 8N1).
 *
 * Sets up the UART pins and gives simple print functions, without printf
 * (printf from the C library would add several KB of code).
 */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdbool.h>
#include <stdint.h>
#include "fw_status.h"

#define CONSOLE_BAUD            115200U
#define CONSOLE_RX_BUFFER_SIZE  128U    /* must be a power of 2 */

/** @brief  Configure PA2/PA3 for USART2 and start it with an RX buffer. */
fw_status_t console_init(void);

void console_write(const char *str);            /**< print text                 */
void console_writeln(const char *str);          /**< print text + new line      */
void console_write_u32(uint32_t value);         /**< print 1234                 */
void console_write_i32(int32_t value);          /**< print -12                  */
void console_put_char(char c);                  /**< print one character        */

/** @brief  Get one received character. False if nothing is waiting. */
bool console_read_char(char *c);

/** @brief  Wait until all text has been sent (e.g. before a reset). */
void console_flush(void);

/** @brief  Received bytes lost because the RX buffer was full. */
uint32_t console_rx_dropped(void);

#endif /* CONSOLE_H */
