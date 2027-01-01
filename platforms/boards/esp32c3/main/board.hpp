#pragma once
#include <eveningos/runtime.hpp>
#ifdef EVENINGOS_WITH_CONFIG
#include <eveningos/config.hpp>
#endif
#include "driver/uart.h"
#include "esp_system.h"
#ifdef EVENINGOS_WITH_VFS
#include <eveningos/ram/volume.hpp>
#include <optional>
#include <eveningos/vfs/layout.hpp>
#endif

#ifdef EVENINGOS_FLASH
#include "partition.hpp"
#include <eveningos/littlefs/volume.hpp>
#include <cstdio>
#endif

namespace evening {
struct Board final : RuntimeHooks {
    // Keep the static board buffers in zero-filled BSS on ESP GCC. Defaulting
    // this constructor puts the entire object in the firmware data image.
    Board() noexcept {}

    static constexpr auto uart = UART_NUM_0;
#ifdef EVENINGOS_WITH_VFS
    vfs::RamVolume<12, 256, true> data;
#ifdef EVENINGOS_FLASH
    storage::Partition partition;
    std::optional<vfs::LittleVolume> disk;
#endif
    vfs::Layout layout;
    std::optional<vfs::Vfs> fs;
#ifdef EVENINGOS_WITH_CONFIG
    config::Settings settings;
#endif
#endif

    bool prepare() override {
        // ESP-IDF already configured the console pins and baud rate.
        if (uart_driver_install(uart, 256, 0, 0, nullptr, 0) != ESP_OK) return false;
        installed = true;
#ifdef EVENINGOS_WITH_VFS
        vfs::Volume* persistent = nullptr;
#ifdef EVENINGOS_FLASH
        if (!mount_flash()) {
            std::puts("EveningOS: cannot mount /flash");
            return false;
        }
        persistent = &*disk;
#endif
        if (layout.install(fs.emplace(), &data, persistent) != vfs::Error::ok) return false;
#endif
#ifdef EVENINGOS_WITH_CONFIG
        if (config::load(*fs, settings) != vfs::Error::ok)
            std::puts("Ignoring invalid boot configuration, using defaults");
#endif
        return true;
    }

    bool release() override {
#ifdef EVENINGOS_WITH_VFS
        if (fs && fs->has_open_files()) return false;
        fs.reset();
#ifdef EVENINGOS_FLASH
        disk.reset();
#endif
#endif
        if (installed && uart_driver_delete(uart) != ESP_OK) return false;
        installed = false;
        return true;
    }

    void reboot() override { esp_restart(); }

private:
    bool installed = false;
#ifdef EVENINGOS_FLASH
    bool mount_flash() {
        if (!partition.attach()) return false;
        auto& volume = disk.emplace();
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
