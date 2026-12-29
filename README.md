# EveningOS 0.5.0-dev · Linux and FreeRTOS

EveningOS is a modular C++17 operating environment for FreeRTOS. This developer snapshot runs on Linux with an optional FreeRTOS POSIX test. Device ports and secure updates are future work.

## WSL quick start

Use Ubuntu 22.04 or newer on x86-64 WSL2. Extract into a fresh directory under your Linux home.
Requires CMake 3.21+, GCC with C++17, Make and Python 3.
All kernel sources required for the test are included.

```sh
sudo apt update
sudo apt install build-essential cmake python3
make test
make sim
./build/sim/rtos_probe
make run
```

Open the project with `code .` from WSL. Run Make in the integrated terminal. VS Code settings stay local.

| Command | What runs |
|---|---|
| make test | Shell, registry, service and optional VFS checks plus a standalone application |
| make sim | Host and C++ checks plus a scripted task on the FreeRTOS POSIX scheduler |
| make run | Native interactive Linux shell with the in-memory A/B model |
| make clean | Remove local build outputs |

Equivalent preset commands are `cmake --preset sim`, `cmake --build --preset sim`, and `ctest --preset sim`. Substitute linux for sim to skip the kernel. The external consumer is a separate build via `make consumer`.


## Virtual filesystem

Run `make run` and enter these commands. The demo cannot reach files on your computer.

```text
ls
cat /proc/version
cat /proc/uptime_ms
cd /data
mkdir logs
cd logs
pwd
write first.txt motor enabled
cat first.txt
ls ..
rm first.txt
cd ..
rm logs
```

- `/data` uses RAM. Files survive the demo's logical reboot, which resets the working directory to root. Exiting the process loses all files. Nothing is written to flash or disk.
- `/proc` generates read-only values when read. The uptime unit is milliseconds.
- `cd` without arguments returns to root. `ls` defaults to the current directory. `write` replaces one file with the remaining nonempty text on that line. The shell trims outer whitespace and accepts up to 95 bytes per line. `rm` removes a file or empty directory and protects active directories and mount points.
- Use ASCII letters, digits, periods, underscores or hyphens for names. Paths resolve lexically before lookup, including repeated separators, `.` and `..`. A parent above root is rejected. There are no links, wildcards, quoting or redirection.

### Integration

The Linux demo includes the VFS by default. The minimal executable never links it. For an optional build without VFS use `cmake -S . -B build/off -DEVENINGOS_VFS=OFF`. When embedding EveningOS, set `EVENINGOS_VFS` to `ON` before `add_subdirectory` and link `eveningos_vfs`. Plain RAM access needs neither a shell instance nor a clock. ProcVolume needs the OSAL uptime provider.

```cpp
#include <eveningos/ram_volume.hpp>
#include <eveningos/vfs_commands.hpp>

bool install_storage(evening::Shell& shell) {
    using namespace evening::vfs;
    static RamVolume<8, 128> files;
    static Vfs fs;
    return fs.mount("data", files) == Error::ok &&
           install(shell, fs) == evening::Registration::ok;
}
```

Call once before dispatch. Keep mounted volumes alive longer than the VFS, and the VFS alive longer than its registered commands. Use one owning task. All reads, lists and writes are synchronous. Output callbacks must consume borrowed views immediately and avoid re-entry. Binary reads and writes, including empty files, are available through the C++ API. See [the portable tests](tests/vfs.hpp).

| Limit | Default |
|---|---|
| Root mounts | 4, each name up to 15 bytes |
| Input and resolved path | 80 bytes each |
| RAM nodes per demo volume | 12 files and directories combined |
| RAM payload per file | 256 bytes, reserved per node |
| Shell slots | 16 including 7 filesystem commands |

The full demo fills the default registry. Use `cmake -S . -B build/custom -DEVENINGOS_COMMAND_CAPACITY=24` for extra commands. All targets linking the core inherit the same capacity. A failed VFS registration rolls back its entire command group.

