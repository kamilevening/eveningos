#include <eveningos/branding.hpp>
#include <eveningos/osal.hpp>
#include <eveningos/shell.hpp>

namespace evening {
namespace {
Action version(Console& out, std::string_view, void*) {
    out.write(brand::version);
    return Action::keep;
}
Action uptime(Console& out, std::string_view, void*) {
    auto ms = osal::uptime_ms();
    char buffer[20]; // longest unsigned 64-bit decimal representation
    auto* end = buffer + sizeof buffer;
    auto* p = end;
    do {
        *--p = static_cast<char>('0' + ms % 10);
        ms /= 10;
    } while (ms);
    out.write({p, static_cast<std::size_t>(end - p)});
    out.write(" ms\n");
    return Action::keep;
}
Action reboot(Console&, std::string_view, void*) { return Action::reset; }
Action quit(Console&, std::string_view, void*) { return Action::quit; }
}

bool register_system(Shell& shell) {
    return shell.add({"version", "Show product version", version}) == Registration::ok &&
           shell.add({"uptime", "Show elapsed milliseconds", uptime}) == Registration::ok &&
           shell.add({"reboot", "Request logical reset", reboot}) == Registration::ok &&
           shell.add({"exit", "End session", quit}) == Registration::ok;
}
}
