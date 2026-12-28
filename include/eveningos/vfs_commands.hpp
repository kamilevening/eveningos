#pragma once
#include "shell.hpp"
#include "vfs.hpp"

namespace evening::vfs {
[[nodiscard]] Registration install(Shell&, Vfs&);
}