A new backend implements `Volume::access` with a canonical mount-relative path. The root is an empty view. Implement directory checks, listing, reading, replacement, directory creation and deletion. Backend calls are virtual only at the volume boundary. The portable layer uses fixed storage. No persistent storage driver, open file handles, access control or flash recovery is included.

## Adding a command

The shell only installs `help`. Register the system group explicitly if you want `version`, `uptime`, `reboot` and `exit`. Platform code registers `ps` and `free` independently. The Linux demo adds `service` and `demo`. All these commands use the same public API.

Each command type defines its help entry and behaviour together. This example counts requests and echoes the target that would be calibrated.

```cpp
#include <eveningos/shell.hpp>
using namespace evening;

struct Calibrate {
    static constexpr CommandSpec spec{"calibrate", "Calibrate motor", true};

    static Action execute(int& calls, Console& out, std::string_view target) {
        ++calls;
        out.write(target);
        return Action::keep;
    }
};

Registration install(Shell& shell, int& calls) {
    return shell.add(Command::bind<Calibrate>(calls));
}
```

Call `install(shell, calls)` once and check for `Registration::ok`. Then `shell.execute("calibrate left motor")` passes `"left motor"` to the handler. The mutable context must stay alive at a stable address for the session. Binding produces the same descriptor as a plain function callback. The shell stores no command instance. Existing callbacks remain supported.

For a group, list bound descriptors in a `Command` array and call `shell.add_group` once. See [the VFS commands](modules/vfs/commands.cpp). Add one type and one registration entry per new command. No dispatcher edits are required.

By default each shell holds 16 entries including help. Names are unique, case-sensitive printable ASCII tokens. The final flag accepts an optional argument string. The parser trims spaces and tabs around it and leaves internal spacing intact. Handlers validate their own arguments.

The shell copies descriptors into fixed storage. Keep names, descriptions and any context alive for the session. Input views expire after the callback. Register and dispatch on one owner task without re-entry. See [the standalone consumer](tests/consumer/main.cpp) for a stateful handler with no OSAL dependency. Registration exposes compiled functions. Loading new application code still requires rebuilding.

### Migrating from v0.3

Remove overrides of `Console::diagnostics` and `Console::extension`. Only `write` remains. Register your handlers with `shell.add`. Call `evening::register_system(shell)` once if needed and discard the instance on setup failure. Supply `evening::osal::uptime_ms` when using that group. Link `eveningos_core` for either build. The demo now lives in the Linux executable.

## Services

In the Linux demo, telemetry requires the sensor. Both are simulated. The minimal executable omits this command. Try these lines individually.

```text
service list
service stop sensor
service disable telemetry
service status telemetry
service stop telemetry
service restart sensor
reboot
service list
service enable telemetry
service start telemetry
```

The first stop reports `In use by telemetry`. Disabling telemetry changes only the autostart flag. After reboot the sensor runs alone. Enabling telemetry schedules it for future startup. Start it explicitly to run it now.

| Command | Behaviour |
|---|---|
| `service list` or `service status [name]` | Show health and autostart for all services or a named service |
| `service start NAME` | Start dependencies first, even if disabled. An already healthy instance stays running |
| `service stop NAME` | Stop just that service. Refuse if a running dependent needs it |
| `service restart NAME` | Apply the same stop guard, then start. A failed restart can leave the target stopped |
| `service enable NAME` / `service disable NAME` | Change autostart only. Disabled services can still start manually or as dependencies |
| `service start` / `service stop` / `service restart` | Start enabled services and dependencies, stop all, or stop all and start enabled services |

Flags survive the demo's logical reboot in RAM. Exit clears them. There is no persistent storage yet.

To use this outside the demo, include `<eveningos/service_commands.hpp>` and check that `evening::register_services(shell, registry)` returns `evening::Registration::ok`. Keep the registry alive for the entire session. The optional fourth argument of `add` sets initial autostart. Use `status` for a three-argument visitor (name, state, enabled) or retain the two-argument `inspect` API. Names are case-sensitive printable ASCII without spaces. The full dependency graph must be valid before any launch.

