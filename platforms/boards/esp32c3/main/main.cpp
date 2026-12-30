#include <eveningos/branding.hpp>
#include <eveningos/runtime.hpp>
#include <eveningos/system/commands.hpp>
#include "driver/uart.h"
#include "esp_system.h"
#include <cstdio>

namespace {
using namespace evening;
constexpr auto uart = UART_NUM_0;

class Board final : public RuntimeHooks {
public:
    bool prepare() override {
        // ESP-IDF already configured the console pins and baud rate.
        installed = uart_driver_install(uart, 256, 0, 0, nullptr, 0) == ESP_OK;
        return installed;
    }
    bool release() override {
        if (installed && uart_driver_delete(uart) != ESP_OK) return false;
        installed = false;
        return true;
    }
    void reboot() override { esp_restart(); }
private:
    bool installed = false;
};

class SerialConsole final : public Console {
public:
    void write(std::string_view bytes) override {
        std::fwrite(bytes.data(), 1, bytes.size(), stdout);
    }

    Action read_command(Shell& shell) {
        write(brand::prompt);
        char line[95];
        std::size_t used = 0;
        bool invalid = false;
        for (;;) {
            char c;
            if (uart_read_bytes(uart, &c, 1, portMAX_DELAY) != 1) {
                write("\nUART read failed\n");
                return Action::quit;
            }
            const bool skip = after_cr && c == '\n';
            after_cr = c == '\r';
            if (skip) continue;
            if (c == '\r' || c == '\n') {
                write("\n");
                if (!invalid) return shell.execute({line, used});
                write("Invalid line (95 printable ASCII bytes max)\n");
                return Action::keep;
            }
            // Discard the entire invalid line, including any command suffix.
            if (invalid) continue;
            if (c == '\b' || c == 127) {
                if (used) {
                    --used;
                    write("\b \b");
                }
            } else if (used == sizeof line || (c != '\t' && (c < 32 || c > 126))) {
                invalid = true;
            } else {
                line[used++] = c;
                write({&c, 1});
            }
        }
    }
private:
    bool after_cr = false;
};

SystemRequest session() {
    SerialConsole console;
    Shell shell(console);
    if (!register_system(shell)) {
        console.write("Command registration failed\n");
        return SystemRequest::shutdown;
    }
    console.write(brand::banner);
    for (;;) {
        switch (console.read_command(shell)) {
        case Action::keep: break;
        case Action::reset: return SystemRequest::reboot;
        case Action::quit: return SystemRequest::shutdown;
        }
    }
}
}

// The existing ESP-IDF main task owns the runtime and UART.
extern "C" void app_main() {
    using namespace evening;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    Board board;
    Runtime runtime(&board);
    if (!runtime.boot()) {
        std::puts("EveningOS: boot failed");
        return;
    }
    while (runtime.state() == SystemState::running) {
        if (!runtime.request(session()) || !runtime.process()) {
            std::puts("EveningOS: transition failed");
            return;
        }
    }
    // Record separator distinguishes shutdown from printable shell output.
    std::puts("\036EveningOS: stopped");
}
