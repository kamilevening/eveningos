#pragma once
#include <eveningos/runtime.hpp>
#include <eveningos/system/storage.hpp>
#ifdef EVENINGOS_FLASH
#include "storage.hpp"
#endif

namespace evening {
struct LinuxPlatform final : RuntimeHooks {
#ifdef EVENINGOS_FLASH
    const char* path = nullptr;
    std::optional<FlashImage> image;
#endif
    SystemStorage storage;
    bool prepare() override;
#ifdef EVENINGOS_WITH_SCRIPTING
    void started() override;
#endif
    bool release() override;
};
}
