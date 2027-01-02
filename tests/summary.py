"""Stream the serial test matrix and summarise this invocation only."""
import re
import subprocess
import sys
import time

SUITES = ("Linux", "FreeRTOS simulator", "ESP32-C3 common", "ESP32-C3 RAM", "ESP32-C3 flash")
EXTRA = ("Minimal firmware", "Branding")


class Summary:
    def __init__(self):
        self.results = {}
        self.stage = None
        self.count = ""

    def line(self, line):
        marker = re.fullmatch(r"=== (.+?)(?: \(LUA=(ON|OFF)\))? ===", line)
        if marker and marker[1] in SUITES + EXTRA:
            # Make runs stages serially and stops at the first failed recipe.
            self.finish(True)
            self.stage = marker.groups()
            return
        if not self.stage:
            return
        suite, _ = self.stage
        if suite in ("Linux", "FreeRTOS simulator"):
            match = re.search(r"(\d+) tests failed out of (\d+)", line)
            if match:
                failed, total = map(int, match.groups())
                self.count = f"{failed} failed" if failed else f"{total}/{total}"
        elif suite == "ESP32-C3 common":
            match = re.fullmatch(r"PASS (\d+) common checks", line)
            if match:
                self.count = f"{match[1]}/{match[1]}"

    def finish(self, success):
        if self.stage:
            self.results[self.stage] = (self.count or "PASS") if success else "FAIL"
            self.stage = None
            self.count = ""

    def report(self, code, elapsed):
        self.finish(code == 0)
        print(f"\nEveningOS test summary  |  {'FAIL' if code else 'PASS'}  |  {elapsed:.1f}s")
        print(f"{'Suite':<23}{'Lua ON':>10}{'Lua OFF':>10}")
        print("-" * 43)
        for suite in SUITES:
            on, off = (self.results.get((suite, lua), "not run") for lua in ("ON", "OFF"))
            print(f"{suite:<23}{on:>10}{off:>10}")
        print("-" * 43)
        for suite in EXTRA:
            print(f"{suite:<23}{self.results.get((suite, None), 'not run'):>20}")


def main(command):
    start = time.monotonic()
    summary = Summary()
    # Preserve GNU Make jobserver descriptors and propagate the real exit status.
    with subprocess.Popen(command, stdout=subprocess.PIPE, close_fds=False) as proc:
        for raw in proc.stdout:
            sys.stdout.buffer.write(raw)
            sys.stdout.buffer.flush()
            summary.line(raw.decode(errors="replace").strip())
    summary.report(proc.returncode, time.monotonic() - start)
    return proc.returncode


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
