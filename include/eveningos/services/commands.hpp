#pragma once
#include <eveningos/services/registry.hpp>
#include <eveningos/commands/dispatcher.hpp>

namespace evening {
// Optional command adapter. The registry must outlive the command.
struct ServiceCommand {
    static constexpr CommandSpec spec{
        "service", "Inspect or control services",
        {"list | status [name] | start/stop/restart [name] | enable/disable NAME", 0, 2}};

    template<std::size_t Capacity>
    static Action execute(Services<Capacity>& services, Console& out, const Arguments& args) {
        return execute(static_cast<ServiceTable&>(services), out, args);
    }
    static Action execute(ServiceTable&, Console&, const Arguments&);
};

Registration register_services(Dispatcher&, ServiceTable&);
template<std::size_t Capacity>
Registration register_services(Dispatcher& dispatcher, Services<Capacity>& services) {
    return register_services(dispatcher, static_cast<ServiceTable&>(services));
}
}
