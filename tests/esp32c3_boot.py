"""Exercise the same UART launcher as make esp32c3-qemu."""
import fcntl
import os
from pathlib import Path
import tempfile
import re
import select
import subprocess
import sys
import time

PROMPT = b"evening@device:/$ "
BANNER = b"EveningOS | ESP32-C3 | type help"


def check(proc, vfs, flash, restart):
    config = flash and os.getenv("CONFIG", "ON").upper() in ("ON", "1", "YES", "TRUE")
    prompt = b"board> " if config and restart else PROMPT

    def expect(marker=None):
        if marker is None:
            marker = prompt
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

    def transition(marker):
        data = expect(marker)
        if os.getenv("ESP32C3_PROBE") == "ON":
            sample = re.search(rb"EveningOS resources stack_free=(\d+) heap_free=(\d+)", data)
            if not sample:
                raise SystemExit("Missing resource measurement")
            stack, heap = map(int, sample.groups())
            if stack < 2048 or heap < 280 * 1024:
                print(f"Review memory headroom: {stack} stack, {heap} heap bytes free", file=sys.stderr)
        return data

    def command(line, result=None):
        send(line)
        response = expect()
        # Silent commands should only produce the UART echo and next prompt.
        if result is None:
            if response != line.rstrip(b"\r\n") + b"\n" + prompt:
                raise SystemExit(f"Unexpected output for {line!r}: {response!r}")
        elif result not in response or BANNER in response:
            raise SystemExit(f"Unexpected response to {line!r}")
        return response

    scripting = vfs and os.getenv("SCRIPTING") == "ON"
    initial = expect()
    if restart and scripting and b"rc-ready\n" not in initial:
        raise SystemExit("Missing cold-start script output")
    if BANNER not in initial:
        raise SystemExit("Missing boot banner")
    editor = vfs and os.getenv("VI", "ON").upper() in ("ON", "1", "YES", "TRUE")
    target = b"/var/vi.txt" if flash else b"/data/vi.txt"
    if restart:
        command(b"cat /bin/status\r", b"\nonline\n")
        command(b"cat /var/copied\r", b"\nhello world\n")
        if editor:
            command(b"cat " + target + b"\r", b"\na\n")
            for i in range(10):
                command(f"cat /var/.eos-save-{i}\r".encode(), b"\nkept\n")
        command(b"cat /var/log/after\r", b"\nsurvived reboot\n")
        command(b"cat /var/log/before\r", b"vfs: not found")
        command(b"cat /data/temporary\r", b"vfs: not found")
        command(b"rm /var/log/after\r")
        command(b"rm /var/log\r")
        if config:
            command(b"rm /etc/shell.config\r")
            command(b"write /etc/vi.config rows=3\r")
            prompt = PROMPT
            send(b"reboot\r")
            transition(prompt)
            if editor:
                send(b"vi " + target + b"\r")
                if expect(b"-- NORMAL --").count(b"~") != 2:
                    raise SystemExit("Configured vi viewport missing")
                send(b":q\r")
                expect()
            command(b"rm /etc/vi.config\r")
        send(b"exit\r")
        transition(b"EveningOS: stopped")
        return
    up, down = b"\x1b[A", b"\x1b[B"
    depth = int(os.environ.get("HISTORY", "5"))
    command(b"echo recall\r", b"\nrecall\n")
    if depth:
        command(up + b"!\r", b"\nrecall!\n")
        command(b"echo ac\x1b[D" + up + down + b"b\r", b"\nabc\n")
        if depth == 5:
            for n in range(6):
                value = str(n).encode()
                command(b"echo " + value + b"\r", b"\n" + value + b"\n")
            command(up * 6 + b"\r", b"\n1\n")
    else:
        command(up + b"echo disabled\r", b"\ndisabled\n")
    help_text = command(b"help\r\n", b"exit - End session")
    for entry in help_text.splitlines():
        if b" - " in entry:
            name = entry.split(b" - ", 1)[0]
            command(name + b" -h\r", b"Usage: " + name)
    command(b"help echo\r", b"-n, --no-newline")
    command(b'echo -n "hello  world"\r', b"\nhello  world" + prompt)
    command(b"echo -- --help\r", b"\n--help\n")
    command(b"echo 'open\r", b"Unclosed quote.")
    command(b"version\n", b"EveningOS 0.5.23-dev")
    command(b"echo ac\x1b[Db\x1b[C!\r", b"\nabc!\n")
    command(b"Xecho ok\x1b[H\x1b[3~\x1b[F!\r", b"\nok!\n")
    command(b"reboot\x1b[9~\r", b"Invalid line")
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
        command(b"ls\r", b"\nbin/\netc/\nvar/\ntmp/\ndev/\n" + prompt)
        lua = os.getenv("LUA") == "ON"
        if lua:
            command(b"""write /bin/demo.lua 'print(6*7)'\r""")
            command(b"lua /bin/demo.lua\r", b"\n42\n")
            command(b"write /bin/demo.lua while true do end\r")
            command(b"lua /bin/demo.lua\r", b"execution limit")
            command(b"lua /bin/demo.eos\r", b"expected .lua")
            command(b"rm /bin/demo.lua\r")
        elif b"lua - " in help_text:
            raise SystemExit("Lua was disabled")
        if scripting:
            command(b"write /bin/demo.eos echo hello\r")
            command(b"run /bin/demo.eos\r", b"\nhello\n")
            command(b"run /bin/demo.lua\r", b"expected .eos")
            command(b"write /bin/demo.eos set DEVICE esp32c3\r")
            command(b"run /bin/demo.eos\r")
            command(b"write /bin/demo.eos echo $DEVICE\r")
            command(b"run /bin/demo.eos\r", b"Undefined variable.")
            command(b"echo $DEVICE\r", b"\n$DEVICE\n")
            command(b"write /bin/demo.eos run /bin/demo.eos\r")
            command(b"run /bin/demo.eos\r", b"nesting limit")
            # Exercise filesystem and interpreter calls at maximum script depth.
            command(b"write /bin/demo.eos run /bin/b.eos\r")
            command(b"write /bin/b.eos run /bin/c.eos\r")
            command(b"write /bin/c.eos cp /bin/b.eos /tmp/copy\r")
            command(b"run /bin/demo.eos\r")
            command(b"cat /tmp/copy\r", b"\nrun /bin/c.eos\n")
            command(b"rm /tmp/copy\r")
            if lua:
                command(b"write /bin/c.eos lua /bin/check.lua\r")
                command(b"write /bin/check.lua local t={} for i=1,20000 do t[i]=i end\r")
                command(b"run /bin/demo.eos\r", b"/bin/check.lua: out of memory")
                command(b"write /bin/check.lua print(6*7)\r")
                command(b"run /bin/demo.eos\r", b"\n42\n")
                command(b"rm /bin/check.lua\r")
            command(b"rm /bin/c.eos\r")
            command(b"rm /bin/b.eos\r")
            command(b"rm /bin/demo.eos\r")
            if flash:
                if lua:
                    command(b"""write /bin/init.lua 'print("rc-ready")'\r""")
                    command(b"write /etc/rc.eos lua /bin/init.lua\r")
                else:
                    command(b"write /etc/rc.eos echo rc-ready\r")
        elif b"run - " in help_text:
            raise SystemExit("Scripting was disabled")
        command(b"mkdir /data/docs\r")
        command(b"ls /dev\r", b"\nnull\n")
        command(b"write /dev/null discarded\r")
        command(b"write /var/status online\r")
        command(b"cp /var/status /bin\r")
        command(b"cat /bin/status\r", b"\nonline\n")
        command(b"rm -r /etc\r", b"vfs: read only")
        command(b"cd /data/docs\r")
        command(b"pwd\r", b"\n/tmp/docs\n")
        command(b"write a 'first  value'\r")
        command(b"write a \"oops\r", b"Unclosed quote.")
        command(b"cat a\r", b"\nfirst  value\n")
        command(b"write a hello world\r")
        command(b"mv a b\r")
        command(b"cat b\r", b"\nhello world\n")
        command(b"touch b\r")
        command(b"cat ../docs/./b\r", b"\nhello world\n")
        command(b"cd b\r", b"vfs: not a directory")
        command(b"pwd\r", b"\n/tmp/docs\n")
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
        command(b"cp b child\r")
        command(b"cat child/b\r", b"\nhello world\n")
        command(b"cp b child\r", b"vfs: already exists")
        command(b"rm -r child\r")
        command(b"cat child/b\r", b"vfs: not found")
        command(b"rm -r /data\r", b"vfs: read only")
    else:
        if b"pwd - " in help_text:
            raise SystemExit("VFS leaked into shell-only build")
        command(b"pwd\r", b"Unknown command")
    if flash:
        command(b"mkdir /var/tree\r")
        command(b"cp /data/docs/b /var/tree\r")
        command(b"cp /var/tree/b /var/copied\r")
        command(b"rm --recursive /var/tree\r")
        command(b"mkdir /var/log\r")
        command(b"write /var/log/before initial\r")
        command(b"write /var/log/before survived reboot\r")
        command(b"mv /var/log/before /data/other\r", b"vfs: cross-volume move")
        command(b"cat /var/log/before\r", b"\nsurvived reboot\n")
    if (b"vi - " in help_text) != editor:
        raise SystemExit("Incorrect vi registration")
    if editor and flash:
        for i in range(10):
            command(f"write /var/.eos-save-{i} kept\r".encode())
    if editor:
        send(b"vi " + target + b"\r\n")
        expect(b"New file")
        send(b"ia\x1b:wq\r")
        expect()
        command(b"cat " + target + b"\r", b"\na\n")
        send(b"vi " + target + b"\r")
        reopened = expect(b"-- NORMAL --")
        if b"\x1b[2Ka\x1b[2;1H" not in reopened or reopened.count(b"~") != 7:
            raise SystemExit("Unexpected vi contents or viewport on reopen")
        send(b"x:q\r")
        expect(b"Unsaved changes")
        send(b":q!\r")
        expect()
        command(b"cat " + target + b"\r", b"\na\n")
    first = command(b"uptime\r", b" ms\n")
    time.sleep(0.1)
    second = command(b"uptime\r", b" ms\n")
    if int(re.search(rb"(\d+) ms", second)[1]) <= int(re.search(rb"(\d+) ms", first)[1]):
        raise SystemExit("Clock stalled")
    if config:
        command(b"write /etc/shell.config prompt=board>\r")
        prompt = b"board> "
    send(b"reboot\r")
    boot = transition(prompt)
    if scripting and flash and boot.count(b"rc-ready\n") != 1:
        raise SystemExit("Expected startup script once per reboot")
    if BANNER not in boot or b"RTC_SW_CPU_RST" not in boot:
        raise SystemExit("Missing CPU reboot")
    # A stale history would recall the reboot command here.
    command(up + b"echo fresh\r", b"\nfresh\n")
    if vfs:
        command(b"pwd\r", b"\n/\n")
        command(b"ls\r", b"\nbin/\netc/\nvar/\ntmp/\ndev/\n" + prompt)
        command(b"cat /data/docs/b\r", b"vfs: not found")
        command(b"cat /var/status\r", b"\nonline\n" if flash else b"vfs: not found")
    if flash:
        command(b"cat /var/log/before\r", b"\nsurvived reboot\n")
        command(b"cat /var/copied\r", b"\nhello world\n")
        command(b"cat /var/tree/b\r", b"vfs: not found")
        command(b"mv /var/log/before /var/log/after\r")
        command(b"write /data/temporary volatile\r")
    send(b"exit\r")
    transition(b"EveningOS: stopped")


