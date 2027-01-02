#pragma once
#include <eveningos/runtime.hpp>
#include <eveningos/system/storage.hpp>
#include "terminal.hpp"
#ifdef EVENINGOS_FLASH
#include "storage.hpp"
#endif

namespace evening::idf {
struct Settings {
    uart_port_t uart;
    int rx_bytes;
    const char* partition_label;
};

class Platform final : public RuntimeHooks {
public:
    explicit Platform(const Settings& settings);
    void run();

private:
    const Settings settings;
    SerialConsole terminal;
#ifdef EVENINGOS_FLASH
    storage::Partition partition;
    bool mount_flash();
#endif
    SystemStorage storage;
    bool prepare() override;
#ifdef EVENINGOS_WITH_SCRIPTING
    void started() override;
#endif
    bool release() override;
    void reboot() override;
};
}
