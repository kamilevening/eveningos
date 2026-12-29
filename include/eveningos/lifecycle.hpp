#pragma once
#include <cstdint>

namespace evening {
enum class SystemState : std::uint8_t { stopped, starting, running, stopping, fault };
enum class SystemRequest : std::uint8_t { none, reboot, shutdown };

// Applications can request a transition. Only the owner drives it to completion.
class Lifecycle {
public:
    Lifecycle(const Lifecycle&) = delete;
    Lifecycle& operator=(const Lifecycle&) = delete;
    SystemState state() const { return phase; }
    [[nodiscard]] bool request(SystemRequest action);

private:
    friend class Runtime;
    Lifecycle() = default;
    SystemState phase = SystemState::stopped;
    SystemRequest pending = SystemRequest::none;

    bool begin_boot();
    void finish_boot(bool success);
    bool begin_stop();
    void finish_stop(bool success);
};
}
