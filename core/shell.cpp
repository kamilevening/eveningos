#include <eveningos/branding.hpp>
#include <eveningos/shell.hpp>
#include <eveningos/osal.hpp>
#include <charconv>

namespace evening {
#ifdef EVENINGOS_DEMO
void Shell::status() {
    const char slots[]{trial.running(), trial.confirmed()};
    port.write("model running=");
    port.write({slots, 1});
    port.write(" confirmed=");
    port.write({slots + 1, 1});
    switch (trial.state()) {
        case Trial::State::stable: port.write(" stable\n"); break;
        case Trial::State::staged: port.write(" staged\n"); break;
        case Trial::State::testing: port.write(" trial\n"); break;
    }
}
#endif

Action Shell::execute(std::string_view cmd) {
    const auto first = cmd.find_first_not_of(" \t");
    if (first == cmd.npos) return Action::keep;
    cmd = cmd.substr(first, cmd.find_last_not_of(" \t") - first + 1);
    if (cmd == "help") {
        port.write("help version uptime ps free reboot exit\n");
        port.extension("help");
#ifdef EVENINGOS_DEMO
        port.write("A/B model only: demo status | demo stage | demo confirm\n");
#endif
    } else if (cmd == "version") {
        port.write(brand::version);
    } else if (cmd == "uptime") {
        char buffer[24];
        auto result = std::to_chars(buffer, buffer + sizeof buffer, osal::uptime_ms());
        port.write({buffer, static_cast<std::size_t>(result.ptr - buffer)});
        port.write(" ms\n");
    } else if (cmd == "ps" || cmd == "free") {
        port.diagnostics(cmd == "free");
    } else if (cmd == "exit") {
        return Action::quit;
    } else if (cmd == "reboot") {
#ifdef EVENINGOS_DEMO
        trial.reset();
        status();
#endif
        return Action::reset;
#ifdef EVENINGOS_DEMO
    } else if (cmd == "demo status") {
        status();
    } else if (cmd == "demo stage") {
        if (!trial.stage()) port.write("Busy: image already pending\n");
        status();
    } else if (cmd == "demo confirm") {
        if (!trial.confirm()) port.write("No running trial\n");
        status();
#endif
    } else if (!port.extension(cmd)) {
        port.write("Unknown command. Try help.\n");
    }
    return Action::keep;
}
}
