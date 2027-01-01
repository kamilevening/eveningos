#pragma once
#include <eveningos/vfs/vfs.hpp>
#include <cstdint>

namespace evening::config {
struct Settings {
    // Leave unset values to the consumer's build defaults.
    char prompt[34]{}; // 32 printable characters, a space and terminator
    std::uint8_t vi_rows = 0;
};

// Reset on every boot. Missing files are normal. Reject a bad file as a unit.
vfs::Error load(vfs::Vfs&, Settings&);
vfs::Error load(vfs::Vfs&, Settings&, vfs::View path);
}