def launch(args, vfs, flash, restart=False):
    with subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        try:
            check(proc, vfs, flash, restart)
            if proc.wait(timeout=5) != 0:
                raise SystemExit("Launcher failed")
        finally:
            if proc.poll() is None:
                proc.stdin.write(b"\x1d")
                proc.stdin.flush()
                try:
                    proc.wait(timeout=4)
                except subprocess.TimeoutExpired:
                    proc.kill()


if __name__ == "__main__":
    vfs = sys.argv[1] == "ON"
    flash = vfs and sys.argv[2] == "ON"
    args = sys.argv[3:]
    with tempfile.TemporaryDirectory() as directory:
        if flash:
            template = Path(args[-1]).read_bytes()
            state = Path(directory) / "test.bin"
            args.append(str(state))
        launch(args, vfs, flash)
        if flash:
            # A second launcher must not replace an active guest's flash.
            saved = state.read_bytes()
            with open(str(state) + ".lock", "a") as lock:
                fcntl.flock(lock, fcntl.LOCK_EX)
                busy = subprocess.run(args, stdin=subprocess.DEVNULL, capture_output=True, timeout=5)
                if not busy.returncode or b"already in use" not in busy.stderr or state.read_bytes() != saved:
                    raise SystemExit("Concurrent flash access was not rejected")
            # A firmware rebuild must refresh the app while retaining LittleFS.
            stale = bytearray(saved)
            stale[0x10000] = 0
            state.write_bytes(stale)
            launch(args, vfs, flash, restart=True)
            if state.read_bytes()[0x10000] != template[0x10000]:
                raise SystemExit("QEMU did not refresh the application")
            state.write_bytes(b"truncated")
            invalid = subprocess.run(args, stdin=subprocess.DEVNULL, capture_output=True, timeout=5)
            if not invalid.returncode or state.read_bytes() != b"truncated":
                raise SystemExit("Truncated flash image was overwritten")
            # With both superblocks blank, a single non-erased byte at the
            # very end must still prevent automatic formatting.
            damaged = template[:-1] + b"\x00"
            state.write_bytes(damaged)
            result = subprocess.run(args, stdin=subprocess.DEVNULL, capture_output=True, timeout=15)
            if (not result.returncode or b"cannot mount LittleFS" not in result.stdout
                    or state.read_bytes() != damaged):
                raise SystemExit("Nonblank partition was not protected")
            print("LittleFS reboot, cold restart and corruption protection passed")
            state.unlink()
        subprocess.run(args, input=b"\x1d", stdout=subprocess.PIPE, check=True, timeout=6)
    print("ESP32-C3 UART, reboot and emulator exit passed")
