#include <eveningos/lifecycle.hpp>

namespace evening {
bool Lifecycle::request(SystemRequest action) {
    if (phase != SystemState::running ||
        (action != SystemRequest::reboot && action != SystemRequest::shutdown)) return false;
    // Repeated requests coalesce. A conflicting request cannot replace one.
    if (pending != SystemRequest::none && pending != action) return false;
    pending = action;
    return true;
}

bool Lifecycle::begin_boot() {
    if (phase != SystemState::stopped && phase != SystemState::fault)
        return false;
    phase = SystemState::starting;
    return true;
}

void Lifecycle::finish_boot(bool success) {
    phase = success ? SystemState::running : SystemState::stopping;
}

bool Lifecycle::begin_stop() {
    if (phase != SystemState::running && phase != SystemState::fault) return false;
    phase = SystemState::stopping;
    pending = SystemRequest::none;
    return true;
}

void Lifecycle::finish_stop(bool success) {
    phase = success ? SystemState::stopped : SystemState::fault;
}
}
