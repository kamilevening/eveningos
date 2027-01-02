#include "common/entry.hpp"
#include <eveningos/system/console.hpp>
#include <string>

namespace {
using namespace evening;
struct Port final : Terminal {
    std::string_view input;
    std::string output;
    void write(std::string_view text) override { output += text; }
    int read() override {
        if (input.empty()) return end;
        const auto byte = input.front();
        input.remove_prefix(1);
        return byte;
    }
};
}

// Exercise the same composition used by both platforms without a UART or tty.
TEST_ENTRY(composition)() {
    SystemStorage storage;
    SystemConsole console;
    Port port;
    if (console.run(port, storage, InputMode::cooked) != Session::setup_error ||
        !port.output.empty()) return 1;
    if (!storage.prepare()) return 2;
    port.input = "help\nwrite /tmp/msg ready\nreboot\n";
    if (console.run(port, storage, InputMode::cooked, false) != Session::reboot ||
        port.output.find("pwd - ") == std::string::npos ||
        port.output.find("exit - ") == std::string::npos) return 3;
#ifdef EVENINGOS_WITH_VI
    if (port.output.find("vi - ") == std::string::npos) return 4;
#else
    if (port.output.find("vi - ") != std::string::npos) return 5;
#endif
#if defined(EVENINGOS_WITH_SCRIPTING) && defined(EVENINGOS_WITH_VI)
    port.output.clear();
    port.input = "write /tmp/test.eos vi /tmp/msg\nrun /tmp/test.eos\necho alive\nexit\n";
    if (console.run(port, storage, InputMode::cooked, false) != Session::closed ||
        port.output.find("Interactive command only.\n/tmp/test.eos:1: command failed\nalive\n") ==
            std::string::npos) return 9;
#endif
    if (!storage.release() || !storage.prepare()) return 6;
    port.output.clear();
    port.input = "cat /tmp/msg\nexit\n";
    if (console.run(port, storage, InputMode::cooked, false) != Session::closed ||
        port.output.find("\nready\n") == std::string::npos) return 7;
    return storage.release() ? 0 : 8;
}
