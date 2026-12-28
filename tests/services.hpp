#pragma once
#include <eveningos/services.hpp>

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
    return 0;
}
}
