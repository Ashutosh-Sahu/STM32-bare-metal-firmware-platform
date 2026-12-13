# Hardware Verification Checklist — NUCLEO-F030R8

Each item is marked **PASS** only after it has been observed on the real board.
"Builds cleanly" is never treated as a hardware pass.

| ID | Milestone | Test | Expected result | Status |
|----|-----------|------|-----------------|--------|
| HW-01 | Day 1 | Flash `firmware.bin`, observe LD2 (green LED) | Steady blink, ~1 s period (on 0.5 s / off 0.5 s) | **PASS** (2026-12-11, user observed) |
| HW-02 | Day 1 | Count LD2 toggles for 20 s against a phone stopwatch | ~20 on-off cycles (±1). 6 s period would mean SysTick at 8 MHz | **PASS** (2026-12-11, 20 blinks in 20 s) |
| HW-03 | Day 1 | Fallback indicator | A fast blink (~5 Hz) means the PLL failed and the MCU fell back to HSI 8 MHz | N/A (fallback not triggered) |
| HW-04 | Day 1 | Press black RESET button B2 | LED restarts blinking at the same 1 s rate | Not reported (superseded by HW-05 reset check) |
| HW-05 | Day 2 | Flash Day 2 `firmware.bin`. Press blue B1 ten times, ~1 s apart | LD2 starts OFF; toggles once per press; OFF again after 10 presses | **PASS** (2026-12-11, user: "B1 and LD2 behave correctly") |
| HW-06 | Day 2 | Press B1 and hold for 3 s, then release | LD2 changes the moment B1 goes down; nothing happens while held or on release (confirms active-low wiring) | **PASS** (2026-12-11, user: "B1 and LD2 behave correctly") |
| HW-07 | Day 2 | Tap B1 quickly, about 4-5 times per second, 10 taps | LD2 toggles on every tap; no missed or double toggles | **PASS** (2026-12-11, user: "B1 and LD2 behave correctly") |
| HW-08 | Day 2 | Press black RESET B2 | LD2 goes OFF and the button works again | **PASS** (2026-12-11, user: "B1 and LD2 behave correctly") |
| HW-09 | Day 3 | Flash Day 3 `firmware.bin`; count LD2 blinks for 20 s | ~20 blinks (1 Hz, driven by the TIM6 interrupt) | **PASS** (2026-12-12, user: "working as expected") |
| HW-10 | Day 3 | Press B1 once, then again | 1st press: fast ~4 Hz blink (SysTick soft timer). 2nd press: back to 1 Hz | **PASS** (2026-12-12, user: "working as expected") |
| HW-11 | Day 3 | Leave the board running for at least 2 minutes (any mode) | LD2 never stays solidly ON. Solid ON = TIM6 vs SysTick cross-check failed | **PASS** (2026-12-12, user: "working as expected") |
| HW-12 | Day 3 | Press black RESET B2 | Restarts in 1 Hz TIM6 mode | **PASS** (2026-12-12, user: "working as expected") |
| HW-13 | Day 4 | Open a serial terminal on the ST-LINK COM port at 115200 8N1, then press RESET B2 | Banner appears without garbage; `Reset cause: NRST-PIN`; SYSCLK 48000000; USART2 BRR 417 | **PASS** (2026-12-12) banner clean, NRST-PIN, SYSCLK 48000000, BRR 417, 115108 baud |
| HW-14 | Day 4/5 | Unplug and replug the USB cable, open the terminal, press `?` (do NOT press RESET) | `Reset cause` includes POWER-ON; uptime small | **PASS** (2026-12-12, user: all Day 5 checks OK) |
| HW-15 | Day 4 | Type `hello`, Enter, then Backspace a few times | Each character echoed once; Enter starts a new line; Backspace erases | **PARTIAL** (2026-12-12) echo of `hello` OK; Enter/Backspace not shown in log |
| HW-16 | Day 4 | Press `?` twice, ~5 s apart | Statistics printed; uptime grows by ~5000 ms; UART error counters 0 | **PASS** (2026-12-12) TIM6 count matched uptime: 4 @ 2315 ms, 218 @ 109013 ms; errors 0 |
| HW-17 | Day 4 | Press B1 three times | A `[B1] presses=N raw_edges=M` line per press; N counts 1,2,3; M >= 2N (both edges) | **PASS** (2026-12-12) presses 1..5 counted once each; raw edges 2N-1 (no bounce) and once 9 for N=3 (bounce filtered) |
| HW-18 | Day 4 (observation) | Paste ~500 characters of text in one go, then press `?` | Record what is echoed and the `UART overrun` count. Losses are possible with polled RX; Day 5 adds interrupt RX + ring buffer | **OBSERVED** (2026-12-12) ~190 chars pasted, all echoed, overrun 0 |
| HW-19 | Day 5 | Flash Day 5 `firmware.bin`, press RESET, type a few characters | Banner shows Version 0.5.0; echo works as on Day 4 | **PASS** (2026-12-12, user: "everything is okay") |
| HW-20 | Day 5 | Type `#`, then type about 20 characters within 5 s | Nothing echoes during the pause; then `[RX pause] done. buffered=20 dropped(total)=0` and the 20 characters echo | **PASS** (2026-12-12, user: "everything is okay") |
| HW-21 | Day 5 | Type `#`, then paste ~300 characters within 5 s, then press `?` | `buffered=128`, dropped about 172; exactly the first 128 characters echo; `?` shows RX buffer peak 128 and UART overrun 0 | **PASS** (2026-12-12, user: "everything is okay") |
| HW-22 | Day 5 | Without pausing, paste ~500 characters, then press `?` | All characters echo; `RX buffer dropped` unchanged since HW-21; UART overrun 0 | **PASS** (2026-12-12, user: "everything is okay") |
| HW-23 | Day 6 | Flash Day 6 `firmware.bin`, press RESET, type `help` | Banner v0.6.0, `> ` prompt; `help` lists 8 commands | **PASS** (2026-12-13, user: "everything passed") |
| HW-24 | Day 6 | `led on`, `led off`, `led toggle`, `led fast`, `led blink` | LD2 follows each command; reply `LED: <mode>` | **PASS** (2026-12-13, user: "everything passed") |
| HW-25 | Day 6 | `led`, `led purple`, `led on extra`, `foo`, then `LED ON` | Usage / unknown-command errors for the first four; `LED ON` works (case-insensitive) | **PASS** (2026-12-13, user: "everything passed") |
| HW-26 | Day 6 | Paste a line of 80 characters and press Enter | `error: line too long (max 63 characters) - ignored`; next command works | **PASS** (2026-12-13, user: "everything passed") |
| HW-27 | Day 6 | Type `upt` (no Enter), press B1, then type `ime` and Enter | `[B1] press #N` on its own line, prompt re-shows `upt`, then `uptime` runs | **PASS** (2026-12-13, user: "everything passed") |
| HW-28 | Day 6 | `status`, then `reboot`, then `status` again | Second `status` shows reset cause SOFTWARE | **PASS** (2026-12-13, user: "everything passed") |
| HW-29 | Day 6 | `rxpause`, then paste the 200-character digit line within 5 s | `buffered=128 dropped(total)=72`; the 128 characters then reach the CLI as one over-long line -> `line too long` | **PASS** (2026-12-13, user: "everything passed") |
| HW-30 | Day 7 | Flash Day 7 `firmware.bin`, RESET, `help` | Banner v0.7.0, no `[WARN] ADC init failed`; `help` lists `adc read\|selftest` | **PASS** (2026-12-13) v0.7.0, ADC init OK |
| HW-31 | Day 7 | `adc read` three times, a few seconds apart | VDDA between 3200 and 3400 mV (board 3.3 V regulator); readings stable within a few counts | **PASS** (2026-12-13) VDDA 3302 mV in 5 reads; VREFINT raw 1525 every time (factory 1526) |
| HW-32 | Day 7 | Read `die temp` at rest, then hold a finger on the STM32 chip for ~30 s and `adc read` again | Plausible value (room temp to ~15 C above); rises a little with the finger. Approximate only | **PASS** (2026-12-13) 34.85 C at rest (TS raw 1747, TS_CAL1 1774), 38.03 C with finger |
| HW-33 | Day 7 | With nothing connected to A0, `adc selftest` | `PASS`: pull-down raw <= 200, pull-up raw >= 3895 | **PASS** (2026-12-13) pull-down raw 2, pull-up raw 4088 |
| HW-34 | Day 7 | `status` | `ADC timeouts : 0` | **PASS** (2026-12-13) ADC timeouts 0; TIM6 945 @ 472928 ms (= 1 per 500 ms) |
| HW-35 | Day 8 | Flash Day 8 `firmware.bin`, RESET, `pwm status` | v0.8.0, no PWM warning; stopped, PSC 0, ARR 47999 (1 kHz); measured duty 0.00 %, freq 0 Hz | **PASS** (2026-12-13, user: "everything worked") |
| HW-36 | Day 8 | `pwm set 25`, `pwm status`; then `pwm set 50`, `pwm set 75` with `pwm status` each | Measured duty within +/-1 % of 25/50/75; measured freq 1000 Hz +/-5 Hz | **PASS** (2026-12-13, user: "everything worked") |
| HW-37 | Day 8 | `pwm set 0` and `pwm set 100`, `pwm status` after each | 0.00 % and 100.00 % (freq 0 Hz: constant level, no edges) | **PASS** (2026-12-13, user: "everything worked") |
| HW-38 | Day 8 | `pwm freq 50`, `pwm set 50`, `pwm status`; then `pwm freq 10000`, `pwm status` | ~50 Hz and ~10000 Hz measured; duty stays ~50 % across the frequency change | **PASS** (2026-12-13, user: "everything worked") |
| HW-39 | Day 8 | `pwm freq 1000`, `pwm led on`, then `pwm set 5`, `pwm set 50`, `pwm set 100` | LD2 brightness visibly increases; no flicker at 1 kHz | **PASS** (2026-12-13, user: "everything worked") |
| HW-40 | Day 8 | With mirror on: `led on`, then `pwm led on`, then `pwm stop` | `led on` takes the LED back (steady); `pwm stop` turns LD2 dark; PA6 measured 0 % | **PASS** (2026-12-13, user: "everything worked") |
| HW-41 | Day 8 | Invalid input: `pwm set 101`, `pwm set -5`, `pwm set 50%`, `pwm freq 0`, `pwm freq 200000`, `pwm` | Clear error / usage message for each; PWM state unchanged | **PASS** (2026-12-13, user: "everything worked") |
| HW-42 | Day 9 | Flash Day 9 `firmware.bin`, RESET, wait ~15 s, `task list` | v0.9.0; 4 tasks (cli, button, led, selftest) all enabled; selftest RUNS = 1 after ~10-19 s; LATE 0 for button/led | **PASS** (2026-12-14) boot-time LATE 0 confirmed with the Day 10 build (HW-46) |
| HW-43 | Day 9 | All earlier features still work: LD2 1 Hz blink, B1 toggles LD2, `led fast`, `adc read`, `pwm set 50` + `pwm status` | Same behaviour as Days 6-8 (regression check after moving everything into tasks) | **PASS** (2026-12-13) LED, PWM (100 Hz: PSC 7, ARR 59999), mirror hand-over all OK |
| HW-44 | Day 9 | `status` (long output), then immediately `task list` | cli MAXus shows the long print (several thousand us); button/led MAXLATE > 0 and possibly LATE > 0: the cost of blocking UART TX in a cooperative system | **PASS** (2026-12-13) cli MAXus 51708 (status print) -> button MAXLATE 50 ms / LATE 11, led 51 ms / LATE 14 |
| HW-45 | Day 9 | `task reset`, wait 5 s, `task list` | Counters restart from 0; led RUNS about 5000, button about 1000 | **PASS** (2026-12-13) counters restarted; led LATE 1 / 1 ms caused by the 2.4 ms 'task reset' print |
| HW-46 | Day 10 | Flash Day 10 `firmware.bin`, RESET, wait ~15 s, `task list` | v0.10.0; 5 tasks; cli period 2 ms; adcwatch disabled; CPU load now a few % (was ~40 % from empty polling); button/led LATE 0 right after boot | **PASS** (2026-12-14, user: "everything worked") |
| HW-47 | Day 10 | `task disable led`, `task enable led`, `task disable cli`, `task period selftest 5000`, `task period cli 10`, `task disable foo` | LED freezes then resumes; cli disable refused; selftest RUNS grow every 5 s; cli period 10 rejected (max 5); unknown task error | **PASS** (2026-12-14, user: "everything worked") |
| HW-48 | Day 10 | `adc watch 1000`; while lines print, type `upt` slowly and then `ime` + Enter; then `adc watch off` | One `[adc]` line per second; your partial input is re-shown after each line; `uptime` runs; output stops after `watch off` | **PASS** (2026-12-14, user: "everything worked") |
| HW-49 | Day 10 | `rxpause` is NOT used: just paste the 200-digit line and press Enter, then `status` | `line too long` error; `rx buffer dropped` unchanged, overrun 0: the 2 ms CLI task keeps up with a full-speed paste | **PASS** (2026-12-14, user: "everything worked") |
| HW-50 | Day 11 | Flash Day 11 `firmware.bin`, RESET, wait ~5 s, `status` | v0.11.0; `state : RUNNING`; idle sleep shows a high % asleep (most of the time) and ~1000-2000 wake-ups/s; selftest passes counting | **PASS** (2026-12-14, user: "done everything") |
| HW-51 | Day 11 | `idle off`, wait 2 s, `status`; then `idle on` | With idle off the sleep line says `off`; everything still works; `idle on` restores WFI | **PASS** (2026-12-14, user: "done everything") |
| HW-52 | Day 11 | `sleep`, wait ~10 s, press B1 | LD2 dark while asleep; wakes on B1 with "Woke up by B1"; duration ~10000 ms; LD2 mode restored; `[B1] press` notice appears | **PASS** (2026-12-14, user: "done everything") |
| HW-53 | Day 11 | `sleep`, wait ~10 s, press any key | "Woke up by UART RX interrupt"; the key is not executed as a command | **PASS** (2026-12-14, user: "done everything") |
| HW-54 | Day 11 | `sleep` for ~30 s, wake, then wait 15 s | No `[SELFTEST FAIL]`: the TIM6 check uses the real elapsed time, so paused tasks are not a false alarm | **PASS** (2026-12-14, user: "done everything") |
| HW-55 | Day 11 (optional) | Only with a multimeter: remove jumper JP6 (IDD) and measure MCU current in mA with `idle on` vs `idle off` | Lower current with `idle on`. Implemented but NOT hardware-verified without a meter | Not measured (no ammeter) - implemented, not hardware-verified |
| HW-56 | Day 12 | Flash Day 12 `firmware.bin`, RESET, `status` | v0.12.0; `watchdog (IWDG) : running`; `stack : max N of 7192 bytes` with N well below half; `last HardFault : none` | **PASS** (2026-12-14, HIL) v0.12.0, IWDG running, stack max 432 of 7192 B, no HardFault |
| HW-57 | Day 12 | `fault test hardfault` | Board resets by itself; banner shows `[!] previous run ended in a HARDFAULT at PC=0x...`; `fault` prints the stacked registers | **PASS** (2026-12-14, HIL) reset by itself; banner PC=0x08000C2A (the LDR in fault_trigger_hardfault), R3=0x20000001 |
| HW-58 | Day 12 | `fault test hang` | Board resets after ~2 s (watchdog); banner shows `[!] ... reset by the WATCHDOG`; `status` reset cause includes IWDG | **PASS** (2026-12-14, HIL) watchdog reset ~2 s; banner WATCHDOG; reset cause NRST-PIN IWDG |
| HW-59 | Day 12 | `sleep` for 10 s, wake with a key | No watchdog reset during sleep (the sleep loop refreshes it) | **PASS** (2026-12-14, HIL) 2054 ms sleep, woken by UART, no watchdog reset |
| HW-60 | Day 12 | Automated HIL test: `pip install pyserial`, close PuTTY, then `python Tests\hardware_tests\hil_test.py COMx --fault-tests` | All checks PASS; report saved in `Documentation\test_reports\hil_<date>.txt` | **PASS** (2026-12-14) 41/41 checks; report `Documentation/test_reports/hil_20261214_021823.txt` |

