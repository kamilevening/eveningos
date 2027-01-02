"""Run the dedicated test firmware. Fail on a reset, timeout or missing result."""
import os
import re
import signal
import subprocess
import sys

with subprocess.Popen([sys.executable, *sys.argv[1:]], stdin=subprocess.DEVNULL,
                      stdout=subprocess.PIPE, start_new_session=True) as proc:
    try:
        output, _ = proc.communicate(timeout=90)
    except subprocess.TimeoutExpired:
        os.killpg(proc.pid, signal.SIGKILL)
        output, _ = proc.communicate()
        sys.stdout.buffer.write(output[-4096:])
        raise SystemExit("ESP32-C3 common checks timed out")
    sys.stdout.buffer.write(output)
    runs = re.findall(rb"^RUN (\w+)", output, re.MULTILINE)
    totals = re.findall(rb"^PASS (\d+) common checks", output, re.MULTILINE)
    if (os.getenv("LUA", "OFF") == "ON") != (b"lua" in runs):
        raise SystemExit("ESP32-C3 Lua test registration does not match the requested profile")
    if (proc.returncode or not runs or len(set(runs)) != len(runs) or
            totals != [str(len(runs)).encode()] or b"FAIL " in output or
            b"EveningOS: stopped" not in output):
        raise SystemExit("ESP32-C3 common checks failed")
