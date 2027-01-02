#include "platform.hpp"
#include "esp_system.h"
#include <cstdio>

namespace evening {

Board::Board() noexcept {}

bool Board::prepare() {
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

bool Board::release() {
    return storage.release() && terminal.stop();
}

void Board::reboot() {
    esp_restart();
}

#ifdef EVENINGOS_FLASH
bool Board::mount_flash() {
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
}