## How to flash (no extra tools needed)

1. Connect the NUCLEO board to the PC with the USB cable (CN1, Mini-B).
2. A USB drive named like `NODE_F030R8` appears.
3. Copy `build/firmware.bin` onto that drive. The ST-LINK LED (LD1) flashes
   red/green while programming; the board resets and runs the new firmware.

Alternatives: STM32CubeProgrammer (load `build/firmware.elf` or `.hex`,
address 0x08000000 for `.bin`) or STM32CubeIDE debug launch.

## Notes on what HW-01/02 prove

SysTick is loaded with `SystemCoreClock / 1000 - 1`, where `SystemCoreClock`
is decoded from the live RCC registers. A 1 s blink therefore confirms that
the core is running at the frequency the RCC registers report (48 MHz). An
independent check against the PC's clock comes with the Day 4 UART test:
115200 baud only works if the clock is correct.

## Notes on HW-05..HW-08 (Day 2)

The firmware debounces in software (30 ms stable time) even though the board
has an RC filter on B1. Raw EXTI edges and debounced presses are counted
separately (`button_get_edge_count()` vs `button_get_press_count()`); both
become visible over UART with the CLI (Day 6). A clock fault still shows up as
a fast ~5 Hz blink before the button is armed.

## Notes on HW-09..HW-12 (Day 3)

