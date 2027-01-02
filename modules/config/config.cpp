#include <eveningos/config.hpp>

namespace evening::config::detail {
namespace {
using vfs::View;
View trim(View s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

bool parse(View input, void* data, Accept accept) {
    while (!input.empty()) {
        const auto end = input.find('\n');
        auto line = input.substr(0, end);
        if (end != View::npos && !line.empty() && line.back() == '\r') line.remove_suffix(1);
        input.remove_prefix(end == View::npos ? input.size() : end + 1);
        for (unsigned char c : line)
            if ((c < 32 && c != '\t') || c > 126) return false;
        line = trim(line);
        if (line.empty() || line.front() == '#') continue;
        const auto eq = line.find('=');
        if (eq == View::npos) return false;
        const auto key = trim(line.substr(0, eq));
        const auto value = trim(line.substr(eq + 1));
        if (key.empty() || value.empty() || !accept(data, key, value)) return false;
    }
    return true;
}
}

vfs::Error read(vfs::Vfs& fs, vfs::View path, void* data, Accept accept) {
    using vfs::Error;
    auto file = fs.open(path);
    if (!file) return file.open_error();
    // Bound both stack use and boot-time I/O, even for a very large file.
    char bytes[256];
    const auto size = file.size();
    if (size > sizeof bytes) return Error::too_large;
    while (file.tell() < size) {
        const auto part = file.read(bytes + file.tell(), size - file.tell());
        if (part.error != Error::ok) return part.error;
        if (!part.count) return Error::io;
    }
    const auto rc = file.close();
    if (rc != Error::ok) return rc;
    return parse({bytes, size}, data, accept) ? Error::ok : Error::invalid;
}

vfs::Error read_scoped(vfs::Vfs& fs, View path, View prefix, void* data, Accept accept,
                       const char* warning, void (*warn)(const char*)) {
    using vfs::Error;
    auto rc = read(fs, path, data, accept);
    if (rc == Error::missing) {
        struct Scope { View prefix; void* settings; Accept accept; } scope{prefix, data, accept};
        rc = read(fs, "/etc/eveningos.conf", &scope, [](void* ctx, View key, View value) {
            auto& owner = *static_cast<Scope*>(ctx);
            const auto dot = key.find('.');
            const auto ns = dot == View::npos ? View{} : key.substr(0, dot + 1);
            return ns != owner.prefix || owner.accept(owner.settings, key.substr(ns.size()), value);
        });
        warning = "Ignoring invalid boot configuration, using defaults";
    }
    if (rc != Error::ok && rc != Error::missing && warn) warn(warning);
    return rc;
}
}
