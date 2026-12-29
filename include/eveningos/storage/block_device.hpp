#pragma once
#include <cstdint>

namespace evening::storage {
using Size = std::uint32_t;
struct Geometry {
    Size block_size, block_count, read_size, program_size;
};

enum class Result { ok, io, bad_block };

// Synchronous erase-before-program storage. Offsets and lengths are bytes
// within one block, aligned to the respective read or program unit.
// The caller owns the device and keeps it alive until the volume is gone.
struct BlockDevice {
    virtual Geometry geometry() const = 0;
    virtual Result read(Size block, Size offset, void* dst, Size bytes) = 0;
    virtual Result program(Size block, Size offset, const void* src, Size bytes) = 0;
    virtual Result erase(Size block) = 0;
    virtual Result sync() = 0;
protected:
    ~BlockDevice() = default;
};
}
