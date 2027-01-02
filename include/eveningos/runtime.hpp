#pragma once
#include <eveningos/lifecycle.hpp>
#include <eveningos/services/registry.hpp>

namespace evening {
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
    // Called once after successful preparation and service startup, before running.
    virtual void started() {}
    virtual bool release() { return true; }
    virtual void reboot() {}
protected:
    ~RuntimeHooks() = default;
};

// One owner task, after scheduler startup. The registry must be stopped
// initially. Keep all borrowed objects alive through shutdown().
class Runtime {
public:
    explicit Runtime(RuntimeHooks* platform = nullptr) : hooks(platform) {}
    explicit Runtime(ServiceRegistry& registry, RuntimeHooks* platform = nullptr)
        : services(&registry), hooks(platform) {}
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;

    Lifecycle& lifecycle() { return control; }
    SystemState state() const { return control.state(); }
    [[nodiscard]] bool request(SystemRequest action) { return control.request(action); }

    [[nodiscard]] RuntimeResult boot();
    [[nodiscard]] RuntimeResult shutdown();
    // Call outside the requesting callback, after releasing session resources.
    [[nodiscard]] RuntimeResult process();

private:
    ServiceRegistry* services = nullptr;
    RuntimeHooks* hooks;
    Lifecycle control;
    bool needs_release = false;

    RuntimeResult stop(bool reboot);
    RuntimeResult release(RuntimeResult result, bool reboot);
};
}
