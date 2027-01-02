#pragma once
#include <eveningos/runtime.hpp>
#include <eveningos/system/storage.hpp>
#include <cstdio>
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

    bool prepare() override {
#ifdef EVENINGOS_FLASH
        if (path) {
            if (!image && !image.emplace().attach(path)) {
                image.reset();
                return false;
            }
            if (storage.disk.emplace().mount(*image) != vfs::Error::ok) return false;
        }
#endif
        return storage.prepare([](const char* message) { std::fprintf(stderr, "%s\n", message); });
    }

    bool release() override {
#ifdef EVENINGOS_FLASH
        if (storage.busy()) return false;
        if (storage.disk && image->sync() != storage::Result::ok) return false;
#endif
        return storage.release();
    }
};
}
