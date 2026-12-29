/**
 * @file    cli_parser.h
 * @brief   Command-line helpers with no hardware access (unit-tested on a PC):
 *          a line editor, a word splitter and a number parser.
 */
#ifndef CLI_PARSER_H
#define CLI_PARSER_H

#include <stdbool.h>
#include <stdint.h>

#define CLI_LINE_MAX    64U     /* longest line + 1 for the terminating '\0' */
#define CLI_MAX_ARGS    8U      /* most words in one command */

/* ---- line editor ------------------------------------------------------ */

/** What the caller should do after feeding one character. */
typedef enum
{
    CLI_LINE_NONE = 0,      /**< ignored character, nothing to do       */
    CLI_LINE_ECHO,          /**< stored: echo the character back        */
    CLI_LINE_ERASE,         /**< backspace: send "\b \b" to erase it    */
    CLI_LINE_READY,         /**< Enter: the line is complete            */
    CLI_LINE_TOO_LONG       /**< Enter, but the line was too long       */
} cli_line_event_t;

typedef struct
{
    char     buf[CLI_LINE_MAX];
    uint32_t len;
    bool     overflowed;    /**< characters were dropped on this line   */
    bool     last_was_cr;   /**< so that CR followed by LF is one Enter */
} cli_line_t;

/** @brief  Start with an empty line (call once at start-up). */
void cli_line_init(cli_line_t *line);

/**
 * @brief  Empty the line after it was used. Unlike cli_line_init(), this
 *         remembers whether the last character was CR, so the LF of a
 *         CR LF pair is not seen as a second Enter.
 */
void cli_line_clear(cli_line_t *line);

/**
 * @brief  Add one received character. Handles Backspace/DEL, and Enter
 *         sent as CR, LF or CR LF. Other control characters are ignored.
 */
cli_line_event_t cli_line_feed(cli_line_t *line, char c);

/* ---- parsing ------------------------------------------------------------ */

/**
 * @brief  Split @p line into words at spaces (changes @p line in place).
 * @param  argv  Gets a pointer to each word.
 * @return Number of words, or -1 if there are more than @p max_args.
 */
int cli_split_words(char *line, char *argv[], uint32_t max_args);

/**
 * @brief  Read a whole decimal number in the range [min, max].
 *         Only digits are accepted ("12a", "-5", "" are rejected), and
 *         numbers too big for 32 bits are rejected instead of wrapping.
 */
bool cli_parse_u32(const char *str, uint32_t min, uint32_t max, uint32_t *out);

/** @brief  Compare two strings, ignoring upper/lower case. */
bool cli_streq_nocase(const char *a, const char *b);

#endif /* CLI_PARSER_H */
