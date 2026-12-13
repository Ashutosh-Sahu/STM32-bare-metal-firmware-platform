# Test Report

Firmware: STM32 Bare-Metal Firmware Platform **v1.0.0** (development history v0.4.0 to v0.13.0)
Target: NUCLEO-F030R8 (STM32F030R8, Cortex-M0, 48 MHz)
Period: 2026-12-11 to 2026-12-14

Every result below comes from either the host test run or an observation on the
real board. Hardware results were reported by the board owner or captured in the
automated HIL transcripts kept in this folder. A successful build is never
counted as a hardware pass.

## 1. Summary

| Level | Result |
|-------|--------|
| Firmware build (`-Wall -Wextra -Werror -Wshadow -Wstrict-prototypes -Wmissing-prototypes`) | 0 warnings |
| Host unit tests (ASan + UBSan) | **79 / 79 pass** in 10 suites |
| Planted-bug (mutation) checks | 7 of 7 planted defects detected by the tests |
| Static analysis (cppcheck 2.13: warning, style, performance, portability) | 2 findings fixed, **0 remaining** |
| Hardware checklist | **55 PASS**, 1 partial, 1 observation, 1 N/A, 1 superseded, 1 not measured (60 items) |
| Automated HIL test, with fault injection | **41 / 41** ([hil_20261214_021823.txt](hil_20261214_021823.txt)) |
| Automated HIL re-test after the PWM fix | **37 / 37** ([hil_20261214_023218.txt](hil_20261214_023218.txt)) |
| **Release validation, v1.0.0, with fault injection** | **41 / 41** ([hil_20261214_025135_v1.0.0.txt](hil_20261214_025135_v1.0.0.txt)) |

## 2. Host unit tests

Built with the native `gcc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined`
(`make test`). These cover the hardware-independent modules only. Drivers are
verified on the board.

| Suite | Tests | Covers |
|-------|:---:|--------|
| time_utils | 6 | Elapsed time across the 2^32 wrap; why a naive `now >= deadline` fails; event-rate check with late or delayed measurements |
| debounce | 8 | Stable-time boundary (29 vs 30 ms), bounce restarting the timer, glitch rejection, one event per change, press across the tick wrap, NULL safety |
| soft_timer | 7 | One-shot, drift-free periodic, 80 events in 10 s, resync instead of burst, wraparound, stop, zero interval |
| timer_calc | 11 | 500 ms → PSC 374 / ARR 63999 (exact), 1 ms, 16-bit boundaries, exact-divider preference, inexact (prime) periods, range errors, frequency mode 1 Hz to 100 kHz, duty → CCR including 0 % and 100 % |
| uart_baud | 4 | 115200 @ 48 MHz → BRR 417 (0.08 %), exact rates, round-to-nearest, rejection of out-of-range or >2 % error settings |
| fmt | 4 | Decimal, hex, zero padding, buffer too small |
| ring_buffer | 9 | Init validation, empty, FIFO order, all slots usable, overflow drops new data and counts it, storage wrap, **2^32 index wrap**, peak/reset, **100,000-step randomised run against a reference model** |
| cli | 11 | Line editor (CR, LF, CR LF, Backspace/DEL, control characters, over-long line rejected not truncated), tokenizer, strict u32 parser (signs, hex, trailing characters, overflow), case-insensitive matching, dispatcher results |
| adc_conv | 9 | VDDA at 3.0 / 3.3 / 3.6 V, implausible readings rejected, mV conversion, temperature at the calibration point, slope, supply independence, negative temperatures, invalid input |
| scheduler | 10 | Limits, first delay and period, table-order priority, period 0, enable/disable, late start and resync, **wraparound**, execution time and CPU load, lookup and period change, no-clock safety |
| **Total** | **79** | |

### Planted-bug (mutation) checks

Each defect was inserted on purpose and the suite was re-run to prove the tests
can fail. The code was then restored.

| Planted defect | Detected by |
|----------------|-------------|
| `>=` changed to `>` in `time_has_elapsed` | 6 tests (debounce and time boundaries) |
| Soft timer resyncs to `now` instead of `+= interval` (drift) | `test_periodic_no_drift` |
| UART BRR truncated instead of rounded | 2 tests (BRR 416 at 115200; 8 MHz / 230400) |
| Ring buffer full check `>=` changed to `>` (overwrite) | 3 tests |
| CLI number parser without the 32-bit overflow guard | `test_parse_u32_invalid` ("4294967296" wrapped to 0) |
| Scheduler resyncs on every run (drift) | `test_late_start_and_resync` |
| Scheduler naive `now < release + period` compare | `test_wraparound` |

One property cannot be tested on the host: memory ordering between an ISR and
the main loop. The compiler barrier in the ring buffer was instead verified in
the ARM disassembly (`strb data` comes before `str head`).

## 3. Static analysis

cppcheck 2.13 on `Core/ Drivers/ Application/ Utils/ Tests/host_tests` with
`--enable=warning,style,performance,portability --std=c11`:

| Finding | Fix |
|---------|-----|
| `comparePointers` in `stack_max_used()`: comparing `&_enoinit` with `&_estack`, two distinct objects (undefined behaviour in C) | Iterate over integer addresses (`uintptr_t`) |
| `constParameterPointer` in `usart_flush()` | Parameter made `const USART_TypeDef *` |

Result after the fixes: 0 findings.

## 4. Defects found by testing

