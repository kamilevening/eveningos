"""Check production firmware size and linked features using its own build configuration."""
from pathlib import Path
import re
import subprocess
import sys


def audit(app):
    cache = (app.parent / "CMakeCache.txt").read_text()
    options = dict(re.findall(r"^EVENINGOS_(\w+):BOOL=(.*)$", cache, re.MULTILINE))

    def enabled(name):
        return options[name].upper() in ("ON", "YES", "TRUE", "1")

    if enabled("RESOURCE_PROBE"):
        raise SystemExit("Use an uninstrumented build for production size measurements")
    vfs = enabled("VFS")
    flash = vfs and enabled("FLASH")
    lua = vfs and enabled("LUA")
    profile = "flash" if flash else "ram" if vfs else "minimal"
    image = app.with_suffix(".bin").stat().st_size
    elf = app.with_suffix(".elf")
    output = subprocess.check_output(["riscv32-esp-elf-size", "-A", elf], text=True)
    sections = {}
    for line in output.splitlines():
        fields = line.split()
        if fields and fields[0] in (".dram0.data", ".dram0.bss"):
            sections[fields[0]] = int(fields[1])
    dram = sections[".dram0.data"] + sections[".dram0.bss"]
    print(f"EveningOS {profile} lua={lua} image={image} static_dram={dram} bytes")
    # Advisory review thresholds, independent of the actual partition limit.
    image_kib = {"minimal": 168, "ram": 192, "flash": 224}[profile] + (96 if lua else 0)
    dram_kib = {"minimal": 11, "ram": 18, "flash": 22}[profile]
    if image > image_kib * 1024 or dram > dram_kib * 1024:
        print(f"Review ESP32-C3 growth (image {image_kib} KiB, DRAM {dram_kib} KiB)", file=sys.stderr)

    # UART tests cover enabled commands. Also catch implementations that
    # survived linking even though their commands were removed.
    symbols = subprocess.check_output(["riscv32-esp-elf-nm", "-C", "--defined-only", elf], text=True)
    for active, name, symbol in (
        (vfs, "VFS", "evening::vfs::"),
        (flash, "LittleFS", " lfs_mount"),
        (lua, "Lua", " lua_newstate"),
        (vfs and enabled("VI"), "vi", "evening::vi::"),
        (vfs and enabled("SCRIPTING"), "scripting", "evening::scripting::"),
        (flash and enabled("CONFIG"), "configuration", "evening::config::"),
    ):
        if not active and symbol in symbols:
            raise SystemExit(f"{name} disabled but linked into {elf}")


if __name__ == "__main__":
    audit(Path(sys.argv[1]))
