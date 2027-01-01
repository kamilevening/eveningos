#include <eveningos/branding.hpp>
#include <eveningos/session.hpp>
#ifdef EVENINGOS_WITH_VI
#include <eveningos/vi/commands.hpp>
#endif
#include <eveningos/system/commands.hpp>
#ifdef EVENINGOS_WITH_VFS
#include <eveningos/vfs/commands.hpp>
#endif
#include "board.hpp"
#include <cstdio>
#ifdef EVENINGOS_RESOURCE_PROBE
#include "esp_heap_caps.h"
#include "freertos/task.h"
#endif

namespace {
using namespace evening;

class SerialConsole final : public Terminal {
public:
    void write(std::string_view bytes) override {
        std::fwrite(bytes.data(), 1, bytes.size(), stdout);
    }
    int read_for(unsigned ms) override {
        unsigned char c;
        const auto ticks = pdMS_TO_TICKS(ms);
        const int count = uart_read_bytes(Board::uart, &c, 1, ticks ? ticks : 1);
        return count == 1 ? c : count == 0 ? timeout : error;
    }
    int read() override {
        unsigned char c;
        return uart_read_bytes(Board::uart, &c, 1, portMAX_DELAY) == 1 ? c : error;
    }
};

Session session(SerialConsole& port, [[maybe_unused]] Board& board) {
    const char* prompt = brand::prompt;
#ifdef EVENINGOS_WITH_CONFIG
    if (*board.settings.prompt) prompt = board.settings.prompt;
#endif
    Shell shell(port);
    constexpr auto required = Shell::builtin_count + system_command_count
#ifdef EVENINGOS_WITH_VFS
        + vfs::command_count
#endif
#ifdef EVENINGOS_WITH_VI
        + vi::command_count
#endif
        ;
    static_assert(Shell::capacity >= required, "Increase EVENINGOS_COMMAND_CAPACITY");
    if (!register_system(shell)) return Session::setup_error;
#ifdef EVENINGOS_WITH_VFS
    if (vfs::install(shell, *board.fs) != Registration::ok) return Session::setup_error;
#endif
    constexpr auto mode = InputMode::raw;
    static HistoryBuffer history;
    KeyReader keys(port);
#ifdef EVENINGOS_WITH_VI
    static vi::Workspace workspace;
    vi::Context editor{port, mode == InputMode::raw ? &keys : nullptr, *board.fs, workspace};
#ifdef EVENINGOS_WITH_CONFIG
    editor.rows = board.settings.vi_rows;
#endif
    if (vi::install(shell, editor) != Registration::ok) return Session::setup_error;
#endif
    port.write(brand::banner);
    return run_session(shell, port, mode, prompt, history, keys);
}
}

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
    SerialConsole port;
    while (runtime.state() == SystemState::running) {
        // Session bindings expire before the runtime releases the mounts.
        const auto end = session(port, board);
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
