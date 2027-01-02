#pragma once
#include <eveningos/vfs/vfs.hpp>

namespace evening::config {
namespace detail {
using Accept = bool (*)(void*, vfs::View, vfs::View);
vfs::Error read(vfs::Vfs&, vfs::View path, void*, Accept);
}

// The owner validates keys and copies any retained values. Views expire after
// parsing. Only a complete file replaces defaults, including on repeated loads.
// Preserve Error::missing so callers can distinguish absence from a bad file.
template<class Settings>
vfs::Error load(vfs::Vfs& fs, vfs::View path, Settings& out) {
    Settings next{};
    const auto rc = detail::read(fs, path, &next,
        [](void* data, vfs::View key, vfs::View value) {
            return static_cast<Settings*>(data)->accept(key, value);
        });
    out = rc == vfs::Error::ok ? next : Settings{};
    return rc;
}
}
