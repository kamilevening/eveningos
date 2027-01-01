#pragma once
#include <eveningos/shell.hpp>
#include <eveningos/vfs/vfs.hpp>

namespace evening::vfs {
inline constexpr std::size_t command_count = 10;
[[nodiscard]] Registration install(Shell&, Vfs&);
}
