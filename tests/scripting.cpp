#include "common/entry.hpp"
#include <eveningos/ram/volume.hpp>
#include <eveningos/system/startup.hpp>
#include <string>

namespace {
struct Capture final : evening::Console {
    std::string output;
    void write(std::string_view bytes) override { output += bytes; }
};
}

TEST_ENTRY(scripting)() {
    using namespace evening;
    using namespace evening::vfs;
    RamVolume<3, 4097> disk;
    Vfs fs;
    Capture out;
    if (fs.mount("etc", disk) != Error::ok) return 1;
    startup(fs, out);
    if (!out.output.empty()) return 2;
    auto run = [&](View text, View expected) {
        if (fs.replace("/etc/rc.eos", text) != Error::ok) return false;
        out.output.clear();
        startup(fs, out);
        return out.output == expected && !fs.has_open_files();
    };
    if (!run("  # init\r\n\n echo 'hello # world'\r\necho done", "hello # world\ndone\n")) return 3;
    if (!run("write /etc/msg 'two words'\ncat /etc/msg", "two words\n")) return 4;
    if (!run("echo ok\nnope\necho skipped", "ok\nUnknown command. Try help.\n/etc/rc.eos:2: command failed\n")) return 5;
    if (!run("cat /etc/missing\necho skipped", "vfs: not found\n/etc/rc.eos:1: command failed\n")) return 6;
    if (!run("exit", "Interactive command only.\n/etc/rc.eos:1: command failed\n") ||
        !run("reboot", "Interactive command only.\n/etc/rc.eos:1: command failed\n")) return 7;
    if (!run("echo 'bad", "Unclosed quote.\n/etc/rc.eos:1: command failed\n")) return 8;
    if (!run(std::string(4097, ' '), "/etc/rc.eos: script too large\n")) return 9;
    if (!run(std::string(96, 'x'), "/etc/rc.eos:1: line too long\n") ||
        !run(std::string(95, ' ') + "\r\necho ok", "ok\n")) return 10;
    if (!run(View("echo a\0b", 8), "/etc/rc.eos:1: invalid byte\n") ||
        !run("echo a\recho b", "/etc/rc.eos:1: invalid line ending\n")) return 11;
    if (!run("run /etc/rc.eos", "/etc/rc.eos: nesting limit\n/etc/rc.eos:1: command failed\n"
              "/etc/rc.eos:1: command failed\n/etc/rc.eos:1: command failed\n")) return 12;
    if (fs.replace("/etc/child.eos", "echo child") != Error::ok ||
        !run("run /etc/child.eos\necho parent", "child\nparent\n")) return 13;
    std::string many;
    for (int i = 0; i < 257; ++i) many += "echo -n x\n";
    if (!run(many, std::string(256, 'x') + "/etc/rc.eos:257: command limit\n")) return 14;
    return 0;
}
