#!/usr/bin/env python3
"""
Hardware-in-the-loop (HIL) test for the STM32 Bare-Metal Firmware Platform.

Drives the firmware's UART command-line interface on the NUCLEO-F030R8
(ST-LINK virtual COM port, 115200 8N1), checks every response against the
expected behaviour, and writes a timestamped report with the full
transcript to Documentation/test_reports/.

Requirements (on the PC):  Python 3.8+,  pip install pyserial
Usage:
    python Tests/hardware_tests/hil_test.py COM5            # Windows
    python Tests/hardware_tests/hil_test.py /dev/ttyACM0    # Linux
    python Tests/hardware_tests/hil_test.py COM5 --fault-tests
        (adds the HardFault and watchdog resets; each reboots the board)
    python Tests/hardware_tests/hil_test.py --selftest
        (no board needed: checks this script's parsers on captured output)

Nothing to connect: only the USB cable. Leave A0 (PA0) unconnected for the
ADC self-test. Close any other terminal (PuTTY etc.) using the COM port.
"""

import argparse
import datetime
import os
import re
import sys
import time

PROMPT = "\r\n> "
VERSION_RE = re.compile(r"v(\d+\.\d+\.\d+)")


# --------------------------------------------------------------------------
# Parsers (pure functions; exercised by --selftest without hardware)
# --------------------------------------------------------------------------

def parse_int(pattern, text):
    m = re.search(pattern, text)
    return int(m.group(1)) if m else None


def parse_float(pattern, text):
    m = re.search(pattern, text)
    return float(m.group(1)) if m else None


def parse_adc_read(text):
    return {
        "vdda_mv": parse_int(r"VDDA\s*:\s*(\d+)\s*mV", text),
        "temp_c": parse_float(r"die temp\s*:\s*~(-?\d+\.\d+)\s*C", text),
        "a0_mv": parse_int(r"A0 \(PA0\)\s*:\s*raw\s*\d+\s*=\s*(\d+)\s*mV", text),
    }


def parse_pwm_status(text):
    return {
        "duty_pct": parse_float(r"measured\s*:\s*duty\s*(\d+\.\d+)\s*%", text),
        "freq_hz": parse_float(r"measured\s*:.*freq\s*(\d+\.\d+)\s*Hz", text),
    }


def parse_task_list(text):
    rows = re.findall(r"^\s*(\d+)\s+(\w+)\s+([yn])\s", text, re.MULTILINE)
    return [(int(i), name, en == "y") for i, name, en in rows]


def parse_status(text):
    return {
        "state": (re.search(r"state\s*:\s*(\w+)", text) or [None, None])[1],
        "overrun": parse_int(r"overrun errors\s*:\s*(\d+)", text),
        "framing": parse_int(r"framing errors\s*:\s*(\d+)", text),
        "dropped": parse_int(r"rx buffer dropped\s*:\s*(\d+)", text),
        "stack_used": parse_int(r"stack\s*:\s*max\s*(\d+)", text),
        "stack_size": parse_int(r"stack\s*:\s*max\s*\d+\s*of\s*(\d+)", text),
        "watchdog": "running" in (re.search(r"watchdog \(IWDG\)\s*:\s*(.*)", text) or [None, ""])[1],
        "reset_cause": (re.search(r"reset cause\s*:\s*(.*)", text) or [None, ""])[1].strip(),
    }


# --------------------------------------------------------------------------
# Serial session
# --------------------------------------------------------------------------

class Board:
    def __init__(self, port, log):
        import serial  # imported here so --selftest works without pyserial
        self.ser = serial.Serial(port, 115200, timeout=0.05)
        self.log = log

    def read_until(self, marker, timeout):
        buf = ""
        end = time.time() + timeout
        while time.time() < end:
            chunk = self.ser.read(256).decode("ascii", errors="replace")
            if chunk:
                buf += chunk
                if marker in buf:
                    break
        self.log.append(buf)
        return buf

    def send_raw(self, text):
        self.ser.write(text.encode("ascii"))
        self.ser.flush()

    def cmd(self, line, timeout=3.0):
        """Send one command line and return everything up to the next prompt."""
        self.log.append("\n>>> " + line + "\n")
        self.send_raw(line + "\r")
        return self.read_until(PROMPT, timeout)

    def sync(self):
        """Get a clean prompt (also clears any partial line)."""
        self.ser.reset_input_buffer()
        return self.cmd("", timeout=2.0)

    def wait_boot(self, timeout=6.0):
        """After a reset: wait for the banner and the first prompt."""
        return self.read_until("Type 'help'", timeout) + self.read_until(PROMPT, 2.0)


# --------------------------------------------------------------------------
# Test cases
# --------------------------------------------------------------------------

class Results:
    def __init__(self):
        self.items = []

    def check(self, name, ok, detail=""):
        self.items.append((name, bool(ok), detail))
        mark = "PASS" if ok else "FAIL"
        print(f"  [{mark}] {name}" + (f"  ({detail})" if detail else ""))
        return ok