Two independent timer peripherals run from the same 48 MHz clock: SysTick
(core) and TIM6 (APB). Every 10 s the firmware checks that TIM6 produced
20 +/- 1 interrupts during 10,000 SysTick milliseconds. HW-11 therefore
exercises the self-test about 12 times without any instrument. TIM6 is set
to PSC = 374, ARR = 63999 (375 x 64000 = 24,000,000 ticks = exactly 500 ms).

## Notes on HW-13..HW-18 (Day 4)

Terminal setup: Windows Device Manager -> Ports (COM & LPT) ->
"STMicroelectronics STLink Virtual COM Port (COMx)". Use PuTTY or Tera Term
(Serial, COMx, 115200, 8 data bits, no parity, 1 stop bit, no flow control).
The Arduino IDE Serial Monitor also works (115200, "Carriage return" line
ending) but sends a whole line at once and cannot send Backspace.

HW-13 is the independent clock check promised on Day 1: with BRR = 417 the
link only works if PCLK really is 48 MHz (an 8 MHz clock would give ~19200
baud and unreadable text).

## Notes on HW-19..HW-22 (Day 5)

USART2 RX is interrupt-driven: the ISR moves each byte from RDR into a
128-byte lock-free ring buffer; the main loop pops from it. HW-21 fills the
buffer on purpose. Two different losses are counted separately:
`RX buffer dropped` (buffer full, by design under overload) and
`UART overrun` (ORE: the ISR was too late to read RDR). Overrun must stay
0 even in HW-21, showing the ISR keeps up at 115200 baud.

