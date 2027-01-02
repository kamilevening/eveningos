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
    bool release() override;
};
}
