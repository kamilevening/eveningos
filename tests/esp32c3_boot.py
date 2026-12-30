"""Check the boot banner and two FreeRTOS clock samples over QEMU UART."""
import os
import re
import select
import signal
import subprocess
import sys
import time


def check(stream):
    deadline = time.monotonic() + 45
    pending = b""
    running = False
    previous = None
    while time.monotonic() < deadline:
        if not select.select([stream], [], [], max(0, deadline - time.monotonic()))[0]:
            break
        chunk = os.read(stream.fileno(), 4096)
        if not chunk:
            raise SystemExit("QEMU exited before the second uptime sample")
        sys.stdout.buffer.write(chunk)
        sys.stdout.buffer.flush()
        *lines, pending = (pending + chunk).split(b"\n")
        for line in lines:
            if b"EveningOS: boot failed" in line:
                raise SystemExit("Runtime boot failed")
            if b"EveningOS: ESP32-C3 running" in line:
                if running:
                    raise SystemExit("Unexpected reboot")
                running = True
            match = re.search(rb"EveningOS: uptime (\d+) ms", line)
            if running and match:
                current = int(match[1])
                if not current or (previous is not None and current <= previous):
                    raise SystemExit("Uptime did not advance")
                if previous is not None:
                    return
                previous = current
    raise SystemExit("Timed out waiting for EveningOS uptime")


if __name__ == "__main__":
    # idf.py launches QEMU as a child. Stop both after the check.
    with subprocess.Popen(sys.argv[1:], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          stdin=subprocess.DEVNULL, start_new_session=True) as proc:
        try:
            check(proc.stdout)
        finally:
            try:
                os.killpg(proc.pid, signal.SIGTERM)
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                os.killpg(proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
    print("ESP32-C3 boot and uptime passed")
