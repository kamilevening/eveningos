#ifdef EVENINGOS_FLASH
#include "../common/persistence.hpp"
#endif
#ifdef EVENINGOS_WITH_VFS
#include "../vfs.hpp"
#endif
#include "../services.hpp"
#include <eveningos/branding.hpp>
#include <eveningos/runtime.hpp>
#include <eveningos/osal.hpp>
#include <eveningos/commands/dispatcher.hpp>
#include <eveningos/system/commands.hpp>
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

struct Memory {
    static constexpr CommandSpec spec{"free", "Kernel heap"};
    static Action execute(Console& out, std::string_view) {
        char text[80];
        std::snprintf(text, sizeof text, "FreeRTOS heap available: %zu bytes\n", xPortGetFreeHeapSize());
        out.write(text);
        return Action::keep;
    }
};
struct Tasks {
    static constexpr CommandSpec spec{"ps", "Task count"};
    static Action execute(Console& out, std::string_view) {
        char text[80];
        std::snprintf(text, sizeof text, "FreeRTOS tasks: %u\n", unsigned(uxTaskGetNumberOfTasks()));
        out.write(text);
        return Action::keep;
    }
};

static bool console_probe() {
    Probe console;
    Dispatcher shell(console);
    if (!register_system(shell) ||
        shell.add(Command::bind<Tasks>()) != Registration::ok ||
        shell.add(Command::bind<Memory>()) != Registration::ok) return false;
    shell.execute("version");
    shell.execute("ps");
    shell.execute("free");
    osal::sleep_ms(21);
    shell.execute("uptime");
    return console.version_seen && osal::uptime_ms() >= 30 &&
           shell.execute("reboot") == Action::reset;
}

static int result = 1;
static void exercise(void*) {
    Runtime runtime;
    if (runtime.boot() && console_probe() && runtime.request(SystemRequest::reboot) &&
        runtime.process()) result = validation::check_services();
#ifdef EVENINGOS_WITH_VFS
    if (!result) result = validation::check_vfs();
#endif
#ifdef EVENINGOS_FLASH
    if (!result) result = validation::check_flash();
#endif
    if (!runtime.shutdown()) result = 1;
    vTaskEndScheduler();
    for (;;) {}
}

int main() {
    if (xTaskCreate(exercise, "probe", 8192, nullptr, 2, nullptr) != pdPASS) return 2;
    vTaskStartScheduler();
    return result;
}
