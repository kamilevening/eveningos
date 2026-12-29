#include <eveningos/services/registry.hpp>
#include <eveningos/trial.hpp>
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

// Independent transition table. Check stage, reset and confirm from every
// reachable state with either slot confirmed, including rejected operations.
struct Row {
    Trial::State phase;
    char good, running;
    unsigned stage, reset, confirm;
};

bool trial() {
    using S = Trial::State;
    constexpr Row table[] = {
        {S::stable,  'A','A', 1,0,0}, {S::staged, 'A','A', 1,2,1},
        {S::testing, 'A','B', 2,0,3}, {S::stable, 'B','B', 4,3,3},
        {S::staged,  'B','B', 4,5,4}, {S::testing,'B','A', 5,3,0}
    };
    for (unsigned i = 0; i < 6; ++i) {
        Trial start;
        if (i >= 3) {
            if (!start.stage()) return false;
            start.reset();
            if (!start.confirm()) return false;
        }
        if (i % 3 && !start.stage()) return false;
        if (i % 3 == 2) start.reset();
        auto matches = [&](const Trial& t, unsigned index) {
            const auto& row = table[index];
            return t.state() == row.phase && t.running() == row.running && t.confirmed() == row.good;
        };
        if (!matches(start, i)) return false;
        Trial staged = start, reset = start, confirmed = start;
        const auto& row = table[i];
        if (staged.stage() != (row.stage != i) || !matches(staged, row.stage)) return false;
        reset.reset();
        if (!matches(reset, row.reset)) return false;
        if (confirmed.confirm() != (row.confirm != i) || !matches(confirmed, row.confirm)) return false;
    }
    return true;
}
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string_view test = argv[1];
    if (test == "trial") return !trial();
    if (test == "diamond") return !diamond();
    return 2;
}
