#include "platform.hpp"
#ifdef EVENINGOS_WITH_SCRIPTING
#include "terminal.hpp"
#include <eveningos/system/startup.hpp>
#endif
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
    return storage.prepare();
}

#ifdef EVENINGOS_WITH_SCRIPTING
void LinuxPlatform::started() {
    LinuxPort terminal;
    startup(*storage.fs, terminal);
}
#endif

bool LinuxPlatform::release() {
#ifdef EVENINGOS_FLASH
    if (storage.busy()) return false;
    if (storage.disk && image->sync() != storage::Result::ok) return false;
#endif
    return storage.release();
}
}
