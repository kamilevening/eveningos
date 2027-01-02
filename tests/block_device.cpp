// The Linux block device works independently of the VFS.
#include <linux/storage.hpp>
#include <unistd.h>
#include <cstring>
#include <fcntl.h>
#include <sys/file.h>
#include <cstdio>
#include <cstdlib>

int main() {
    using namespace evening::storage;
    char dir[] = "/tmp/eveningos-block-XXXXXX";
    if (!mkdtemp(dir)) return 1;
    char path[128];
    std::snprintf(path, sizeof path, "%s/test.img", dir);
    FlashImage image;
    // Reject a short image without retaining its lock or poisoning this object.
    int raw = open(path, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (raw < 0 || image.attach(path)) return 8;
    if (flock(raw, LOCK_EX | LOCK_NB) != 0) return 9;
    close(raw);
    unlink(path);
    FlashImage retry;
    {
        FlashImage owner;
        if (!owner.create(path) || retry.attach(path)) return 10;
    }
    if (!retry.attach(path)) return 11;
    unlink(path);
    if (!image.create(path)) return 2;
    unlink(path);
    rmdir(dir);
    BlockDevice& dev = image;
    const auto g = dev.geometry();
    unsigned char data[16]{};
    if (g.read_size != sizeof data || g.program_size != sizeof data ||
        dev.program(0, 0, data, sizeof data) != Result::ok) return 3;
    std::memset(data, 0xff, sizeof data);
    if (dev.program(0, 0, data, sizeof data) != Result::bad_block ||
        dev.erase(0) != Result::ok || dev.sync() != Result::ok) return 4;
    std::memset(data, 0, sizeof data);
    if (dev.read(0, 0, data, sizeof data) != Result::ok) return 5;
    for (auto byte : data) if (byte != 0xff) return 6;
    if (dev.read(g.block_count, 0, data, sizeof data) != Result::io ||
        dev.program(0, g.block_size, data, sizeof data) != Result::io ||
        dev.read(0, 1, data, sizeof data) != Result::io) return 7;
    return 0;
}
