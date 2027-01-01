#pragma once
#include <eveningos/runtime.hpp>
#ifdef EVENINGOS_WITH_CONFIG
#include <eveningos/config.hpp>
#include <cstdio>
#endif
#ifdef EVENINGOS_WITH_VFS
#include <eveningos/vfs/vfs.hpp>
#include <optional>
#include <eveningos/vfs/layout.hpp>
#endif
#ifdef EVENINGOS_RAMFS
#include <eveningos/ram/volume.hpp>
#endif
#ifdef EVENINGOS_PROCFS
#include <eveningos/proc/volume.hpp>
#endif
#ifdef EVENINGOS_FLASH
#include "image.hpp"
#include <eveningos/littlefs/volume.hpp>
#endif

namespace evening {
struct Host final : RuntimeHooks {
#ifdef EVENINGOS_WITH_VFS
    // Backing storage and the image lock survive logical reboots. Each boot
    // gets fresh mounts and a fresh working directory.
#ifdef EVENINGOS_RAMFS
    vfs::RamVolume<12, 256, true> data;
#endif
#ifdef EVENINGOS_PROCFS
    vfs::ProcVolume proc;
#endif
#ifdef EVENINGOS_FLASH
    const char* path = nullptr;
    std::optional<FlashImage> image;
    std::optional<vfs::LittleVolume> disk;
#endif
    vfs::Layout layout;
    std::optional<vfs::Vfs> fs;
#ifdef EVENINGOS_WITH_CONFIG
    config::Settings settings;
#endif

    bool prepare() override {
        vfs::Volume *ram = nullptr, *persistent = nullptr, *system = nullptr;
#ifdef EVENINGOS_FLASH
        if (path) {
            if (!image && !image.emplace().attach(path)) {
                image.reset();
                return false;
            }
            if (disk.emplace().mount(*image) != vfs::Error::ok) return false;
            persistent = &*disk;
        }
#endif
#ifdef EVENINGOS_RAMFS
        ram = &data;
#endif
#ifdef EVENINGOS_PROCFS
        system = &proc;
#endif
        if (layout.install(fs.emplace(), ram, persistent, system) != vfs::Error::ok) return false;
#ifdef EVENINGOS_WITH_CONFIG
        if (config::load(*fs, settings) != vfs::Error::ok)
            std::fputs("Ignoring invalid boot configuration, using defaults\n", stderr);
#endif
        return true;
    }

    bool release() override {
        if (fs && fs->has_open_files()) return false;
#ifdef EVENINGOS_FLASH
        if (disk && image->sync() != storage::Result::ok) return false;
#endif
        fs.reset();
#ifdef EVENINGOS_FLASH
        disk.reset();
#endif
        return true;
    }
#endif
};
}
