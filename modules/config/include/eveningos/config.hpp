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

// Only the original owners opt into the combined file. Its unqualified keys
// and each dotted namespace are independent, as in the dedicated files.
template<class Settings>
void load_scoped(vfs::Vfs& fs, Settings& out, void (*warn)(const char*)) {
    using vfs::Error;
    auto rc = load(fs, Settings::path, out);
    if (rc != Error::missing) {
        if (rc != Error::ok && warn) warn(Settings::warning);
        return;
    }
    struct Legacy : Settings {
        bool accept(vfs::View key, vfs::View value) {
            const auto dot = key.find('.');
            const auto prefix = dot == vfs::View::npos ? vfs::View{} : key.substr(0, dot + 1);
            return prefix != Settings::legacy_prefix ||
                   Settings::accept(key.substr(prefix.size()), value);
        }
    } legacy{};
    rc = load(fs, "/etc/eveningos.conf", legacy);
    if (rc == Error::ok) out = legacy;
    else if (rc != Error::missing && warn) warn("Ignoring invalid boot configuration, using defaults");
}
}
