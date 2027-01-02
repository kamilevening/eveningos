#pragma once
#include <eveningos/commands/dispatcher.hpp>
#include <eveningos/vi/editor.hpp>

namespace evening::vi {
inline constexpr std::size_t command_count = 1;
[[nodiscard]] Registration install(Dispatcher&, Context&, void (*warn)(const char*) = nullptr);
}
