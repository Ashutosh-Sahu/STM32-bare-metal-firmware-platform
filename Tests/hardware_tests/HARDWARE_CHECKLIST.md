# Hardware test checklist (v2.0.0)

Board: NUCLEO-F030R8 connected by USB, nothing else attached.
Terminal: ST-LINK COM port, 115200 baud, 8N1, local echo off.

Fill in the Result column only with what you saw on the board.

**Run on 2026-12-29: all 24 steps passed** (reported by the board owner).

| # | Step | Expected result | Result |
|---|---|---|---|
| 1 | Flash the firmware, press the black RESET button | Welcome text with "v2.0.0", no `[WARN]` lines, then `> ` | PASS |
| 2 | Watch LD2 for 20 s | Blinks at 1 Hz: 20 blinks in 20 s | PASS |
| 3 | `help` | List of 11 commands | PASS |
| 4 | `version`, then `uptime` twice a few seconds apart | Version text; uptime grows by the waited time | PASS |
| 5 | `status` | Clock `48000000 Hz (PLL OK)`, VDDA about 3300 mV, UART RX lost 0 | PASS |
| 6 | `led on`, `led off`, `led toggle`, `led blink` | LD2 on, off, on, then blinking | PASS |
| 7 | Press B1 five times | LD2 toggles each time; `[B1] press #1` .. `#5` printed | PASS |
| 8 | `button count` | presses: 5; raw edges 10 or more | PASS |
| 9 | Type half a command, then press B1 | Event line appears, the half-typed text is shown again after `> ` | PASS |
| 10 | `adc read` | VDDA about 3300 mV, temperature roughly room temperature (± 5 °C) | PASS |
| 11 | `pwm set 25`, then `pwm status` | Measured duty close to 25 % (within about 1 %) | PASS |
| 12 | `pwm set 75`, `pwm status` | Measured duty close to 75 % | PASS |
| 13 | `pwm freq 5000`, `pwm status` | 5000 Hz, duty still close to 75 % | PASS |
| 14 | `pwm stop`, `pwm status` | stopped, measured duty 0.0 % | PASS |
| 15 | `pwm set 101`, `pwm freq 10` | `usage:` line for both, settings unchanged | PASS |
| 16 | `task list` | cli 2 ms, button 5 ms, led 10 ms, all `yes`, run counts growing | PASS |
| 17 | `task disable led`, wait, `task enable led` | LED stops blinking, then blinks again | PASS |
| 18 | `task disable cli` | Error: cli task cannot be disabled | PASS |
| 19 | `sleep`, wait 5 s, press B1 | "Woke up by B1 after about 5000 ms"; then the `[B1] press` line | PASS |
| 20 | `sleep`, press any key | "Woke up by a key" | PASS |
| 21 | `foo`, a line with 9 words, a line longer than 63 characters | unknown command / too many words / line too long | PASS |
| 22 | Type `ledd`, Backspace, ` on`, Enter | LED on (Backspace works) | PASS |
| 23 | Paste a 100-character line | "line too long", then `status` shows UART RX lost 0 | PASS |
| 24 | `reboot` | Welcome text again | PASS |
