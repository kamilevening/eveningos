#pragma once
#include <eveningos/littlefs/volume.hpp>
#include "../tests/memory_flash.hpp"

namespace validation {
inline int check_flash() {
    using namespace evening::vfs;
    static MemoryFlash device;
    {
        LittleVolume volume;
        Vfs fs;
        if (volume.mount(device) == Error::ok ||
            volume.format(device) != Error::ok || volume.mount(device) != Error::ok ||
            volume.format(device) != Error::busy || fs.mount("flash", volume) != Error::ok ||
            fs.write("/flash/boot", "saved") != Error::ok) return 60;
    }
    LittleVolume volume;
    Vfs fs;
    if (volume.mount(device) != Error::ok || fs.mount("flash", volume) != Error::ok) return 61;
    auto file = fs.open("/flash/boot");
    char buf[5]{};
    auto part = file.read(buf, sizeof buf);
    return part.eof && part.count == 5 && View(buf,5) == "saved" ? 0 : 62;
}
}
