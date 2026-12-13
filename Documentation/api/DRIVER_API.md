# Driver API Reference

Generated from the driver headers in `Drivers/` (prototypes and their
doc comments). Every function that can fail returns `fw_status_t`
(`FW_OK` = 0, `FW_ERR_PARAM`, `FW_ERR_TIMEOUT`, `FW_ERR_BUSY`,
`FW_ERR_STATE`, `FW_ERR_HW`; see `Core/fw_status.h`).

## Drivers

- [rcc](#rcc)
- [gpio](#gpio)
- [exti](#exti)
- [systick](#systick)
- [timer](#timer)
- [pwm](#pwm)
- [usart](#usart)
- [adc](#adc)
- [iwdg](#iwdg)
- [power](#power)

<a id="rcc"></a>
## RCC — `Drivers/rcc/rcc.h`

```text
Register-level RCC (Reset and Clock Control) driver for STM32F030x8.

Clock tree configured by rcc_clock_init_48mhz():

  HSI 8 MHz --> /2 --> PLL x12 --> SYSCLK 48 MHz --> AHB /1 --> HCLK 48 MHz
                                                  --> APB /1 --> PCLK 48 MHz

Reference: RM0360 (STM32F030x4/x6/x8/xC reference manual), section "Reset
and clock control (RCC)" and "Flash memory" (read latency).
```

| Function | Description |
|---|---|
| `fw_status_t rcc_clock_init_48mhz(void);` | Switch SYSCLK to 48 MHz from HSI/2 x 12 via the PLL.  Sequence: ensure HSI on -> move SYSCLK to HSI if needed -> stop PLL -> set 1 flash wait state + prefetch -> program PLL -> start PLL -> switch. On any timeout the clock is restored to HSI 8 MHz, flash latency to 0, and FW_ERR_TIMEOUT is returned. SystemCoreClock is updated either way. — **return** FW_OK when SYSCLK is confirmed (SWS bits) to come from the PLL. |
| `uint32_t rcc_get_sysclk_hz(void);` | SYSCLK frequency in Hz, decoded from the live RCC registers. |
| `uint32_t rcc_get_hclk_hz(void);` | HCLK (AHB / core) frequency in Hz, decoded from RCC registers. |
| `uint32_t rcc_get_pclk_hz(void);` | PCLK (APB) frequency in Hz, decoded from RCC registers. |
| `uint32_t rcc_get_timer_clk_hz(void);` | Clock fed to the APB timers (TIM1/3/6/14/15/16/17). RM0360: equals PCLK when the APB prescaler is 1, else 2 x PCLK. |
| `uint32_t rcc_take_reset_flags(void);` | Read the reset-cause flags, then clear them (RMVF) so the next reset reports only its own cause. Call once, early at boot. — **return** RCC_CSR masked with RCC_RESET_FLAGS_MASK. |
| `fw_status_t rcc_periph_clock_enable(rcc_bus_t bus, uint32_t mask);` | Enable a peripheral clock. — **param** bus   Bus register holding the enable bit. — **param** mask  CMSIS enable mask, e.g. RCC_APB1ENR_USART2EN. |
| `fw_status_t rcc_periph_clock_disable(rcc_bus_t bus, uint32_t mask);` | Disable a peripheral clock (same arguments as enable). |
| `fw_status_t rcc_gpio_clock_enable(const GPIO_TypeDef *port);` | Enable the AHB clock of a GPIO port. — **return** FW_ERR_PARAM if @p port is not GPIOA/B/C/D/F. |

<a id="gpio"></a>
## GPIO — `Drivers/gpio/gpio.h`

```text
Register-level GPIO driver for STM32F030x8.

Ports available on STM32F030R8 (LQFP64): GPIOA, GPIOB, GPIOC, GPIOD, GPIOF.
Each pin is configured through MODER, OTYPER, OSPEEDR, PUPDR and AFR[2]
(RM0360, "General-purpose I/Os (GPIO)"). Alternate functions are AF0..AF7.
```

| Function | Description |
|---|---|
| `fw_status_t gpio_init(GPIO_TypeDef *port, uint8_t pin, const gpio_config_t *cfg);` | Enable the port clock and apply a full pin configuration. — **return** FW_ERR_PARAM for an invalid port, pin, AF number or NULL config. |
| `fw_status_t gpio_set_pull(GPIO_TypeDef *port, uint8_t pin, gpio_pull_t pull);` | Change only the pull-up / pull-down setting of a pin. |
| `fw_status_t gpio_set_speed(GPIO_TypeDef *port, uint8_t pin, gpio_speed_t speed);` | Change only the output speed of a pin. |
| `fw_status_t gpio_set_af(GPIO_TypeDef *port, uint8_t pin, uint8_t af);` | Select alternate function @p af (0..7) and put the pin in AF mode. |
| `void gpio_write(GPIO_TypeDef *port, uint8_t pin, bool high);` | Drive an output pin high (true) or low (false). Atomic (BSRR/BRR). |
| `bool gpio_read(const GPIO_TypeDef *port, uint8_t pin);` | Read the logic level on a pin (IDR). |
| `void gpio_toggle(GPIO_TypeDef *port, uint8_t pin);` | Invert an output pin. Uses BSRR so other pins are never disturbed. |

<a id="exti"></a>
## EXTI — `Drivers/exti/exti.h`

```text
Register-level EXTI (external interrupt) driver for GPIO lines 0..15.

Signal path (RM0360): GPIO pin -> SYSCFG_EXTICRx port select -> EXTI line
edge detector (RTSR/FTSR) -> mask (IMR) -> pending (PR) -> NVIC.
On STM32F030 the 16 GPIO lines share three NVIC vectors:
  EXTI0_1_IRQn (lines 0-1), EXTI2_3_IRQn (2-3), EXTI4_15_IRQn (4-15).

Callbacks run in interrupt context: keep them to setting flags/counters.
```

| Function | Description |
|---|---|
| `fw_status_t exti_gpio_config(const GPIO_TypeDef *port, uint8_t pin, exti_trigger_t trigger, exti_callback_t callback, uint8_t nvic_priority);` | Route a GPIO pin to its EXTI line, select edges, register a callback, clear stale pending state, unmask and enable the NVIC IRQ.  The pin itself must already be configured as an input (gpio_init). — **param** nvic_priority  0 (most urgent) .. 3. |
| `void exti_enable(uint8_t line);` | Unmask a line (IMR bit = 1): its edges raise interrupts. |
| `void exti_disable(uint8_t line);` | Mask a line (IMR bit = 0): edges are still latched in PR. |
| `void exti_clear_pending(uint8_t line);` | Clear a line's pending flag (PR is write-1-to-clear). |
| `bool exti_is_pending(uint8_t line);` | True if the line has a latched edge. |

<a id="systick"></a>
## SYSTICK — `Drivers/systick/systick.h`

```text
Cortex-M0 SysTick driver: 1 ms interrupt-driven system timebase.

SysTick is a 24-bit down-counter in the Arm core (Armv6-M ARM, B3.3).
The handler only increments a counter; all timing decisions are made in
the main loop using the wrap-safe helpers in time_utils.h.
```

| Function | Description |
|---|---|
| `fw_status_t systick_init(uint32_t core_clock_hz, uint32_t tick_hz);` | Start SysTick from the core clock with a periodic interrupt. — **param** core_clock_hz  HCLK in Hz (use SystemCoreClock). — **param** tick_hz        Interrupt rate; 1000 gives a 1 ms tick. — **return** FW_ERR_PARAM if the reload value does not fit in 24 bits or is 0. |
| `uint32_t systick_get_ms(void);` | Milliseconds since systick_init(). Wraps after ~49.7 days. |
| `uint32_t systick_get_us(void);` | Microseconds since systick_init() (ms counter + current-ms progress read from SysTick->VAL). Wraps after ~71.6 minutes, which is fine for measuring short durations by subtraction. Thread mode only: inside an ISR that blocks SysTick the ms part can lag by one tick. |

<a id="timer"></a>
## Timer — `Drivers/timer/timer_periodic.h`

```text
Periodic interrupt driver on basic timer TIM6 (STM32F030x8).

TIM6 is a 16-bit up-counter with a 16-bit prescaler and no I/O pins
(RM0360, "Basic timer TIM6"). Each counter overflow (update event)
raises TIM6_IRQn. The ISR clears the flag, counts the event and calls
an optional short callback; real work belongs in the main loop.

Period range at 48 MHz: about 1 us up to about 89 s.
```

| Function | Description |
|---|---|
| `fw_status_t timer_periodic_init(uint32_t period_us, timer_periodic_callback_t callback, uint8_t nvic_priority);` | Configure TIM6 for an update interrupt every @p period_us. The timer is left stopped; call timer_periodic_start(). — **param** callback       May be NULL (events are still counted). — **param** nvic_priority  0 (most urgent) .. 3. |
| `fw_status_t timer_periodic_set_period(uint32_t period_us);` | Change the period (applied at the next update event). |
| `uint32_t timer_periodic_get_period_us(void);` | Period actually configured (PSC/ARR rounding), in us. |
| `void timer_periodic_start(void);` | Reset the counter and start counting. |
| `void timer_periodic_stop(void);` | Stop counting (configuration is kept). |
| `uint32_t timer_periodic_get_count(void);` | Update events since init (written only by the ISR). |

<a id="pwm"></a>
## PWM — `Drivers/pwm/pwm.h`

```text
Register-level PWM driver on TIM3 (16-bit general-purpose timer).

Edge-aligned PWM mode 1, active-high: the channel output is high while
CNT < CCRx and low for the rest of the period (RM0360, TIM3 "PWM mode").
CCR and ARR are preloaded, so duty/frequency changes take effect at the
next period boundary: no glitches or runt pulses.

TIM3 channel pins on STM32F030R8 (datasheet AF tables), all AF1:
  CH1: PA6, PB4, PC6   CH2: PA7, PB5, PC7   CH3: PB0, PC8   CH4: PB1, PC9
Pin muxing is done by the caller.

Optional interrupts at the start of each period (update event) and at
the compare match let software mirror the waveform on another pin
(used to dim LED LD2, whose pin PA5 has no timer function).
```

| Function | Description |
|---|---|
| `fw_status_t pwm_init(uint32_t freq_hz);` | Enable TIM3, set @p freq_hz, all channels off. Counter stopped. |
| `fw_status_t pwm_set_frequency(uint32_t freq_hz);` | Change the frequency; each channel keeps its duty in per-mille. |
| `fw_status_t pwm_channel_enable(uint8_t channel);` | Configure @p channel (1..4) for PWM output at 0 % duty. |
| `fw_status_t pwm_set_duty_permille(uint8_t channel, uint32_t duty_permille);` | Duty in per-mille (0..1000) for @p channel (1..4). |
| `void pwm_start(void);` | Start the counter (outputs follow their duty). |
| `void pwm_stop(void);` | Stop the counter and force every enabled output LOW. |
| `bool pwm_is_running(void);` |  |
| `uint32_t pwm_get_frequency_mhz(void);` |  |
| `uint32_t pwm_get_duty_permille(uint8_t channel);` | < actual, milli-hertz |
| `uint16_t pwm_get_arr(void);` |  |
| `uint16_t pwm_get_psc(void);` |  |
| `uint32_t pwm_get_ccr(uint8_t channel);` |  |
| `fw_status_t pwm_set_edge_callback(pwm_edge_callback_t callback, uint8_t nvic_priority);` | Enable/disable the period-start and CH1-compare interrupts. — **param** callback  NULL disables the interrupts. |

<a id="usart"></a>
## USART — `Drivers/usart/usart.h`

```text
Register-level USART driver for STM32F030x8 (USART1, USART2).

Frame format: 8 data bits, no parity, 1 stop bit (8N1), 16x oversampling.
Kernel clock: PCLK for both instances (USART1SW is left at its reset
value "PCLK"; USART2 has no clock selector on this device). RM0360,
"Universal synchronous asynchronous receiver transmitter (USART)".

This driver only touches the USART peripheral. Pin muxing (GPIO AF) is
board-specific and is done by the caller before usart_init().

TX is polled. RX can be polled, or interrupt-driven into a ring buffer
(usart_rx_irq_enable): the ISR moves each byte from RDR into the buffer
and usart_read_byte() then pops from the buffer instead of reading RDR.
```

| Function | Description |
|---|---|
| `fw_status_t usart_init(USART_TypeDef *usart, uint32_t baud);` | Enable the clock and configure 8N1 at @p baud, TX and RX enabled. — **return** FW_ERR_PARAM for an unsupported instance or an unreachable baud. |
| `uint32_t usart_get_actual_baud(const USART_TypeDef *usart);` | Baud rate actually produced after rounding BRR. |
| `fw_status_t usart_write_byte(USART_TypeDef *usart, uint8_t byte);` | Send one byte (waits for TXE, bounded by a timeout). |
| `fw_status_t usart_write(USART_TypeDef *usart, const uint8_t *data, size_t len);` | Send @p len bytes. Stops at the first error. |
| `fw_status_t usart_write_str(USART_TypeDef *usart, const char *str);` | Send a NUL-terminated string. |
| `fw_status_t usart_flush(const USART_TypeDef *usart);` | Wait until the last byte has left the shift register (TC). |
| `bool usart_read_byte(USART_TypeDef *usart, uint8_t *byte);` | Non-blocking receive. Also detects, counts and clears RX errors. — **return** true and stores the byte if one was available. |
| `fw_status_t usart_rx_irq_enable(USART_TypeDef *usart, ring_buffer_t *rx_buffer, uint8_t nvic_priority);` | Switch RX to interrupt mode: every received byte is pushed into @p rx_buffer by the USART ISR. Bytes that arrive while the buffer is full are dropped and counted (rb_overflow_count). — **param** rx_buffer      Initialised ring buffer; must outlive the USART. — **param** nvic_priority  0 (most urgent) .. 3. |
| `void usart_rx_irq_disable(USART_TypeDef *usart);` | Back to polled RX: disable the RX interrupt (buffer is kept). |
| `usart_errors_t usart_get_errors(const USART_TypeDef *usart);` | Copy of the error counters for @p usart (zeros if unsupported). |

<a id="adc"></a>
## ADC — `Drivers/adc/adc.h`

```text
Register-level ADC driver for STM32F030x8 (single 12-bit ADC).

Configuration (RM0360, "Analog-to-digital converter (ADC)"):
  - Clock: PCLK/4 = 12 MHz (synchronous mode, CKMODE = 10; max 14 MHz).
  - Self-calibration (ADCAL) before enabling.
  - 12-bit, right-aligned, single conversion, software start.
  - Sampling time 239.5 ADC cycles (~20 us) for every channel: the
    temperature sensor and VREFINT need a long sampling time, and a
    slow sample also suits high-impedance external sources.
    One conversion = (239.5 + 12.5) / 12 MHz = 21 us.

Channels on STM32F030R8: 0..15 external (PA0..PA7, PB0..PB1, PC0..PC5),
16 = temperature sensor, 17 = VREFINT. (No VBAT channel on this device.)
```

| Function | Description |
|---|---|
| `fw_status_t adc_init(void);` | Clock, calibrate and enable the ADC; enable the internal temperature-sensor and VREFINT paths. — **return** FW_ERR_TIMEOUT if calibration or enable does not complete. |
| `fw_status_t adc_read(uint8_t channel, uint16_t *raw);` | One blocking conversion (~21 us) of @p channel. |
| `fw_status_t adc_read_average(uint8_t channel, uint32_t samples, uint16_t *raw);` | Average of @p samples conversions (1..ADC_AVG_MAX_SAMPLES), rounded. |
| `uint8_t adc_get_calibration_factor(void);` | Calibration factor the ADC produced during adc_init(). |
| `uint32_t adc_get_timeout_count(void);` | Conversions that timed out since init (basic health counter). |
| `uint16_t adc_factory_ts_cal1(void);` | Factory TS_CAL1 (raw counts at 30 C, VDDA 3.3 V). |
| `uint16_t adc_factory_vrefint_cal(void);` | Factory VREFINT_CAL (raw counts at VDDA 3.3 V). |

<a id="iwdg"></a>
## IWDG — `Drivers/iwdg/iwdg.h`

```text
Independent watchdog (IWDG) driver for STM32F030x8.

The IWDG is a 12-bit down-counter clocked by the internal LSI RC
oscillator (~40 kHz nominal; the datasheet allows roughly 30..50 kHz, so
every timeout below is approximate). If software does not reload it in
time, it resets the MCU; RCC_CSR.IWDGRSTF then reports the cause.
Once started it cannot be stopped except by a reset (RM0360, "IWDG").

Configuration: prescaler /64 -> ~625 Hz, reload 1250 -> ~2.0 s nominal
(about 1.6 s .. 2.7 s over the LSI tolerance).
During a debugger halt the IWDG is frozen (DBGMCU APB1_FZ) so single-
stepping does not trigger resets.
```

| Function | Description |
|---|---|
| `fw_status_t iwdg_start(void);` | Start the watchdog (~2 s timeout). Irreversible until reset. |
| `void iwdg_refresh(void);` | Reload the counter ("kick" / "feed" the watchdog). |
| `bool iwdg_is_running(void);` | True once iwdg_start() succeeded. |

<a id="power"></a>
## Power — `Drivers/power/power.h`

```text
Cortex-M0 Sleep mode (core clock stopped, peripherals running).

Sleep mode only: SLEEPDEEP = 0, so WFI stops the CPU clock while every
peripheral, the PLL and all clocks keep running. Any enabled interrupt
wakes the core within a few cycles and execution continues after WFI;
no clock re-configuration is needed (Armv6-M ARM B1.5.17; RM0360
"Low-power modes"). STOP and STANDBY are deliberately not used: they
stop the PLL / lose RAM and would need clock restoration that this
project cannot verify without measurement equipment.
```

| Function | Description |
|---|---|
| `void power_sleep_wfi(void);` | Enter Sleep mode until the next interrupt (WFI).  If an interrupt became pending after the caller last checked for work, WFI returns immediately (the pending interrupt is a wake-up event), so a wake-up can be delayed by at most the next SysTick (1 ms), never lost. |
