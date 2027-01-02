#pragma once
#include "driver/uart.h"
#include <eveningos/terminal.hpp>

namespace evening::idf {
class SerialConsole final : public Terminal {
    uart_port_t uart;
    bool installed = false;
public:
    explicit SerialConsole(uart_port_t port);
    SerialConsole(const SerialConsole&) = delete;
    SerialConsole& operator=(const SerialConsole&) = delete;

    // The platform selects and configures the UART pins and baud rate.
    bool start(int rx_bytes);
    bool stop();
    void write(std::string_view bytes) override;
    int read_for(unsigned ms) override;
    int read() override;
};
}