## Notes on HW-23..HW-29 (Day 6)

The CLI echoes characters itself (the line editor decides what to echo),
so the terminal must have local echo OFF (PuTTY default). Lines are limited
to 63 characters and 8 words; longer input is rejected, never truncated,
so a cut-off command can never run with partial arguments.

## Notes on HW-30..HW-34 (Day 7)

VDDA is computed from the internal reference (VREFINT) and its factory
value, so HW-31 checks the whole chain: ADC clock, calibration, internal
channel routing, sampling time and the conversion formula. The temperature
uses one factory point (TS_CAL1 at 30 C +/-5 C) and the datasheet's typical
slope; treat it as an estimate of the DIE temperature, not room temperature.
The PA0 self-test reads the pin while the GPIO's internal pull-up/pull-down
drive it; it relies on the ADC input being connected to the pad in input
mode, which this test itself demonstrates on real silicon.

## Notes on HW-35..HW-41 (Day 8)

PA6 (Arduino D12) carries TIM3_CH1 (AF1). No probe is needed: `pwm status`
samples PA6's own input data register for 200 ms (SysTick-timed, so
independent of TIM3) and reports the fraction of HIGH samples (duty) and
rising edges per second (frequency). The input buffer stays active when the
pin is in alternate-function mode. With a multimeter, D12 should read
about duty x 3.3 V in DC mode; with an oscilloscope the waveform can be seen
directly (optional). LD2 (PA5) has no timer channel, so its brightness is a
software mirror driven by TIM3's update and compare interrupts.

