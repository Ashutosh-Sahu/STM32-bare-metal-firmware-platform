/**
 * @file    test_cli.c
 * @brief   Host tests: CLI line editor, tokenizer, number parser, dispatcher.
 */
#include <stdint.h>
#include <string.h>
#include "test_framework.h"
#include "cli_line.h"
#include "cli_parse.h"
#include "cli_dispatch.h"

void run_cli_tests(void);

/* ---- helpers --------------------------------------------------------- */

/* Feed a string; return the event of the last character. */
static cli_line_event_t feed_str(cli_line_t *l, const char *s)
{
    cli_line_event_t ev = CLI_LINE_NONE;
    while (*s != '\0') { ev = cli_line_feed(l, *s++); }
    return ev;
}

/* ---- line editor ----------------------------------------------------- */

static void test_line_basic_cr(void)
{
    cli_line_t l;
    cli_line_init(&l);
    TEST_ASSERT_EQ_U32(CLI_LINE_ECHO, cli_line_feed(&l, 'l'));
    (void)feed_str(&l, "ed on");
    TEST_ASSERT_EQ_U32(CLI_LINE_READY, cli_line_feed(&l, '\r'));
    TEST_ASSERT(strcmp(cli_line_get(&l), "led on") == 0);
}

static void test_line_crlf_is_one_enter(void)
{
    cli_line_t l;
    cli_line_init(&l);
    (void)feed_str(&l, "help");
    TEST_ASSERT_EQ_U32(CLI_LINE_READY, cli_line_feed(&l, '\r'));
    cli_line_clear(&l);
    TEST_ASSERT_EQ_U32(CLI_LINE_NONE, cli_line_feed(&l, '\n'));    /* LF of CR LF */
    TEST_ASSERT_EQ_U32(0U, l.len);
}

static void test_line_lone_lf_is_enter(void)
{
    cli_line_t l;
    cli_line_init(&l);
    (void)feed_str(&l, "uptime");
    TEST_ASSERT_EQ_U32(CLI_LINE_READY, cli_line_feed(&l, '\n'));
    TEST_ASSERT(strcmp(cli_line_get(&l), "uptime") == 0);
}

static void test_line_backspace(void)
{
    cli_line_t l;
    cli_line_init(&l);
    TEST_ASSERT_EQ_U32(CLI_LINE_NONE, cli_line_feed(&l, '\b'));    /* empty: nothing */
    (void)feed_str(&l, "lex");
    TEST_ASSERT_EQ_U32(CLI_LINE_ERASE, cli_line_feed(&l, 0x7F));
    TEST_ASSERT_EQ_U32(CLI_LINE_ERASE, cli_line_feed(&l, '\b'));
    (void)feed_str(&l, "ed\r");
    TEST_ASSERT(strcmp(cli_line_get(&l), "led") == 0);
}

static void test_line_ignores_control_and_non_ascii(void)
{
    cli_line_t l;
    cli_line_init(&l);
    TEST_ASSERT_EQ_U32(CLI_LINE_NONE, cli_line_feed(&l, 0x1B));    /* ESC */
    TEST_ASSERT_EQ_U32(CLI_LINE_NONE, cli_line_feed(&l, (char)0xE9));
    TEST_ASSERT_EQ_U32(CLI_LINE_NONE, cli_line_feed(&l, '\t'));
    TEST_ASSERT_EQ_U32(0U, l.len);
}

static void test_line_too_long_rejected_not_truncated(void)
{
    cli_line_t l;
    cli_line_init(&l);
    for (uint32_t i = 0U; i < CLI_LINE_MAX - 1U; i++)
    {
        TEST_ASSERT_EQ_U32(CLI_LINE_ECHO, cli_line_feed(&l, 'a'));
    }
    TEST_ASSERT_EQ_U32(CLI_LINE_NONE, cli_line_feed(&l, 'b'));     /* no room */
    TEST_ASSERT_EQ_U32(CLI_LINE_TOO_LONG, cli_line_feed(&l, '\r'));
    TEST_ASSERT_EQ_U32(CLI_LINE_MAX - 1U, (uint32_t)strlen(l.buf));/* NUL kept in bounds */

    cli_line_clear(&l);                                            /* next line is fine */
    TEST_ASSERT_EQ_U32(CLI_LINE_READY, feed_str(&l, "ok\r"));
}

/* ---- tokenizer ------------------------------------------------------- */

static void test_tokenize(void)
{
    char line[] = "  pwm \t set   50  ";
    char *argv[CLI_MAX_ARGS];
    TEST_ASSERT_EQ_U32(3U, (uint32_t)cli_tokenize(line, argv, CLI_MAX_ARGS));
    TEST_ASSERT(strcmp(argv[0], "pwm") == 0);
    TEST_ASSERT(strcmp(argv[1], "set") == 0);
    TEST_ASSERT(strcmp(argv[2], "50") == 0);

    char blank[] = "   ";
    TEST_ASSERT_EQ_U32(0U, (uint32_t)cli_tokenize(blank, argv, CLI_MAX_ARGS));

    char many[] = "a b c d";
    TEST_ASSERT(cli_tokenize(many, argv, 3U) == -1);
}

/* ---- number parser --------------------------------------------------- */

