#pragma once
#include <eveningos/shell.hpp>

namespace evening {
inline constexpr std::size_t system_command_count = 5;
[[nodiscard]] bool register_system(Shell& shell);
}
