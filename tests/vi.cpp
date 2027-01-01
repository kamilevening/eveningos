#include "common/entry.hpp"
#include "../apps/vi/buffer.hpp"
#include <eveningos/ram/volume.hpp>
#include <string>

namespace {
using namespace evening;
struct Port final : Terminal {
    std::string_view input;
    std::string output;
    ScreenSize dimensions{32, 5};
    ScreenSize size() const override { return dimensions; }
    int read() override {
        if (input.empty()) return end;
        const auto c = static_cast<unsigned char>(input.front());
        input.remove_prefix(1);
        return c;
    }
    int read_for(unsigned) override { return input.empty() ? timeout : read(); }
    void write(std::string_view bytes) override { output += bytes; }
};
}

TEST_ENTRY(vi)() {
    using namespace evening;
    using vfs::Error;
    static vi::Workspace ws;
    vi::Buffer buffer(ws);
    std::string model;
    unsigned seed = 123;
    // Exercise both directions of gap movement without compacting on each step.
    for (unsigned i = 0; i < 800; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const auto at = seed % (model.size() + 1);
        if (at < model.size() && (seed & 256)) {
            model.erase(at, 1);
            buffer.erase(at, 1);
        } else if (model.size() < buffer.capacity) {
            char c = char('a' + seed % 26);
            model.insert(at, 1, c);
            if (!buffer.insert(at, c)) return 1;
        }
        if (buffer.size() != model.size()) return 2;
        for (unsigned j = 0; j < model.size(); ++j)
            if (buffer[j] != model[j]) return 3;
    }
    if (buffer.contents() != model) return 4;
    while (buffer.size() < buffer.capacity)
        if (!buffer.insert(buffer.size(), 'x')) return 5;
    if (buffer.insert(0, 'a')) return 6;

    vfs::RamVolume<2, 16> ram;
    struct Large final : vfs::Volume {
        vfs::Error access(vfs::Op, vfs::View, vfs::View, vfs::Output out) override {
            for (unsigned i = 0; i <= vi::Buffer::capacity; ++i) out("a");
            return vfs::Error::ok;
        }
    } large;
    vfs::Vfs fs;
    if (fs.mount("data", ram) != Error::ok) return 7;
    Port port;
    if (fs.mount("large", large) != Error::ok) return 20;
    const char* path = "/large/file";
    auto run = [&](std::string_view input, std::string_view marker) {
        port.input = input;
        port.output.clear();
        KeyReader keys(port);
        vi::Context context{port, &keys, fs, ws};
        vi::edit(context, path);
        return port.input.empty() && port.output.find(marker) != std::string::npos;
    };
    auto saved = [&](std::string_view expected) {
        std::string data;
        auto collect = [](void* dst, vfs::View chunk) { *static_cast<std::string*>(dst) += chunk; };
        return fs.read(path, {collect, &data}) == Error::ok && data == expected;
    };
    if (!run("", "File too large")) return 21;
    path = "/data/f";
    if (!run(":q\r", "New file") || !run(":q!\r", "New file")) return 8;
    if (!run("ia\033:wq\r", "\033[?1049l") || !saved("a")) return 9;
    if (buffer.capacity > 1 && (!run("ix\033:q\r:q!\r", "Unsaved changes") ||
        !saved("a"))) return 10;
    if (fs.write(path, "a\033[2J") != Error::ok || !run("", "Only ASCII")
        || port.output.find("\033[2J") != std::string::npos) return 11;
    if (buffer.capacity < 17) return 0;
    if (!run("", "Only ASCII") || fs.write(path, "") != Error::ok) return 12;
    if (!run("ione\rtwo\rthree\033ggddG$a!\033:wq\r", "INSERT") || !saved("two\nthree!")) return 13;
    if (!run("gg0xiT\033G$xa?\033:w\r:q\r", "Written") || !saved("Two\nthree?")) return 14;
    if (!run("i1234567\033:wq\r:q\r:q!\r", "Unsaved changes") || !saved("Two\nthree?")) return 15;
    if (!run("ddoabc\177\033[DZ\033:wq\r", "NORMAL") || !saved("three?\naZb")) return 16;
    if (!run("ix", "\033[?1049l") || !saved("three?\naZb")) return 17;
    if (fs.write(path, "a\nb\nc\nd\n") != Error::ok ||
        !run("Gddx:wq\r", "NORMAL") || !saved("a\nb\n\n")) return 22;
    port.dimensions = {};
    if (fs.write(path, "Hello") != Error::ok || !run(":q\r", "Hello")) return 24;
    if (port.output.find("\033[10;1H\033[2K:q\033[?25h\033[2J\033[H") == std::string::npos ||
        port.output.find("\033[11;1H") != std::string::npos) return 25;
    if (!run("", "Hello\033[2;1H") || port.output.find(":q") != std::string::npos ||
        !saved("Hello")) return 26;
    // A literal command typed in insert mode is legitimate file content.
    if (!run("$a:q\033:wq\r", "INSERT") || !saved("Hello:q")) return 27;
    if (fs.write(path, "three?\naZb") != Error::ok) return 28;
    auto reader = fs.open(path);
    if (!reader || fs.replace(path, "lost") != Error::busy) return 18;
    if (!run("ix\033:wq\r:q!\r", "path in use") || !saved("three?\naZb")) return 19;
    return 0;
}
