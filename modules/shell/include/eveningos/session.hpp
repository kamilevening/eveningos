#pragma once
#include <eveningos/shell.hpp>

namespace evening {
enum class Session { closed, reboot, input_error, setup_error, next };
enum class InputMode { cooked, raw };

// Raw streams need local echo and editing. Cooked streams supply complete lines.
[[nodiscard]] Session run_session(Shell&, Terminal&, InputMode, std::string_view prompt);
}
