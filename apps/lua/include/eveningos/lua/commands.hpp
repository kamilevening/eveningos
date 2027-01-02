#pragma once
#include <eveningos/commands/dispatcher.hpp>
#include <eveningos/vfs/vfs.hpp>

namespace evening::lua {
inline constexpr std::size_t command_count = 1;
[[nodiscard]] Registration install(Dispatcher&, vfs::Vfs&);
}
