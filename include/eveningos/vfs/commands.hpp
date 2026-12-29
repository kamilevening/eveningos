#pragma once
#include <eveningos/shell.hpp>
#include <eveningos/vfs/vfs.hpp>

namespace evening::vfs {
[[nodiscard]] Registration install(Shell&, Vfs&);
}
