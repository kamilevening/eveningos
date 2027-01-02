#pragma once
#include <eveningos/storage/block_device.hpp>
#include "esp_partition.h"

namespace evening::storage {
// Only the named data partition is exposed. All driver offsets are relative
// to its start, never absolute addresses in the MCU flash.
class Partition final : public BlockDevice {
    const esp_partition_t* part = nullptr;
    static constexpr Size unit = 16;
    bool valid(Size block, Size offset, Size bytes) const;

public:
    bool attach(const char* label);
    Geometry geometry() const override;
    Result read(Size block, Size offset, void* dst, Size bytes) override;
    Result program(Size block, Size offset, const void* src, Size bytes) override;
    Result erase(Size block) override;

    // ESP-IDF partition writes and erases complete synchronously.
    Result sync() override;
    bool erased() const;
};
}
