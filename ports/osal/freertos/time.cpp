#include <eveningos/osal.hpp>
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#else
#include "FreeRTOS.h"
#include "task.h"
#endif

namespace evening::osal {
constexpr std::uint64_t hz = configTICK_RATE_HZ;
static_assert(hz > 0 && hz <= 1000000, "Unsupported tick rate");
static TickType_t last;
static std::uint64_t elapsed;

void reset_epoch() {
    last = xTaskGetTickCount();
    elapsed = 0;
}

// Single reader. Sample at least once per counter wrap.
std::uint64_t uptime_ms() {
    const auto now = xTaskGetTickCount();
    elapsed += static_cast<TickType_t>(now - last);
    last = now;
    return elapsed / hz * 1000 + (elapsed % hz) * 1000 / hz;
}

void sleep_ms(std::uint32_t ms) {
    auto ticks = (ms * hz + 999) / 1000;
    constexpr std::uint64_t limit = portMAX_DELAY / 2;
    while (ticks) {
        const auto chunk = ticks > limit ? limit : ticks;
        vTaskDelay(static_cast<TickType_t>(chunk));
        ticks -= chunk;
    }
}
}
