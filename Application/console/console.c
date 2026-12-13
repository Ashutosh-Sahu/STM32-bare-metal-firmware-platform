/**
 * @file    console.c
 * @brief   VCP console implementation (see console.h).
 */
#include "console.h"
#include "board.h"
#include "gpio.h"
#include "usart.h"
#include "fmt.h"
#include "ring_buffer.h"

#define CONSOLE_USART   USART2

static uint8_t       s_rx_storage[CONSOLE_RX_BUFFER_SIZE];
static ring_buffer_t s_rx_buffer;

fw_status_t console_init(void)
{
    /* TX: push-pull AF output. RX: AF input with pull-up so the line idles
     * high (UART idle level) even if nothing drives it. */
    const gpio_config_t tx_cfg = {
        .mode = GPIO_MODE_AF, .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_MEDIUM, .pull = GPIO_PULL_NONE, .af = BOARD_VCP_AF
    };
    const gpio_config_t rx_cfg = {
        .mode = GPIO_MODE_AF, .otype = GPIO_OTYPE_PUSHPULL,
        .speed = GPIO_SPEED_MEDIUM, .pull = GPIO_PULL_UP, .af = BOARD_VCP_AF
    };

    fw_status_t st = gpio_init(BOARD_VCP_TX_PORT, BOARD_VCP_TX_PIN, &tx_cfg);
    if (st == FW_OK)
    {
        st = gpio_init(BOARD_VCP_RX_PORT, BOARD_VCP_RX_PIN, &rx_cfg);
    }
    if (st == FW_OK)
    {
        st = usart_init(CONSOLE_USART, CONSOLE_BAUD);
    }
    if (st == FW_OK)
    {
        st = rb_init(&s_rx_buffer, s_rx_storage, CONSOLE_RX_BUFFER_SIZE);
    }
    if (st == FW_OK)
    {
        st = usart_rx_irq_enable(CONSOLE_USART, &s_rx_buffer, CONSOLE_RX_IRQ_PRIORITY);
    }
    return st;
}

console_rx_stats_t console_rx_stats(void)
{
    console_rx_stats_t st;
    st.buffered = rb_count(&s_rx_buffer);
    st.peak     = rb_peak(&s_rx_buffer);
    st.dropped  = rb_overflow_count(&s_rx_buffer);
    return st;
}

void console_write(const char *str)
{
    (void)usart_write_str(CONSOLE_USART, str);
}

void console_writeln(const char *str)
{
    console_write(str);
    console_write("\r\n");
}

void console_write_u32(uint32_t value)
{
    char buf[FMT_U32_DEC_MAX_LEN + 1U];
    (void)fmt_u32_dec(buf, sizeof(buf), value);
    console_write(buf);
}

void console_write_centi(int32_t centi)
{
    char frac[3];
    /* Magnitude without overflow for INT32_MIN. */
    const uint32_t mag = (centi < 0) ? ((uint32_t)(-(centi + 1)) + 1U) : (uint32_t)centi;
    if (centi < 0)
    {
        console_put_char('-');
    }
    console_write_u32(mag / 100U);
    console_put_char('.');
    (void)fmt_u32_dec_pad(frac, sizeof(frac), mag % 100U, 2U);
    console_write(frac);
}

void console_write_hex(uint32_t value)
{
    char buf[FMT_U32_HEX_LEN + 1U];
    (void)fmt_u32_hex(buf, sizeof(buf), value);
    console_write(buf);
}

void console_write_kv(const char *label, uint32_t value)
{
    console_write(label);
    console_write_u32(value);
    console_write("\r\n");
}

bool console_read_char(char *c)
{
    uint8_t b;
    if ((c == 0) || !usart_read_byte(CONSOLE_USART, &b))
    {
        return false;
    }
    *c = (char)b;
    return true;
}

void console_put_char(char c)
{
    (void)usart_write_byte(CONSOLE_USART, (uint8_t)c);
}
