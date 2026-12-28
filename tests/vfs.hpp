#pragma once
#include <eveningos/ram_volume.hpp>
#include <eveningos/vfs_commands.hpp>

namespace validation {
inline int check_vfs() {
    using namespace evening::vfs;
    RamVolume<3, 5> ram;
    RamVolume<1, 8> other;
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
    return 0;
}
}
