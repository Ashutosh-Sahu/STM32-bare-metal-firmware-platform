# Hardware test checklist (v2.0.0)

Board: NUCLEO-F030R8 connected by USB, nothing else attached.
Terminal: ST-LINK COM port, 115200 baud, 8N1, local echo off.

Fill in the Result column only with what you saw on the board.

| # | Step | Expected result | Result |
|---|---|---|---|
| 1 | Flash the firmware, press the black RESET button | Welcome text with "v2.0.0", no `[WARN]` lines, then `> ` | |
| 2 | Watch LD2 for 20 s | Blinks at 1 Hz: 20 blinks in 20 s | |
| 3 | `help` | List of 11 commands | |
| 4 | `version`, then `uptime` twice a few seconds apart | Version text; uptime grows by the waited time | |
| 5 | `status` | Clock `48000000 Hz (PLL OK)`, VDDA about 3300 mV, UART RX lost 0 | |
| 6 | `led on`, `led off`, `led toggle`, `led blink` | LD2 on, off, on, then blinking | |
| 7 | Press B1 five times | LD2 toggles each time; `[B1] press #1` .. `#5` printed | |
| 8 | `button count` | presses: 5; raw edges 10 or more | |
| 9 | Type half a command, then press B1 | Event line appears, the half-typed text is shown again after `> ` | |
| 10 | `adc read` | VDDA about 3300 mV, temperature roughly room temperature (± 5 °C) | |
| 11 | `pwm set 25`, then `pwm status` | Measured duty close to 25 % (within about 1 %) | |
| 12 | `pwm set 75`, `pwm status` | Measured duty close to 75 % | |
| 13 | `pwm freq 5000`, `pwm status` | 5000 Hz, duty still close to 75 % | |
| 14 | `pwm stop`, `pwm status` | stopped, measured duty 0.0 % | |
| 15 | `pwm set 101`, `pwm freq 10` | `usage:` line for both, settings unchanged | |
| 16 | `task list` | cli 2 ms, button 5 ms, led 10 ms, all `yes`, run counts growing | |
| 17 | `task disable led`, wait, `task enable led` | LED stops blinking, then blinks again | |
| 18 | `task disable cli` | Error: cli task cannot be disabled | |
| 19 | `sleep`, wait 5 s, press B1 | "Woke up by B1 after about 5000 ms"; then the `[B1] press` line | |
| 20 | `sleep`, press any key | "Woke up by a key" | |
| 21 | `foo`, a line with 9 words, a line longer than 63 characters | unknown command / too many words / line too long | |
| 22 | Type `ledd`, Backspace, ` on`, Enter | LED on (Backspace works) | |
| 23 | Paste a 100-character line | "line too long", then `status` shows UART RX lost 0 | |
| 24 | `reboot` | Welcome text again | |
