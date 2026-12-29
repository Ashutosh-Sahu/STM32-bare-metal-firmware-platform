/**
 * @file    test_cli.c
 * @brief   Host tests: CLI line editor, word splitter, number parser.
 */
#include <stdint.h>
#include <string.h>
#include "test_framework.h"
#include "cli_parser.h"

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
    TEST_ASSERT(strcmp(l.buf, "led on") == 0);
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
    TEST_ASSERT(strcmp(l.buf, "uptime") == 0);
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
    TEST_ASSERT(strcmp(l.buf, "led") == 0);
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

/* ---- word splitter ------------------------------------------------------- */

static void test_split_words(void)
{
    char line[] = "  pwm \t set   50  ";
    char *argv[CLI_MAX_ARGS];
    TEST_ASSERT_EQ_U32(3U, (uint32_t)cli_split_words(line, argv, CLI_MAX_ARGS));
    TEST_ASSERT(strcmp(argv[0], "pwm") == 0);
    TEST_ASSERT(strcmp(argv[1], "set") == 0);
    TEST_ASSERT(strcmp(argv[2], "50") == 0);

    char blank[] = "   ";
    TEST_ASSERT_EQ_U32(0U, (uint32_t)cli_split_words(blank, argv, CLI_MAX_ARGS));

    char many[] = "a b c d";
    TEST_ASSERT(cli_split_words(many, argv, 3U) == -1);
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
    RUN_TEST(test_split_words);
    RUN_TEST(test_parse_u32_valid);
    RUN_TEST(test_parse_u32_invalid);
    RUN_TEST(test_streq_nocase);
}
