/**
 * @file    cli_line.h
 * @brief   Line editor for a serial command line (pure logic, no I/O).
 *
 * Characters are fed one at a time; the editor builds a line and tells
 * the caller what to echo. Supports Backspace/DEL, CR, LF and CR LF line
 * endings, ignores other control characters and protects against lines
 * longer than the buffer (the whole line is then rejected, never cut).
 */
#ifndef CLI_LINE_H
#define CLI_LINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CLI_LINE_MAX    64U     /* including the terminating NUL */

typedef enum
{
    CLI_LINE_NONE = 0,          /**< Nothing to do (ignored character).        */
    CLI_LINE_ECHO,              /**< Character accepted: echo it.              */
    CLI_LINE_ERASE,             /**< Backspace accepted: echo "\b \b".         */
    CLI_LINE_READY,             /**< Enter: line complete, call cli_line_get(). */
    CLI_LINE_TOO_LONG           /**< Enter on an over-long line: line discarded. */
} cli_line_event_t;

typedef struct
{
    char     buf[CLI_LINE_MAX];
    uint32_t len;
    bool     overflowed;        /**< Characters were dropped on this line. */
    bool     last_was_cr;       /**< To treat CR LF as a single Enter.     */
} cli_line_t;

void cli_line_init(cli_line_t *line);

/** @brief  Feed one received character. */
cli_line_event_t cli_line_feed(cli_line_t *line, char c);

/**
 * @brief  After CLI_LINE_READY: the NUL-terminated line. Valid until the
 *         next cli_line_feed()/cli_line_clear(). The caller may modify it
 *         in place (the tokenizer does).
 */
char *cli_line_get(cli_line_t *line);

/** @brief  Start a new, empty line. */
void cli_line_clear(cli_line_t *line);

#endif /* CLI_LINE_H */