def run_tests(b, r, fault_tests):
    b.sync()

    out = b.cmd("version")
    m = VERSION_RE.search(out)
    r.check("version reported", m is not None, m.group(0) if m else out.strip()[:60])

    out = b.cmd("help")
    names = ["help", "version", "uptime", "status", "led", "button", "adc", "pwm",
             "task", "sleep", "idle", "fault", "reboot"]
    missing = [n for n in names if not re.search(r"^\s+" + n + r"\b", out, re.MULTILINE)]
    r.check("help lists all commands", not missing, "missing: " + ", ".join(missing) if missing else "")

    for arg, expect in [("on", "LED: on"), ("off", "LED: off"), ("fast", "blink 4 Hz"),
                        ("blink", "blink 1 Hz")]:
        out = b.cmd("led " + arg)
        r.check(f"led {arg}", expect in out)

    for line, expect in [("led purple", "usage:"), ("foo", "unknown command"),
                         ("pwm set 101", "error"), ("pwm set 50%", "error"),
                         ("pwm freq 0", "error"), ("task period cli 10", "error"),
                         ("task disable cli", "refusing"), ("task disable nosuch", "no task"),
                         ("LED ON", "LED: on")]:
        out = b.cmd(line)
        r.check(f"input validation: '{line}'", expect in out)
    b.cmd("led blink")

    out = b.cmd("uptime")
    r.check("uptime", re.search(r"uptime: \d+ ms", out) is not None)

    out = b.cmd("adc read", timeout=4)
    a = parse_adc_read(out)
    r.check("ADC: VDDA in 3000..3600 mV", a["vdda_mv"] is not None and 3000 <= a["vdda_mv"] <= 3600,
            f"{a['vdda_mv']} mV")
    r.check("ADC: die temperature plausible (0..80 C)",
            a["temp_c"] is not None and 0.0 <= a["temp_c"] <= 80.0, f"{a['temp_c']} C")
    out = b.cmd("adc selftest", timeout=4)
    r.check("ADC: PA0 pull-up/down self-test", "self-test PASS" in out,
            "A0 must be unconnected" if "PASS" not in out else "")

    b.cmd("pwm freq 1000")
    for duty in (25, 75):
        b.cmd(f"pwm set {duty}")
        out = b.cmd("pwm status", timeout=4)
        p = parse_pwm_status(out)
        r.check(f"PWM: measured duty {duty} % +/- 1.5", p["duty_pct"] is not None
                and abs(p["duty_pct"] - duty) <= 1.5, f"{p['duty_pct']} %")
        r.check(f"PWM: measured freq 1000 Hz +/- 1 % (at {duty} %)", p["freq_hz"] is not None
                and abs(p["freq_hz"] - 1000.0) <= 10.0, f"{p['freq_hz']} Hz")
    b.cmd("pwm stop")
    out = b.cmd("pwm status", timeout=4)
    p = parse_pwm_status(out)
    r.check("PWM: stopped output is 0 %", p["duty_pct"] == 0.0, f"{p['duty_pct']} %")

    out = b.cmd("task list")
    tasks = parse_task_list(out)
    r.check("scheduler: 5 tasks listed", len(tasks) == 5, ", ".join(t[1] for t in tasks))

    # Periodic output also re-prints the prompt, so collect for a fixed time
    # instead of waiting for the next prompt, then resynchronise.
    b.log.append("\n>>> adc watch 200 (collect 1.5 s)\n")
    b.send_raw("adc watch 200\r")
    collected = b.read_until("\x00never\x00", 1.5)
    b.send_raw("adc watch off\r")
    collected += b.read_until("adc watch: off", 2.0)
    time.sleep(0.3)
    b.sync()
    lines = collected.count("[adc]")
    r.check("adc watch prints periodically (5 Hz for 1.5 s)", 5 <= lines <= 9, f"{lines} lines")
    r.check("adc watch off stops it", "adc watch: off" in collected)

    out = b.cmd("x" * 80)
    r.check("over-long line rejected", "line too long" in out)
    out = b.cmd("0123456789" * 20)                       # 200 chars at full speed
    r.check("full-speed 200-char paste handled", "line too long" in out)

    out = b.cmd("status", timeout=4)
    st = parse_status(out)
    r.check("status: state RUNNING", st["state"] == "RUNNING", str(st["state"]))
    r.check("status: no UART overrun/framing errors", st["overrun"] == 0 and st["framing"] == 0,
            f"overrun {st['overrun']}, framing {st['framing']}")
    r.check("status: no RX bytes dropped", st["dropped"] == 0, str(st["dropped"]))
    r.check("status: watchdog running", st["watchdog"])
    r.check("status: stack within limits",
            st["stack_used"] is not None and st["stack_size"] is not None
            and st["stack_used"] < st["stack_size"] // 2,
            f"{st['stack_used']} of {st['stack_size']} bytes")

    b.log.append("\n>>> sleep\n")
    b.send_raw("sleep\r")
    b.read_until("wake up", 3)
    time.sleep(2.0)
    b.send_raw("w")                                      # wake-up key (discarded)
    out = b.read_until(PROMPT, 3)
    r.check("sleep: wakes on UART RX", "Woke up by UART" in out)
    dur = parse_int(r"after (\d+) ms", out)
    r.check("sleep: duration ~2 s", dur is not None and 1500 <= dur <= 4000, f"{dur} ms")

    b.log.append("\n>>> reboot\n")
    b.send_raw("reboot\r")
    b.wait_boot()
    out = b.cmd("status", timeout=4)
    r.check("reboot: reset cause SOFTWARE", "SOFTWARE" in parse_status(out)["reset_cause"])

    if fault_tests:
        b.log.append("\n>>> fault test hardfault\n")
        b.send_raw("fault test hardfault\r")
        boot = b.wait_boot()
        r.check("HardFault: banner reports it", "HARDFAULT" in boot)
        out = b.cmd("fault")
        r.check("HardFault: 'fault' shows PC", re.search(r"PC\s*=\s*0x[0-9A-F]{8}", out) is not None)

        b.log.append("\n>>> fault test hang\n")
        b.send_raw("fault test hang\r")
        boot = b.wait_boot(timeout=8.0)
        r.check("Watchdog: banner reports it", "WATCHDOG" in boot)
        out = b.cmd("status", timeout=4)
        r.check("Watchdog: reset cause IWDG", "IWDG" in parse_status(out)["reset_cause"])


