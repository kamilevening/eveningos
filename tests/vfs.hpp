#pragma once
#include "streams.hpp"
#include <eveningos/ram/volume.hpp>
#include <eveningos/vfs/commands.hpp>

namespace validation {
inline int check_vfs() {
    using namespace evening::vfs;
    RamVolume<3, 5> ram;
    RamVolume<1, 8> other;
    RamVolume<1, 1> c, d, e;
    Vfs fs;
    if (fs.mount("data", ram) != Error::ok ||
        fs.mount("data", other) != Error::exists ||
        fs.mount("other", other) != Error::ok) return 1;
    if (fs.cd("/data") != Error::ok || fs.mkdir("a") != Error::ok ||
        fs.cd("a") != Error::ok || fs.mkdir("b") != Error::ok) return 2;
    const View binary{"a\0b", 3};
    if (fs.write("b/x", binary) != Error::ok ||
        fs.write("b/x", "123456") != Error::too_large ||
        fs.write("b/y", "123") != Error::full) return 3;
    bool seen = false;
    auto capture = [](void* ctx, View s) { *static_cast<bool*>(ctx) = s == View{"a\0b", 3}; };
    if (fs.read("./b//x", {capture, &seen}) != Error::ok || !seen) return 4;
    if (fs.remove("b") != Error::not_empty || fs.remove("../a") != Error::busy ||
        fs.cd("b/x") != Error::not_dir || fs.cwd() != "/data/a") return 5;
    if (fs.write("b/x", {}) != Error::ok || fs.remove("b/x") != Error::ok ||
        fs.mkdir("b/x") != Error::ok || fs.write("b/x", "z") != Error::is_dir) return 6;
    if (fs.cd("../../../") != Error::invalid || fs.cwd() != "/data/a" ||
        fs.cd("../../other") != Error::ok || fs.write("y", "1") != Error::ok ||
        fs.read("/data/y", {}) != Error::missing) return 7;
    if (fs.remove("/other") != Error::read_only || fs.write("../otherx/x", "a") != Error::missing ||
        fs.write("missing/x", "a") != Error::missing) return 8;
    char long_name[Vfs::max_path];
    for (auto& c : long_name) c = 'a';
    if (fs.mkdir({long_name, sizeof long_name}) != Error::too_long) return 9;
    if (fs.mkdir("bad name") != Error::invalid || fs.mkdir({"a\0b",3}) != Error::invalid) return 10;
    // The data volume is full. A subtree rename must not allocate new nodes.
    if (fs.move("/data/a", "/data/tree") != Error::ok ||
        fs.move("/data/tree", "/data/tree/b") != Error::invalid ||
        fs.move("/data/tree", "/other") != Error::cross_volume) return 11;
    if (fs.cd("/data/tree/b/x") != Error::ok ||
        fs.move("/data/tree", "/data/z") != Error::busy ||
        fs.cd("/data") != Error::ok) return 12;
    if (fs.remove("tree/b/x") != Error::ok || fs.write("tree/b/f", binary) != Error::ok ||
        fs.touch("tree/b/f") != Error::ok || fs.move("tree/b/f", "tree") != Error::ok ||
        fs.move("tree", "a") != Error::ok) return 13;
    seen = false;
    if (fs.read("a/f", {capture, &seen}) != Error::ok || !seen) return 14;
    if (fs.move("a/f", "a/b/") != Error::ok || fs.remove("a/b") != Error::not_empty ||
        fs.remove("a/b/f") != Error::ok || fs.touch("a/new") != Error::ok) return 15;
    if (fs.move("a/new", "a/b/missing/") != Error::missing ||
        fs.move("a/new", "a/new") != Error::exists ||
        fs.move("a/new", ".") != Error::ok || fs.touch("a/b") != Error::is_dir) return 16;
    if (fs.mount("..", c) != Error::invalid || fs.mount("0123456789abcdef", c) != Error::too_long ||
        fs.mount("c", c) != Error::ok || fs.mount("d", d) != Error::ok ||
        fs.mount("e", e) != Error::full) return 17;
    // A full table must not acquire the rejected volume.
    Vfs retry;
    if (retry.mount("e", e) != Error::ok) return 73;
    RamVolume<2,8> stream_ram;
    Vfs isolated;
    if (isolated.mount("ram",stream_ram)!=Error::ok || isolated.cd("/ram")!=Error::ok) return 30;
    return streams(isolated);
}
}
