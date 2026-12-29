# EveningOS 0.5.3-dev · Linux and FreeRTOS

EveningOS is a modular C++17 operating environment for FreeRTOS. This developer snapshot runs on Linux with an optional FreeRTOS POSIX test. Device ports and secure updates are future work.

## Architecture

[Runtime overview](docs/architecture/architecture.svg) ·
[Shell and service classes](docs/architecture/classes-shell.svg) ·
[Storage classes](docs/architecture/classes-storage.svg) ·
[Design review](docs/architecture/review.svg)

![Linux and FreeRTOS runtime architecture](docs/architecture/architecture.svg)

## Upgrading from 0.5.0

Use a fresh build directory or run `make clean` before building. The previous CMake cache may still limit the shell to 16 slots. The full demo uses 19 of the new default of 24. Without the filesystem the demo needs 10.

| Previous header under `eveningos/` | New header |
|---|---|
| `vfs.hpp` | `vfs/vfs.hpp` or just `vfs/volume.hpp` for backend interfaces |
| `vfs_commands.hpp` | `vfs/commands.hpp` |
| `ram_volume.hpp` | `ram/volume.hpp` |
| `proc_volume.hpp` | `proc/volume.hpp` |
| `services.hpp` | `services/registry.hpp` |
| `service_commands.hpp` | `services/commands.hpp` |

Include paths changed. The public C++ namespaces are unchanged. Custom volumes must handle `Op::touch` and may implement `Volume::rename`. The default rename reports read-only. Rebuild all consumers.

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
| make coverage | Rebuild the simulator suite with GCC and report first-party C++ line coverage |
| make sim | Host and C++ checks plus a scripted task on the FreeRTOS POSIX scheduler |
| make run | Native interactive Linux shell with the in-memory A/B model |
| make clean | Remove local build outputs |

### Coverage and host checks

Run `make coverage` on Linux or WSL with GCC and matching `gcov` supporting
JSON output to stdout (tested with GCC 14). It uses a dedicated
`build/coverage` directory, clears old execution counters and reports
uncovered line numbers. Counts merge lines across executables and template
instantiations. The report covers instrumented lines in core, include, modules,
platforms and ports. It excludes vendor code, tests and simulator scaffolding.
It does not measure branch coverage or code omitted from the build.

The clock tests compile the actual FreeRTOS time adapter with controlled
16-bit and 32-bit tick sources to exercise rollover and long delays without
waiting in real time. The separate scheduler test uses the bundled FreeRTOS
kernel. The Linux console tests require a pseudo-terminal. To run just these
tests after a simulator build, use
`ctest --test-dir build/sim -R 'clock|scheduler|console' --output-on-failure`.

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
echo Recording status
touch first.txt
write first.txt motor enabled
touch first.txt
mv first.txt status.txt
cd ..
mv logs archive
cat archive/status.txt
rm archive/status.txt
rm archive
```

- `/data` uses RAM. Files survive the demo's logical reboot, which resets the working directory to root. Exiting the process discards files on this mount.
- `/flash` uses LittleFS when launched with `--flash IMAGE`.
- `/proc` generates read-only values when read. The uptime unit is milliseconds.
- `cd` without arguments returns to root. `ls` defaults to the current directory. `write` replaces one file with the remaining nonempty text on that line. The shell trims outer whitespace and accepts up to 95 bytes per line. `rm` removes a file or empty directory and protects active directories and mount points.
- Use ASCII letters, digits, periods, underscores or hyphens for names. Paths resolve lexically before lookup, including repeated separators, `.` and `..`. A parent above root is rejected. There are no links, wildcards, quoting or redirection.

### File operations

- `touch FILE` creates an empty file or preserves the existing contents. The RAM backend does not store timestamps.
- `mv SOURCE DEST` accepts either a new path or an existing directory. A trailing slash on the destination requires an existing directory. Moves stay on one volume and refuse overwrites, moving a directory into itself, or moving the working directory or its ancestors. Before renaming a tree the RAM backend checks every resulting path. It reuses the existing slots, including on a full volume.
- `echo [TEXT]` prints text with a newline on any build with system commands. It treats `>` literally. Use `write FILE TEXT` to save text.

### Integration

The Linux demo includes the VFS by default. The minimal executable never links it. For an optional build without VFS use `cmake -S . -B build/off -DEVENINGOS_VFS=OFF`. When embedding EveningOS, set `EVENINGOS_VFS` to `ON` before `add_subdirectory` and link the required filesystem targets below. Plain RAM access needs neither a shell instance nor a clock. ProcVolume needs the OSAL uptime provider.

```cpp
#include <eveningos/ram/volume.hpp>
#include <eveningos/vfs/commands.hpp>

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
| Shell slots | 24 including 9 filesystem commands in the demo |

The full demo leaves five slots available. Use `cmake -S . -B build/custom -DEVENINGOS_COMMAND_CAPACITY=32` for extra commands. All targets linking the core inherit the same capacity. A failed VFS registration rolls back its entire command group.

