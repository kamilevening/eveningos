"""Report normal firmware size in bytes, independently of runtime instrumentation."""
from pathlib import Path
import subprocess
import sys

app = Path(sys.argv[1])
image = app.with_suffix(".bin").stat().st_size
output = subprocess.check_output(["riscv32-esp-elf-size", "-A", app.with_suffix(".elf")], text=True)
sections = {}
for line in output.splitlines():
    fields = line.split()
    if fields and fields[0] in (".dram0.data", ".dram0.bss"):
        sections[fields[0]] = int(fields[1])
dram = sections[".dram0.data"] + sections[".dram0.bss"]
print(f"EveningOS production image={image} static_dram={dram} bytes")
if image > 224 * 1024 or dram > 22 * 1024:
    print("Review ESP32-C3 image or static DRAM growth", file=sys.stderr)
