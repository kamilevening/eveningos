#include "common/entry.hpp"
#include <eveningos/commands/dispatcher.hpp>
#include <string>

namespace {
using namespace evening;
struct Output final : Console {
    std::string text;
    void write(std::string_view s) override { text += s; }
};
struct Probe {
    static constexpr OptionSpec options[] = {
        {'a', "all", "All entries", 1}, {'b', "binary", "Binary mode", 2}
    };
    static constexpr CommandSpec spec{"probe", "Test options", {"SOURCE [DEST]", 1, 2}, options};
    static Action execute(int& calls, Console& out, const Arguments& args) {
        ++calls;
        if (args.has(1)) out.write("A");
        if (args.has(2)) out.write("B");
        out.write(args.count() == 1 ? "1:" : "2:");
        out.write(args[0]);
        out.write("|");
        out.write(args[1]);
        return Action::keep;
    }
};
struct Invalid {
    static constexpr OptionSpec options[] = {{'h', "hidden", "Reserved", 1}};
    static constexpr CommandSpec spec{"bad", "Invalid options", {"", 0, 0}, options};
    static Action execute(Console&, const Arguments&) { return Action::quit; }
};
}

TEST_ENTRY(arguments)() {
    Output out;
    Dispatcher shell(out);
    int calls = 0;
    if (shell.add(Command::bind<Invalid>()) != Registration::invalid ||
        shell.add(Command::bind<Probe>(calls)) != Registration::ok) return 1;
    OptionSpec items[] = {Probe::options[0], Probe::options[1]};
    for (auto bad : {OptionSpec{'a', "other", "Duplicate short", 2},
                     OptionSpec{'b', "all", "Duplicate long", 2},
                     OptionSpec{'b', "help", "Reserved", 2},
                     OptionSpec{'b', "other", "Duplicate flag", 1},
                     OptionSpec{'b', "other", "Zero", 0},
                     OptionSpec{'b', "other", "Multiple bits", 6}}) {
        items[1] = bad;
        if (Options(items).valid()) return 2;
    }
    auto check = [&](std::string_view line, std::string_view expected, int invoked = 1) {
        out.text.clear();
        const auto before = calls;
        return shell.execute(line) == Action::keep && out.text == expected && calls == before + invoked;
    };
    if (!check("probe -ab x y", "AB2:x|y") || !check("probe -b -a -a x", "AB1:x|") ||
        !check("probe --binary --all x", "AB1:x|") || !check("probe -- -h", "1:-h|") ||
        !check("probe -", "1:-|") || !check("probe x --help", "2:x|--help") ||
        !check("probe '-a' \"two words\"", "2:-a|two words") ||
        !check(R"(probe a" b"c 'd\e')", "2:a bc|d\\e") ||
        !check(R"(probe "say \"hi\"" a\ b)", "2:say \"hi\"|a b")) return 3;
    out.text.clear();
    const int before = calls;
    if (shell.execute("help probe") != Action::keep || calls != before) return 4;
    const auto help = out.text;
    if (help.find("-a, --all") == help.npos || help.find("-b, --binary") == help.npos ||
        !check("probe -h", help, 0) || !check("probe --help", help, 0) ||
        !check("probe -ah", help, 0)) return 5;
    for (auto line : {"probe -az x", "probe --all=yes x", "probe --unknown", "probe -hx"})
        if (!check(line, "Unknown option. Try probe -h.\n", 0)) return 6;
    for (auto line : {"probe", "probe --", "probe ''", "probe x y z"})
        if (!check(line, "Usage: probe [OPTIONS] SOURCE [DEST]\n", 0)) return 7;
    if (!check("probe 'x", "Unclosed quote.\n", 0) ||
        !check("probe x \"y", "Unclosed quote.\n", 0)) return 8;
    const std::string value(Arguments::limit - 6, 'x');
    constexpr auto invalid = "Invalid line (95 printable ASCII bytes max)\n";
    if (!check("probe " + value, "1:" + value + "|") ||
        !check("probe " + value + "x", invalid, 0) ||
        !check(std::string_view("probe x\0y", 9), invalid, 0)) return 9;
    return 0;
}
