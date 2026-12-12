/**
 * @file    fmt.c
 * @brief   Integer-to-text helpers (see fmt.h).
 */
#include "fmt.h"

size_t fmt_u32_dec(char *buf, size_t size, uint32_t value)
{
    char   tmp[FMT_U32_DEC_MAX_LEN];
    size_t n = 0U;

    if ((buf == 0) || (size == 0U))
    {
        return 0U;
    }

    /* Generate digits in reverse (at least one digit for 0). */
    do
    {
        tmp[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);

    if (n + 1U > size)
    {
        buf[0] = '\0';
        return 0U;
    }
    for (size_t i = 0U; i < n; i++)
    {
        buf[i] = tmp[n - 1U - i];
    }
    buf[n] = '\0';
    return n;
}

size_t fmt_u32_dec_pad(char *buf, size_t size, uint32_t value, uint32_t width)
{
    char digits[FMT_U32_DEC_MAX_LEN + 1U];
    const size_t n = fmt_u32_dec(digits, sizeof(digits), value);
    const size_t pad = (width > n) ? (width - n) : 0U;

    if ((buf == 0) || (size == 0U))
    {
        return 0U;
    }
    if ((n + pad + 1U) > size)
    {
        buf[0] = '\0';
        return 0U;
    }
    for (size_t i = 0U; i < pad; i++)
    {
        buf[i] = '0';
    }
    for (size_t i = 0U; i <= n; i++)        /* includes the NUL */
    {
        buf[pad + i] = digits[i];
    }
    return n + pad;
}

size_t fmt_u32_hex(char *buf, size_t size, uint32_t value)
{
    static const char digits[] = "0123456789ABCDEF";

    if ((buf == 0) || (size == 0U))
    {
        return 0U;
    }
    if (size < FMT_U32_HEX_LEN + 1U)
    {
        buf[0] = '\0';
        return 0U;
    }

    buf[0] = '0';
    buf[1] = 'x';
    for (size_t i = 0U; i < 8U; i++)
    {
        buf[2U + i] = digits[(value >> (28U - (4U * i))) & 0xFU];
    }
    buf[FMT_U32_HEX_LEN] = '\0';
    return FMT_U32_HEX_LEN;
}
