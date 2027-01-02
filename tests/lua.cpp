#include "common/entry.hpp"
#include <eveningos/ram/volume.hpp>
#include <eveningos/lua/engine.hpp>
#include <string>

namespace {
struct Capture final : evening::Console {
    std::string output;
    void write(std::string_view bytes) override { output += bytes; }
};
}

TEST_ENTRY(lua)() {
    using namespace evening;
    using namespace evening::vfs;
    using lua::Result;
    RamVolume<1, lua::max_source + 1> disk;
    Vfs fs;
    Capture out;
    constexpr auto path = "/etc/rc.lua";
    if (fs.mount("etc", disk) != Error::ok) return 1;
    if (!out.output.empty() || lua::execute(fs, path, out) != Result::missing ||
        lua::execute(fs, "/etc/other", out) != Result::extension) return 2;
    auto run = [&](View text, Result expected) {
        out.output.clear();
        return fs.replace(path, text) == Error::ok &&
               lua::execute(fs, path, out) == expected && !fs.has_open_files();
    };
    if (!run("local n=0 for i=1,6 do n=n+i end print(n,true)", Result::ok) ||
        out.output != "21\ttrue\n") return 3;
    if (!run("saved=5", Result::ok) ||
        !run("print(saved,io,os,require,load,debug)", Result::ok) ||
        out.output != "nil\tnil\tnil\tnil\tnil\tnil\n") return 4;
    if (!run("print('partial') if", Result::syntax) || !out.output.empty() ||
        !run("\033Lua", Result::syntax) || !run("unknown()", Result::runtime)) return 5;
    if (!run("while true do end", Result::limit)) return 6;
    if (!run("local s='ab' while true do s=s..s end", Result::memory)) return 7;
    if (!run(std::string(lua::max_source + 1, ' '), Result::too_large)) return 8;
    std::string text(lua::max_source, ' ');
    text.replace(125, 10, "print(123)");
    if (!run(text, Result::ok) || out.output != "123\n") return 9;
    if (!run("while true do print('12345678') end", Result::limit) ||
        out.output.size() > 4096) return 10;
    return run("print(42)", Result::ok) && out.output == "42\n" ? 0 : 11;
}
