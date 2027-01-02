"""Bridge a POSIX terminal to the ESP32-C3 UART and own QEMU's lifetime."""
import fcntl
import os
from pathlib import Path
import struct
import tempfile
import select
import subprocess
import sys
import termios
import tty

STOP = b"\x1eEveningOS: stopped"
FAILURES = (b"\x1eEveningOS: boot failed", b"\x1eEveningOS: transition failed")


def partition(image):
    # ESP-IDF partition entries are 32 bytes. Only carry over the named
    # LittleFS partition, never bootloader, app or partition-table bytes.
    if len(image) != 2 * 1024 * 1024:
        raise SystemExit("Unexpected ESP32-C3 image size")
    for pos in range(0x8000, 0x9000, 32):
        magic, kind, subtype, offset, size, name, flags = struct.unpack_from(
            "<HBBII16sI", image, pos)
        if magic != 0x50aa:
            break
        if (kind, subtype, name.rstrip(b"\0")) == (1, 0x83, b"evening"):
            if flags or offset < 0x110000 or not size or offset + size > len(image):
                break
            return slice(offset, offset + size)
    raise SystemExit("Invalid or missing EveningOS LittleFS partition")


def refresh(template, state):
    image = bytearray(template.read_bytes())
    region = partition(image)
    if state.exists():
        previous = state.read_bytes()
        if partition(previous) != region:
            raise SystemExit("Partition layout changed. Saved image left intact.")
        image[region] = previous[region]
    # Replace only after a complete write, even if the build was interrupted.
    with tempfile.NamedTemporaryFile(dir=state.parent, delete=False) as temp:
        try:
            temp.write(image)
            temp.flush()
            os.fsync(temp.fileno())
            os.replace(temp.name, state)
        finally:
            Path(temp.name).unlink(missing_ok=True)


def bridge(vm):
    tail = b""
    inputs = [vm.stdout, sys.stdin]
    while True:
        ready, _, _ = select.select(inputs, [], [])
        if vm.stdout in ready:
            data = os.read(vm.stdout.fileno(), 4096)
            if not data:
                raise SystemExit("QEMU closed before EveningOS shutdown")
            sys.stdout.buffer.write(data.replace(b"\x1e", b""))
            sys.stdout.buffer.flush()
            tail += data
            if STOP in tail:
                return
            if any(marker in tail for marker in FAILURES):
                raise SystemExit("EveningOS could not complete the lifecycle transition")
            tail = tail[-64:]
        if sys.stdin in ready:
            data = os.read(sys.stdin.fileno(), 256)
            if not data:
                inputs.remove(sys.stdin)
            elif b"\x1d" in data or b"\x03" in data:
                return
            else:
                vm.stdin.write(data.replace(b"\x01", b"\x01\x01"))
                vm.stdin.flush()


def run(image):
    command = ["qemu-system-riscv32", "-M", "esp32c3", "-nographic",
               "-serial", "mon:stdio",
               "-drive", f"file={image},if=mtd,format=raw"]
    terminal = termios.tcgetattr(0) if os.isatty(0) else None
    with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as vm:
        try:
            if terminal:
                print("Type exit to shut down, or press Ctrl+] to force quit.", flush=True)
                tty.setraw(0)
            bridge(vm)
        finally:
            if terminal:
                termios.tcsetattr(0, termios.TCSADRAIN, terminal)
                print()
            # QEMU monitor escape, Ctrl+A then X. A hung VM gets a hard stop.
            try:
                vm.communicate(b"\x01x", timeout=2)
            except subprocess.TimeoutExpired:
                vm.kill()
                vm.wait()


if __name__ == "__main__":
    template = Path(sys.argv[1])
    if len(sys.argv) == 2:
        run(template)
    else:
        state = Path(sys.argv[2])
        state.parent.mkdir(parents=True, exist_ok=True)
        # A stable lock covers the atomic rename and the entire QEMU process.
        with open(str(state) + ".lock", "a") as lock:
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                raise SystemExit("ESP32-C3 flash image already in use")
            refresh(template, state)
            run(state)
