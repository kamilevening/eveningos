#include "common/entry.hpp"
#include <eveningos/vfs/vfs.hpp>
#include <cstdio>
#include <string>
#ifdef CHECK_RAM
#include <eveningos/ram/volume.hpp>
#endif
#ifdef CHECK_FLASH
#include <eveningos/littlefs/volume.hpp>
#include "memory_flash.hpp"
#endif

namespace {
using namespace evening::vfs;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); return false; } } while (false)

bool contents(Vfs& fs, View path, View expected) {
    std::string actual;
    auto append = [](void* out, View chunk) { static_cast<std::string*>(out)->append(chunk); };
    return fs.read(path, {append, &actual}) == Error::ok && actual == expected;
}

bool ownership(Volume& disk) {
    Vfs second;
    {
        Vfs first;
        CHECK(first.mount("a", disk) == Error::ok);
        CHECK(first.mount("alias", disk) == Error::exists);
        CHECK(second.mount("b", disk) == Error::busy);
        CHECK(first.write("/a/x", "old") == Error::ok);
        auto writer = first.open("/a/x", Mode::update);
        CHECK(writer);
        // With a one-node RAM volume the deleted x would be reused for y.
        CHECK(second.mount("b", disk) == Error::busy);
        CHECK(second.remove("/b/x") == Error::missing);
        CHECK(second.write("/b/y", "yyy") == Error::missing);
        CHECK(writer.write("new").count == 3 && writer.close() == Error::ok);
        CHECK(contents(first, "/a/x", "new"));
        CHECK(second.mount("b", disk) == Error::busy);
    }
    CHECK(second.mount("b", disk) == Error::ok);
    CHECK(contents(second, "/b/x", "new"));
    CHECK(second.remove("/b/x") == Error::ok);
    CHECK(second.write("/b/y", "yyy") == Error::ok);
    CHECK(contents(second, "/b/y", "yyy"));
    return true;
}

bool visibility(Volume& disk) {
    Vfs fs;
    CHECK(fs.mount("f", disk) == Error::ok && fs.cd("/f") == Error::ok);
    for (auto mode : {Mode::update, Mode::truncate, Mode::append}) {
        CHECK(fs.write("x", "old") == Error::ok);
        auto writer = fs.open("./x", mode);
        CHECK(writer && writer.write("new").count == 3);
        bool called = false;
        Output sink{[](void* p, View) { *static_cast<bool*>(p) = true; }, &called};
        CHECK(fs.read("/f//./x", sink) == Error::busy && !called);
        CHECK(writer.flush() == Error::ok);
        CHECK(fs.read("x", sink) == Error::busy && !called);
        CHECK(writer.close() == Error::ok);
        auto reader = fs.open("x");
        CHECK(reader && contents(fs, "x", mode == Mode::append ? "oldnew" : "new"));
        CHECK(reader.tell() == 0);
    }
    return true;
}
}

TEST_ENTRY(ownership)(int argc, TestArg* argv) {
    if (argc != 3) return 2;
    const View scenario = argv[2];
    if (scenario != "ownership" && scenario != "visibility") return 2;
    const auto check = scenario == "ownership" ? ownership : visibility;
#ifdef CHECK_RAM
    if (View(argv[1]) == "ram") {
        RamVolume<1, 8> disk;
        return !check(disk);
    }
#endif
#ifdef CHECK_FLASH
    if (View(argv[1]) == "flash") {
        validation::MemoryFlash device;
        LittleVolume disk;
        if (disk.format(device) != Error::ok || disk.mount(device) != Error::ok) return 3;
        return !check(disk);
    }
#endif
    return 2;
}
