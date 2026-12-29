/**
 * @file    cli_parser.c
 * @brief   Line editor, word splitter and number parser (see cli_parser.h).
 */
#include "cli_parser.h"

/* ---- line editor ------------------------------------------------------ */

void cli_line_init(cli_line_t *line)
{
    line->last_was_cr = false;
    cli_line_clear(line);
}

void cli_line_clear(cli_line_t *line)
{
    line->len        = 0U;
    line->buf[0]     = '\0';
    line->overflowed = false;
}

cli_line_event_t cli_line_feed(cli_line_t *line, char c)
{
    const bool prev_was_cr = line->last_was_cr;
    line->last_was_cr = (c == '\r');

    /* LF right after CR: second half of a CR LF Enter, already handled. */
    if ((c == '\n') && prev_was_cr)
    {
        return CLI_LINE_NONE;
    }

    /* Enter (CR or LF). The caller reads line->buf, then calls cli_line_clear(). */
    if ((c == '\r') || (c == '\n'))
    {
        return line->overflowed ? CLI_LINE_TOO_LONG : CLI_LINE_READY;
    }

    /* Backspace or DEL: remove the last character, if there is one. */
    if ((c == '\b') || (c == 0x7F))
    {
        if (line->len == 0U)
        {
            return CLI_LINE_NONE;
        }
        line->len--;
        line->buf[line->len] = '\0';
        return CLI_LINE_ERASE;
    }

    /* Only printable ASCII is stored. */
    if ((c < ' ') || (c > '~'))
    {
        return CLI_LINE_NONE;
    }

    /* Full: remember it, so the whole line is rejected at Enter (running
     * a cut-off command could do the wrong thing). */
    if (line->len >= (CLI_LINE_MAX - 1U))
    {
        line->overflowed = true;
        return CLI_LINE_NONE;
    }

    line->buf[line->len] = c;
    line->len++;
    line->buf[line->len] = '\0';
    return CLI_LINE_ECHO;
}

/* ---- parsing ------------------------------------------------------------ */

int cli_split_words(char *line, char *argv[], uint32_t max_args)
{
    uint32_t argc = 0U;
    char *p = line;

    while (*p != '\0')
    {
        /* Turn the spaces between words into '\0' so each word ends there. */
        if ((*p == ' ') || (*p == '\t'))
        {
            *p = '\0';
            p++;
            continue;
        }

        /* Start of a word. */
        if (argc >= max_args)
        {
            return -1;
        }
        argv[argc] = p;
        argc++;

        /* Skip to the end of the word. */
        while ((*p != '\0') && (*p != ' ') && (*p != '\t'))
        {
            p++;
        }
    }
    return (int)argc;
}

bool cli_parse_u32(const char *str, uint32_t min, uint32_t max, uint32_t *out)
{
    uint32_t value = 0U;

    if ((str == 0) || (*str == '\0'))
    {
        return false;
    }

    for (const char *p = str; *p != '\0'; p++)
    {
        if ((*p < '0') || (*p > '9'))
        {
            return false;
        }
        const uint32_t digit = (uint32_t)(*p - '0');

        /* Would value * 10 + digit go above UINT32_MAX? Check before doing it. */
        if (value > ((UINT32_MAX - digit) / 10U))
        {
            return false;
        }
        value = (value * 10U) + digit;
    }

    if ((value < min) || (value > max))
    {
        return false;
    }
    *out = value;
    return true;
}

static char to_lower(char c)
{
    return ((c >= 'A') && (c <= 'Z')) ? (char)(c - 'A' + 'a') : c;
}

bool cli_streq_nocase(const char *a, const char *b)
{
    while ((*a != '\0') && (to_lower(*a) == to_lower(*b)))
    {
        a++;
        b++;
    }
    return to_lower(*a) == to_lower(*b);    /* both '\0' only if equal */
}
