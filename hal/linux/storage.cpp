#include "storage.hpp"
#include <cstring>
#include <utility>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

bool FlashImage::valid(Size b, Size off, Size n) {
    return b < blocks && off <= block_bytes && n <= block_bytes-off &&
           off % unit == 0 && n % unit == 0;
}

bool FlashImage::open_image(const char* path, bool create) {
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

FlashImage::~FlashImage() {
    if (fd >= 0) close(fd);
}

bool FlashImage::create(const char* path) {
    return open_image(path, true);
}

bool FlashImage::attach(const char* path) {
    return open_image(path, false);
}

evening::storage::Geometry FlashImage::geometry() const {
    return {block_bytes, blocks, unit, unit};
}

FlashImage::Result FlashImage::read(Size b, Size off, void* dst, Size n) {
    if (!valid(b, off, n)) return Result::io;
    return pread(fd, dst, n, b*block_bytes+off) == n ? Result::ok : Result::io;
}

FlashImage::Result FlashImage::program(Size b, Size off, const void* src, Size n) {
    unsigned char old[block_bytes];
    if (read(b, off, old, n) != Result::ok) return Result::io;
    auto bytes = static_cast<const unsigned char*>(src);
    for (Size i = 0; i < n; ++i)
        if ((bytes[i] & old[i]) != bytes[i]) return Result::bad_block;
    return pwrite(fd, src, n, b*block_bytes+off) == n ? Result::ok : Result::io;
}

FlashImage::Result FlashImage::erase(Size b) {
    if (b >= blocks) return Result::io;
    unsigned char block[block_bytes];
    std::memset(block, 0xff, sizeof block);
    return pwrite(fd, block, sizeof block, b*block_bytes) == block_bytes ? Result::ok : Result::io;
}

FlashImage::Result FlashImage::sync() {
    return fsync(fd) == 0 ? Result::ok : Result::io;
}
