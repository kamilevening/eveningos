#include <eveningos/vfs.hpp>
#include <algorithm>

namespace evening::vfs {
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
        case Error::io: return "I/O error";
    }
    return "unknown error";
}

static bool valid(View name) {
    return !name.empty() && name != "." && name != ".." &&
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") == View::npos;
}

Error Vfs::mount(View name, Volume& volume) {
    if (!valid(name)) return Error::invalid;
    if (name.size() >= mounts.front().name.size()) return Error::too_long;
    for (auto& m : mounts) {
        if (!m.volume) {
            std::copy(name.begin(), name.end(), m.name.begin());
            m.volume = &volume;
            return Error::ok;
        }
        if (name == m.name.data() || m.volume == &volume) return Error::exists;
    }
    return Error::full;
}

Error Vfs::cd(View path) { return access(Op::directory, path, {}, {}); }

Error Vfs::access(Op op, View path, View data, Output out) {
    if (path.empty()) return Error::invalid;
    if (path.size() > max_path) return Error::too_long;
    auto buffer = current;
    auto n = path.front() == '/' ? std::size_t{1} : length;
    const auto leaf = path.substr(path.rfind('/') + 1);
    const bool directory_only = leaf.empty() || leaf == "." || leaf == "..";
    if (directory_only && (op == Op::remove || op == Op::write)) return Error::invalid;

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
    const View full{buffer.data(), n};
    if (n == 1) {
        if (op == Op::directory) length = 1;
        else if (op == Op::list) {
            for (const auto& m : mounts) {
                if (!m.volume) break;
                out(m.name.data());
                out("/\n");
            }
        } else return op == Op::read ? Error::is_dir : Error::read_only;
        return Error::ok;
    }
    const auto slash = full.find('/', 1);
    const auto name = full.substr(1, slash-1);
    const auto relative = slash == View::npos ? View{} : full.substr(slash+1);
    for (const auto& m : mounts) {
        if (!m.volume || name != m.name.data()) continue;
        if (relative.empty() && op != Op::list && op != Op::directory)
            return op == Op::read ? Error::is_dir : Error::read_only;
        if (op == Op::remove && cwd().substr(0,n) == full &&
            (length == n || current[n] == '/')) return Error::busy;
        if (directory_only && op == Op::read) return Error::is_dir;
        const auto result = m.volume->access(op, relative, data, out);
        if (op == Op::directory && result == Error::ok) {
            current = buffer;
            length = n;
        }
        return result;
    }
    return Error::missing;
}
}
