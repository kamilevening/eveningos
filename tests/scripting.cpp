#include "common/entry.hpp"
#include <eveningos/ram/volume.hpp>
#include <eveningos/system/startup.hpp>
#include <eveningos/scripting/engine.hpp>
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
    if (!run("set DEVICE \"Evening OS\"\nset DIR /etc\nwrite $DIR/msg \"Hello $DEVICE\"\ncat /etc/msg",
             "Hello Evening OS\n")) return 15;
    if (!run("set X --help\necho $X\necho '$X'\necho \\$X\nset X '$Y'\necho $X",
             "--help\n$X\n$X\n$Y\n")) return 16;
    if (!run("set MODE safe\nif $MODE == safe\nif $MODE != debug\necho ok\nelse\nnope\nendif\n"
             "else\nif $BAD == bad\nexit\nelse\necho no\nendif\nendif", "ok\n")) return 17;
    if (!run("set X ''\nif $X != ''\necho no\nelse\necho yes\nendif", "yes\n")) return 18;
    if (!run("if a == a\necho ok", "ok\n/etc/rc.eos:2: missing endif\n") ||
        !run("else", "/etc/rc.eos:1: invalid branch\n") ||
        !run("endif", "/etc/rc.eos:1: invalid branch\n") ||
        !run("if a == b\nelse\nelse", "/etc/rc.eos:3: duplicate else\n") ||
        !run("if a = b", "/etc/rc.eos:1: expected if LEFT == RIGHT or if LEFT != RIGHT\n") ||
        !run("if a == b\nif x\nif x\nif x\nif x", "/etc/rc.eos:5: condition limit\n")) return 19;
    if (!run("set 9bad x", "/etc/rc.eos:1: expected set NAME VALUE\n") ||
        !run("set abcdefghijklmnop x", "/etc/rc.eos:1: variable too long\n") ||
        !run("set X " + std::string(32, 'x'), "/etc/rc.eos:1: variable too long\n") ||
        !run("set X $bad", "/etc/rc.eos:1: undefined variable\n") ||
        !run("if $bad == x", "/etc/rc.eos:1: undefined variable\n")) return 20;
    if (!run("set A 1\nset B 2\nset C 3\nset D 4\nset E 5\nset F 6\nset A 7\necho $A\nset G 8",
             "7\n/etc/rc.eos:9: variable limit\n")) return 21;
    if (!run("set X " + std::string(31, 'a') + "\necho $X$X$X..\necho $X$X$X...\necho skipped",
             std::string(93, 'a') + "..\nExpanded arguments too long.\n/etc/rc.eos:3: command failed\n"))
        return 22;
    if (fs.replace("/etc/child.eos", "echo $X\nset X child") != Error::ok ||
        !run("set X parent\nrun /etc/child.eos\necho $X", "parent\nchild\n")) return 23;

    // Reuse a single engine, as the interactive console does.
    Dispatcher dispatcher(out);
    scripting::Engine engine(dispatcher, fs, out);
    out.output.clear();
    if (fs.replace("/etc/rc.eos", "set X old") != Error::ok || !engine.run("/etc/rc.eos") ||
        fs.replace("/etc/rc.eos", "set Y $X") != Error::ok || engine.run("/etc/rc.eos") ||
        out.output != "/etc/rc.eos:1: undefined variable\n" || fs.has_open_files()) return 24;
    return 0;
}
