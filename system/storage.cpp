#include <eveningos/system/storage.hpp>

namespace evening {

bool SystemStorage::prepare([[maybe_unused]] void (*warn)(const char*)) {
#ifdef EVENINGOS_WITH_VFS
    vfs::Volume *ram = nullptr, *persistent = nullptr, *system = nullptr;
#ifdef EVENINGOS_RAMFS
    ram = &data;
#endif
#ifdef EVENINGOS_FLASH
    if (disk) persistent = &*disk;
#endif
#ifdef EVENINGOS_PROCFS
    system = &proc;
#endif
    if (layout.install(fs.emplace(), ram, persistent, system) != vfs::Error::ok) return false;
#ifdef EVENINGOS_WITH_CONFIG
    if (config::load(*fs, settings) != vfs::Error::ok && warn)
        warn("Ignoring invalid boot configuration, using defaults");
#endif
#endif
    return true;
}

bool SystemStorage::busy() const {
#ifdef EVENINGOS_WITH_VFS
    return fs && fs->has_open_files();
#else
    return false;
#endif
}

bool SystemStorage::release() {
    if (busy()) return false;
#ifdef EVENINGOS_WITH_VFS
    fs.reset();
#ifdef EVENINGOS_FLASH
    disk.reset();
#endif
#endif
    return true;
}
}
