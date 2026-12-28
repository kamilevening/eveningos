#include <eveningos/osal.hpp>
#include <chrono>
#include <thread>

namespace evening::osal {
using Clock = std::chrono::steady_clock;
static Clock::time_point epoch;
void reset_epoch() { epoch = Clock::now(); }
std::uint64_t uptime_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-epoch).count();
}
void sleep_ms(std::uint32_t ms) {
    if (ms) std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}
}
