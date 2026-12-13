/**
 * @file    cli.h
 * @brief   UART command-line interface on the console (USART2 VCP).
 *
 * cli_service() is called from the main loop. It drains the console RX
 * buffer through the line editor, echoes input and runs complete lines
 * through the command table. Nothing here runs in interrupt context.
 */
#ifndef CLI_H
#define CLI_H

#include <stdint.h>

/** @brief  Reset the line editor and print the first prompt. */
void cli_init(void);

/** @brief  Process pending input. Non-blocking apart from TX of output. */
void cli_service(uint32_t now_ms);

/**
 * @brief  Print an asynchronous message (e.g. a button event) without
 *         corrupting what the user is typing: the message goes on its own
 *         line, then the prompt and the partial input are re-displayed.
 */
void cli_print_async(const char *msg);

/** @brief  Multi-part asynchronous output: begin, print with console_*,
 *          end (re-displays the prompt and the partial input line). */
void cli_async_begin(void);
void cli_async_end(void);

/** @brief  Same as cli_print_async() with a number appended. */
void cli_print_async_u32(const char *msg, uint32_t value);

#endif /* CLI_H */
