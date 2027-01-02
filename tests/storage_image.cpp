#include <eveningos/littlefs/volume.hpp>
#include <linux/storage.hpp>
#include <unistd.h>
#include "streams.hpp"
#include <cstdlib>
#include <cstdio>

int main() {
    using namespace evening::vfs;
    char dir[]="/tmp/eveningos-XXXXXX";
    if (!mkdtemp(dir)) return 1;
    char path[128];
    std::snprintf(path,sizeof path,"%s/storage.img",dir);
    {
        FlashImage creator;
        LittleVolume disk;
        if (!creator.create(path) || disk.format(creator) != Error::ok) return 11;
    }
    {
        FlashImage image, conflict;
        LittleVolume disk;
        Vfs fs;
        if (!image.attach(path) || disk.mount(image) != Error::ok || conflict.attach(path) ||
            fs.mount("data",disk)!=Error::ok || fs.cd("data")!=Error::ok) return 2;
        if (auto rc=validation::streams(fs)) return rc;
        if (fs.mkdir("a")!=Error::ok || fs.mkdir("a/b")!=Error::ok ||
            fs.mkdir("a/b/d")!=Error::ok || fs.mkdir("a/c")!=Error::ok) return 3;
        auto f=fs.open("a/b/d/test",Mode::truncate);
        for (int i=0;i<1024;++i)
            if (f.write({"abc\0xyz!",8}).count!=8) return 4;
        if (f.close()!=Error::ok || fs.move("a","expanded")!=Error::ok) return 5;
    }
    {
        FlashImage image;
        LittleVolume disk;
        Vfs fs;
        if (!image.attach(path) || disk.mount(image) != Error::ok || fs.mount("data",disk)!=Error::ok) return 6;
        auto r=fs.open("/data/expanded/b/d/test");
        if (!r || r.size()!=8192) return 7;
        char buf[71];
        std::size_t total=0;
        while (true) {
            auto part=r.read(buf,sizeof buf);
            if (part.error!=Error::ok) return 8;
            for (std::size_t i=0;i<part.count;++i)
                if (buf[i]!="abc\0xyz!"[total++%8]) return 9;
            if (part.eof) break;
        }
        if (total!=8192) return 10;
    }
    unlink(path);
    rmdir(dir);
}