## Notes on HW-42..HW-45 (Day 9)

Every activity is now a cooperative task; `main()` only calls the scheduler.
HW-44 is meant to show a real property of cooperative scheduling: a task
that runs long (the CLI printing ~1000 characters with polled TX at
~87 us per character) delays every other task. The scheduler measures and
reports this (MAXLATE, LATE) instead of hiding it.

## Notes on HW-46..HW-49 (Day 10)

The CLI task now runs every 2 ms and drains up to 64 characters; at 115200
baud about 23 characters arrive per 2 ms, so HW-49 should never drop data.
While `adc watch` prints, the 1 ms `led` task records a late start about
once per line (a ~6 ms blocking print). That is expected for cooperative
scheduling with polled TX and is reported, not hidden.

## Notes on HW-50..HW-55 (Day 11)

Only Cortex-M0 Sleep mode (WFI, SLEEPDEEP = 0) is used: clocks, PLL and
peripherals keep running, so no clock restoration is needed and every
interrupt wakes the core. STOP/STANDBY are intentionally not implemented
(their wake-up clock restoration cannot be verified here). The firmware
measures the time spent in WFI, which is the real idle share of the CPU.
The current saving itself can only be confirmed with an ammeter on JP6;
without one it is reported as implemented but not hardware-verified.

