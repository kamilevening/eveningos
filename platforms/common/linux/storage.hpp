#pragma once
#include <eveningos/storage/block_device.hpp>

// Linux NOR simulation. No filesystem-specific types or formatting policy.
class FlashImage final : public evening::storage::BlockDevice {
    using Size = evening::storage::Size;
    using Result = evening::storage::Result;
    static constexpr Size block_bytes = 4096, blocks = 64, unit = 16;
    int fd = -1;
    static bool valid(Size b, Size off, Size n);
    bool open_image(const char* path, bool create);
public:
    FlashImage() = default;
    FlashImage(const FlashImage&) = delete;
    FlashImage& operator=(const FlashImage&) = delete;
    ~FlashImage();
    bool create(const char* path);
    bool attach(const char* path);
    evening::storage::Geometry geometry() const override;
    Result read(Size b, Size off, void* dst, Size n) override;
    Result program(Size b, Size off, const void* src, Size n) override;
    Result erase(Size b) override;
    Result sync() override;
};
