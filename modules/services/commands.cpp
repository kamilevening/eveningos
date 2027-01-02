#include <eveningos/services/commands.hpp>

namespace evening {
Action ServiceCommand::execute(ServiceTable& registry, Console& out, const Arguments& args) {
    const auto op = args[0];
    const auto name = args[1];
    auto result = StartResult::ok;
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
        out.write("Usage: service ");
        out.write(spec.operands.usage);
        out.write("\n");
        return Action::failed;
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
    return Action::failed;
}

Registration register_services(Dispatcher& dispatcher, ServiceTable& services) {
    return dispatcher.add(Command::bind<ServiceCommand>(services));
}
}
