/**
 * @file    cli_parse.c
 * @brief   Tokenizer and argument parsers (see cli_parse.h).
 */
#include "cli_parse.h"

static bool is_space(char c)
{
    return (c == ' ') || (c == '\t');
}

int cli_tokenize(char *line, char *argv[], uint32_t max_args)
{
    uint32_t argc = 0U;

    if ((line == 0) || (argv == 0))
    {
        return -1;
    }

    char *p = line;
    for (;;)
    {
        while (is_space(*p)) { *p = '\0'; p++; }   /* skip separators */
        if (*p == '\0')
        {
            break;
        }
        if (argc >= max_args)
        {
            return -1;
        }
        argv[argc++] = p;
        while ((*p != '\0') && !is_space(*p)) { p++; }
    }
    return (int)argc;
}

bool cli_parse_u32(const char *str, uint32_t min, uint32_t max, uint32_t *out)
{
    uint32_t value = 0U;

    if ((str == 0) || (out == 0) || (*str == '\0'))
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
        if (value > ((UINT32_MAX - digit) / 10U))   /* value*10 + digit would overflow */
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
    if ((a == 0) || (b == 0))
    {
        return false;
    }
    while ((*a != '\0') && (*b != '\0'))
    {
        if (to_lower(*a) != to_lower(*b))
        {
            return false;
        }
        a++;
        b++;
    }
    return (*a == '\0') && (*b == '\0');
}
