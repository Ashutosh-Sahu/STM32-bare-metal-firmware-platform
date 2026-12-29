# Changelog

All notable changes, newest first. Versions follow semantic versioning;
0.x versions correspond to the daily development milestones.

## [2.0.0] - 2026-12-29: simplified edition

The code base was made smaller and easier to follow. The 1.0.0 code is
unchanged on the `full-version` branch.

- Removed: HardFault capture, watchdog, stack measurement, system state
  monitor, scheduler timing statistics and CPU load, ADC pull-up/down
  self-test, LED PWM mirror, automated hardware-in-the-loop script, and the
  commands `fault`, `idle`, `rxpause`, `adc selftest|watch`, `task period|reset`,
  `pwm led`, `led fast`.
- Simplified: TIM6 and TIM3 use fixed prescalers (1 kHz and 1 MHz counter
  clocks) instead of a PSC/ARR search; the baud rate is one formula inside the
  USART driver (USART2 only); the scheduler keeps only period, enable flag
  and run count; temperature maths uses 32-bit integers; one CLI parser
  module instead of three; number printing moved into the console.
- PWM range is now 20 Hz to 20 kHz.
- Documentation reduced to the README and a short hardware checklist.
- Host tests: 34 tests in 4 suites.
- Hardware: all 24 checklist steps passed on the NUCLEO-F030R8.

## [1.0.0] - 2026-12-14

First release, validated on the NUCLEO-F030R8 with the automated
hardware-in-the-loop test including fault injection.

## [0.13.0] - Day 13: documentation

- README rewrite, architecture document with Mermaid diagrams, driver API
  reference (generated from the headers), test report, demonstration guide.
- Fixed: the build stamp in `version` was stale after partial rebuilds
  (`version.c` is now rebuilt every time).

## [0.12.0] - Day 12: integration testing and error handling

- HardFault capture across reset (stacked frame in `.noinit`), independent
  watchdog (~2 s), stack high-water mark, `fault` command with fault injection.
- `hil_test.py`: automated hardware-in-the-loop test over the virtual COM port.
- cppcheck clean (2 findings fixed).
- Fixed: fault injection did not fault (the compiler split the unaligned
  access into byte loads).
- Fixed: PWM self-measurement read +1.4 % high (loop timing depended on the
  pin level); the loop is now branch-free.

## [0.11.0] - Day 11: diagnostics and low power

- System state machine, init-failure tracking, CPU-load and idle statistics.
- Sleep mode: WFI in the main loop; `sleep` command with B1 / UART wake-up.
- Self-test now uses the real elapsed time (no false alarm after a sleep).

## [0.10.0] - Day 10: scheduler integration

- `task enable|disable|period`, `adc watch`; CLI task every 2 ms.

## [0.9.0] - Day 9: cooperative scheduler

- Static task table, wrap-safe drift-free periods, lateness and execution
  statistics; `task list`.
- Fixed: tasks counted as late after boot (registered before the banner).

## [0.8.0] - Day 8: PWM

- TIM3 PWM on PA6 (1 Hz to 100 kHz), wire-free self-measurement, LD2 brightness mirror.

## [0.7.0] - Day 7: ADC

- VDDA via VREFINT, approximate die temperature (TS_CAL1), A0 input,
  pull-up/pull-down ADC self-test.

## [0.6.0] - Day 6: command-line interface

- Line editor, tokenizer, strict number parser, table-driven dispatcher.

## [0.5.0] - Day 5: interrupt-driven UART RX

- Lock-free SPSC ring buffer, RX error counting, buffer-overflow test hook.

## [0.4.0] - Day 4: polling USART

- USART2 on the ST-LINK VCP at 115200 8N1, reset-cause reporting, printf-free formatting.

## Days 1-3 (before version numbering was introduced on Day 4)

- Day 3: TIM6 periodic interrupt with an exact PSC/ARR solver, non-blocking soft timers.
- Day 2: EXTI driver, SysTick 1 ms timebase, debounced user button.
- Day 1: build system, linker script, 48 MHz PLL clock, GPIO driver.
