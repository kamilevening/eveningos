#include <esp-idf/platform.hpp>

extern "C" void app_main() {
    // Keep the volume buffers off the ESP-IDF main task stack.
    static evening::idf::Platform platform({UART_NUM_0, 256, "evening"});
    platform.run();
}