A new backend implements `Volume::access` with a canonical mount-relative path. The root is an empty view. Implement directory checks, listing, reading, replacement, directory creation and deletion. Backend calls are virtual only at the volume boundary. The portable layer uses fixed storage. The optional LittleFS driver uses the same interface. There is no access control.

## Filesystem modules

The VFS depends only on the Volume contract. Filesystem targets publish their
own include directories under `modules/filesystems/`. Existing RAM and Proc
include spellings still work after linking the corresponding targets.

| Target | CMake switch | Public header |
|---|---|---|
| eveningos_vfs | EVENINGOS_VFS | eveningos/vfs/vfs.hpp |
| eveningos_ramfs | EVENINGOS_RAMFS | eveningos/ram/volume.hpp |
| eveningos_procfs | EVENINGOS_PROCFS | eveningos/proc/volume.hpp |
| eveningos_littlefs | EVENINGOS_LITTLEFS | eveningos/littlefs/volume.hpp |

Each backend links the VFS transitively. RamFS is a header-only template.
The independent `eveningos_storage` interface exposes block devices even in a
build without the VFS. Only the LittleFS module compiles against the vendor C
headers. Its state is constructed in fixed, aligned inline storage with a
compile-time size and alignment check.

To add a backend, implement `Volume` in a new module and register it with
`fs.mount` at platform startup. Consume `storage::BlockDevice` for compatible
erase-before-program devices. Filesystems that require rewritable sectors
may need an additional translation layer. Changing filesystem formats also
requires a data migration plan.

## Persistent files in 0.5.3

Build with `make test`. The Linux demo includes LittleFS by default. Without
arguments it runs entirely in memory. To try persistence, choose a new file
outside the build directory and run the first command once.

```sh
./build/eveningos --format-flash eveningos.img
printf 'write /flash/message hello\nexit\n' | ./build/eveningos --flash eveningos.img
printf 'cat /flash/message\n' | ./build/eveningos --flash eveningos.img
```

The second process prints `hello`. For interactive use, run
`./build/eveningos --flash eveningos.img`. The image holds 64 erase blocks of
4096 bytes (256 KiB total) with 16-byte reads and programming units. A
program operation can clear bits. Erasing restores all bits to one. Only
one process can mount the image. Formatting refuses existing paths. Mount
failures leave the image in place and never trigger formatting. Preserve a
copy of a damaged image before attempting recovery.

### Embedded integration

For RAM-only builds use `-DEVENINGOS_LITTLEFS=OFF -DEVENINGOS_PROCFS=OFF`. When using
`add_subdirectory`, enable both `EVENINGOS_VFS` and `EVENINGOS_LITTLEFS`
before adding the project. Link `eveningos_littlefs` and include
`<eveningos/littlefs/volume.hpp>`. The included LittleFS 2.11.2 sources
require a C compiler and build with `LFS_NO_MALLOC`.

1. Implement [BlockDevice](include/eveningos/storage/block_device.hpp) for
   your storage. Report geometry in bytes and implement synchronous read,
   program, erase and sync. Return `Result::bad_block` for an unusable block
   and `Result::io` for other failures. See the [Linux image](platforms/linux/image.hpp)
   and [simulator device](tests/memory_flash.hpp). LittleFS maps the callbacks internally
   and uses a block cycle count of 100.
2. Provide at least two blocks of at least 256 bytes. Each block must contain
   a whole number of caches. Each cache must contain a whole number of both
   read and programming units.
3. During explicit provisioning only, call `volume.format(device)` on dedicated
   storage. This destroys previous contents. On normal boots call
   `volume.mount(device)`, then `fs.mount("flash", volume)`. Check each result
   for `Error::ok`. Never format automatically on mount failure.
4. Use one owning task. Keep the device alive longer than the volume and
   close all files before destroying the VFS and volume. Check `flush()`
   and `close()` for delayed write errors. The hardware port must implement
   durable sync. This release includes no MCU flash driver.

The volume reserves two device caches, a cache for each open slot, one
for path-based operations, 16 bytes of lookahead and fixed metadata.
`EVENINGOS_LFS_CACHE_BYTES` defaults to 256 and accepts powers of two from
16 through 4096. For a small target try `-DEVENINGOS_OPEN_FILES=1
-DEVENINGOS_LFS_CACHE_BYTES=32` if the device geometry permits. Measure
stack headroom and storage latency on the target.

### Storage regression tests

After `make test`, run the flash checks alone with
`ctest --test-dir build -R 'littlefs|flash|block_device' --output-on-failure`.
The host suite checks image locking, invalid geometry, failed device reads
and syncs, full storage, directory rename limits and persistence across
process restarts.

The host suite runs the same 512 deterministic file operations on RAM and
LittleFS. It checks reads, writes, append, seek, flush and reopen against a
byte string. LittleFS also gets a final remount check. A separate test mounts
a snapshot taken immediately after flush while the writer is still open.

