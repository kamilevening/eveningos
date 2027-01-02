#include <eveningos/system/console.hpp>
#include "platform.hpp"
#include <cstdio>
#ifdef EVENINGOS_RESOURCE_PROBE
#include "esp_heap_caps.h"
#include "freertos/task.h"
#endif

// Keep volume buffers off the ESP-IDF main task's stack.
extern "C" void app_main() {
    using namespace evening;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static Board board;
    Runtime runtime(&board);
    if (!runtime.boot()) {
        std::puts("\036EveningOS: boot failed");
        return;
    }
    auto& port = board.terminal;
    static SystemConsole console;
    while (runtime.state() == SystemState::running) {
        // Session bindings expire before the runtime releases the mounts.
        const auto end = console.run(port, board.storage, InputMode::raw);
        if (end == Session::setup_error) port.write("Command registration failed\n");
        if (end == Session::input_error) port.write("UART read failed\n");
#ifdef EVENINGOS_RESOURCE_PROBE
        // Capture before printing. printf itself can raise the stack high-water mark.
        const auto stack = uxTaskGetStackHighWaterMark(nullptr);
        const auto heap = heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
        std::printf("EveningOS resources stack_free=%u heap_free=%u\n",
                    unsigned(stack), unsigned(heap));
#endif
        const auto request = end == Session::reboot ? SystemRequest::reboot : SystemRequest::shutdown;
        if (!runtime.request(request) || !runtime.process()) {
            std::puts("\036EveningOS: transition failed");
            return;
        }
    }
    // Record separator distinguishes shutdown from printable shell output.
    std::puts("\036EveningOS: stopped");
}
