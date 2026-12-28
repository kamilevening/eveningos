# EveningOS 0.3.0-dev · Linux and FreeRTOS

**Built after hours. Designed to run around the clock.**

EveningOS is a modular C++17 operating environment for FreeRTOS. This developer snapshot runs on Linux with an optional FreeRTOS POSIX test. Device ports and secure updates are future work.

## What's new in v0.3

Use a fresh build directory. The repo folder, executable and public include prefix are `eveningos`. CMake targets use `eveningos_`, configuration uses `EVENINGOS_` and the C++ namespace is `evening`. This is a source-breaking rename. The consumer in tests/consumer shows the new names.

In the native shell run `service list`, `service stop`, `service start` or `service restart`. These commands control two simulated services as a group. Sensor starts before telemetry and stops last. No hardware or networking is involved.

The portable header `include/eveningos/services.hpp` provides `evening::Services<N>`. Supply long-lived names and service instances, up to three direct dependencies each. One task owns the registry. Keep callbacks non-reentrant. Graph errors prevent startup. On failure the manager stops previously started services in reverse order. A service whose start returns false cleans up its own partial work. Health checks run at start and on inspection. Explicitly stop before destroying services. Recovery after a runtime fault is manual.

## Custom device branding

```sh
cmake -S . -B build/custom -DEVENINGOS_PRODUCT="Workshop Node" -DEVENINGOS_PROMPT="node>"
cmake --build build/custom
./build/custom/eveningos
```

The generated header sets the banner, version text and interactive prompt. Targets and public APIs stay stable.

## WSL quick start

Use Ubuntu 22.04 or newer on x86-64 WSL2. Extract into a fresh directory under your Linux home.
Requires CMake 3.21+, GCC with C++17 integer to_chars, Make and Python 3.
All kernel sources required for the test are included.

```sh
sudo apt update
sudo apt install build-essential cmake python3
make test
make sim
./build/sim/rtos_probe
make run
```

Open the extracted eveningos directory with `code .` from WSL. Ctrl+Shift+B builds and tests the host.
Use Terminal → Run Task for the simulator or interactive host.

| Command | What runs |
|---|---|
| make test | Eight Linux shell checks and an independent CMake consumer with a fake clock |
| make sim | Same host checks plus a scripted task on the FreeRTOS POSIX scheduler |
| make run | Native interactive Linux shell with the in-memory A/B model |
| make clean | Remove local build outputs |

Equivalent preset commands are `cmake --preset sim`, `cmake --build --preset sim`, and `ctest --preset sim`. Substitute linux for sim to skip the kernel. The external consumer is a separate build via `make consumer`.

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
- The upstream kernel subset is for local testing only. The release licence for our own code remains undecided.

## Porting into a FreeRTOS application

In the parent CMake project, after defining your kernel target with public include paths for FreeRTOS.h, FreeRTOSConfig.h and portmacro.h, use the following pattern. Replace firmware and board_kernel with your target names.

```cmake
add_subdirectory(eveningos)
target_link_libraries(eveningos_freertos PUBLIC board_kernel)
target_link_libraries(firmware PRIVATE eveningos_core eveningos_freertos)
```

The parent supplies its kernel, port, task creation, board configuration and console. Subdirectory mode skips Python, Linux and simulator setup. No simulator sources are linked. See tests/consumer for a minimal alternate clock provider and sim/main.cpp for the task example. Use the vendor SDK's component registration if it does not support this CMake layout.

1. Enable INCLUDE_vTaskDelay. Build with a C++17 standard library and the vendor's FreeRTOS headers. Some SDKs need adjusted include paths.
2. In one task after scheduler startup, call evening::osal::reset_epoch(). Keep all time queries in the same task. Poll uptime at least once per tick wrap (about 49.7 days at 1 kHz with 32-bit ticks). For long idle intervals supply a board monotonic clock instead. Delay requests round up to ticks. The partial first tick means actual elapsed wall time can be shorter.
3. Implement evening::Console with synchronous output and board-specific diagnostics. Deliver bounded, validated lines without line endings to Shell::execute. Handle Action values externally. Keep the debug shell off production interfaces.
4. Check stack use, tick configuration, serial transport and reset handling on real hardware. No MCU BSP or secure update implementation is included yet.

Keep platform headers in ports, platforms and sim. Add OS abstractions only when a portable service needs them. The OSAL covers time and delay. Tasks and queues remain application-owned.
