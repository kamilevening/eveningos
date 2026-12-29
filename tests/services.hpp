#pragma once
#include <eveningos/services/registry.hpp>

namespace validation {
using namespace evening;
struct Dummy final : Service {
    int& trace;
    int id;
    bool allowed = true, good = true;
    Dummy(int& log, int digit) : trace(log), id(digit) {}
    bool start() override { trace = trace*10+id; return allowed; }
    bool healthy() const override { return good; }
    void stop() override { trace = trace*10+id+4; }
};

inline int check_services() {
    int log = 0;
    Dummy a(log,1), b(log,2), c(log,3), d(log,4);
    Services<3> services;
    if (!services.add("c", c, {&a,&b}) || !services.add("b", b, {&a})) return 1;
    if (services.add("b", a) || services.add("other", b)) return 2;
    if (services.start() != StartResult::missing || log) return 3;
    if (!services.add("a", a) || services.add("d", d)) return 4;
    b.allowed = false;
    if (services.start() != StartResult::failed || log != 125) return 5;
    log = 0;
    b.allowed = true;
    b.good = false;
    if (services.start() != StartResult::failed || log != 1265) return 6;
    log = 0;
    b.good = true;
    if (services.start() != StartResult::ok || services.start() != StartResult::ok || log != 123) return 7;
    b.good = false;
    int faults = 0;
    services.inspect([&](std::string_view name, std::string_view state) {
        if (name == "b" && state == "fault") ++faults;
    });
    services.stop();
    services.stop();
    if (faults != 1 || log != 123765) return 8;
    Services<2> cycle;
    cycle.add("a", a, {&b});
    cycle.add("b", b, {&a});
    if (cycle.start() != StartResult::cycle || log != 123765) return 9;
    // Exercise selective rollback on the host and inside the kernel probe.
    log = 0;
    Services<3> partial;
    b.good = true;
    if (!partial.add("a", a) || !partial.add("b", b, {&a}) ||
        !partial.add("c", c, {&b}, false)) return 10;
    if (partial.start("a") != StartResult::ok || log != 1) return 11;
    c.allowed = false;
    if (partial.start("c") != StartResult::failed || log != 1236 ||
        partial.error_service() != "c") return 12;
    log = 0;
    c.allowed = true;
    if (partial.start("c") != StartResult::ok || log != 23) return 13;
    if (partial.stop("a") != StartResult::in_use || partial.error_service() != "b") return 14;
    if (partial.restart("b") != StartResult::in_use || log != 23) return 15;
    if (partial.restart("c") != StartResult::ok || log != 2373) return 16;
    log = 0;
    partial.stop();
    if (log != 765) return 17;
    log = 0;
    if (partial.start() != StartResult::ok || log != 12) return 18;
    partial.stop();
    if (log != 1265) return 19;

    // A disabled dependency is still required by an enabled service. A
    // subsequent boot skips both once the dependant is disabled as well.
    log = 0;
    Services<2> boot;
    if (!boot.add("client", b, {&a}) || !boot.add("driver", a, {}, false) ||
        boot.start() != StartResult::ok || log != 12) return 20;
    if (boot.set_enabled("client", false) != StartResult::ok ||
        boot.stop("driver") != StartResult::in_use || log != 12) return 21;
    boot.stop();
    if (log != 1265 || boot.start() != StartResult::ok || log != 1265) return 22;
    if (boot.start("missing") != StartResult::unknown || !boot.error_service().empty())
        return 23;
    return 0;
}
}
