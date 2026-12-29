// This test links only the generic storage target, even in a VFS-free build.
#include "../platforms/linux/image.hpp"
#include <cstdio>
#include <cstdlib>

int main() {
    using namespace evening::storage;
    char dir[] = "/tmp/eveningos-block-XXXXXX";
    if (!mkdtemp(dir)) return 1;
    char path[128];
    std::snprintf(path, sizeof path, "%s/test.img", dir);
    FlashImage image;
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
