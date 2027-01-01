#pragma once
#include <eveningos/shell.hpp>
#include <eveningos/vfs/vfs.hpp>

namespace evening::vfs {
inline constexpr std::size_t command_count = 9;
[[nodiscard]] Registration install(Shell&, Vfs&);
}
