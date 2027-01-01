#include "common/entry.hpp"
#include "memory_flash.hpp"
#include <eveningos/littlefs/volume.hpp>
#include <eveningos/ram/volume.hpp>
#include <cstdio>
#include <string>

namespace {
using namespace evening::vfs;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); return __LINE__; } } while (false)

bool matches(Vfs& fs, View path, View expected) {
    std::string data;
    auto append = [](void* p, View chunk) { static_cast<std::string*>(p)->append(chunk); };
    return fs.read(path, {append, &data}) == Error::ok && data == expected;
}

struct BrokenSource final : Volume {
    Error access(Op op, View, View, Output out) override {
        if (op == Op::directory) return Error::not_dir;
        out("partial");
        return Error::io;
    }
};

int exercise(Volume& volume) {
    BrokenSource broken;
    Vfs fs;
    CHECK(fs.mount("f", volume) == Error::ok && fs.mount("bad", broken) == Error::ok);
    CHECK(fs.cd("/f") == Error::ok);
    CHECK(fs.mkdir("d") == Error::ok && fs.mkdir("d/sub") == Error::ok);
    CHECK(fs.write("d/sub/x", View("a\0b", 3)) == Error::ok);
    CHECK(fs.touch("d/empty") == Error::ok);
    CHECK(fs.copy("d/empty", "d/sub/") == Error::ok && matches(fs, "d/sub/empty", ""));
    CHECK(fs.copy("d/sub/x", ".") == Error::ok && matches(fs, "x", View("a\0b", 3)));
    CHECK(fs.copy("x", "d/sub") == Error::exists);
    CHECK(fs.copy("x", "x") == Error::exists);
    CHECK(fs.copy("x", "absent/") == Error::missing);
    CHECK(fs.copy("x", "absent/y") == Error::missing);
    CHECK(fs.copy("x", "/") == Error::read_only);
    CHECK(fs.copy("d", "y") == Error::is_dir && fs.copy("x/", "y") == Error::is_dir);
    CHECK(fs.copy("missing", "y") == Error::missing);
    CHECK(fs.copy("/bad/source", "y") == Error::io && fs.read("y", {}) == Error::missing);
    CHECK(fs.copy("x", "y") == Error::ok);
    CHECK(fs.remove_tree("y") == Error::ok);
    CHECK(fs.remove_tree("missing") == Error::missing);
    CHECK(fs.remove_tree("/") == Error::read_only && fs.remove_tree("/f") == Error::read_only);
    CHECK(fs.remove_tree("d/sub/..") == Error::invalid);
    CHECK(fs.remove("d") == Error::not_empty);
    CHECK(fs.cd("d/sub") == Error::ok && fs.remove_tree("/f/d") == Error::busy);
    CHECK(fs.cd("/f") == Error::ok);
    {
        auto writer = fs.open("d/sub/x", Mode::update);
        CHECK(writer && fs.copy("d/sub/x", "y") == Error::busy);
        CHECK(fs.remove_tree("d") == Error::busy && matches(fs, "d/empty", ""));
    }
    struct Seen { unsigned dirs = 0, files = 0; } seen;
    auto collect = [](void* p, View name, bool dir) {
        auto& s = *static_cast<Seen*>(p);
        if (dir && name == "sub") ++s.dirs;
        if (!dir && name == "empty") ++s.files;
        return true;
    };
    CHECK(fs.visit("d", {collect, &seen}) == Error::ok && seen.dirs == 1 && seen.files == 1);
    CHECK(fs.visit("d", {}) == Error::invalid);
    auto stop = [](void* p, View, bool) { ++*static_cast<int*>(p); return false; };
    int calls = 0;
    CHECK(fs.visit("/", {stop, &calls}) == Error::ok && calls == 1);
    CHECK(fs.visit("d", {stop, &calls}) == Error::ok && calls == 2);
    CHECK(fs.write("dog", "safe") == Error::ok);
    CHECK(fs.remove_tree("d") == Error::ok && fs.cd("d") == Error::missing);
    CHECK(matches(fs, "dog", "safe") && matches(fs, "x", View("a\0b", 3)));
    CHECK(fs.remove("dog") == Error::ok && fs.remove("x") == Error::ok);
    return 0;
}
}

TEST_ENTRY(copy_tree)() {
    using namespace evening::vfs;
    RamVolume<8, 16> ram;
    if (int rc = exercise(ram)) return rc;
    validation::MemoryFlash device;
    const std::string large(4300, 'z');
    {
        LittleVolume flash;
        CHECK(flash.format(device) == Error::ok && flash.mount(device) == Error::ok);
        if (int rc = exercise(flash)) return rc;
        Vfs fs;
        CHECK(fs.mount("f", flash) == Error::ok && fs.mount("r", ram) == Error::ok);
        CHECK(fs.write("/f/source", large) == Error::ok);
        CHECK(fs.copy("/f/source", "/f/saved") == Error::ok);
        CHECK(fs.copy("/f/saved", "/r/x") == Error::too_large && fs.read("/r/x", {}) == Error::missing);
        CHECK(fs.write("/r/x", "small") == Error::ok && fs.copy("/r/x", "/f") == Error::ok);
        CHECK(fs.copy("/f/x", "/r/back") == Error::ok && matches(fs, "/r/back", "small"));
        CHECK(fs.copy("/f/source", "/r/x") == Error::exists && matches(fs, "/r/x", "small"));
        std::string dir = "/f";
        for (int i = 0; i < 4; ++i) {
            dir += "/12345678901234567";
            CHECK(fs.mkdir(dir) == Error::ok);
        }
        CHECK(fs.copy("/r/x", dir) == Error::ok);
        CHECK(fs.copy("/f/source", dir) == Error::too_long);
        CHECK(fs.remove_tree("/f/12345678901234567") == Error::ok);
        CHECK(!fs.has_open_files());
    }
    LittleVolume reboot;
    Vfs fs;
    CHECK(reboot.mount(device) == Error::ok && fs.mount("f", reboot) == Error::ok);
    CHECK(matches(fs, "/f/saved", large) && matches(fs, "/f/source", large));
    CHECK(fs.cd("/f/12345678901234567") == Error::missing);
    return 0;
}
