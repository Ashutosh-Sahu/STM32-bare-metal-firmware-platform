# STM32 Bare-Metal Firmware Development Platform

**Register-level peripheral drivers, interrupt-driven communication and real-time
task management on the NUCLEO-F030R8 (STM32F030R8, Arm Cortex-M0).**

A complete bare-metal firmware written from the reference manual up: no STM32 HAL,
no LL drivers, no RTOS and no dynamic memory. Every peripheral (clock tree, GPIO,
EXTI, SysTick, TIM6, TIM3 PWM, USART, ADC, IWDG) is configured by our own
register-level drivers on top of the vendor CMSIS headers. The board is controlled
and monitored through a UART command-line interface over the on-board ST-LINK
virtual COM port, and everything was verified on real hardware with nothing but
the board and its USB cable.

| | |
|---|---|
| **Hardware tests** | 55 of 60 checklist items passed on the board, plus the automated 41-check hardware-in-the-loop test: **41/41 on the v1.0.0 release** ([report](Documentation/test_reports/hil_20261214_025135_v1.0.0.txt)) |
| **Host unit tests** | 79 tests in 10 suites, built with AddressSanitizer and UndefinedBehaviorSanitizer |
| **Static analysis** | cppcheck 2.13 (warning, style, performance, portability): 0 findings |
| **Build** | `-Wall -Wextra -Werror -Wshadow -Wstrict-prototypes -Wmissing-prototypes`: 0 warnings |
| **Footprint** | 23.1 KB of 64 KB Flash (35 %); about 1 KB of static RAM; measured worst-case stack 432 B of 7.2 KB |

---

## Contents

