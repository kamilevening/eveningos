#pragma once
#include <eveningos/vfs/vfs.hpp>

namespace evening::config {
namespace detail {
using Accept = bool (*)(void*, vfs::View, vfs::View);
vfs::Error read(vfs::Vfs&, vfs::View path, void*, Accept);
vfs::Error read_scoped(vfs::Vfs&, vfs::View path, vfs::View prefix, void*, Accept,
                       const char* warning, void (*warn)(const char*));

template<class Settings>
bool accept(void* data, vfs::View key, vfs::View value) {
    return static_cast<Settings*>(data)->accept(key, value);
}
}

// The owner validates keys and copies any retained values. Views expire after
// parsing. Only a complete file replaces defaults, including on repeated loads.
// Preserve Error::missing so callers can distinguish absence from a bad file.
template<class Settings>
vfs::Error load(vfs::Vfs& fs, vfs::View path, Settings& out) {
    Settings next{};
    const auto rc = detail::read(fs, path, &next, detail::accept<Settings>);
    out = rc == vfs::Error::ok ? next : Settings{};
    return rc;
}

// Only the original owners opt into the combined file. Its unqualified keys
// and each dotted namespace are independent, as in the dedicated files.
template<class Settings>
void load_scoped(vfs::Vfs& fs, Settings& out, void (*warn)(const char*)) {
    Settings next{};
    const auto rc = detail::read_scoped(fs, Settings::path, Settings::legacy_prefix, &next,
                                        detail::accept<Settings>, Settings::warning, warn);
    out = rc == vfs::Error::ok ? next : Settings{};
}
}
