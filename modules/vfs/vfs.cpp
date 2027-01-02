#include <eveningos/vfs/layout.hpp>
#include <algorithm>

namespace evening::vfs {
bool Output::entry(View name, bool directory) const {
    if (visit) return visit(context, name, directory);
    (*this)(name);
    (*this)(directory ? "/\n" : "\n");
    return true;
}

Error CopySource::read(Output out) const {
    return volume.access(Op::read, path, {}, out);
}

View message(Error error) {
    switch (error) {
        case Error::ok: return "ok";
        case Error::invalid: return "invalid path";
        case Error::too_long: return "path too long";
        case Error::missing: return "not found";
        case Error::exists: return "already exists";
        case Error::not_dir: return "not a directory";
        case Error::is_dir: return "is a directory";
        case Error::not_empty: return "directory not empty";
        case Error::read_only: return "read only";
        case Error::busy: return "path in use";
        case Error::full: return "no space";
        case Error::too_large: return "file too large";
        case Error::cross_volume: return "cross-volume move";
        case Error::closed: return "closed file";
        case Error::mode: return "wrong open mode";
        case Error::unsupported: return "unsupported operation";
        case Error::handles: return "open file limit";
        case Error::scratch_conflict: return "save path occupied";
        case Error::io: return "I/O error";
    }
    return "unknown error";
}

static bool valid(View name) {
    return !name.empty() && name != "." && name != ".." &&
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") == View::npos;
}

bool Vfs::has_open_files() const {
    for (const auto& file : files)
        if (file.stream.owner) return true;
    return false;
}

Vfs::~Vfs() {
    assert(!has_open_files() && "A File must not outlive its Vfs");
    for (const auto& m : mounts)
        if (m.volume) m.volume->claimed = false;
}

Error Vfs::rollback(Error reason) {
    // Only used during installation on an initially empty VFS.
    for (auto& m : mounts) {
        if (m.volume) m.volume->claimed = false;
        m = {};
    }
    return reason;
}

Error Vfs::mount(View name, Volume& volume) {
    if (layout) {
        if (name == "data" || name == "flash") return Error::exists;
        for (auto root : Layout::roots) if (name == root) return Error::exists;
    }
    if (!valid(name)) return Error::invalid;
    if (name.size() >= mounts.front().name.size()) return Error::too_long;
    for (auto& m : mounts) {
        if (!m.volume) {
            // Claim only once all local checks have passed. Failed mounts
            // must leave both the slot and the volume available for retry.
            if (volume.claimed) return Error::busy;
            volume.claimed = true;
            std::copy(name.begin(), name.end(), m.name.begin());
            m.volume = &volume;
            return Error::ok;
        }
        if (name == m.name.data() || m.volume == &volume) return Error::exists;
    }
    return Error::full;
}

Error Vfs::list(View path, Output out) { return access(Op::list, path, {}, out); }

Error Vfs::read(View path, Output out) { return access(Op::read, path, {}, out); }

Error Vfs::write(View path, View bytes) { return access(Op::write, path, bytes, {}); }

Error Vfs::touch(View path) { return access(Op::touch, path, {}, {}); }

Error Vfs::visit(View path, Entries entries) {
    if (!entries.visit) return Error::invalid;
    return access(Op::list, path, {}, {nullptr, entries.context, entries.visit});
}

Error Vfs::mkdir(View path) { return access(Op::mkdir, path, {}, {}); }

Error Vfs::remove(View path) { return access(Op::remove, path, {}, {}); }

Error Vfs::cd(View path) { return access(Op::directory, path, {}, {}); }

Error Vfs::resolve(View path, Path& result) const {
    if (path.empty()) return Error::invalid;
    if (path.size() > max_path) return Error::too_long;
    auto& buffer = result.buffer;
    buffer = current;
    auto n = path.front() == '/' ? std::size_t{1} : length;
    // Keep directory intent before folding separators and dot components.
    // Otherwise "file/." could become a valid write target.
    const auto leaf = path.substr(path.rfind('/') + 1);
    result.directory_only = leaf.empty() || leaf == "." || leaf == "..";


    // Lexical resolution. No symbolic links or host filesystem paths.
    while (!path.empty()) {
        const auto end = path.find('/');
        const auto part = path.substr(0, end);
        path.remove_prefix(end == View::npos ? path.size() : end + 1);
        if (part.empty() || part == ".") continue;
        if (part == "..") {
            if (n == 1) return Error::invalid;
            while (n > 1 && buffer[n-1] != '/') --n;
            if (n > 1) --n;
            continue;
        }
        if (!valid(part)) return Error::invalid;
        if (n + (n > 1) + part.size() > max_path) return Error::too_long;
        if (n > 1) buffer[n++] = '/';
        std::copy(part.begin(), part.end(), buffer.begin() + n);
        n += part.size();
    }
    result.size = n;
    if (n == 1) return Error::ok;
    if (layout && layout->route(result)) return Error::ok;
    const auto name = result.full().substr(1, result.full().find('/', 1) - 1);
    for (const auto& m : mounts) {
        if (m.volume && name == m.name.data()) {
            result.volume = m.volume;
            result.prefix = name.size() + 2;
            return Error::ok;
        }
    }
    return Error::missing;
}

bool Vfs::busy(View full) const {
    return cwd().substr(0, full.size()) == full &&
           (length == full.size() || current[full.size()] == '/');
}

Error Vfs::prepare_parent(const Path& path) {
    return path.pending ? layout->prepare(path) : Error::ok;
}

Error Vfs::access(Op op, View path, View data, Output out) {
    Path p;
    const auto resolved = resolve(path, p);
    if (resolved != Error::ok) return resolved;
    if (p.directory_only && (op == Op::remove || op == Op::write || op == Op::touch))
        return Error::invalid;
    if (!p.volume) {
        if (op == Op::directory) length = 1;
        else if (op == Op::list) {
            if (layout) {
                layout->list(*this, out);
                return Error::ok;
            }
            for (const auto& m : mounts) {
                if (!m.volume) break;
                if (!out.entry(m.name.data(), true)) break;
            }
        } else return op == Op::read ? Error::is_dir : Error::read_only;
        return Error::ok;
    }
    if (p.root() && op != Op::list && op != Op::directory)
        return op == Op::read ? Error::is_dir : Error::read_only;
    if (op == Op::read && locked(p.full(), true)) return Error::busy;
    if ((op == Op::remove || op == Op::write || op == Op::touch) && locked(p.full()))
        return Error::busy;
    if (op == Op::remove && busy(p.full())) return Error::busy;
    if (p.directory_only && op == Op::read) return Error::is_dir;
    if (op == Op::mkdir || op == Op::touch || op == Op::write) {
        const auto rc = prepare_parent(p);
        if (rc != Error::ok) return rc;
    }
    const auto result = p.pending && p.root() ? Error::ok
                                              : p.volume->access(op, p.relative(), data, out);
    if (op == Op::directory && result == Error::ok) {
        current = p.buffer;
        length = p.size;
    }
    return result;
}

Error Vfs::move(View source, View destination) {
    Path from, to;
    auto error = resolve(source, from);
    if (error != Error::ok) return error;
    if (from.root()) return Error::read_only;
    if (busy(from.full()) || locked(from.full())) return Error::busy;
    error = resolve(destination, to);
    if (error != Error::ok) return error;
    if (!to.volume) return Error::read_only;
    if (to.volume != from.volume) return Error::cross_volume;
    auto& volume = *from.volume;
    if (from.directory_only) {
        error = volume.access(Op::directory, from.relative(), {}, {});
        if (error != Error::ok) return error;
    }
    error = Vfs::destination(from, to);
    if (error != Error::ok) return error;
    // Keep every descendant reachable after a directory move.
    return volume.rename(from.relative(), to.relative(), max_path - to.prefix);
}

Error Vfs::destination(const Path& from, Path& to) {
    if (from.full() == to.full()) return Error::exists;
    auto error = to.pending && to.root() ? Error::ok
                                         : to.volume->access(Op::directory, to.relative(), {}, {});
    if (error == Error::ok) {
        const auto base = from.full().substr(from.full().rfind('/') + 1);
        if (to.size + 1 + base.size() > max_path) return Error::too_long;
        to.buffer[to.size++] = '/';
        std::copy(base.begin(), base.end(), to.buffer.begin() + to.size);
        to.size += base.size();
        // Appending a basename to a legacy mount may select a projected root.
        if (layout) {
            Path expanded;
            error = resolve(to.full(), expanded);
            if (error != Error::ok) return error;
            if (expanded.root()) return Error::exists;
            to = expanded;
        }
    } else if (error == Error::not_dir) {
        return Error::exists;
    } else if (error != Error::missing || to.directory_only) {
        return error;
    }
    return prepare_parent(to);
}

Error Vfs::copy(View source, View target) {
    Path from, to;
    auto rc = resolve(source, from);
    if (rc != Error::ok) return rc;
    if (from.directory_only || from.root()) return Error::is_dir;
    if (locked(from.full(), true)) return Error::busy;
    rc = from.volume->access(Op::directory, from.relative(), {}, {});
    if (rc == Error::ok) return Error::is_dir;
    if (rc != Error::not_dir) return rc;
    rc = resolve(target, to);
    if (rc != Error::ok) return rc;
    if (!to.volume) return Error::read_only;
    rc = destination(from, to);
    if (rc != Error::ok) return rc;
    if (locked(to.full())) return Error::busy;
    return to.volume->create_from(to.relative(), {*from.volume, from.relative()});
}

Error Vfs::remove_tree(View path) {
    Path p;
    auto rc = resolve(path, p);
    if (rc != Error::ok) return rc;
    if (!p.volume || p.root()) return Error::read_only;
    if (p.directory_only) return Error::invalid;
    if (busy(p.full()) || locked(p.full())) return Error::busy;

    // After each removal reopen the parent. No live directory cursor spans
    // a mutation and the stack bound is independent of directory depth.
    const auto root = p.size;
    while (true) {
        rc = p.volume->access(Op::remove, p.relative(), {}, {});
        if (rc == Error::ok) {
            if (p.size == root) return Error::ok;
            p.size = p.full().rfind('/');
            continue;
        }
        if (rc != Error::not_empty) return rc;
        struct Child { Path& path; Error error; } child{p, Error::io};
        auto first = [](void* ctx, View name, bool) {
            auto& next = *static_cast<Child*>(ctx);
            auto& dest = next.path;
            if (!valid(name)) next.error = Error::invalid;
            else if (name.size() >= max_path - dest.size) next.error = Error::too_long;
            else {
                dest.buffer[dest.size++] = '/';
                std::copy(name.begin(), name.end(), dest.buffer.begin() + dest.size);
                dest.size += name.size();
                next.error = Error::ok;
            }
            return false;
        };
        rc = p.volume->access(Op::list, p.relative(), {}, {nullptr, &child, first});
        if (rc != Error::ok) return rc;
        if (child.error != Error::ok) return child.error;
    }
}
}

namespace evening::vfs {
Error Vfs::replace(View path, View bytes) {
    Path p;
    const auto result = resolve(path, p);
    if (result != Error::ok) return result;
    if (!p.volume || p.root()) return Error::read_only;
    if (p.directory_only) return Error::invalid;
    if (locked(p.full()) || busy(p.full())) return Error::busy;
    const auto rc = prepare_parent(p);
    if (rc != Error::ok) return rc;
    return p.volume->replace(p.relative(), bytes);
}
}
