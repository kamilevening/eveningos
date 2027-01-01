#include <eveningos/branding.hpp>
#include <eveningos/osal.hpp>
#include <eveningos/system/commands.hpp>

namespace evening {
namespace {
struct Version {
    static constexpr CommandSpec spec{"version", "Show product version"};
    static Action execute(Console& out, std::string_view) {
        out.write(brand::version);
        return Action::keep;
    }
};

struct Uptime {
    static constexpr CommandSpec spec{"uptime", "Show elapsed milliseconds"};
    static Action execute(Console& out, std::string_view) {
        auto ms = osal::uptime_ms();
        char buffer[20];
        auto* end = buffer + sizeof buffer;
        auto* p = end;
        do {
            *--p = static_cast<char>('0' + ms % 10);
            ms /= 10;
        } while (ms);
        out.write({p, static_cast<std::size_t>(end-p)});
        out.write(" ms\n");
        return Action::keep;
    }
};

struct Echo {
    static constexpr CommandSpec spec{"echo", "[TEXT]  Print text", true};
    static Action execute(Console& out, std::string_view args) {
        if (!args.empty()) out.write(args);
        out.write("\n");
        return Action::keep;
    }
};

struct Reboot {
    static constexpr CommandSpec spec{"reboot", "Request logical reset"};
    static Action execute(Console&, std::string_view) { return Action::reset; }
};

struct Exit {
    static constexpr CommandSpec spec{"exit", "End session"};
    static Action execute(Console&, std::string_view) { return Action::quit; }
};
}

bool register_system(Shell& shell) {
    const Command group[] = {
        Command::bind<Version>(), Command::bind<Uptime>(), Command::bind<Echo>(),
        Command::bind<Reboot>(), Command::bind<Exit>()
    };
    static_assert(sizeof group / sizeof group[0] == system_command_count, "Update system command count");
    return shell.add_group(group) == Registration::ok;
}
}
