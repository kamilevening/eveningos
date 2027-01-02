#include "terminal.hpp"
#include "sdkconfig.h"
#include <cstdio>

namespace evening::idf {

SerialConsole::SerialConsole(uart_port_t port) : uart(port) {}

bool SerialConsole::start(int rx_bytes) {
    if (installed || uart_driver_install(uart, rx_bytes, 0, 0, nullptr, 0) != ESP_OK)
        return false;
    installed = true;
    return true;
}

bool SerialConsole::stop() {
    if (installed && uart_driver_delete(uart) != ESP_OK) return false;
    installed = false;
    return true;
}

void SerialConsole::write(std::string_view bytes) {
    if (bytes.empty()) return;
#if defined(CONFIG_ESP_CONSOLE_UART_NUM)
    // Preserve the SDK console's configured line endings.
    if (uart == CONFIG_ESP_CONSOLE_UART_NUM) {
        std::fwrite(bytes.data(), 1, bytes.size(), stdout);
        return;
    }
#endif
    uart_write_bytes(uart, bytes.data(), bytes.size());
}

int SerialConsole::read_for(unsigned ms) {
    unsigned char c;
    const auto ticks = pdMS_TO_TICKS(ms);
    const int count = uart_read_bytes(uart, &c, 1, ticks ? ticks : 1);
    return count == 1 ? c : count == 0 ? timeout : error;
}

int SerialConsole::read() {
    unsigned char c;
    return uart_read_bytes(uart, &c, 1, portMAX_DELAY) == 1 ? c : error;
}
}
