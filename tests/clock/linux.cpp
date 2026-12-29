#include <eveningos/osal.hpp>
#include <chrono>

int main() {
    using namespace evening::osal;
    using namespace std::chrono;
    reset_epoch();
    sleep_ms(0);
    const auto start = steady_clock::now();
    sleep_ms(5);
    const auto first = uptime_ms();
    if (steady_clock::now() - start < milliseconds(5) || first < 5) return 1;
    if (uptime_ms() < first) return 2;
    // Bound the new epoch by the actual elapsed interval, even on a busy host.
    const auto before = steady_clock::now();
    reset_epoch();
    const auto second = uptime_ms();
    const auto bound = duration_cast<milliseconds>(steady_clock::now() - before);
    if (milliseconds(second) > bound) return 3;
}
