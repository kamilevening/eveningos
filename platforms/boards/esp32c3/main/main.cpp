#include <eveningos/osal.hpp>
#include <eveningos/runtime.hpp>
#include <cstdio>

using namespace evening;

// ESP-IDF has already started FreeRTOS. Its main task owns the runtime.
extern "C" void app_main() {
    Runtime runtime;
    if (!runtime.boot() || runtime.state() != SystemState::running) {
        std::puts("EveningOS: boot failed");
        return;
    }
    std::puts("EveningOS: ESP32-C3 running");
    for (;;) {
        osal::sleep_ms(1000);
        std::printf("EveningOS: uptime %llu ms\n",
                    static_cast<unsigned long long>(osal::uptime_ms()));
    }
}
