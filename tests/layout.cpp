#include "common/entry.hpp"
#include <eveningos/vfs/layout.hpp>
#include <eveningos/ram/volume.hpp>
#include <cstdio>
#include <string>

namespace {
using namespace evening::vfs;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); return __LINE__; } } while (false)

std::string listing(Vfs& fs, View path) {
    std::string result;
    auto append = [](void* ctx, View s) { static_cast<std::string*>(ctx)->append(s); };
    if (fs.list(path, {append, &result}) != Error::ok) return "error";
    return result;
}
}

TEST_ENTRY(layout)() {
    RamVolume<4, 16, true> ram;
    RamVolume<10, 24> disk;
    Layout layout;
    {
        Vfs fs;
        CHECK(layout.install(fs, &ram, &ram) == Error::exists);
        CHECK(layout.install(fs, &ram, &disk) == Error::ok);
        CHECK(listing(fs, "/") == "bin/\netc/\nvar/\ntmp/\ndev/\n");
        CHECK(fs.mount("", disk) == Error::invalid);
        for (auto root : {"/etc", "/bin", "/var", "/tmp", "/data"}) {
            CHECK(fs.cd(root) == Error::ok && listing(fs, ".").empty());
            CHECK(fs.remove_tree(root) == Error::read_only);
            CHECK(fs.move(root, "/tmp/target") == Error::read_only);
            CHECK(fs.replace(root, "x") == Error::read_only);
        }
        CHECK(fs.cd("/") == Error::ok);
        CHECK(fs.touch("/etc/missing/x") == Error::missing);
        CHECK(fs.write("/tmp/etc", "name") == Error::ok);
        CHECK(fs.copy("/data/etc", "/tmp") == Error::exists);
        CHECK(fs.replace("/etc/config", "ok") == Error::ok);
        CHECK(fs.copy("/etc/config", "/bin") == Error::ok);
        CHECK(fs.move("/bin/config", "/var") == Error::ok);
        CHECK(fs.move("/var/config", "/tmp") == Error::cross_volume);
        CHECK(listing(fs, "/var") == "config\n");
        CHECK(fs.mkdir("/var/a") == Error::ok && fs.cd("/var/a") == Error::ok);
        CHECK(fs.cwd() == "/var/a" && fs.remove_tree("/var/a") == Error::busy);
        CHECK(fs.cd("/") == Error::ok);
        {
            auto f = fs.open("/var/a/tmp", Mode::truncate);
            CHECK(f && f.write("ok").count == 2);
            CHECK(fs.read("/var/a/tmp", {}) == Error::busy);
            CHECK(fs.remove_tree("/var/a") == Error::busy);
        }
        CHECK(fs.remove_tree("/var/a") == Error::ok);
        {
            auto f = fs.open("/data/etc");
            CHECK(f && fs.remove("/tmp/etc") == Error::busy);
        }
        CHECK(fs.write("/var/tmp", "persistent") == Error::ok);
        CHECK(listing(fs, "/tmp") == "etc\n");
        CHECK(listing(fs, "/dev") == "null\n");
        CHECK(fs.write("/dev/null", "ignored") == Error::ok);
        CHECK(fs.read("/dev/null", {}) == Error::ok);
        CHECK(fs.remove_tree("/dev/null") == Error::read_only);
        CHECK(fs.write("/dev/new", "x") == Error::read_only);
        {
            auto sink = fs.open("/dev/null", Mode::truncate);
            CHECK(sink && sink.write("abc").count == 3);
        }
        auto empty = fs.open("/dev/null");
        CHECK(empty && empty.read(nullptr, 0).eof);
    }
    {
        Vfs fs;
        CHECK(layout.install(fs, nullptr, &disk) == Error::ok);
        CHECK(listing(fs, "/") == "bin/\netc/\nvar/\ndev/\n");
        CHECK(fs.cd("/tmp") == Error::missing && fs.cd("/data") == Error::missing);
        CHECK(fs.open("/var/config").size() == 2);
        CHECK(fs.open("/var/tmp").size() == 10);
    }
    {
        Vfs fs;
        CHECK(layout.install(fs, &ram, nullptr) == Error::ok);
        CHECK(fs.write("/var/v", "volatile") == Error::ok);
        CHECK(fs.write("/bin/v", "script") == Error::ok);
        CHECK(fs.write("/etc/v", "config") == Error::ok);
        CHECK(fs.touch("/tmp/full") == Error::full);
        CHECK(listing(fs, "/tmp") == "etc\n");
    }
    {
        RamVolume<1, 8> old;
        {
            Vfs previous;
            CHECK(previous.mount("raw", old) == Error::ok);
            CHECK(previous.write("/raw/etc", "keep") == Error::ok);
        }
        {
            Vfs fs;
            CHECK(layout.install(fs, nullptr, &old) == Error::ok);
            CHECK(fs.cd("/etc") == Error::missing && fs.cd("/raw") == Error::missing);
            CHECK(fs.touch("/var/file") == Error::full);
            Vfs other;
            CHECK(other.mount("raw", old) == Error::busy);
        }
        {
            Vfs inspect;
            CHECK(inspect.mount("raw", old) == Error::ok);
            CHECK(inspect.open("/raw/etc").size() == 4);
            CHECK(inspect.remove("/raw/etc") == Error::ok);
        }
        Vfs fs;
        CHECK(layout.install(fs, nullptr, &old) == Error::ok);
        auto f = fs.open("/bin/test", Mode::append);
        CHECK(f.open_error() == Error::full && listing(fs, "/bin").empty());
    }
    return 0;
}
