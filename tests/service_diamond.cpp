#include "common/entry.hpp"
#include <eveningos/services/registry.hpp>
#include <string>

namespace {
using namespace evening;

struct Node final : Service {
    std::string& log;
    char id;
    bool ok = true;
    Node(std::string& events, char label) : log(events), id(label) {}
    bool start() override { log += id; return true; }
    bool healthy() const override { return ok; }
    void stop() override { log += static_cast<char>('a' + (id - 'A')); }
};

bool diamond() {
    // Uppercase records starts, lowercase records stops. D depends on both
    // branches of the diamond. B already owns A when C fails its health check.
    std::string events;
    Node a(events, 'A'), b(events, 'B'), c(events, 'C'), d(events, 'D');
    Services<4> graph;
    if (!graph.add("top", d, {&b, &c}) || !graph.add("left", b, {&a}) ||
        !graph.add("right", c, {&a}) || !graph.add("base", a)) return false;
    if (graph.start("left") != StartResult::ok || events != "AB") return false;
    c.ok = false;
    if (graph.start("top") != StartResult::failed || graph.error_service() != "right" ||
        events != "ABCc") return false;
    c.ok = true;
    if (graph.start("top") != StartResult::ok || !graph.error_service().empty() ||
        events != "ABCcCD") return false;
    if (graph.stop("base") != StartResult::in_use ||
        graph.restart("right") != StartResult::in_use || events != "ABCcCD") return false;
    graph.stop();
    return events == "ABCcCDdcba";
}

}

TEST_ENTRY(service_diamond)() { return !diamond(); }
