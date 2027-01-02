#include "platform.hpp"
#include <cstdio>

namespace evening {

bool LinuxPlatform::prepare() {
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

bool LinuxPlatform::release() {
#ifdef EVENINGOS_FLASH
    if (storage.busy()) return false;
    if (storage.disk && image->sync() != storage::Result::ok) return false;
#endif
    return storage.release();
}
}
