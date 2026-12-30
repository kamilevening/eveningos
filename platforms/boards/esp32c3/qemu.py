"""Bridge a POSIX terminal to the ESP32-C3 UART and own QEMU's lifetime."""
import os
import select
import subprocess
import sys
import termios
import tty

STOP = b"\x1eEveningOS: stopped"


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
            tail = tail[-len(STOP):]
        if sys.stdin in ready:
            data = os.read(sys.stdin.fileno(), 256)
            if not data:
                inputs.remove(sys.stdin)
            elif b"\x1d" in data or b"\x03" in data:
                return
            else:
                vm.stdin.write(data.replace(b"\x01", b"\x01\x01"))
                vm.stdin.flush()


def main():
    command = ["qemu-system-riscv32", "-M", "esp32c3", "-nographic",
               "-serial", "mon:stdio",
               "-drive", f"file={sys.argv[1]},if=mtd,format=raw"]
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
    main()
