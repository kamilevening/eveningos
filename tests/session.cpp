#include "common/entry.hpp"
#include <eveningos/session.hpp>
#include <string>

using namespace evening;

struct Port final : Terminal {
    std::string_view input;
    std::string output;
    int last = end;
    int read() override {
        if (input.empty()) return last;
        const auto c = static_cast<unsigned char>(input.front());
        input.remove_prefix(1);
        return c;
    }
    void write(std::string_view bytes) override { output += bytes; }
};

TEST_ENTRY(session)() {
    Port port;
    Shell shell(port);
    if (shell.add({"stop", "end", [](Console&, std::string_view, void*) {
        return Action::quit;
    }}) != Registration::ok) return 2;

    // Raw input echoes edits and consumes a CRLF pair as one line break.
    port.input = "\r\nstox\bp\r";
    if (run_session(shell, port, InputMode::raw, ">") != Session::closed ||
        port.output != ">\n>stox\b \bp\n" || !port.input.empty()) return 3;

    // An I/O failure must never execute even a complete-looking command.
    port.input = "stop";
    port.last = Terminal::error;
    port.output.clear();
    if (run_session(shell, port, InputMode::cooked, "") != Session::input_error ||
        !port.output.empty()) return 4;

    // EOF on a normal pipe still dispatches its last unterminated line.
    port.input = "unknown";
    port.last = Terminal::end;
    if (run_session(shell, port, InputMode::cooked, "") != Session::closed ||
        port.output != "Unknown command. Try help.\n") return 5;
    return 0;
}
