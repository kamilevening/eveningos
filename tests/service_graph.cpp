#include "common/entry.hpp"
#include <eveningos/services/registry.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>

namespace {
using namespace evening;

struct Node final : Service {
    std::string& log;
    char id;
    bool available = true;
    Node(std::string& log, char id) : log(log), id(id) {}
    bool start() override { log += id; return available; }
    bool healthy() const override { return true; }
    void stop() override { log += static_cast<char>(id - 'A' + 'a'); }
};

bool permutation(const std::array<unsigned,4>& order) {
    std::string log;
    Node a(log,'A'), b(log,'B'), c(log,'C'), d(log,'D');
    Node* nodes[] = {&a, &b, &c, &d};
    const char* names[] = {"a", "b", "c", "d"};
    Services<4> services;
    for (auto i : order) {
        std::array<Service*,3> deps{};
        if (i == 3) deps = {&a, &b, &c};
        if (!services.add(names[i], *nodes[i], deps, i == 3)) return false;
    }
    // Every dependency is disabled for autostart but required by D.
    if (services.start() != StartResult::ok || log.size() != 4 || log.back() != 'D') return false;
    const std::string started = log;
    auto prerequisites = started.substr(0, 3);
    std::sort(prerequisites.begin(), prerequisites.end());
    if (prerequisites != "ABC") return false;
    for (unsigned i = 0; i < 3; ++i)
        if (services.stop(names[i]) != StartResult::in_use ||
            services.error_service() != "d") return false;
    services.stop();
    std::string stopped;
    for (auto it = started.rbegin(); it != started.rend(); ++it)
        stopped += static_cast<char>(*it - 'A' + 'a');
    if (log != started + stopped) return false;
    log.clear();
    d.available = false;
    return services.start("d") == StartResult::failed && services.error_service() == "d" &&
           log == started + stopped.substr(1);
}

bool repeated_launch() {
    std::string log;
    Node a(log, 'A'), b(log, 'B'), c(log, 'C');
    Services<3> services;
    if (!services.add("c", c, {&b}) || !services.add("b", b, {&a}) ||
        !services.add("a", a) || services.start("a") != StartResult::ok) return false;
    c.available = false;
    if (services.start("c") != StartResult::failed || log != "ABCb") return false;
    c.available = true;
    if (services.start("c") != StartResult::ok) return false;
    services.stop();
    return log == "ABCbBCcba";
}

bool registration() {
    std::string log;
    Node a(log,'A'), b(log,'B'), c(log,'C');
    Services<3> services;
    if (services.add("", a) || services.add("bad name", a) || services.add("bad\tname", a) ||
        services.add({"a\0b",3}, a) || !services.add("a", a)) return false;
    if (services.start() != StartResult::ok || services.add("b", b)) return false;
    services.stop();
    if (!services.add("b", b, {&c}) || services.start() != StartResult::missing ||
        log != "Aa") return false;
    // Adding C after a failed plan must cause dependency resolution to run again.
    if (!services.add("c", c) || services.start() != StartResult::ok || log != "AaACB")
        return false;
    services.stop();
    Services<2> cycle;
    if (!cycle.add("a", a) || !cycle.add("b", b, {&b})) return false;
    return cycle.start("a") == StartResult::cycle && log == "AaACBbca";
}
}

TEST_ENTRY(service_graph)() {
    if (!repeated_launch()) return 3;
    if (!registration()) return 1;
    std::array<unsigned,4> order{0,1,2,3};
    do {
        if (!permutation(order)) {
            std::fprintf(stderr, "registration order %u%u%u%u failed\n",
                         order[0], order[1], order[2], order[3]);
            return 2;
        }
    } while (std::next_permutation(order.begin(), order.end()));
    return 0;
}
