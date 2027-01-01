#include <eveningos/vfs/layout.hpp>
#include <algorithm>

namespace evening::vfs {
Error Layout::Devices::access(Op op, View path, View, Output out) {
    if (path.empty()) {
        if (op == Op::list) out.entry("null", false);
        return Error::ok;
    }
    if (path != "null") return op == Op::directory || op == Op::read || op == Op::list
        ? Error::missing : Error::read_only;
    if (op == Op::directory || op == Op::list) return Error::not_dir;
    if (op == Op::read || op == Op::write) return Error::ok;
    return Error::read_only;
}

Error Layout::Devices::begin(Stream& stream, View path) {
    if (path != "null") return Error::missing;
    if (stream.mode == Mode::update) return Error::unsupported;
    return Error::ok;
}

Error Layout::install(Vfs& fs, Volume* ram, Volume* disk, Volume* proc) {
    if (fs.mounts.front().volume) return Error::busy;
    // Keep physical volumes exclusively owned. Multiple logical roots share
    // one backend, one handle budget and one lock namespace.
    struct Binding { View name; Volume* volume; };
    for (auto binding : {Binding{"tmp", ram}, Binding{"flash", disk},
                         Binding{"dev", &devices}, Binding{"proc", proc}}) {
        if (!binding.volume) continue;
        const auto rc = fs.mount(binding.name, *binding.volume);
        if (rc != Error::ok) return fs.rollback(rc);
    }
    storage = disk ? disk : ram;
    temporary = ram;
    persistent = disk != nullptr;
    exposed = pending = 0;
    for (unsigned i = 0; i < root_count; ++i) {
        auto* volume = roots[i] == "tmp" ? temporary : storage;
        if (!volume) continue;
        const auto rc = volume->access(Op::directory, roots[i], {}, {});
        // A legacy file named e.g. "etc" must remain recoverable via /flash.
        if (rc == Error::not_dir) continue;
        if (rc == Error::missing) pending |= 1u << i;
        else if (rc != Error::ok) return fs.rollback(rc);
        exposed |= 1u << i;
    }
    fs.layout = this;
    return Error::ok;
}

bool Layout::route(Vfs::Path& path) const {
    // Normalize aliases before checking locks or recording the working directory.
    auto key = path.full().substr(1);
    if (temporary && key.substr(0, key.find('/')) == "data") {
        auto& b = path.buffer;
        std::move(b.begin() + 5, b.begin() + path.size, b.begin() + 4);
        --path.size;
        std::copy_n("tmp", 3, b.begin() + 1);
        key = path.full().substr(1);
    }
    const bool legacy = persistent && key.substr(0, 6) == "flash/";
    if (legacy) key.remove_prefix(6);
    const auto name = key.substr(0, key.find('/'));
    for (unsigned i = 0; i < root_count; ++i) {
        if (!(exposed & (1u << i)) || name != roots[i]) continue;
        // /flash/tmp is legacy persistent data, never an alias for volatile RAM.
        if (legacy && name == "tmp") return false;
        if (legacy) {
            auto& b = path.buffer;
            std::move(b.begin() + 6, b.begin() + path.size, b.begin());
            path.size -= 6;
        }
        path.volume = roots[i] == "tmp" ? temporary : storage;
        path.prefix = 1;
        path.pending = pending & (1u << i);
        return true;
    }
    return false;
}

void Layout::list(const Vfs& fs, Output out) const {
    for (unsigned i = 0; i < root_count; ++i)
        if ((exposed & (1u << i)) && !out.entry(roots[i], true)) return;
    for (const auto& m : fs.mounts) {
        if (!m.volume) break;
        const View name = m.name.data();
        if (name != "flash" && name != "tmp" && !out.entry(name, true)) return;
    }
}

Error Layout::prepare(const Vfs::Path& path) {
    // Empty roots are virtual until their first child. Never allocate a
    // LittleFS directory merely to boot or inspect an existing image.
    const auto key = path.relative();
    const auto slash = key.find('/');
    if (slash == View::npos || slash != key.rfind('/')) return Error::missing;
    const auto rc = path.volume->access(Op::mkdir, key.substr(0, slash), {}, {});
    if (rc == Error::ok) pending &= ~path.pending;
    return rc;
}
}