| # | Found by | Defect | Fix |
|---|----------|--------|-----|
| 1 | Unit test | The TIM6 500 ms period was about 1 µs short (smallest prescaler, inexact division), so it slowly drifted against SysTick | PSC/ARR search prefers an exact divider: 375 × 64000 |
| 2 | Unit test | The VDDA plausibility window accepted 1.23 V | Limited to 2.0–3.9 V (device range 2.4–3.6 V) |
| 3 | Planted-bug check | The host-test Makefile did not rebuild when a header in `Utils/` changed (planted bug not caught) | Header dependencies added |
| 4 | Hardware (`task list`) | `button`/`led` showed LATE 1 after boot: tasks were registered before a ~35 ms banner print | Tasks registered last, just before the loop |
| 5 | Hardware (`task list`) | CPU load reported ~40 %: the `cli` task ran every pass, so empty RX polling counted as work | `cli` period 2 ms; load now 0.7–4 % idle |
| 6 | Design review | `sleep` pauses tasks, so the fixed 20-events-per-10 s self-test would falsely fail after a long sleep | Expected count derived from the real elapsed time (`time_rate_ok`, unit-tested) |
| 7 | Hardware (`fault test hardfault`) | No fault: the compiler split the odd-address 32-bit read into four `LDRB` byte loads | Single inline-asm `LDR`, checked in the disassembly |
| 8 | Hardware (HIL report) | PWM self-measurement read +1.4 % high at both 25 % and 75 %: the LOW branch took one more taken branch (Flash prefetch refill), so LOW was under-sampled | Branch-free loop; samples per window now independent of duty (208,523 vs 208,521); error ≤ 0.1 % |
| 9 | HIL report review | `version` showed a stale build time (`__DATE__` only refreshed when an including file was recompiled) | `version.c` recompiled on every build |

## 5. Hardware measurements (NUCLEO-F030R8)

No instruments were used. Each value is reported by the firmware's own
diagnostics or observed directly.

| Quantity | Measured | Expected | Item |
|----------|----------|----------|------|
| SYSCLK / HCLK / PCLK | 48,000,000 Hz (decoded from RCC registers) | 48 MHz | HW-13 |
| Clock, checked against the PC | 115200-baud link error-free (BRR 417, actual 115108 baud) | Readable text | HW-13 |
| LED blink | 20 blinks in 20 s | 1 Hz | HW-02 |
| TIM6 against SysTick | 945 interrupts in 472,928 ms; self-test passes | 1 per 500 ms | HW-34 |
| Button bounce | Mostly 2 edges per press (no bounce); one press produced 6 edges and was still counted once | 1 press per press | HW-17 |
| UART RX under load | Buffer fills to 128 during a 5 s read pause and the excess is counted as dropped; 0 overrun; a full-speed 200-character paste with no pause loses nothing | ISR keeps up; overflow detected | HW-20..22, HW-29, HIL |
| VDDA (via VREFINT) | 3302–3304 mV (VREFINT raw 1524–1525, factory 1526) | 3.3 V regulator | HW-31 |
| Die temperature (approx.) | 32.4–34.9 °C at rest; 38.0 °C with a finger on the chip | Plausible, rises with heat | HW-32 |
| ADC self-test on PA0 | Pull-down raw 2, pull-up raw 4087–4091 | ≤ 200 / ≥ 3895 | HW-33 |
| PWM duty at 25 / 75 % (after fix) | 24.90 % / 75.00 % | ±1 % | HIL |
| PWM frequency at 1 kHz | 1000–1005 Hz (±1 edge in 200 ms = ±5 Hz) | 1000 Hz | HIL |
| PWM at 100 Hz | PSC 7, ARR 59999 (exactly 480,000 ticks) | 100 Hz | HW-43 |
| Scheduler lateness | `status` print 220 ms → button/led MAXLATE 218–220 ms | Measured and reported | HW-44 |
| Idle sleep | 94.0–97.3 % of time in WFI, ~1000 wake-ups/s | Mostly asleep | HW-50 |
| `sleep` wake-up | UART wake after 2052–2054 ms; B1 wake verified | Wake on interrupt | HW-52/53 |
| Stack high-water mark | 432 B of 7192 B | < 50 % | HW-56 |
| HardFault capture | PC = 0x08000C2A (the injected `LDR`), R3 = 0x20000001 | Faulting instruction | HW-57 |
| Watchdog recovery | Reset ~2 s after the hang; cause NRST-PIN IWDG | ~2 s (LSI ±30 %) | HW-58 |

## 6. Not verified, and partial results

| Item | Status | Reason |
|------|--------|--------|
| HW-55: current saving of Sleep mode | Not measured | Needs an ammeter on JP6 |
| HW-15: Backspace echo | Partial | The Day 4 log showed echo and Enter. Backspace is covered by unit tests and HW-26/27, but was not explicitly logged |
| HW-03: clock-fault blink | N/A | Requires a PLL failure, which did not occur |
| HW-04: reset after Day 1 | Superseded | Covered by later reset tests (HW-08, HW-12, HW-28) |
| HW-18: polled-RX paste | Observation | No pass/fail criterion; documented the polled behaviour before Day 5 |

## 7. How to reproduce

```sh
make test                                                  # host unit tests
cppcheck --enable=warning,style,performance,portability --std=c11 \
         -DSTM32F030x8 -ICore -IDrivers/... Core Drivers Application Utils
python Tests/hardware_tests/hil_test.py COM7 --fault-tests  # board connected
```

Manual hardware procedure: [HARDWARE_CHECKLIST.md](../../Tests/hardware_tests/HARDWARE_CHECKLIST.md).
