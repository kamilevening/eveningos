#pragma once
#include <eveningos/commands/dispatcher.hpp>
#include <eveningos/vfs/vfs.hpp>

namespace evening::vfs {
inline constexpr std::size_t command_count = 10;
[[nodiscard]] Registration install(Dispatcher&, Vfs&);
}
