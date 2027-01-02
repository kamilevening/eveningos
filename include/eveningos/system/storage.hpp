#pragma once
#ifdef EVENINGOS_WITH_VFS
#include <eveningos/vfs/layout.hpp>
#include <optional>
#ifdef EVENINGOS_RAMFS
#include <eveningos/ram/volume.hpp>
#endif
#ifdef EVENINGOS_PROCFS
#include <eveningos/proc/volume.hpp>
#endif
#ifdef EVENINGOS_FLASH
#include <eveningos/littlefs/volume.hpp>
#endif
#ifdef EVENINGOS_WITH_CONFIG
#include <eveningos/config.hpp>
#endif
#endif

namespace evening {
// Platform devices outlive this object. Each boot creates fresh mounts while
// RAM contents survive a logical reboot. No console dependency is required.
struct SystemStorage {
#ifdef EVENINGOS_WITH_VFS
#ifdef EVENINGOS_RAMFS
    vfs::RamVolume<12, 256, true> data;
#endif
#ifdef EVENINGOS_PROCFS
    vfs::ProcVolume proc;
#endif
#ifdef EVENINGOS_FLASH
    std::optional<vfs::LittleVolume> disk;
#endif
    vfs::Layout layout;
    std::optional<vfs::Vfs> fs;
#ifdef EVENINGOS_WITH_CONFIG
    config::Settings settings;
#endif
#endif

    bool prepare([[maybe_unused]] void (*warn)(const char*)) {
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

    bool busy() const {
#ifdef EVENINGOS_WITH_VFS
        return fs && fs->has_open_files();
#else
        return false;
#endif
    }

    bool release() {
        if (busy()) return false;
#ifdef EVENINGOS_WITH_VFS
        fs.reset();
#ifdef EVENINGOS_FLASH
        disk.reset();
#endif
#endif
        return true;
    }
};
}
