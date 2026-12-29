#pragma once
#include <eveningos/littlefs/volume.hpp>
#include <cstring>

namespace validation {
class MemoryFlash final : public evening::storage::BlockDevice {
    using Size = evening::storage::Size;
    using Result = evening::storage::Result;
    static constexpr Size block = 4096;
    unsigned char cells[16][block];
public:
    MemoryFlash() { std::memset(cells, 0xff, sizeof cells); }
    evening::storage::Geometry geometry() const override { return {block, 16, 16, 16}; }
    Result read(Size b, Size off, void* dst, Size n) override {
        if (b >= 16 || off > block || n > block-off) return Result::io;
        std::memcpy(dst, cells[b]+off, n);
        return Result::ok;
    }
    Result program(Size b, Size off, const void* src, Size n) override {
        if (b >= 16 || off > block || n > block-off) return Result::io;
        auto bytes = static_cast<const unsigned char*>(src);
        for (Size i = 0; i < n; ++i) cells[b][off+i] &= bytes[i];
        return Result::ok;
    }
    Result erase(Size b) override {
        if (b >= 16) return Result::io;
        std::memset(cells[b], 0xff, block);
        return Result::ok;
    }
    Result sync() override { return Result::ok; }
};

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
