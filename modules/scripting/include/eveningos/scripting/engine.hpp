#pragma once
#include <eveningos/terminal.hpp>
#include <eveningos/vfs/vfs.hpp>

namespace evening::scripting {
enum class Result { ok, missing, io, extension, too_large, syntax, runtime, memory, limit };
inline constexpr std::size_t max_source = 4096;
inline constexpr std::size_t max_heap = 32 * 1024;
inline constexpr int max_instructions = 50000;

// One fresh interpreter per call. The caller owns the filesystem and output.
[[nodiscard]] Result execute(vfs::Vfs&, vfs::View path, Console&);
void report(Result, vfs::View path, Console&);
}
