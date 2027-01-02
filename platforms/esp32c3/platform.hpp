#pragma once
#include <eveningos/runtime.hpp>
#include <eveningos/system/storage.hpp>
#include <esp-idf/terminal.hpp>
#include "esp_system.h"
#include <cstdio>
#ifdef EVENINGOS_FLASH
#include <esp-idf/storage.hpp>
#endif

namespace evening {
struct Board final : RuntimeHooks {
    // Keep the static board buffers in zero-filled BSS on ESP GCC. Defaulting
    // this constructor puts the entire object in the firmware data image.
    Board() noexcept {}

    idf::SerialConsole terminal{UART_NUM_0};
#ifdef EVENINGOS_FLASH
    storage::Partition partition;
#endif
    SystemStorage storage;

    bool prepare() override {
        // ESP-IDF already configured the console pins and baud rate.
        if (!terminal.start(256)) return false;
#ifdef EVENINGOS_FLASH
        if (!mount_flash()) {
            std::puts("EveningOS: cannot mount /flash");
            return false;
        }
#endif
        return storage.prepare([](const char* message) { std::puts(message); });
    }

    bool release() override {
        return storage.release() && terminal.stop();
    }

    void reboot() override { esp_restart(); }

private:
#ifdef EVENINGOS_FLASH
    bool mount_flash() {
        if (!partition.attach("evening")) return false;
        auto& volume = storage.disk.emplace();
        // A failed mount alone is never permission to destroy existing data.
        if (volume.mount(partition) != vfs::Error::ok) {
            if (!partition.erased() || volume.format(partition) != vfs::Error::ok ||
                volume.mount(partition) != vfs::Error::ok) return false;
        }
        return true;
    }
#endif
};
}
