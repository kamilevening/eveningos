#include "common/entry.hpp"
#include <eveningos/runtime.hpp>
#include <cstdio>
#include <string>
#include <type_traits>

using namespace evening;
static_assert(!std::is_copy_constructible_v<Runtime>);
static_assert(!std::is_move_constructible_v<Runtime>);
static_assert(!std::is_copy_constructible_v<Lifecycle>);
static_assert(!std::is_copy_assignable_v<Lifecycle>);

// Record clock reset, preparation, starts (A,B), stops (b,a), release and reset.
static std::string events;
namespace evening::osal {
#ifdef EVENINGOS_COMMON
// Deterministic test clock. Real delays are checked by the scheduler and UART tests.
std::uint64_t elapsed;
void reset_epoch() { events += 'T'; elapsed = 0; }
void sleep_ms(std::uint32_t ms) { elapsed += ms; }
std::uint64_t uptime_ms() { return elapsed; }
#else
void reset_epoch() { events += 'T'; }
#endif
}

struct Node final : Service {
    char id;
    bool good = true;
    explicit Node(char id) : id(id) {}
    bool start() override { events += id; return true; }
    bool healthy() const override { return good; }
    void stop() override { events += char(id - 'A' + 'a'); }
};

struct Platform final : RuntimeHooks {
    Runtime* runtime = nullptr;
    bool ready = true, clean = true;
    void check_guard(SystemState expected) {
        if (runtime->state() != expected || runtime->request(SystemRequest::shutdown) ||
            runtime->boot() || runtime->shutdown() || runtime->process()) events += '!';
    }
    bool prepare() override {
        check_guard(SystemState::starting);
        events += 'P';
        return ready;
    }
    void started() override {
        check_guard(SystemState::starting);
        events += 'S';
    }
    bool release() override {
        check_guard(SystemState::stopping);
        events += 'R';
        return clean;
    }
    void reboot() override {
        check_guard(SystemState::stopping);
        events += 'X';
    }
};

static int exercise() {
    Node driver('A'), client('B');
    Services<2> services;
    Platform board;
    Runtime system(services, &board);
    board.runtime = &system;
    if (!services.add("client", client, {&driver})) return 1;
    if (system.state() != SystemState::stopped || !system.shutdown() ||
        system.request(SystemRequest::reboot) || system.process() || !events.empty()) return 2;

    board.ready = false;
    if (system.boot().error != RuntimeError::prepare ||
        system.state() != SystemState::fault || events != "TPR") return 3;
    events.clear();
    board.ready = true;
    auto missing = system.boot();
    if (missing.error != RuntimeError::services || missing.cause != StartResult::missing ||
        !missing.service.empty() || events != "TPR") return 4;

    events.clear();
    client.good = false;
    if (!services.add("driver", driver)) return 5;
    auto failed = system.boot();
    if (failed.error != RuntimeError::services || failed.cause != StartResult::failed ||
        failed.service != "client" || events != "TPABbaR" || system.process()) return 6;

    events.clear();
    client.good = true;
    if (!system.boot() || system.state() != SystemState::running || system.boot() ||
        !system.process() || system.request(SystemRequest::none) ||
        !system.request(SystemRequest::reboot) || !system.request(SystemRequest::reboot) ||
        system.request(SystemRequest::shutdown) || events != "TPABS") return 7;
    events.clear();
    if (!system.process() || !system.process() || events != "baRXTPABS") return 8;

    // A failed release cancels reboot. A retry must only repeat release.
    events.clear();
    board.clean = false;
    if (!system.request(SystemRequest::reboot) ||
        system.process().error != RuntimeError::cleanup ||
        system.state() != SystemState::fault || system.boot() || system.process() ||
        system.request(SystemRequest::reboot) || events != "baR") return 9;
    board.clean = true;
    if (!system.shutdown() || !system.shutdown() || events != "baRR") return 10;

    // A successful teardown can still be followed by a failed new boot.
    events.clear();
    if (!system.boot() || !system.request(SystemRequest::reboot)) return 11;
    client.good = false;
    auto restart = system.process();
    if (restart.error != RuntimeError::services || restart.service != "client" ||
        system.state() != SystemState::fault || events != "TPABSbaRXTPABbaR") return 12;

    events.clear();
    board.clean = false;
    auto rollback = system.boot();
    if (rollback.error != RuntimeError::cleanup || rollback.service != "client" ||
        rollback.cause != StartResult::failed || system.boot() || events != "TPABbaR") return 13;
    board.clean = true;
    client.good = true;
    if (!system.shutdown() || !system.boot() || !system.request(SystemRequest::shutdown) ||
        !system.process() || system.state() != SystemState::stopped ||
        events != "TPABbaRRTPABSbaR") return 14;
    return 0;
}

// A client receives only the request interface. It cannot run the transition.
static bool request_only() {
    Runtime owner;
    Lifecycle& client = owner.lifecycle();
    if (client.request(SystemRequest::shutdown) || !owner.boot()) return false;
    if (!client.request(SystemRequest::reboot) || client.request(SystemRequest::shutdown) ||
        client.state() != SystemState::running || events != "T") return false;
    if (!owner.process() || events != "TT" || !client.request(SystemRequest::shutdown)) return false;
    return owner.process() && client.state() == SystemState::stopped;
}

TEST_ENTRY(runtime)() {
    events.clear();
    if (!request_only()) return 15;
    events.clear();
    const auto result = exercise();
    if (result) std::fprintf(stderr, "Runtime check %d failed, trace %s\n", result, events.c_str());
    return result;
}
