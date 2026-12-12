/**
 * @file    cli_dispatch.h
 * @brief   Table-driven command dispatcher (pure logic, no I/O).
 *
 * Commands live in a const table (Flash, no RAM, no heap). Each handler
 * validates its own arguments and returns a cli_result_t; the caller turns
 * results into messages, using the command's usage text for CLI_ERR_USAGE.
 */
#ifndef CLI_DISPATCH_H
#define CLI_DISPATCH_H

#include <stddef.h>
#include <stdint.h>

typedef enum
{
    CLI_OK = 0,             /**< Command ran successfully.                    */
    CLI_EMPTY,              /**< Blank line: nothing to do.                   */
    CLI_ERR_UNKNOWN,        /**< First word matches no command.               */
    CLI_ERR_USAGE,          /**< Wrong / missing / invalid arguments.         */
    CLI_ERR_TOO_MANY_ARGS,  /**< More than CLI_MAX_ARGS words.                */
    CLI_ERR_FAILED          /**< Arguments fine, but the action failed.       */
} cli_result_t;

typedef cli_result_t (*cli_handler_t)(int argc, char *argv[]);

typedef struct
{
    const char   *name;     /**< First word, matched case-insensitively.  */
    const char   *usage;    /**< e.g. "led on|off|toggle|blink".          */
    const char   *help;     /**< One-line description for 'help'.         */
    cli_handler_t handler;  /**< Receives all words, argv[0] = name.      */
} cli_command_t;

/**
 * @brief  Tokenize @p line (modified in place) and run the matching command.
 * @param  matched  Out (may be NULL): the command found, or NULL.
 */
cli_result_t cli_execute(const cli_command_t *table, size_t count, char *line,
                         const cli_command_t **matched);

/** @brief  Look up a command by name (case-insensitive). NULL if not found. */
const cli_command_t *cli_find(const cli_command_t *table, size_t count, const char *name);

#endif /* CLI_DISPATCH_H */
