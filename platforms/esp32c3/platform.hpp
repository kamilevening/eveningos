#pragma once
#include <eveningos/runtime.hpp>
#include <eveningos/system/storage.hpp>
#include <esp-idf/terminal.hpp>
#ifdef EVENINGOS_FLASH
#include <esp-idf/storage.hpp>
#endif

namespace evening {
struct Board final : RuntimeHooks {
    // Keep the static board buffers in zero-filled BSS on ESP GCC. Defaulting
    // this constructor puts the entire object in the firmware data image.
    Board() noexcept;
    idf::SerialConsole terminal{UART_NUM_0};
#ifdef EVENINGOS_FLASH
    storage::Partition partition;
#endif
    SystemStorage storage;
    bool prepare() override;
    bool release() override;
    void reboot() override;

#ifdef EVENINGOS_FLASH
private:
    bool mount_flash();
#endif
};
}
