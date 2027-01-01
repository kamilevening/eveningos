#pragma once
#include <eveningos/runtime.hpp>
#ifdef EVENINGOS_WITH_CONFIG
#include <eveningos/config.hpp>
#include <cstdio>
#endif
#ifdef EVENINGOS_WITH_VFS
#include <eveningos/vfs/vfs.hpp>
#include <optional>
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
    vfs::RamVolume<> data;
#endif
#ifdef EVENINGOS_PROCFS
    vfs::ProcVolume proc;
#endif
#ifdef EVENINGOS_FLASH
    const char* path = nullptr;
    std::optional<FlashImage> image;
    std::optional<vfs::LittleVolume> disk;
#endif
    std::optional<vfs::Vfs> fs;
#ifdef EVENINGOS_WITH_CONFIG
    config::Settings settings;
#endif

    bool prepare() override {
        fs.emplace();
#ifdef EVENINGOS_FLASH
        if (path) {
            if (!image && !image.emplace().attach(path)) {
                image.reset();
                return false;
            }
            if (disk.emplace().mount(*image) != vfs::Error::ok ||
                fs->mount("flash", *disk) != vfs::Error::ok) return false;
        }
#endif
#ifdef EVENINGOS_RAMFS
        if (fs->mount("data", data) != vfs::Error::ok) return false;
#endif
#ifdef EVENINGOS_PROCFS
        if (fs->mount("proc", proc) != vfs::Error::ok) return false;
#endif
#ifdef EVENINGOS_WITH_CONFIG
        if (config::load(*fs, settings) != vfs::Error::ok)
            std::fputs("Ignoring /flash/eveningos.conf, using defaults\n", stderr);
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
