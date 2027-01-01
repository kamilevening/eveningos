#include <eveningos/config.hpp>
#include <algorithm>

namespace evening::config {
namespace {
using vfs::View;
View trim(View s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

bool parse(View input, Settings& next) {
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
        if (value.empty()) return false;
        if (key == "prompt") {
            if (*next.prompt || value.size() > sizeof next.prompt - 2 ||
                value.find('\t') != View::npos) return false;
            std::copy(value.begin(), value.end(), next.prompt);
            next.prompt[value.size()] = ' ';
        } else if (key == "vi.rows") {
            if (next.vi_rows || value.size() > 2) return false;
            unsigned rows = 0;
            for (char c : value) {
                if (c < '0' || c > '9') return false;
                rows = rows * 10 + (c - '0');
            }
            if (!rows || rows > 22) return false;
            next.vi_rows = static_cast<std::uint8_t>(rows);
        } else return false;
    }
    return true;
}
}

static vfs::Error read_settings(vfs::Vfs& fs, Settings& settings, vfs::View path) {
    using vfs::Error;
    settings = {};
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
    Settings next{};
    if (!parse({bytes, size}, next)) return Error::invalid;
    settings = next;
    return Error::ok;
}

vfs::Error load(vfs::Vfs& fs, Settings& settings, vfs::View path) {
    const auto rc = read_settings(fs, settings, path);
    return rc == vfs::Error::missing ? vfs::Error::ok : rc;
}

vfs::Error load(vfs::Vfs& fs, Settings& settings) {
    const auto rc = read_settings(fs, settings, "/etc/eveningos.conf");
    if (rc != vfs::Error::missing) return rc;
    return load(fs, settings, "/flash/eveningos.conf");
}
}
