# Project Demonstration Guide (about 10 minutes)

A script for showing the project live, for example in an interview or a video
recording. You need only the NUCLEO-F030R8, its USB cable and a terminal
(PuTTY or Tera Term, 115200 8N1, local echo off).

## 0. Preparation (before the demo)

1. Flash the latest `build/firmware.bin` (drag and drop onto `NODE_F030R8`).
2. Open the terminal on the ST-LINK COM port.
3. Keep `README.md` and `Documentation/architecture/ARCHITECTURE.md` open to show the diagrams.

## 1. Boot and identity (1 min)

Press the black RESET button.

- Point out the banner: version, reset flags and `SYSCLK 48000000`.
- **Say:** "The clock is set to 48 MHz from the internal oscillator through the PLL, at register level. The fact that this text is readable at 115200 baud is itself proof the clock is right."
- Type `version`, then `help`.

## 2. Drivers and interrupts (2 min)

```
led on
led off
led fast
led blink
```

Press the blue B1 button a few times, then type `button count`.

- **Say:** "B1 is an EXTI interrupt. The ISR only counts the edge and sets a flag; the 30 ms debounce runs in a scheduler task. Raw edges against debounced presses shows the bounce that was filtered."

## 3. Analog (1 min)

```
adc read
adc selftest
```

- **Say:** "VDDA is measured with the internal reference and its factory calibration value. The temperature uses the single factory point plus the typical slope, so it is an estimate of the die temperature. The self-test drives PA0 with the internal pull-up and pull-down, so the ADC is checked without any wires."
- Optional: hold a finger on the MCU, then run `adc read` again to show the temperature rising.

## 4. PWM with self-measurement (2 min)

```
pwm freq 1000
pwm set 25
pwm status
pwm set 75
pwm status
pwm led on
pwm set 5
pwm set 100
pwm led off
pwm stop
```

- **Say:** "TIM3 channel 1 drives PA6 in hardware. Without a scope, the firmware samples the pin's own input register for 200 ms and computes duty and frequency. The HIL test found a 1.4 % measurement bias caused by branch timing. I fixed it by making the loop branch-free, and the error is now 0.1 %."

## 5. Scheduler and diagnostics (2 min)

```
task list
status
task list
```

- **Say:** "Everything runs as cooperative tasks; interrupts only feed them. Look at MAXLATE after `status`: printing about 1.5 KB with polled TX blocks for around 200 ms, so the other tasks start late. The scheduler measures that, and it is the first thing I would improve with interrupt-driven TX."
- Point out the idle-sleep line: about 95 % of the time in WFI.

```
adc watch 500
(type 'upt' while lines appear, then 'ime' + Enter)
adc watch off
```

- **Say:** "Background output re-prints the prompt and the line you are typing."

## 6. Low power (1 min)

```
sleep
(wait a few seconds, then press any key)
```

- **Say:** "Sleep mode with WFI. The core stops, the peripherals keep running, and it wakes on the UART RX or B1 interrupt. I chose not to use STOP mode, because I couldn't verify its clock restoration without measurement equipment."

## 7. Fault handling (1 min)

```
fault test hardfault
fault
fault test hang
status
```

- **Say:** "A deliberate unaligned load causes a HardFault. The handler saves the stacked registers in a RAM section the startup code doesn't clear, then resets, so the next boot reports the faulting PC. A deliberate hang lets the independent watchdog reset the board after about 2 s, and the reset cause shows IWDG."

## 8. Automated test (optional, 1 min)

```
python Tests/hardware_tests/hil_test.py COM7 --fault-tests
```

Show the `41/41 checks passed` summary and the saved report in
`Documentation/test_reports/`.

## Likely follow-up questions to prepare

- Why does `(now - start) >= interval` survive the counter wrap when `now >= start + interval` does not?
- Why is the ring buffer safe without disabling interrupts?
- What would change with a preemptive RTOS (locks, stacks, priority inversion)?
- Why does a cooperative scheduler show "late" tasks, and how would you fix it?
