# STM32 Bare-Metal Firmware Development Platform

**Register-level peripheral drivers, interrupt-driven communication and
real-time task management on the NUCLEO-F030R8 (STM32F030R8, Arm Cortex-M0).**

> 🚧 Work in progress. A full README with architecture diagrams, command
> reference and test reports will be added as the project is completed.

- No STM32 HAL / LL drivers: all peripheral configuration is written at register level.
- Uses only ST/Arm CMSIS headers and the ST startup file (see `Vendor/`).
- No RTOS, no dynamic memory allocation.
- Needs only the NUCLEO-F030R8 board: no extra hardware.

## Status

| Module | Builds | Hardware-verified |
|--------|--------|-------------------|
| RCC: 48 MHz from HSI/2 × 12 PLL | ✅ | ✅ LED timing (HW-01/02) |
| GPIO driver: LED LD2 on PA5 | ✅ | ✅ HW-01 |
| SysTick 1 ms timebase | ✅ | ✅ HW-05..08 (debounce timing) |
| EXTI driver + debounced button B1 (PC13) | ✅ | ✅ HW-05..08 |
| TIM6 periodic interrupt (exact PSC/ARR) | ✅ | ✅ HW-09..12 |
| Non-blocking soft timers | ✅ | ✅ HW-10 |
| USART2 driver on ST-LINK VCP (115200 8N1) | ✅ | ✅ HW-13, HW-16 |
| Reset-cause reporting, printf-free formatting | ✅ | ✅ HW-13 (pin reset) |
| Interrupt-driven UART RX + lock-free ring buffer | ✅ | ✅ HW-19..22 |
| UART command-line interface | ✅ | ✅ HW-23..29 |
| ADC: VDDA (VREFINT), die temperature (approx.), A0 + self-test | ✅ | ✅ HW-30..34 |
| TIM3 PWM on PA6 (D12), self-measurement, LD2 brightness mirror | ✅ | ✅ HW-35..41 |
| Cooperative scheduler (task table, wrap-safe timing, statistics) | ✅ | ✅ HW-43..45 |
| Scheduler integration: task control, ADC watch task | ✅ | ✅ HW-46..49 |
| System diagnostics (state, init health, CPU/idle stats) | ✅ | ✅ HW-50..51 |
| Sleep mode: idle WFI + `sleep` with B1/UART wake-up | ✅ | ✅ HW-52..54 (current saving not measured: no ammeter) |
| Error handling: HardFault capture, watchdog (IWDG), stack high-water mark | ✅ | ✅ HW-56..59 |
| Static analysis (cppcheck 2.13: warning/style/performance/portability) | ✅ 0 findings | n/a |
| Automated hardware-in-the-loop test script (`hil_test.py`) | ✅ parser self-test | ✅ 41/41 on hardware ([report](Documentation/test_reports/hil_20261214_021823.txt)) |
| Host unit tests | ✅ 78/78 pass | n/a |

## UART command reference (115200 8N1, ST-LINK virtual COM port)

| Command | Description |
|---------|-------------|
| `help` | List commands |
| `version` | Firmware version and build date |
| `uptime` | Time since reset (ms and d hh:mm:ss.mmm) |
| `status` | System state, reset cause, clocks, self-test, CPU load and idle sleep, VDDA/temperature, I/O and UART diagnostics |
| `led on\|off\|toggle\|blink\|fast` | Control LD2 (blink = 1 Hz TIM6, fast = 4 Hz soft timer) |
| `button count` | B1 debounced presses and raw EXTI edges |
| `adc read` | VDDA (mV), approximate die temperature, A0 (PA0) raw and mV |
| `adc selftest` | Wire-free ADC check on PA0 using internal pull-down/pull-up |
| `pwm set <0-100>` | PWM duty in % on PA6 (D12), starts the output |
| `pwm freq <1-100000>` | PWM frequency in Hz (duty kept) |
| `pwm stop` | Stop PWM, PA6 driven low |
| `pwm status` | Configuration + duty/frequency measured on the pin itself |
| `pwm led on\|off` | Mirror the PWM on LD2 to show brightness |
| `task list` | Scheduler tasks: period, runs, late starts, execution time, CPU load |
| `task reset` | Clear task statistics |
| `task enable\|disable <name>` | Switch a task on/off (`cli` cannot be disabled) |
| `task period <name> <ms>` | Change a task period (`cli` limited to 1..5 ms) |
| `adc watch <ms>` / `adc watch off` | Print VDDA, die temperature and A0 periodically |
| `sleep` | Sleep mode until B1 press or any key (tasks paused) |
| `idle on\|off` | WFI in the main loop between scheduler passes |
| `fault` / `fault clear` | Show / forget the HardFault record from the previous run |
| `fault test hardfault\|hang` | Fault injection: HardFault capture, watchdog reset |
| `rxpause` | Test hook: stop reading UART RX for 5 s |
| `reboot` | Software reset |



## Build

```sh
make          # needs arm-none-eabi-gcc; outputs build/firmware.{elf,bin,hex}
make size
make test     # host unit tests (native gcc + ASan/UBSan)
```

Hardware-in-the-loop test (on the PC, board connected by USB only):

```sh
pip install pyserial
python Tests/hardware_tests/hil_test.py COM5 --fault-tests
```

Flashing: copy `build/firmware.bin` onto the board's `NODE_F030R8` USB drive.
See `Tests/hardware_tests/HARDWARE_CHECKLIST.md`.

## Future improvements

- Minimal preemptive kernel (PendSV context switching, per-task stacks) as an
  optional demo alongside the cooperative scheduler.

## License

MIT for project code. Vendor files keep their Apache-2.0 licenses (see `LICENSE`).
