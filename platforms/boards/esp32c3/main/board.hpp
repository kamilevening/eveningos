#pragma once
#include <eveningos/runtime.hpp>
#include "driver/uart.h"
#include "esp_system.h"
#ifdef EVENINGOS_WITH_VFS
#include <eveningos/ram/volume.hpp>
#include <optional>
#endif

namespace evening {
struct Board final : RuntimeHooks {
    static constexpr auto uart = UART_NUM_0;
#ifdef EVENINGOS_WITH_VFS
    vfs::RamVolume<> data;
    std::optional<vfs::Vfs> fs;
#endif

    bool prepare() override {
        // ESP-IDF already configured the console pins and baud rate.
        if (uart_driver_install(uart, 256, 0, 0, nullptr, 0) != ESP_OK) return false;
        installed = true;
#ifdef EVENINGOS_WITH_VFS
        if (fs.emplace().mount("data", data) != vfs::Error::ok) return false;
#endif
        return true;
    }

    bool release() override {
#ifdef EVENINGOS_WITH_VFS
        if (fs && fs->has_open_files()) return false;
        fs.reset();
#endif
        if (installed && uart_driver_delete(uart) != ESP_OK) return false;
        installed = false;
        return true;
    }

    void reboot() override { esp_restart(); }

private:
    bool installed = false;
};
}
