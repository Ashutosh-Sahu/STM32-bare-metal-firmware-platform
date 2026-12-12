/**
 * @file    cli_dispatch.c
 * @brief   Table-driven command dispatcher (see cli_dispatch.h).
 */
#include "cli_dispatch.h"
#include "cli_parse.h"

const cli_command_t *cli_find(const cli_command_t *table, size_t count, const char *name)
{
    if ((table == 0) || (name == 0))
    {
        return 0;
    }
    for (size_t i = 0U; i < count; i++)
    {
        if (cli_streq_nocase(table[i].name, name))
        {
            return &table[i];
        }
    }
    return 0;
}

cli_result_t cli_execute(const cli_command_t *table, size_t count, char *line,
                         const cli_command_t **matched)
{
    char *argv[CLI_MAX_ARGS];

    if (matched != 0)
    {
        *matched = 0;
    }

    const int argc = cli_tokenize(line, argv, CLI_MAX_ARGS);
    if (argc < 0)
    {
        return CLI_ERR_TOO_MANY_ARGS;
    }
    if (argc == 0)
    {
        return CLI_EMPTY;
    }

    const cli_command_t *cmd = cli_find(table, count, argv[0]);
    if ((cmd == 0) || (cmd->handler == 0))
    {
        return CLI_ERR_UNKNOWN;
    }
    if (matched != 0)
    {
        *matched = cmd;
    }
    return cmd->handler(argc, argv);
}
