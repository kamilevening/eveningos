#pragma once
#include <eveningos/storage/block_device.hpp>
#include <cstring>
#include <utility>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

// Linux NOR simulation. No filesystem-specific types or formatting policy.
class FlashImage final : public evening::storage::BlockDevice {
    using Size = evening::storage::Size;
    using Result = evening::storage::Result;
    static constexpr Size block_bytes = 4096, blocks = 64, unit = 16;
    int fd = -1;

    static bool valid(Size b, Size off, Size n) {
        return b < blocks && off <= block_bytes && n <= block_bytes-off &&
               off % unit == 0 && n % unit == 0;
    }
    bool open_image(const char* path, bool create) {
        if (fd >= 0) return false;
        // The temporary owns the descriptor and lock until validation and
        // initialisation succeed. Every failure leaves this object reusable.
        FlashImage pending;
        const int flags = O_RDWR | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK;
        pending.fd = open(path, flags | (create ? O_CREAT | O_EXCL : 0), 0600);
        struct stat st{};
        if (pending.fd < 0 || fstat(pending.fd, &st) < 0 || !S_ISREG(st.st_mode) || st.st_nlink != 1 ||
            flock(pending.fd, LOCK_EX | LOCK_NB) < 0) return false;
        if (create) {
            for (Size i = 0; i < blocks; ++i)
                if (pending.erase(i) != Result::ok) return false;
        } else if (st.st_size != block_bytes * blocks) return false;
        fd = std::exchange(pending.fd, -1);
        return true;
    }
public:
    FlashImage() = default;
    FlashImage(const FlashImage&) = delete;
    FlashImage& operator=(const FlashImage&) = delete;
    ~FlashImage() { if (fd >= 0) close(fd); }
    bool create(const char* path) { return open_image(path, true); }
    bool attach(const char* path) { return open_image(path, false); }
    evening::storage::Geometry geometry() const override {
        return {block_bytes, blocks, unit, unit};
    }
    Result read(Size b, Size off, void* dst, Size n) override {
        if (!valid(b, off, n)) return Result::io;
        return pread(fd, dst, n, b*block_bytes+off) == n ? Result::ok : Result::io;
    }
    Result program(Size b, Size off, const void* src, Size n) override {
        unsigned char old[block_bytes];
        if (read(b, off, old, n) != Result::ok) return Result::io;
        auto bytes = static_cast<const unsigned char*>(src);
        for (Size i = 0; i < n; ++i)
            if ((bytes[i] & old[i]) != bytes[i]) return Result::bad_block;
        return pwrite(fd, src, n, b*block_bytes+off) == n ? Result::ok : Result::io;
    }
    Result erase(Size b) override {
        if (b >= blocks) return Result::io;
        unsigned char block[block_bytes];
        std::memset(block, 0xff, sizeof block);
        return pwrite(fd, block, sizeof block, b*block_bytes) == block_bytes ? Result::ok : Result::io;
    }
    Result sync() override { return fsync(fd) == 0 ? Result::ok : Result::io; }
};
