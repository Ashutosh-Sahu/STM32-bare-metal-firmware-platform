/**
 * @file    fmt.h
 * @brief   Minimal integer-to-text formatting (no printf, no heap).
 *
 * newlib's printf family would add several KB of Flash and may call malloc.
 * These helpers cover what the firmware prints: unsigned decimal and hex.
 * All functions write a NUL-terminated string and return its length, or 0
 * if the buffer is too small (the buffer then holds an empty string).
 */
#ifndef FMT_H
#define FMT_H

#include <stddef.h>
#include <stdint.h>

#define FMT_U32_DEC_MAX_LEN     10U     /* "4294967295"  */
#define FMT_U32_HEX_LEN         10U     /* "0x" + 8 digits */

/** @brief  Unsigned decimal, e.g. 48000000 -> "48000000". */
size_t fmt_u32_dec(char *buf, size_t size, uint32_t value);

/** @brief  Decimal, zero-padded to at least @p width digits, e.g. (7, 2) -> "07". */
size_t fmt_u32_dec_pad(char *buf, size_t size, uint32_t value, uint32_t width);

/** @brief  Fixed-width hex with prefix, e.g. 0x2A -> "0x0000002A". */
size_t fmt_u32_hex(char *buf, size_t size, uint32_t value);

#endif /* FMT_H */
