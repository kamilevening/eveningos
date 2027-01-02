#pragma once
#include <eveningos/shell.hpp>
#include <eveningos/vi/editor.hpp>

namespace evening::vi {
inline constexpr std::size_t command_count = 1;
[[nodiscard]] Registration install(Shell&, Context&, void (*warn)(const char*) = nullptr);
}
