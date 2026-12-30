#include "suite.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdio>

static void checks(void*) {
    if (run_common_checks() != 0) std::puts("TEST FAILURE");
    std::puts("\036EveningOS: stopped");
    vTaskDelete(nullptr);
}

extern "C" void app_main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // ESP-IDF measures task stack size in bytes. The RAM file model alone
    // holds a 16 KiB volume and a random engine on the stack.
    if (xTaskCreate(checks, "checks", 49152, nullptr, 2, nullptr) != pdPASS) {
        std::puts("Cannot start checks\n\036EveningOS: stopped");
    }
}
