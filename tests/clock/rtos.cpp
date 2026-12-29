#include "task.h"
#include <eveningos/osal.hpp>
#include <array>
#include <cstdio>

static TickType_t now;
static std::uint64_t delayed;
static bool bad_delay;

TickType_t xTaskGetTickCount() { return now; }
void vTaskDelay(TickType_t ticks) {
    if (!ticks || ticks > portMAX_DELAY / 2) bad_delay = true;
    delayed += ticks;
}

int main() {
    using namespace evening::osal;
    // Track absolute ticks independently, exposing only the low bits to the port.
    now = portMAX_DELAY - 2;
    reset_epoch();
    std::uint64_t total = 0;
    for (auto delta : std::array<TickType_t, 8>{0, 1, 1, 1, 9, portMAX_DELAY, 2, 1}) {
        now = static_cast<TickType_t>(now + delta);
        total += delta;
        const auto expected = total * 1000 / configTICK_RATE_HZ;
        if (uptime_ms() != expected || uptime_ms() != expected) {
            std::fprintf(stderr, "uptime mismatch after %llu ticks\n",
                         static_cast<unsigned long long>(total));
            return 1;
        }
    }
    reset_epoch();
    if (uptime_ms() != 0) return 2;
    for (auto ms : std::array<std::uint32_t, 10>{0, 1, 7, 8, 10, 999, 1000, 1001, 65536, UINT32_MAX}) {
        delayed = 0;
        sleep_ms(ms);
        // The smallest whole tick count covering the requested interval.
        const auto scaled = std::uint64_t(ms) * configTICK_RATE_HZ;
        if (bad_delay || delayed * 1000 < scaled ||
            (delayed && (delayed - 1) * 1000 >= scaled)) {
            std::fprintf(stderr, "invalid delay for %u ms\n", ms);
            return 3;
        }
    }
}
