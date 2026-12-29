#pragma once
#include <eveningos/osal.hpp>
#include <eveningos/services/registry.hpp>

namespace evening {
enum class SystemState : std::uint8_t { stopped, starting, running, stopping, fault };
enum class SystemRequest : std::uint8_t { none, reboot, shutdown };
enum class RuntimeError : std::uint8_t { ok, invalid_state, prepare, services, cleanup };

struct RuntimeResult {
    RuntimeError error = RuntimeError::ok;
    StartResult cause = StartResult::ok;
    std::string_view service{};
    explicit operator bool() const { return error == RuntimeError::ok; }
};

// Borrowed platform resources. release() must handle partial preparation and
// may be retried after failure. A returning reboot() selects a logical reboot.
struct RuntimeHooks {
    virtual bool prepare() { return true; }
    virtual bool release() { return true; }
    virtual void reboot() {}
protected:
    ~RuntimeHooks() = default;
};

// One owner task, after scheduler startup. Supply a stopped registry and keep
// it and the hooks alive through shutdown(). No shell or worker task required.
template<std::size_t Capacity>
class Runtime {
    Services<Capacity>& services;
    RuntimeHooks* hooks;
    SystemState phase = SystemState::stopped;
    SystemRequest pending = SystemRequest::none;
    bool needs_release = false;

    RuntimeResult finish(RuntimeResult result, bool reboot = false) {
        const bool running = phase == SystemState::running;
        phase = SystemState::stopping;
        pending = SystemRequest::none;
        if (running) services.stop();
        if (needs_release) {
            if (hooks->release()) needs_release = false;
            else result.error = RuntimeError::cleanup;
        }
        if (result && reboot && hooks) hooks->reboot();
        phase = result ? SystemState::stopped : SystemState::fault;
        return result;
    }

public:
    explicit Runtime(Services<Capacity>& registry, RuntimeHooks* platform = nullptr)
        : services(registry), hooks(platform) {}
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;

    SystemState state() const { return phase; }

    [[nodiscard]] RuntimeResult boot() {
        if (needs_release || (phase != SystemState::stopped && phase != SystemState::fault))
            return {RuntimeError::invalid_state};
        phase = SystemState::starting;
        osal::reset_epoch();
        if (hooks) {
            needs_release = true;
            if (!hooks->prepare()) return finish({RuntimeError::prepare});
        }

        // The registry has already stopped newly started services on failure.
        const auto cause = services.start();
        if (cause != StartResult::ok)
            return finish({RuntimeError::services, cause, services.error_service()});
        phase = SystemState::running;
        return {};
    }

    [[nodiscard]] RuntimeResult shutdown() {
        if (phase == SystemState::stopped) return {};
        if (phase != SystemState::running && phase != SystemState::fault)
            return {RuntimeError::invalid_state};
        return finish({});
    }

    // Defer until the owner is outside the requesting callback. An accepted
    // request cannot be replaced by a different one before process().
    [[nodiscard]] bool request(SystemRequest action) {
        if (phase != SystemState::running ||
            (action != SystemRequest::reboot && action != SystemRequest::shutdown) ||
            (pending != SystemRequest::none && pending != action)) return false;
        pending = action;
        return true;
    }

    [[nodiscard]] RuntimeResult process() {
        if (phase != SystemState::running) return {RuntimeError::invalid_state};
        if (pending == SystemRequest::none) return {};
        const bool reboot = pending == SystemRequest::reboot;
        const auto result = finish({}, reboot);
        if (!result || !reboot) return result;
        return boot();
    }
};
}