The portable header `include/eveningos/services.hpp` provides `evening::Services<N>`. Supply long-lived names and service instances, up to three direct dependencies each. One task owns the registry. Keep callbacks non-reentrant. Graph errors prevent startup. On failure the manager stops only services newly started by that call in reverse order. A service whose start returns false cleans up its own partial work. Health checks run at start and on inspection. Explicitly stop before destroying services. Recovery after a runtime fault is manual.

## Custom device branding

```sh
make run PRODUCT="Motor Controller" PROMPT="motor>"
make run
```

Exit the first session before the second command. Each Make invocation sets both values. Plain Make restores the defaults for its selected preset when PRODUCT and PROMPT are unset. Run `sh tests/branding.sh` to test this in the Linux build directory. For an independent CMake cache use the following commands.

```sh
cmake -S . -B build/custom -DEVENINGOS_PRODUCT="Workshop Node" -DEVENINGOS_PROMPT="node>"
cmake --build build/custom
./build/custom/eveningos
```

The generated header sets the banner, version text and interactive prompt. Targets and public APIs stay stable.

## Five-minute integration review

1. Run `help`, `version`, `ps`, `free`, and `uptime`. Check the Linux process ID and peak resident memory. They say nothing about MCU heap or task scheduling.
2. Enter `demo stage`, `reboot`, `reboot` on separate lines. Expect A staged for replacement, B on trial, then A restored.
3. Enter `demo stage`, `reboot`, `demo confirm`, `reboot`. B should stay active.
4. Type `exit`. Run `./build/minimal` after `make test`. Check that help omits the demo and that `demo stage` is rejected.
5. For a failure report, include the command sequence, expected result, observed output and `g++ --version`.

## Design boundaries

- The shell uses a synchronous Console and returns actions to its caller. The caller owns reboot semantics. Linux resets the epoch and retains trial state until exit.
- The A/B model has no signature verification, persistent state or actual images. Never wire its confirmation command to a device bootloader.
- The POSIX probe exercises a real task and delay at 100 Hz. Host scheduling, simulated heap, stacks and timing cannot predict MCU performance. The simulator uses heap_4 for task allocation. The shell itself uses fixed storage.
- EveningOS is [Apache-2.0](LICENSE). The bundled FreeRTOS subset retains its [MIT licence](vendor/kernel/LICENSE.md).

## Porting into a FreeRTOS application

In the parent CMake project, after defining your kernel target with public include paths for FreeRTOS.h, FreeRTOSConfig.h and portmacro.h, use the following pattern. Replace firmware and board_kernel with your target names.

```cmake
add_subdirectory(eveningos)
target_link_libraries(eveningos_freertos PUBLIC board_kernel)
target_link_libraries(firmware PRIVATE eveningos_core eveningos_freertos)
```

The parent supplies its kernel, port, task creation, board configuration and console. Subdirectory mode skips Python, Linux and simulator setup. No simulator sources are linked. See tests/consumer for an application-only command and sim/main.cpp for the task example. Use the vendor SDK's component registration if it does not support this CMake layout.

1. Enable INCLUDE_vTaskDelay. Build with a C++17 standard library and the vendor's FreeRTOS headers. Some SDKs need adjusted include paths.
2. In one task after scheduler startup, call evening::osal::reset_epoch(). Keep all time queries in the same task. Poll uptime at least once per tick wrap (about 49.7 days at 1 kHz with 32-bit ticks). For long idle intervals supply a board monotonic clock instead. Delay requests round up to ticks. The partial first tick means actual elapsed wall time can be shorter.
3. Implement evening::Console with synchronous output. Register board-specific diagnostics as commands. Deliver bounded, validated lines without line endings to Shell::execute. Handle Action values externally. Keep the debug shell off production interfaces.
4. Check stack use, tick configuration, serial transport and reset handling on real hardware. No MCU BSP or secure update implementation is included yet.

Keep platform headers in ports, platforms and sim. Add OS abstractions only when a portable service needs them. The OSAL covers time and delay. Tasks and queues remain application-owned.