1. [Objectives](#1-objectives)
2. [Hardware](#2-hardware)
3. [Software tools](#3-software-tools)
4. [System architecture](#4-system-architecture)
5. [Peripheral drivers](#5-peripheral-drivers)
6. [Firmware execution flow](#6-firmware-execution-flow)
7. [UART command reference](#7-uart-command-reference)
8. [Pin mapping](#8-pin-mapping)
9. [Build and flash](#9-build-and-flash)
10. [Testing methodology](#10-testing-methodology)
11. [Known limitations](#11-known-limitations)
12. [Future improvements](#12-future-improvements)
13. [Repository layout](#13-repository-layout)

Further documents: [architecture](Documentation/architecture/ARCHITECTURE.md),
[driver API reference](Documentation/api/DRIVER_API.md),
[test report](Documentation/test_reports/TEST_REPORT.md),
[hardware checklist](Tests/hardware_tests/HARDWARE_CHECKLIST.md),
[demonstration guide](Documentation/DEMO.md).

---

## 1. Objectives

- Write peripheral drivers directly from the STM32F030 reference manual (RM0360)
  and datasheet, with every register, bit field, interrupt name and pin mapping
  taken from the ST CMSIS device header or the ST documents.
- Build interrupt-driven I/O with a clean split between interrupt and thread
  context (interrupts only set flags, count, or buffer data).
- Provide deterministic, non-blocking timing with a cooperative scheduler that
  stays correct when its 32-bit millisecond counter wraps.
- Make the firmware observable: diagnostics, self-tests and fault reporting that
  work without an oscilloscope, logic analyser or multimeter.
- Keep it small, readable and testable: pure logic is separated from hardware
  access and unit-tested on the PC.

## 2. Hardware

| Item | Detail |
|------|--------|
| Board | ST NUCLEO-F030R8 (MB1136) |
| MCU | STM32F030R8T6: Arm Cortex-M0, 64 KB Flash, 8 KB SRAM |
| Clock | HSI 8 MHz → /2 → PLL ×12 = **48 MHz** SYSCLK, HCLK, PCLK (1 Flash wait state) |
| Debug / console | On-board ST-LINK/V2-1: SWD programming plus a virtual COM port on USART2 |
| User I/O | LED LD2 (PA5), push-button B1 (PC13) |
| External parts | **None.** Optional: a multimeter on D12 (PWM) or on JP6 (supply current) |

## 3. Software tools

| Tool | Use |
|------|-----|
| GNU Arm Embedded toolchain (`arm-none-eabi-gcc` 13.2) | Firmware build (C11, `-Os`, Thumb) |
| GNU Make | Firmware build, host tests |
| ST CMSIS device headers, Arm CMSIS-Core, ST startup file | Register definitions and vector table only (Apache-2.0, see `Vendor/`) |
| Native `gcc` with ASan + UBSan | Host unit tests of hardware-independent modules |
| cppcheck 2.13 | Static analysis |
| Python 3 + pyserial | Hardware-in-the-loop test (`hil_test.py`) |
| STM32CubeIDE / STM32CubeProgrammer (optional) | Debugging and flashing; drag-and-drop to the ST-LINK USB drive also works |
| Git + GitHub | Version control; every commit is signed |

## 4. System architecture

Layered design: only the driver layer touches peripheral registers; the
application layer uses driver APIs; `Utils/` holds pure C logic with no hardware
access, unit-tested on the PC.

```mermaid
flowchart TB
    subgraph APP["Application layer (thread context)"]
        direction LR
        MAIN["main.c<br/>init + super-loop"]
        SCHED["scheduler<br/>cooperative tasks"]
        TASKS["app_tasks<br/>cli · button · led · selftest · adcwatch"]
        CLI["cli<br/>command table"]
        MON["system_monitor<br/>state · idle WFI · sleep"]
        MODS["console · button · led_control<br/>analog · pwm_control"]
    end
    subgraph UTL["Utils (pure C, host-tested)"]
        direction LR
        U1["ring_buffer · cli_core · debounce"]
        U2["soft_timer · time_utils · timer_calc"]
        U3["uart_baud · adc_conv · fmt"]
    end
    subgraph DRV["Driver layer (register access)"]
        direction LR
        D1["rcc · gpio · exti · systick"]
        D2["timer (TIM6) · pwm (TIM3)"]
        D3["usart · adc · iwdg · power"]
    end
    subgraph HW["STM32F030R8 hardware"]
        direction LR
        H1["RCC · GPIOA/C · EXTI · SYSCFG · NVIC · SCB"]
        H2["SysTick · TIM6 · TIM3 · USART2 · ADC · IWDG"]
    end
    MAIN --> SCHED --> TASKS
    TASKS --> CLI
    TASKS --> MODS
    CLI --> MODS
    CLI --> MON
    MODS --> DRV
    MON --> DRV
    APP -.uses.-> UTL
    DRV -.uses.-> UTL
    DRV --> HW
```

Interrupt and thread context:

| Interrupt | NVIC priority | What the ISR does | Consumed by (thread context) |
|-----------|:---:|---|---|
| SysTick | 0 (highest) | `ms++` | every time decision (`systick_get_ms`, scheduler) |
| TIM6 | 1 | clear flag, `count++`, set event flag | `led` task (1 Hz blink), `selftest` task |
| USART2 | 1 | count/clear RX errors, push byte into ring buffer | `cli` task (drains the buffer every 2 ms) |
| EXTI4_15 (B1) | 2 | count edge, set activity flag | `button` task (30 ms debounce) |
| TIM3 | 2 | copy PWM edge to LD2 (only in LED-mirror mode) | n/a |
| HardFault | fixed | save stacked frame to `.noinit`, reset | `fault` command after the reboot |

More detail, including the boot sequence, memory map and design decisions, is in
[ARCHITECTURE.md](Documentation/architecture/ARCHITECTURE.md).

## 5. Peripheral drivers

| Driver | Highlights |
|--------|-----------|
| **RCC** | HSI/2 × 12 PLL → 48 MHz with Flash latency set *before* the switch, timeouts with fallback to HSI, clock frequencies decoded from live registers, timer kernel clock, reset-cause capture |
| **GPIO** | Mode, type, speed, pull, alternate function; atomic writes and toggle through BSRR/BRR; argument validation |
| **EXTI** | SYSCFG port routing, rising/falling/both edges, mask/unmask, write-1-to-clear pending, per-line callbacks dispatched from the three shared F0 vectors |
| **SysTick** | 1 ms interrupt timebase; microsecond clock from `VAL` with a consistent two-read sequence |
| **Timer (TIM6)** | Periodic interrupt; PSC/ARR solver that prefers an exact divider (500 ms = 375 × 64000 ticks, no drift); ARPE/URS/UG handled |
| **PWM (TIM3)** | PWM mode 1, preloaded CCR/ARR (glitch-free updates), 1 Hz to 100 kHz, 0.1 % duty steps, outputs forced low on stop, optional update/compare interrupts |
| **USART** | 8N1 with BRR rounding and an error check, polled TX with timeouts, interrupt RX into a lock-free ring buffer, ORE/FE/NE/PE counted and cleared |
| **ADC** | Self-calibration, PCLK/4 clock, 239.5-cycle sampling, VREFINT and temperature-sensor channels, factory calibration from system memory, averaging and timeouts |
| **IWDG** | ~2 s independent watchdog, frozen while a debugger halts the core |
| **Power** | Cortex-M0 Sleep mode (WFI, SLEEPDEEP = 0) |

The full API is in [DRIVER_API.md](Documentation/api/DRIVER_API.md).

## 6. Firmware execution flow

```mermaid
flowchart TD
    R([Reset]) --> S0["Reset_Handler: copy .data, clear .bss<br/>(.noinit left intact)"]
    S0 --> S1["stack_paint() · fault_init()"]
    S1 --> S2["system_init(): reset flags,<br/>48 MHz PLL, LED pin"]
    S2 --> S3["SysTick 1 ms"]
    S3 --> C{"48 MHz<br/>confirmed?"}
    C -- no --> F["5 Hz LED fault blink<br/>(UART would be wrong)"]
    C -- yes --> S4["console: USART2 + RX ring buffer"]
    S4 --> S5["button/EXTI · LED · ADC · PWM"]
    S5 --> S6["banner + CLI prompt"]
    S6 --> S7["app_tasks_init(): TIM6 + task table<br/>(last, so no task starts late)"]
    S7 --> S8["start IWDG · state RUNNING"]
    S8 --> L1["sched_run(now)"]
    L1 --> L2["iwdg_refresh()"]
    L2 --> L3["WFI until the next interrupt<br/>(at the latest the 1 ms SysTick)"]
    L3 --> L1
```

Scheduler tasks (cooperative, run to completion, never from an ISR):

| ID | Task | Period | Job |
|:--:|------|-------:|-----|
| 0 | `cli` | 2 ms | Drain up to 64 received characters, edit the line, run commands |
| 1 | `button` | 5 ms | Debounce B1, toggle LD2, print an asynchronous notice |
| 2 | `led` | 1 ms | LED modes: TIM6 1 Hz blink, 4 Hz soft blink |
| 3 | `selftest` | 10 s | TIM6 vs SysTick cross-check against the real elapsed time |
| 4 | `adcwatch` | 1 s (off by default) | Periodic VDDA / die temperature / A0 report |

## 7. UART command reference

Connect a terminal (PuTTY, Tera Term) to the "STMicroelectronics STLink Virtual
COM Port" at **115200 8N1**, no flow control, local echo off. Commands are
case-insensitive. Unknown commands, wrong arguments, out-of-range numbers,
more than 8 words, and lines over 63 characters are rejected with a message.

| Command | Description |
|---------|-------------|
| `help` | List commands |
| `version` | Firmware version, build date and target |
| `uptime` | Time since reset (ms and d hh:mm:ss.mmm) |
| `status` | System state, reset cause, clock, self-test, watchdog, stack, last HardFault, CPU and idle-sleep load, VDDA and temperature, I/O and UART diagnostics |
| `led on\|off\|toggle\|blink\|fast` | Control LD2 (blink = 1 Hz from TIM6, fast = 4 Hz soft timer) |
| `button count` | B1 debounced presses and raw EXTI edges |
| `adc read` | VDDA (mV), approximate die temperature, A0 (PA0) raw and mV |
| `adc selftest` | Wire-free ADC check on PA0 using the internal pull-down and pull-up |
| `adc watch <ms>` / `adc watch off` | Print VDDA, temperature and A0 periodically |
| `pwm set <0-100>` | PWM duty in % on PA6 (D12); starts the output |
| `pwm freq <1-100000>` | PWM frequency in Hz (duty is kept) |
| `pwm stop` | Stop PWM; PA6 driven low |
| `pwm status` | Configuration, plus duty and frequency measured on the pin itself |
| `pwm led on\|off` | Mirror the PWM on LD2 to show brightness |
| `task list` | Tasks: period, runs, late starts, worst lateness, execution time, CPU load |
| `task reset` | Clear task statistics |
| `task enable\|disable <name>` | Switch a task on or off (`cli` cannot be disabled) |
| `task period <name> <ms>` | Change a task period (`cli` is limited to 1..5 ms) |
| `sleep` | Sleep mode until B1 or any key (tasks paused) |
| `idle on\|off` | WFI in the main loop between scheduler passes |
| `fault` / `fault clear` | Show or forget the HardFault record from the previous run |
| `fault test hardfault\|hang` | Fault injection: HardFault capture, watchdog reset |
| `rxpause` | Test hook: stop reading UART RX for 5 s (exercises buffer overflow) |
| `reboot` | Software reset |

## 8. Pin mapping

| Function | MCU pin | Board | Configuration | Source |
|----------|---------|-------|---------------|--------|
| User LED LD2 | PA5 | Arduino D13 | Push-pull output (PA5 has no timer channel) | UM1724 |
| User button B1 | PC13 | Blue button | Input; external 4.7 kΩ pull-up and RC filter on the board; active low | MB1136 schematic |
| VCP TX | PA2 | to ST-LINK | USART2_TX, AF1 | UM1724, datasheet AF table |
| VCP RX | PA3 | from ST-LINK | USART2_RX, AF1, internal pull-up | UM1724, datasheet AF table |
| PWM output | PA6 | Arduino D12 | TIM3_CH1, AF1 | STM32F030x8 datasheet AF table |
| Analog input | PA0 | Arduino A0 | ADC_IN0, analog mode | Datasheet |
| Temperature sensor | — | internal | ADC_IN16 | RM0360 |
| VREFINT | — | internal | ADC_IN17 | RM0360 |

A sensor with a 0..3.3 V output can be wired to A0 and read with `adc read` or
`adc watch`. **Never exceed 3.3 V on A0.**

## 9. Build and flash

```sh
make            # build/firmware.elf, .bin, .hex, .map and a size report
make test       # host unit tests (native gcc, ASan + UBSan)
make clean
make V=1        # show full compiler command lines
```

Flashing, any one of these:

- Drag and drop `build/firmware.bin` onto the `NODE_F030R8` USB drive (no tools needed).
- STM32CubeProgrammer: load `build/firmware.elf` or `.hex`.
- STM32CubeIDE: import as a "Makefile project with existing code" and debug with ST-LINK.

## 10. Testing methodology

Testing works at three levels. A successful build is never counted as a hardware pass.

1. **Host unit tests** (`make test`): every hardware-independent module (ring
   buffer, CLI line editor, tokenizer and dispatcher, debouncer, soft timers,
   scheduler, timer and baud calculators, ADC conversions, formatting) runs on the
   PC under AddressSanitizer and UndefinedBehaviorSanitizer. The tests cover the
   empty, full and overflow cases, rejection of invalid input, and **32-bit tick
   wraparound**, plus a 100,000-step randomised comparison of the ring buffer
   against a reference model. Bugs were planted on purpose to confirm the
   tests catch them.
2. **Static analysis**: cppcheck with warning, style, performance and portability checks.
3. **Hardware tests on the board**, needing no instruments:
   - a [60-item checklist](Tests/hardware_tests/HARDWARE_CHECKLIST.md), recorded with the date and the observed values;
   - built-in self-tests: TIM6 against SysTick, the ADC pull-up/pull-down check on PA0, and PWM duty and frequency measured on the pin's own input register;
   - fault injection: a deliberate HardFault and a deliberate hang (watchdog);
   - [`hil_test.py`](Tests/hardware_tests/hil_test.py), which drives the CLI over the COM port, checks 41 behaviours and saves a report with the full transcript.

Testing on hardware found real defects that a build alone would not:
- the compiler split a deliberately unaligned access into byte loads, so the fault-injection test did not fault;
- the PWM measurement read about 1.4 % high because of loop timing that depended on the pin level;
- tasks started "late" because they were registered before the boot banner was printed.

All are fixed and documented in the [test report](Documentation/test_reports/TEST_REPORT.md).

## 11. Known limitations

- **Polled UART TX.** Long outputs block the CPU (about 87 µs per character; `status` takes about 220 ms). In a cooperative system this delays the other tasks; the scheduler measures it and reports it as late starts rather than hiding it.
- **Temperature is approximate.** The STM32F030 stores only one calibration point (TS_CAL1 at 30 °C ± 5 °C), so the datasheet's *typical* slope is used. The result is the die temperature, not the room temperature.
- **PWM self-measurement resolution.** Frequency is resolved to ±1 edge per 200 ms window (±5 Hz). Duty accuracy is about ±0.1 % at 1 kHz and degrades as the period approaches the ~0.2 µs sample step.
- **Low-power saving not measured.** Sleep mode is implemented and its wake-up is verified, but the current reduction was not measured (no ammeter). STOP and STANDBY are intentionally not implemented.
- **Watchdog timeout tolerance.** The IWDG runs from the LSI RC oscillator (about ±30 %), so the 2 s timeout is nominal.
- **Blocking ADC reads.** One conversion takes about 21 µs; a full `adc read` with 16× averaging on three channels takes about 1 ms.

## 12. Future improvements

- Interrupt- or DMA-driven UART TX with a transmit ring buffer, removing the main source of task lateness.
- An optional minimal preemptive kernel demo (PendSV context switching, per-task stacks) alongside the cooperative scheduler.
- STOP mode with clock restoration, verified with a current measurement on JP6.
- Persistent settings in a Flash page (for example PWM duty and task periods).
- Continuous integration: build plus host tests on every push (GitHub Actions).
- A two-point temperature calibration performed by the user, stored in Flash.

## 13. Repository layout

```
Core/            main.c, system_init, fault/stack monitor, version, board.h, linker script, startup
Drivers/         rcc, gpio, exti, systick, timer (TIM6), pwm (TIM3), usart, adc, iwdg, power
Application/     scheduler, app_tasks, cli, console, button, led_control, analog,
                 pwm_control, system_monitor
Utils/           ring_buffer, cli_core, debounce, soft_timer, time_utils, timer_calc,
                 uart_baud, adc_conv, fmt   (pure C, host-tested)
Tests/           host_tests/ (unit tests), hardware_tests/ (checklist, hil_test.py)
Documentation/   architecture/, api/, test_reports/, DEMO.md
Vendor/          ST and Arm CMSIS headers (Apache-2.0)
```

## License

MIT for the project code (see `LICENSE`). Files in `Vendor/` and the ST startup
file keep their Apache-2.0 licenses.
