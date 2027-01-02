#include "common/entry.hpp"
#include "file_model.hpp"
#include <cstdio>
#include "vfs.hpp"
using namespace evening;
namespace {
using namespace evening::vfs;
// Odd byte limits expose mistakes in the stride between adjacent file slots.
bool independent_slots() {
    RamVolume<2, 3> small;
    RamVolume<1, 5> other;
    Vfs fs;
    if (fs.mount("a", small) != Error::ok || fs.mount("b", other) != Error::ok ||
        fs.write("/a/one", "abc") != Error::ok || fs.write("/a/two", "xyz") != Error::ok ||
        fs.write("/b/one", "12345") != Error::ok || fs.touch("/a/full") != Error::full ||
        fs.write("/a/one", "abcd") != Error::too_large) return false;
    auto second = fs.open("/a/two");
    if (!second || fs.remove("/a/one") != Error::ok || fs.copy("/b/one", "/a/new") != Error::too_large ||
        fs.write("/a/new", "def") != Error::ok) return false;
    char buffer[3]{};
    return second.read(buffer, sizeof buffer).count == 3 && View(buffer, 3) == "xyz";
}

struct FaultVolume final : Volume {
    Error access(Op, View, View, Output) override { return Error::unsupported; }
    Error begin(Stream&, View) override { return Error::ok; }
    Transfer push(Stream&, View bytes) override {
        return bytes.size() == 2 ? Transfer{Error::io, 1} : Transfer{Error::ok, 2};
    }
    Error finish(Stream&) override { return Error::io; }
};

int check_failures() {
    FaultVolume volume;
    Vfs fs;
    if (fs.mount("fault", volume) != Error::ok) return 40;
    auto f = fs.open("/fault/log", Mode::truncate);
    if (!f) return 41;
    auto partial = f.write("ab");
    if (partial.error != Error::io || partial.count != 1 || f.tell() != 1 || f.size() != 1)
        return 42;
    if (f.write("c").error != Error::io || f.tell() != 1) return 43;
    if (f.close() != Error::io || f || f.flush() != Error::closed) return 44;
    return fs.open("/fault/log", Mode::truncate) ? 0 : 45;
}
}

TEST_ENTRY(vfs)(int argc, TestArg* argv) {
    if (argc == 2 && vfs::View(argv[1]) == "model") {
        vfs::RamVolume<1, 16384> ram;
        vfs::Vfs fs;
        std::string expected;
        return fs.mount("f", ram) != vfs::Error::ok || !validation::file_model(fs, expected);
    }
    if (argc != 1) return 2;
    if (!independent_slots()) return 46;
    if (int error = check_failures()) return error;
    vfs::RamVolume<vfs::Vfs::max_open+1, 4> ram;
    vfs::Vfs fs;
    if (vfs::message(vfs::Error::io) != "I/O error" ||
        vfs::message(vfs::Error::too_large) != "file too large" ||
        vfs::message(vfs::Error::ok) != "ok") return 18;
    if (fs.mount("data",ram)!=vfs::Error::ok || fs.cd("data")!=vfs::Error::ok) return 31;
    {
        std::array<vfs::File, vfs::Vfs::max_open> handles;
        for (std::size_t i=0; i<handles.size(); ++i) {
            char path[32];
            std::snprintf(path,sizeof path,"file%zu",i);
            handles[i]=fs.open(path,vfs::Mode::truncate);
            if (!handles[i]) return 32;
        }
        if (fs.open("extra",vfs::Mode::truncate).open_error()!=vfs::Error::handles) return 33;
    }
    auto file = fs.open("extra",vfs::Mode::truncate);
    if (!file || file.write("12345").error!=vfs::Error::too_large || file.size()) return 34;
    return validation::check_vfs();
}
