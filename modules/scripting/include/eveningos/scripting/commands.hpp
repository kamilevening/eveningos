#pragma once
#include <eveningos/shell.hpp>
#include <eveningos/vfs/vfs.hpp>

namespace evening::scripting {
inline constexpr std::size_t command_count = 1;
[[nodiscard]] Registration install(Shell&, vfs::Vfs&);
}
