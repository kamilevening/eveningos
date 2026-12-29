#pragma once
#include <eveningos/storage/block_device.hpp>
#include <cstring>

namespace validation {
class MemoryFlash : public evening::storage::BlockDevice {
protected:
    using Size = evening::storage::Size;
    using Result = evening::storage::Result;
private:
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

}
