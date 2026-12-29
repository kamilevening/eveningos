#pragma once
#include <eveningos/services/registry.hpp>
#include <eveningos/shell.hpp>

namespace evening {
// Optional shell adapter. The registry must outlive the command.
struct ServiceCommand {
    static constexpr CommandSpec spec{
        "service", "list | status/start/stop/restart [name] | enable/disable NAME", true};

    template<std::size_t Capacity>
    static Action execute(Services<Capacity>& registry, Console& out, std::string_view args) {
        const auto split = args.find_first_of(" \t");
        const auto op = args.substr(0, split);
        const auto pos = args.find_first_not_of(" \t", split);
        const auto name = pos == args.npos ? std::string_view{} : args.substr(pos);
        auto result = StartResult::ok;
        constexpr auto usage = "Usage: service list | status [name] | start/stop/restart [name] | enable/disable NAME\n";
        if (name.find_first_of(" \t") != name.npos) {
            out.write(usage);
            return Action::keep;
        }
        if (op == "start") {
            result = name.empty() ? registry.start() : registry.start(name);
        } else if (op == "stop") {
            if (name.empty()) registry.stop();
            else result = registry.stop(name);
        } else if (op == "restart") {
            if (name.empty()) {
                registry.stop();
                result = registry.start();
            } else result = registry.restart(name);
        } else if ((op == "enable" || op == "disable") && !name.empty()) {
            result = registry.set_enabled(name, op == "enable");
        } else if (op != "status" && !(op == "list" && name.empty())) {
            out.write(usage);
            return Action::keep;
        }

        if (result == StartResult::ok) {
            const bool found = registry.status([&](auto id, auto state, bool enabled) {
                out.write(id);
                out.write(" ");
                out.write(state);
                out.write(enabled ? " autostart=on\n" : " autostart=off\n");
            }, name);
            if (!found && !name.empty()) result = StartResult::unknown;
        }
        switch (result) {
            case StartResult::unknown: out.write("Unknown service: "); out.write(name); break;
            case StartResult::in_use: out.write("In use by "); out.write(registry.error_service()); break;
            case StartResult::failed: out.write("Startup failed: "); out.write(registry.error_service()); break;
            case StartResult::cycle: out.write("Dependency cycle"); break;
            case StartResult::missing: out.write("Missing dependency"); break;
            case StartResult::ok: return Action::keep;
        }
        out.write("\n");
        return Action::keep;
    }
};

template<std::size_t Capacity>
Registration register_services(Shell& shell, Services<Capacity>& services) {
    return shell.add(Command::bind<ServiceCommand>(services));
}
}
