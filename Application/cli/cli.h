/**
 * @file    cli.h
 * @brief   Command-line interface over the UART console.
 *
 * Type a command in a serial terminal (115200 8N1) and press Enter.
 * cli_service() is called by a scheduler task: it takes the received
 * characters, echoes them, and runs the command when Enter arrives.
 */
#ifndef CLI_H
#define CLI_H

#include <stdint.h>

/** @brief  Print the hint and the first prompt. */
void cli_init(void);

/** @brief  Handle received characters and run complete commands. */
void cli_service(uint32_t now_ms);

/**
 * @brief  Print a message that was not typed by the user (e.g. "[B1] press #3")
 *         on its own line, then show the prompt and the half-typed line again.
 */
void cli_print_event(const char *msg, uint32_t value);

#endif /* CLI_H */
