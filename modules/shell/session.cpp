#include <eveningos/session.hpp>

namespace evening {
Session run_session(Shell& shell, Terminal& port, InputMode mode, std::string_view prompt) {
    const bool raw = mode == InputMode::raw;
    bool after_cr = false;
    for (;;) {
        if (!prompt.empty()) port.write(prompt);
        port.flush();
        char line[96]; // 95 bytes plus an optional CR in cooked input
        std::size_t used = 0;
        bool invalid = false;
        int c;
        for (;;) {
            c = port.read();
            if (c == Terminal::error) return Session::input_error;
            if (c == Terminal::end) break;
            const bool skip = after_cr && c == '\n';
            after_cr = raw && c == '\r';
            if (skip) continue;
            if (after_cr || c == '\n') {
                if (raw) port.write("\n");
                break;
            }
            // Never dispatch the suffix of an invalid or overflowing command.
            if (invalid) continue;
            if (raw && (c == '\b' || c == 127)) {
                if (used) {
                    --used;
                    port.write("\b \b");
                }
            } else if (used == (raw ? 95 : 96) ||
                       (c < 32 && c != '\t' && c != '\r') || c > 126) {
                invalid = true;
            } else {
                line[used++] = static_cast<char>(c);
                if (raw) port.write({line + used - 1, 1});
            }
        }
        if (used && line[used-1] == '\r') --used;
        if (invalid || used > 95) {
            port.write("Invalid line (95 printable ASCII bytes max)\n");
        } else {
            const auto action = shell.execute({line, used});
            if (action == Action::quit) return Session::closed;
            if (action == Action::reset) return Session::reboot;
        }
        if (c == Terminal::end) return Session::closed;
    }
}
}
