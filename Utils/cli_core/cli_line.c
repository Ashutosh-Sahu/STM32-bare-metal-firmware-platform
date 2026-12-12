/**
 * @file    cli_line.c
 * @brief   Serial line editor (see cli_line.h).
 */
#include "cli_line.h"

void cli_line_init(cli_line_t *line)
{
    if (line == 0)
    {
        return;
    }
    line->last_was_cr = false;
    cli_line_clear(line);
}

void cli_line_clear(cli_line_t *line)
{
    if (line == 0)
    {
        return;
    }
    line->len        = 0U;
    line->buf[0]     = '\0';
    line->overflowed = false;
}

cli_line_event_t cli_line_feed(cli_line_t *line, char c)
{
    if (line == 0)
    {
        return CLI_LINE_NONE;
    }

    const bool prev_cr = line->last_was_cr;
    line->last_was_cr = (c == '\r');

    /* Enter: CR, or LF that is not the second half of CR LF. */
    if ((c == '\r') || ((c == '\n') && !prev_cr))
    {
        line->buf[line->len] = '\0';
        return line->overflowed ? CLI_LINE_TOO_LONG : CLI_LINE_READY;
    }
    if (c == '\n')
    {
        return CLI_LINE_NONE;               /* LF of CR LF */
    }

    if ((c == '\b') || (c == 0x7F))         /* Backspace / DEL */
    {
        if (line->len == 0U)
        {
            return CLI_LINE_NONE;
        }
        line->len--;
        line->buf[line->len] = '\0';
        return CLI_LINE_ERASE;
    }

    if ((c < 0x20) || (c > 0x7E))           /* other control / non-ASCII */
    {
        return CLI_LINE_NONE;
    }

    if (line->len >= (CLI_LINE_MAX - 1U))
    {
        line->overflowed = true;            /* keep reading until Enter */
        return CLI_LINE_NONE;
    }

    line->buf[line->len] = c;
    line->len++;
    line->buf[line->len] = '\0';
    return CLI_LINE_ECHO;
}

char *cli_line_get(cli_line_t *line)
{
    return (line != 0) ? line->buf : 0;
}
