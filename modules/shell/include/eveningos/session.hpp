#pragma once
#include <eveningos/shell.hpp>

namespace evening {
enum class Session { closed, reboot, input_error, setup_error };
enum class InputMode { cooked, raw };

// Only interactive ports need input. Command handlers still see just Console.
struct Terminal : Console {
    static constexpr int end = -1;
    static constexpr int error = -2;
    virtual int read() = 0; // unsigned byte, end, or error
    virtual void flush() {}
};

// Raw streams need local echo and editing. Cooked streams supply complete lines.
[[nodiscard]] Session run_session(Shell&, Terminal&, InputMode, std::string_view prompt);
}
