"""Exercise the same UART launcher as make esp32c3-qemu."""
import os
import re
import select
import subprocess
import sys
import time

PROMPT = b"evening@device:/$ "
BANNER = b"EveningOS | ESP32-C3 | type help"


def check(proc):
    def expect(marker=PROMPT):
        deadline = time.monotonic() + 15
        output = bytearray()
        while marker not in output:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or not select.select([proc.stdout], [], [], remaining)[0]:
                raise SystemExit(f"Timeout waiting for {marker!r}")
            data = os.read(proc.stdout.fileno(), 4096)
            if not data:
                raise SystemExit(f"Unexpected EOF waiting for {marker!r}")
            sys.stdout.buffer.write(data)
            sys.stdout.buffer.flush()
            output.extend(data)
        return bytes(output).replace(b"\r", b"")

    def send(line):
        proc.stdin.write(line)
        proc.stdin.flush()

    def command(line, result):
        send(line)
        response = expect()
        if result not in response or BANNER in response:
            raise SystemExit(f"Unexpected response to {line!r}")
        return response

    if BANNER not in expect():
        raise SystemExit("Missing boot banner")
    command(b"help\r\n", b"exit - End session")
    command(b"version\n", b"EveningOS 0.5.6-dev")
    command(b"echo abx\bcy\x7f\r", b"\nabc\n")
    command(b"echo EveningOS: stopped\r", b"\nEveningOS: stopped\n")
    command(b"exit extra\r", b"Unexpected arguments")
    command(b"exit" + b" " * 92 + b"\r", b"Invalid line")
    command(b"unknown\r", b"Unknown command")
    first = command(b"uptime\r", b" ms\n")
    time.sleep(0.1)
    second = command(b"uptime\r", b" ms\n")
    if int(re.search(rb"(\d+) ms", second)[1]) <= int(re.search(rb"(\d+) ms", first)[1]):
        raise SystemExit("Clock stalled")
    send(b"reboot\r")
    boot = expect()
    if BANNER not in boot or b"RTC_SW_CPU_RST" not in boot:
        raise SystemExit("Missing CPU reboot")
    send(b"exit\r")
    expect(b"EveningOS: stopped")
    if proc.wait(timeout=5) != 0:
        raise SystemExit("Launcher failed")


if __name__ == "__main__":
    with subprocess.Popen(sys.argv[1:], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        try:
            check(proc)
        finally:
            if proc.poll() is None:
                proc.stdin.write(b"\x1d")
                proc.stdin.flush()
                try:
                    proc.wait(timeout=4)
                except subprocess.TimeoutExpired:
                    proc.kill()
    # The escape must work even before the firmware accepts commands.
    subprocess.run(sys.argv[1:], input=b"\x1d", stdout=subprocess.PIPE,
                   check=True, timeout=6)
    print("ESP32-C3 UART, reboot and emulator exit passed")