static void test_parse_u32_valid(void)
{
    uint32_t v = 0U;
    TEST_ASSERT(cli_parse_u32("0", 0U, 100U, &v));
    TEST_ASSERT_EQ_U32(0U, v);
    TEST_ASSERT(cli_parse_u32("100", 0U, 100U, &v));
    TEST_ASSERT_EQ_U32(100U, v);
    TEST_ASSERT(cli_parse_u32("007", 0U, 100U, &v));
    TEST_ASSERT_EQ_U32(7U, v);
    TEST_ASSERT(cli_parse_u32("4294967295", 0U, UINT32_MAX, &v));
    TEST_ASSERT_EQ_U32(4294967295U, v);
}

static void test_parse_u32_invalid(void)
{
    uint32_t v = 1234U;
    TEST_ASSERT(!cli_parse_u32("", 0U, 100U, &v));
    TEST_ASSERT(!cli_parse_u32("-5", 0U, 100U, &v));
    TEST_ASSERT(!cli_parse_u32("+5", 0U, 100U, &v));
    TEST_ASSERT(!cli_parse_u32("5%", 0U, 100U, &v));
    TEST_ASSERT(!cli_parse_u32("0x10", 0U, 100U, &v));
    TEST_ASSERT(!cli_parse_u32("1 2", 0U, 100U, &v));
    TEST_ASSERT(!cli_parse_u32("101", 0U, 100U, &v));              /* above max */
    TEST_ASSERT(!cli_parse_u32("4", 5U, 100U, &v));                /* below min */
    TEST_ASSERT(!cli_parse_u32("4294967296", 0U, UINT32_MAX, &v)); /* overflow */
    TEST_ASSERT(!cli_parse_u32("99999999999", 0U, UINT32_MAX, &v));
    TEST_ASSERT(!cli_parse_u32(0, 0U, 100U, &v));
    TEST_ASSERT_EQ_U32(1234U, v);                                  /* untouched */
}

static void test_streq_nocase(void)
{
    TEST_ASSERT(cli_streq_nocase("LED", "led"));
    TEST_ASSERT(cli_streq_nocase("Toggle", "tOGGLE"));
    TEST_ASSERT(!cli_streq_nocase("led", "leds"));
    TEST_ASSERT(!cli_streq_nocase("le", "led"));
    TEST_ASSERT(!cli_streq_nocase(0, "led"));
}

/* ---- dispatcher ------------------------------------------------------ */

static int  s_calls;
static int  s_last_argc;
static char s_last_arg1[16];

static cli_result_t fake_led(int argc, char *argv[])
{
    s_calls++;
    s_last_argc = argc;
    s_last_arg1[0] = '\0';
    if (argc != 2) { return CLI_ERR_USAGE; }
    strncpy(s_last_arg1, argv[1], sizeof(s_last_arg1) - 1U);
    s_last_arg1[sizeof(s_last_arg1) - 1U] = '\0';
    return cli_streq_nocase(argv[1], "on") ? CLI_OK : CLI_ERR_USAGE;
}

static cli_result_t fake_fail(int argc, char *argv[])
{
    (void)argc; (void)argv;
    return CLI_ERR_FAILED;
}

static const cli_command_t s_table[] = {
    { "led",  "led on", "LED", fake_led  },
    { "fail", "fail",   "x",   fake_fail },
};
#define TABLE_N (sizeof(s_table) / sizeof(s_table[0]))

static void test_dispatch(void)
{
    const cli_command_t *m;
    char l1[] = "LED on";
    s_calls = 0;
    TEST_ASSERT_EQ_U32(CLI_OK, cli_execute(s_table, TABLE_N, l1, &m));
    TEST_ASSERT(m == &s_table[0]);
    TEST_ASSERT_EQ_U32(1U, (uint32_t)s_calls);
    TEST_ASSERT(strcmp(s_last_arg1, "on") == 0);

    char l2[] = "led";
    TEST_ASSERT_EQ_U32(CLI_ERR_USAGE, cli_execute(s_table, TABLE_N, l2, &m));
    TEST_ASSERT(m == &s_table[0]);                     /* caller can print usage */

    char l3[] = "blink";
    TEST_ASSERT_EQ_U32(CLI_ERR_UNKNOWN, cli_execute(s_table, TABLE_N, l3, &m));
    TEST_ASSERT(m == 0);

    char l4[] = "   ";
    TEST_ASSERT_EQ_U32(CLI_EMPTY, cli_execute(s_table, TABLE_N, l4, &m));

    char l5[] = "led 1 2 3 4 5 6 7 8";                  /* 9 words */
    s_calls = 0;
    TEST_ASSERT_EQ_U32(CLI_ERR_TOO_MANY_ARGS, cli_execute(s_table, TABLE_N, l5, &m));
    TEST_ASSERT_EQ_U32(0U, (uint32_t)s_calls);         /* handler not called */

    char l6[] = "fail";
    TEST_ASSERT_EQ_U32(CLI_ERR_FAILED, cli_execute(s_table, TABLE_N, l6, 0));
}

void run_cli_tests(void)
{
    printf("cli\n");
    RUN_TEST(test_line_basic_cr);
    RUN_TEST(test_line_crlf_is_one_enter);
    RUN_TEST(test_line_lone_lf_is_enter);
    RUN_TEST(test_line_backspace);
    RUN_TEST(test_line_ignores_control_and_non_ascii);
    RUN_TEST(test_line_too_long_rejected_not_truncated);
    RUN_TEST(test_tokenize);
    RUN_TEST(test_parse_u32_valid);
    RUN_TEST(test_parse_u32_invalid);
    RUN_TEST(test_streq_nocase);
    RUN_TEST(test_dispatch);
}
