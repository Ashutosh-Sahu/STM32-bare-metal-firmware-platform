# STM32 Bare-Metal Firmware Platform

Register-level drivers, interrupts, a UART command line and a simple task
scheduler on the **NUCLEO-F030R8** (STM32F030R8, Arm Cortex-M0, 64 KB Flash,
8 KB RAM).

No STM32 HAL, no LL library, no RTOS, no `malloc`. Every peripheral is set up
by writing its registers directly, using the reference manual (RM0360) and the
ST CMSIS register definitions. The board is controlled from a PC terminal over
the ST-LINK USB cable. No extra hardware is needed.

| | |
|---|---|
| **Peripherals** | Clock (PLL 48 MHz), GPIO, EXTI, SysTick, TIM6, TIM3 PWM, USART2, ADC |
| **Code size** | about 9.7 KB of 64 KB Flash, about 1.6 KB of 8 KB RAM |
| **Host unit tests** | 34 tests (ring buffer, debounce, CLI parser, scheduler), run with AddressSanitizer + UBSan |
| **Build** | `-Wall -Wextra -Werror`, 0 warnings; cppcheck: 0 findings |
| **Hardware test** | 24/24 checklist steps passed on the board ([checklist](Tests/hardware_tests/HARDWARE_CHECKLIST.md)) |

> This is the simplified edition (v2.0.0). A larger version with a HardFault
> handler, watchdog, stack measurement and automated hardware tests is kept on
> the [`full-version`](../../tree/full-version) branch.

---

## What it does

- **LED LD2** blinks at 1 Hz, timed by the TIM6 interrupt. It can also be
  switched on, off or toggled from the command line.
- **Button B1** toggles the LED. The press is detected by an EXTI interrupt and
  debounced in software (30 ms), so contact bounce does not count as extra presses.
- **UART command line** at 115200 baud: received bytes are stored by the
  USART interrupt in a ring buffer, and the CLI task reads them from there.
- **PWM** on PA6 (Arduino D12) with adjustable duty (0–100 %) and frequency
  (20 Hz–20 kHz). The firmware can measure its own PWM output by reading the pin.
- **ADC** reads the supply voltage (through the internal reference), an
  approximate chip temperature, and the voltage on A0 (PA0).
- **Sleep mode**: the CPU sleeps (`WFI`) whenever there is nothing to do, and
  the `sleep` command sleeps until B1 or a key is pressed.

## How the code is organised

```mermaid
flowchart TB
    subgraph APP["Application"]
        MAIN["main.c<br/>start-up + tasks"]
        CLI["cli<br/>commands"]
        SCHED["scheduler"]
        MOD["button · led_control<br/>analog · console"]
    end
    subgraph UTIL["Utils (no hardware access, unit-tested)"]
        RB["ring_buffer"]
        DB["debounce"]
        CP["cli_parser"]
    end
    subgraph DRV["Drivers (registers)"]
        D1["rcc · gpio · exti · systick"]
        D2["tim6 · pwm · usart · adc"]
    end
    HW["STM32F030R8 hardware<br/>(CMSIS register definitions)"]

    APP --> UTIL
    APP --> DRV
    DRV --> HW
```

Each layer only uses the layers below it. The `Utils` modules do not touch any
register, so they can be compiled and tested on a normal PC.

## How the program runs

```mermaid
flowchart TB
    A["Reset"] --> B["system_init: clock 48 MHz, LED pin"]
    B --> C["SysTick 1 ms, UART console"]
    C --> D["button (EXTI), ADC, PWM"]
    D --> E["welcome text, CLI prompt"]
    E --> F["TIM6 500 ms, add tasks:<br/>cli 2 ms · button 5 ms · led 10 ms"]
    F --> G["sched_run: run every task that is due"]
    G --> H["WFI: sleep until the next interrupt"]
    H --> G

    I1(["SysTick ISR: ms counter + 1"]) -.-> G
    I2(["USART2 ISR: byte into ring buffer"]) -.-> G
    I3(["EXTI ISR: set button flag"]) -.-> G
    I4(["TIM6 ISR: set blink flag"]) -.-> G
```

Interrupt handlers do almost nothing: they count, set a flag, or store a
received byte. The tasks in the main loop do the real work. This keeps the
handlers short, so no interrupt is missed.

## Commands