## Notes on HW-56..HW-60 (Day 12)

Error handling added: HardFault capture across reset (the stacked PC/LR
identify the faulting instruction; look PC up with
`arm-none-eabi-addr2line -e build/firmware.elf <PC>` or in the map file),
an independent watchdog (~2 s nominal, LSI-based so +/- ~30 %) refreshed
once per scheduler pass, and a stack high-water mark (painted stack).
`fault test ...` commands inject the faults deliberately so the recovery
paths are proven on real hardware, not only in theory.

`hil_test.py` automates most of this checklist over the virtual COM port.
Without `--fault-tests` it never resets the board except via `reboot`.
`python Tests/hardware_tests/hil_test.py --selftest` checks the script's
parsers on captured board output without any hardware.

Note on reset flags: on STM32F0 a software reset (`reboot`, HardFault
recovery) and a watchdog reset are also driven out on the NRST pin, so
PINRSTF is set together with SFTRSTF / IWDGRSTF ("NRST-PIN SOFTWARE",
"NRST-PIN IWDG"). This is expected hardware behaviour.

## Regression after the PWM measurement fix (2026-12-14)

HIL run `Documentation/test_reports/hil_20261214_023218.txt`: 37/37 checks
(fault tests not repeated). Measured duty 24.90 % / 75.00 % for 25 % / 75 %
(was 26.40 % / 76.40 %). Samples per 200 ms window: 208,523 / 208,521, now
independent of the duty cycle (was 238,522 / 247,766), confirming that the
loop timing no longer depends on the pin level. The run started from a
power-up: reset cause `POWER-ON NRST-PIN`.

## Release validation - v1.0.0 (2026-12-14)

HIL run `Documentation/test_reports/hil_20261214_025135_v1.0.0.txt`, started
from a power-up (reset cause POWER-ON NRST-PIN): **41/41 checks**, including
HardFault capture (PC 0x08000C2A) and watchdog recovery (NRST-PIN IWDG).
Duty 24.90 % / 75.00 %, VDDA 3302-3304 mV, stack 432 of 7192 B, 0 UART
errors, 0 RX bytes dropped, 94.2 % of time in WFI.
