/**
 * @file    cli_parse.h
 * @brief   Command-line tokenizer and strict argument parsers (pure logic).
 */
#ifndef CLI_PARSE_H
#define CLI_PARSE_H

#include <stdbool.h>
#include <stdint.h>

#define CLI_MAX_ARGS    8U

/**
 * @brief  Split @p line in place on spaces/tabs (runs collapse).
 * @param  argv      Receives pointers into @p line.
 * @param  max_args  Capacity of @p argv.
 * @return Number of tokens, or -1 if there are more than @p max_args.
 */
int cli_tokenize(char *line, char *argv[], uint32_t max_args);

/**
 * @brief  Parse an unsigned decimal number in [min, max].
 *
 * Strict: digits only (no sign, spaces, hex or trailing characters), and
 * values that overflow 32 bits are rejected rather than wrapped.
 */
bool cli_parse_u32(const char *str, uint32_t min, uint32_t max, uint32_t *out);

/** @brief  ASCII case-insensitive string equality. */
bool cli_streq_nocase(const char *a, const char *b);

#endif /* CLI_PARSE_H */
