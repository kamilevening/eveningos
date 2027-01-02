#pragma once
#include <eveningos/runtime.hpp>
#include <eveningos/system/storage.hpp>
#ifdef EVENINGOS_FLASH
#include <linux/storage.hpp>
#endif

namespace evening {
struct Host final : RuntimeHooks {
#ifdef EVENINGOS_FLASH
    const char* path = nullptr;
    std::optional<FlashImage> image;
#endif
    SystemStorage storage;
    bool prepare() override;
    bool release() override;
};
}