Open a serial terminal (PuTTY, Tera Term, or the STM32CubeIDE terminal) on the
ST-LINK COM port at **115200 baud, 8N1**. Commands are not case-sensitive.

| Command | What it does |
|---|---|
| `help` | List the commands |
| `version` | Firmware name and version |
| `uptime` | Time since reset |
| `status` | Short overview: clock, LED, button, PWM, VDDA, UART |
| `led on` / `off` / `toggle` / `blink` | Control LED LD2 |
| `button count` | Debounced presses and raw edges of B1 |
| `adc read` | VDDA, chip temperature, A0 voltage |
| `pwm set <0-100>` | Set the duty cycle in % and start the PWM |
| `pwm freq <20-20000>` | Set the PWM frequency in Hz |
| `pwm stop` | Stop the PWM (PA6 low) |
| `pwm status` | Settings plus the duty measured on the pin |
| `task list` | Scheduler tasks with period and run count |
| `task enable <name>` / `task disable <name>` | Switch a task on or off |
| `sleep` | Sleep until B1 or a key is pressed |
| `reboot` | Software reset |

Example:

```
> pwm set 25
PWM: running, duty 25 %, 1000 Hz
> task disable led
led: disabled
```

## Pins

| Function | Pin | Notes |
|---|---|---|
| LED LD2 | PA5 | on the board |
| Button B1 | PC13 | on the board, reads 0 when pressed |
| UART TX / RX | PA2 / PA3 | USART2, connected to the ST-LINK USB port |
| PWM output | PA6 (D12) | TIM3 channel 1, AF1 |
| Analog input | PA0 (A0) | ADC channel 0 |

## Key numbers

| Setting | Value | Why |
|---|---|---|
| System clock | HSI 8 MHz / 2 × 12 = 48 MHz | maximum for this chip; needs 1 Flash wait state |
| SysTick | LOAD = 48000 − 1 | 1 ms tick |
| TIM6 | PSC = 47999, ARR = 499 | 48 MHz / 48000 = 1 kHz, 500 counts = 500 ms |
| TIM3 PWM | PSC = 47, ARR = 1 MHz / f − 1 | 1 µs counter; 1 kHz → ARR = 999 |
| USART2 | BRR = 48 MHz / 115200 = 417 | 115108 baud, 0.08 % error |
| ADC | PCLK / 4 = 12 MHz, 239.5-cycle sampling | internal sensors need a long sample time |

## Build and flash

Needs the GNU Arm toolchain (`arm-none-eabi-gcc`) and `make`.

```sh
make            # builds build/firmware.elf, .bin and .hex
make test       # builds and runs the host unit tests with the PC's gcc
make clean
```

Flash `build/firmware.elf` with STM32CubeProgrammer or STM32CubeIDE, or copy
`build/firmware.bin` to the `NODE_F030R8` USB drive that the Nucleo board shows.

## Testing

- **Host unit tests** (`Tests/host_tests`): the pure-logic modules are compiled
  with the PC's gcc and tested, including the cases that are hard to create on
  the board: a full ring buffer, contact bounce, the millisecond counter
  wrapping after 49.7 days, and wrong command input.
- **Hardware checklist** (`Tests/hardware_tests/HARDWARE_CHECKLIST.md`): manual
  steps on the board with the expected result for each.

## Known limitations

- The temperature is approximate (about ±5 °C): the chip has only one factory
  calibration point, so the typical slope from the datasheet is used.
- The PWM self-measurement samples the pin in software, so it is accurate to
  about ±1 % at 1 kHz; it is a quick check, not an oscilloscope.
- TX is polled: printing a long text keeps the CPU busy until it is sent.

## Possible next steps

- UART transmit with interrupts or DMA, so printing does not block.
- An I2C driver for the MPU6050 sensor.
- A watchdog and fault handler (done on the `full-version` branch).

## Repository layout

```
Core/           main.c, start-up, linker script, board pins
Drivers/        register-level drivers: rcc gpio exti systick timer usart adc pwm
Application/    cli, scheduler, console, button, led_control, analog
Utils/          ring_buffer, debounce, cli_parser (no hardware access)
Tests/          host unit tests and the hardware checklist
Vendor/         ST / Arm CMSIS headers (Apache-2.0)
```

## License

MIT, see [LICENSE](LICENSE). Files in `Vendor/` keep their own Apache-2.0 license.
