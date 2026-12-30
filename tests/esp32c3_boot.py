"""Exercise the same UART launcher as make esp32c3-qemu."""
import os
import re
import select
import subprocess
import sys
import time

PROMPT = b"evening@device:/$ "
BANNER = b"EveningOS | ESP32-C3 | type help"


def check(proc, vfs):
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

    def command(line, result=None):
        send(line)
        response = expect()
        # Silent commands should only produce the UART echo and next prompt.
        if result is None:
            if response != line.rstrip(b"\r\n") + b"\n" + PROMPT:
                raise SystemExit(f"Unexpected output for {line!r}: {response!r}")
        elif result not in response or BANNER in response:
            raise SystemExit(f"Unexpected response to {line!r}")
        return response

    if BANNER not in expect():
        raise SystemExit("Missing boot banner")
    help_text = command(b"help\r\n", b"exit - End session")
    command(b"version\n", b"EveningOS 0.5.7-dev")
    command(b"echo abx\bcy\x7f\r", b"\nabc\n")
    command(b"echo EveningOS: stopped\r", b"\nEveningOS: stopped\n")
    command(b"echo " + b"x"*90 + b"\r", b"\n" + b"x"*90 + b"\n")
    command(b" " * 96 + b"reboot\r", b"Invalid line")
    command(b"exit\x00\r", b"Invalid line")
    command(b"reboot\xff\r", b"Invalid line")
    command(b"\b\x7fecho recovered\r", b"\nrecovered\n")
    command(b"reboot now\r", b"Unexpected arguments")
    command(b"exit extra\r", b"Unexpected arguments")
    command(b"exit" + b" " * 92 + b"\r", b"Invalid line")
    command(b"unknown\r", b"Unknown command")
    if vfs:
        if b"pwd - " not in help_text:
            raise SystemExit("Missing VFS commands")
        command(b"ls\r", b"\ndata/\n")
        command(b"mkdir /data/docs\r")
        command(b"cd /data/docs\r")
        command(b"pwd\r", b"\n/data/docs\n")
        command(b"write a hello world\r")
        command(b"mv a b\r")
        command(b"cat b\r", b"\nhello world\n")
        command(b"touch b\r")
        command(b"cat ../docs/./b\r", b"\nhello world\n")
        command(b"cd b\r", b"vfs: not a directory")
        command(b"pwd\r", b"\n/data/docs\n")
        command(b"mkdir child\r")
        command(b"mkdir child\r", b"vfs: already exists")
        command(b"cat child\r", b"vfs: is a directory")
        command(b"write child/c keep\r")
        command(b"rm child\r", b"vfs: directory not empty")
        command(b"mv b child/c\r", b"vfs: already exists")
        command(b"cat child/c\r", b"\nkeep\n")
        command(b"cat b\r", b"\nhello world\n")
        command(b"cat a\r", b"vfs: not found")
        command(b"touch temp\r")
        command(b"rm temp\r")
        command(b"cat temp\r", b"vfs: not found")
    else:
        if b"pwd - " in help_text:
            raise SystemExit("VFS leaked into shell-only build")
        command(b"pwd\r", b"Unknown command")
    first = command(b"uptime\r", b" ms\n")
    time.sleep(0.1)
    second = command(b"uptime\r", b" ms\n")
    if int(re.search(rb"(\d+) ms", second)[1]) <= int(re.search(rb"(\d+) ms", first)[1]):
        raise SystemExit("Clock stalled")
    send(b"reboot\r")
    boot = expect()
    if BANNER not in boot or b"RTC_SW_CPU_RST" not in boot:
        raise SystemExit("Missing CPU reboot")
    if vfs:
        command(b"pwd\r", b"\n/\n")
        command(b"ls\r", b"\ndata/\n")
        command(b"cat /data/docs/b\r", b"vfs: not found")
    send(b"exit\r")
    expect(b"EveningOS: stopped")
    if proc.wait(timeout=5) != 0:
        raise SystemExit("Launcher failed")


if __name__ == "__main__":
    with subprocess.Popen(sys.argv[2:], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        try:
            check(proc, sys.argv[1].upper() in ("ON", "1", "YES", "TRUE"))
        finally:
            if proc.poll() is None:
                proc.stdin.write(b"\x1d")
                proc.stdin.flush()
                try:
                    proc.wait(timeout=4)
                except subprocess.TimeoutExpired:
                    proc.kill()
    # The escape must work even before the firmware accepts commands.
    subprocess.run(sys.argv[2:], input=b"\x1d", stdout=subprocess.PIPE,
                   check=True, timeout=6)
    print("ESP32-C3 UART, reboot and emulator exit passed")
