#ifdef EVENINGOS_WITH_VFS
#include "../tests/vfs.hpp"
#endif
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
};

static Action memory(Console&, std::string_view, void*) {
    std::printf("FreeRTOS heap available: %zu bytes\n", xPortGetFreeHeapSize());
    return Action::keep;
}
static Action tasks(Console&, std::string_view, void*) {
    std::printf("FreeRTOS tasks: %u\n", unsigned(uxTaskGetNumberOfTasks()));
    return Action::keep;
}

static int result = 1;
static void exercise(void*) {
    Probe console;
    Shell shell(console);
    if (!register_system(shell) ||
        shell.add({"ps", "Task count", tasks}) != Registration::ok ||
        shell.add({"free", "Kernel heap", memory}) != Registration::ok) {
        vTaskEndScheduler();
        for (;;) {}
    }
    osal::reset_epoch();
    shell.execute("version");
    shell.execute("ps");
    shell.execute("free");
    osal::sleep_ms(21);
    shell.execute("uptime");
    if (console.version_seen && osal::uptime_ms() >= 30 &&
        shell.execute("reboot") == Action::reset) result = validation::check_services();
#ifdef EVENINGOS_WITH_VFS
    if (!result) result = validation::check_vfs();
#endif
    vTaskEndScheduler();
    for (;;) {}
}

int main() {
    if (xTaskCreate(exercise, "probe", 8192, nullptr, 2, nullptr) != pdPASS) return 2;
    vTaskStartScheduler();
    return result;
}
