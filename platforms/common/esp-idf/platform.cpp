#include "platform.hpp"
#ifdef EVENINGOS_WITH_SCRIPTING
#include "terminal.hpp"
#include <eveningos/system/startup.hpp>
#endif
#include <eveningos/system/console.hpp>
#include "esp_system.h"
#include <cstdio>
#ifdef EVENINGOS_RESOURCE_PROBE
#include "esp_heap_caps.h"
#include "freertos/task.h"
#endif

namespace evening::idf {

Platform::Platform(const Settings& config) : settings(config), terminal(config.uart) {}

bool Platform::prepare() {
    // ESP-IDF already configured the console pins and baud rate.
    if (!terminal.start(settings.rx_bytes)) return false;
#ifdef EVENINGOS_FLASH
    if (!mount_flash()) {
        std::puts("EveningOS: cannot mount LittleFS");
        return false;
    }
#endif
    return storage.prepare();
}

#ifdef EVENINGOS_WITH_SCRIPTING
void Platform::started() {
    startup(*storage.fs, terminal);
}
#endif

bool Platform::release() {
    return storage.release() && terminal.stop();
}

void Platform::reboot() {
    esp_restart();
}

#ifdef EVENINGOS_FLASH
bool Platform::mount_flash() {
    if (!partition.attach(settings.partition_label)) return false;
    auto& volume = storage.disk.emplace();
    // A failed mount alone is never permission to destroy existing data.
    if (volume.mount(partition) != vfs::Error::ok) {
        if (!partition.erased() || volume.format(partition) != vfs::Error::ok ||
            volume.mount(partition) != vfs::Error::ok) return false;
    }
    return true;
}
#endif

void Platform::run() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    Runtime runtime(this);
    if (!runtime.boot()) {
        std::puts("\036EveningOS: boot failed");
        return;
    }
    static SystemConsole console([](const char* message) { std::puts(message); });
    while (runtime.state() == SystemState::running) {
        // Session bindings expire before the runtime releases the mounts.
        const auto end = console.run(terminal, storage, InputMode::raw);
        if (end == Session::setup_error) terminal.write("Command registration failed\n");
        if (end == Session::input_error) terminal.write("UART read failed\n");
#ifdef EVENINGOS_RESOURCE_PROBE
        // Capture before printing. printf itself can raise the stack high-water mark.
        const auto stack = uxTaskGetStackHighWaterMark(nullptr);
        const auto heap = heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
        std::printf("EveningOS resources stack_free=%u heap_free=%u\n",
                    unsigned(stack), unsigned(heap));
#endif
        const auto request = end == Session::reboot ? SystemRequest::reboot : SystemRequest::shutdown;
        if (!runtime.request(request) || !runtime.process()) {
            std::puts("\036EveningOS: transition failed");
            return;
        }
    }
    // Record separator distinguishes shutdown from printable shell output.
    std::puts("\036EveningOS: stopped");
}
}
