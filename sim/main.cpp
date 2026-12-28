#include "../tests/services.hpp"
#include <eveningos/branding.hpp>
#include <eveningos/osal.hpp>
#include <eveningos/shell.hpp>
#include "FreeRTOS.h"
#include "task.h"
#include <cstdio>

using namespace evening;
struct Probe final : Console {
    bool version_seen = false;
    void write(std::string_view s) override {
        if (s == brand::version) version_seen = true;
        std::fwrite(s.data(), 1, s.size(), stdout);
    }
    void diagnostics(bool memory) override {
        if (memory) std::printf("FreeRTOS heap available: %zu bytes\n", xPortGetFreeHeapSize());
        else std::printf("FreeRTOS tasks: %u\n", unsigned(uxTaskGetNumberOfTasks()));
    }
};

static int result = 1;
static void exercise(void*) {
    Probe console;
    Shell shell(console);
    osal::reset_epoch();
    shell.execute("version");
    shell.execute("ps");
    shell.execute("free");
    osal::sleep_ms(21);
    shell.execute("uptime");
    if (console.version_seen && osal::uptime_ms() >= 30 &&
        shell.execute("reboot") == Action::reset) result = validation::check_services();
    vTaskEndScheduler();
    for (;;) {}
}

int main() {
    if (xTaskCreate(exercise, "probe", 8192, nullptr, 2, nullptr) != pdPASS) return 2;
    vTaskStartScheduler();
    return result;
}