# --------------------------------------------------------------------------
# Parser self-test with output captured from the real board
# --------------------------------------------------------------------------

SAMPLE_ADC = """VREFINT  : raw 1525  (factory VREFINT_CAL 1526 @ 3.3 V)
VDDA     : 3302 mV  (measured via VREFINT)
TEMP     : raw 1747  (factory TS_CAL1 1774 @ 30 C)
die temp : ~34.85 C  (approx.: 1-point cal + typical slope)
A0 (PA0) : raw 2092 = 1687 mV  (floating if nothing connected)"""

SAMPLE_TASKS = """ID NAME      EN PERIOD     RUNS  LATE MAXLATE  LASTus   MAXus
 0 cli       y   every 17514354     0     0ms       7   51708
 1 button    y     5ms    69222    11    50ms       5       7
 2 led       y     1ms   346086    14    51ms       4       5
 3 selftest  y 10000ms       34     0     0ms       4       4"""

SAMPLE_STATUS = """state             : RUNNING
reset cause       : NRST-PIN (0x04000000)
watchdog (IWDG)   : running, ~2 s timeout
stack             : max 412 of 7192 bytes used
overrun errors    : 0
framing errors    : 0
rx buffer dropped : 0"""

SAMPLE_PWM = """measured : duty 25.02 %, freq 1000.000 Hz  (PA6 sampled 912345 times in 200 ms)"""


def selftest():
    ok = True
    a = parse_adc_read(SAMPLE_ADC)
    ok &= a == {"vdda_mv": 3302, "temp_c": 34.85, "a0_mv": 1687}
    t = parse_task_list(SAMPLE_TASKS)
    ok &= [x[1] for x in t] == ["cli", "button", "led", "selftest"] and all(x[2] for x in t)
    s = parse_status(SAMPLE_STATUS)
    ok &= (s["state"] == "RUNNING" and s["overrun"] == 0 and s["dropped"] == 0
           and s["stack_used"] == 412 and s["stack_size"] == 7192 and s["watchdog"]
           and s["reset_cause"].startswith("NRST-PIN"))
    p = parse_pwm_status(SAMPLE_PWM)
    ok &= p == {"duty_pct": 25.02, "freq_hz": 1000.0}
    print("parser self-test:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port", nargs="?", help="serial port, e.g. COM5 or /dev/ttyACM0")
    ap.add_argument("--fault-tests", action="store_true", help="also run HardFault and watchdog resets")
    ap.add_argument("--selftest", action="store_true", help="check the parsers only (no board)")
    args = ap.parse_args()

    if args.selftest:
        return selftest()
    if not args.port:
        ap.error("port is required (or use --selftest)")

    log = []
    results = Results()
    started = datetime.datetime.now()
    print(f"HIL test on {args.port} started {started:%Y-%m-%d %H:%M:%S}")
    board = Board(args.port, log)
    try:
        run_tests(board, results, args.fault_tests)
    finally:
        board.ser.close()

    passed = sum(1 for _, ok, _ in results.items if ok)
    total = len(results.items)
    print(f"\n{passed}/{total} checks passed")

    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    out_dir = os.path.join(root, "Documentation", "test_reports")
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, f"hil_{started:%Y%m%d_%H%M%S}.txt")
    with open(path, "w", encoding="utf-8") as f:
        f.write(f"HIL test report - {started:%Y-%m-%d %H:%M:%S} - port {args.port}\n")
        f.write(f"Result: {passed}/{total} checks passed\n\n")
        for name, ok, detail in results.items:
            f.write(f"[{'PASS' if ok else 'FAIL'}] {name}" + (f"  ({detail})" if detail else "") + "\n")
        f.write("\n---- transcript ----\n")
        f.write("".join(log).replace("\r", ""))
    print(f"report written to {path}")
    return 0 if passed == total else 1


if __name__ == "__main__":
    sys.exit(main())