For a multi-block file replacement, `littlefs_power_loss` mounts independent
snapshots after each erase, halfway through each program and after each
program. The recovered file must match either complete version and an
unrelated file must survive. Run `ctest --test-dir build -V -R littlefs_power_loss`
to see counts for your cache configuration. This simulates one pattern of
partial programming. It cannot validate physical flash timing or voltage loss.

The service tests cover rollback with a shared dependency. The trial tests
check all three operations in each of six A/B states. These host-only tests
do not increase firmware storage requirements.

## File handles in 0.5.2

Link `eveningos_vfs` and include `<eveningos/vfs/vfs.hpp>`. RAM and LittleFS volumes support binary streaming. The generated files under `/proc` still use the callback API and return `Error::unsupported` from open.

```cpp
evening::vfs::Error append_record(evening::vfs::Vfs& fs, evening::vfs::View record) {
    using namespace evening::vfs;
    auto f = fs.open("/data/log", Mode::append);
    if (!f) return f.open_error();
    auto result = f.write(record);
    if (result.error != Error::ok) return result.error;
    if (result.count != record.size()) return Error::io;
    return f.close();
}
```

| Mode | On open | Allowed operations |
|---|---|---|
| `read` (default) | Existing file, start | Read |
| `update` | Existing file, start | Read and overwrite |
| `truncate` | Create or empty | Write |
| `append` | Create or keep | Write at end even after seeking |

`seek(offset)` accepts absolute offsets from zero through `size()`. Check the error and byte count on every transfer. A successful read can return data and set `eof` together. `tell()` advances by the transferred count. RAM writes exceeding capacity fail without changing the data.

Each VFS has four fixed slots by default. Set `-DEVENINGOS_OPEN_FILES=1` for a smaller build. Exhaustion returns `Error::handles` before opening or truncating a file. A live handle blocks a second open, path-based mutations of that file and moves or removal of its ancestors. A callback read through `Vfs::read` (including shell `cat`) returns `Error::busy` while an update, truncate or append handle owns the same canonical path. This includes the interval after `flush()` and before `close()`. Callback reads alongside a read-only handle remain valid.

Declare volumes before the VFS so they are destroyed last. A successful mount
claims the volume object until VFS destruction, even when no files are open.
A duplicate in the same VFS returns `Error::exists`. Another VFS cannot mount
the object and returns `Error::busy` for an otherwise available slot.
An unsuccessful mount does not claim the volume. VFS teardown releases this
claim without formatting, resetting or unmounting the backend device.

Volumes are now non-copyable. Rebuild consumers and keep each volume at a
stable address. Debug assertions catch a volume destroyed before its VFS or
a VFS destroyed with outstanding handles. Release builds still require this
lifetime order. Use one owning task and one backend object per physical
device. The claim does not detect distinct objects sharing storage or provide
thread synchronisation.

A move transfers ownership. Keep the VFS and volume alive until all handles close. Destruction closes automatically. Call `flush()` to synchronise and `close()` explicitly to observe final errors. Close releases the slot even on failure. See [stream tests](tests/streams.hpp) and [backend hooks](include/eveningos/vfs/volume.hpp).

## Adding a command

The shell only installs `help`. Register the system group explicitly if you want `version`, `uptime`, `echo`, `reboot` and `exit`. Platform code registers `ps` and `free` independently. The Linux demo adds `service` and `demo`. All these commands use the same public API.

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

Stateless commands use `Command::bind<T>()` and define `static Action execute(Console&, std::string_view)`. See `Echo` in [the system commands](core/system.cpp). The same descriptor supports both signatures.

For a group, list bound descriptors in a `Command` array and call `shell.add_group` once. See [the VFS commands](modules/vfs/commands.cpp). Add one type and one registration entry per new command. No dispatcher edits are required.

By default each shell holds 24 entries including help. Names are unique, case-sensitive printable ASCII tokens. The final flag accepts an optional argument string. The parser trims spaces and tabs around it and leaves internal spacing intact. Handlers validate their own arguments.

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

Flags survive the demo's logical reboot in RAM. Exit clears them. The demo does not save service settings to the flash volume.

To use this outside the demo, include `<eveningos/services/commands.hpp>` and check that `evening::register_services(shell, registry)` returns `evening::Registration::ok`. Keep the registry alive for the entire session. The optional fourth argument of `add` sets initial autostart. Use `status` for a three-argument visitor (name, state, enabled) or retain the two-argument `inspect` API. Names are case-sensitive printable ASCII without spaces. The full dependency graph must be valid before any launch.

The portable header `include/eveningos/services/registry.hpp` provides `evening::Services<N>`. Supply long-lived names and service instances, up to three direct dependencies each. One task owns the registry. Keep callbacks non-reentrant. Graph errors prevent startup. On failure the manager stops only services newly started by that call in reverse order. A service whose start returns false cleans up its own partial work. Health checks run at start and on inspection. Explicitly stop before destroying services. Recovery after a runtime fault is manual.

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
- EveningOS is [Apache-2.0](LICENSE). LittleFS retains its [BSD licence](vendor/littlefs/LICENSE.md). The bundled FreeRTOS subset retains its [MIT licence](vendor/kernel/LICENSE.md).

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
