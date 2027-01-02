#include <eveningos/scripting/engine.hpp>

namespace evening::scripting {
using vfs::View;

Engine::Engine(Dispatcher& commands, vfs::Vfs& files, Console& output)
    : dispatcher(commands), fs(files), out(output) {}

bool Engine::error(View path, unsigned line, View reason) {
    out.write(path);
    if (line) {
        char digits[10];
        auto* end = digits + sizeof digits;
        auto* p = end;
        do {
            *--p = static_cast<char>('0' + line % 10);
            line /= 10;
        } while (line);
        out.write(":");
        out.write({p, static_cast<std::size_t>(end - p)});
    }
    out.write(": ");
    out.write(reason);
    out.write("\n");
    return false;
}

bool Engine::run(View path, bool optional) {
    if (path.size() < 4 || path.substr(path.size() - 4) != ".eos")
        return error(path, 0, "expected .eos");
    if (depth == max_depth) return error(path, 0, "nesting limit");
    auto file = fs.open(path);
    if (!file) {
        if (optional && file.open_error() == vfs::Error::missing) return true;
        return error(path, 0, vfs::message(file.open_error()));
    }
    if (file.size() > max_source) return error(path, 0, "script too large");
    if (!depth) remaining = max_commands;
    ++depth;
    const bool ok = execute(file, path);
    --depth;
    if (file && file.close() != vfs::Error::ok) return error(path, 0, "close failed");
    return ok;
}

bool Engine::execute(vfs::File& file, View path) {
    unsigned number = 1;
    char line[Arguments::limit + 1];
    std::size_t used = 0;
    auto dispatch = [&] {
        const View text(line, used);
        const auto first = text.find_first_not_of(" \t");
        if (first == View::npos || text[first] == '#') return true;
        if (!remaining) return error(path, number, "command limit");
        --remaining;
        return dispatcher.execute_script(text) == Action::keep ||
               error(path, number, "command failed");
    };

    bool cr = false;
    while (file && file.tell() < file.size()) {
        char bytes[96];
        const auto part = file.read(bytes, sizeof bytes);
        if (part.error != vfs::Error::ok || !part.count) return error(path, number, "read failed");
        // Free the handle once buffered, including on one-handle targets.
        if (file.tell() == file.size() && file.close() != vfs::Error::ok)
            return error(path, number, "close failed");
        for (std::size_t i = 0; i < part.count; ++i) {
            const unsigned char c = bytes[i];
            if (cr && c != '\n') return error(path, number, "invalid line ending");
            cr = c == '\r';
            if (cr) continue;
            if (c == '\n') {
                if (!dispatch()) return false;
                ++number;
                used = 0;
            } else {
                if (c != '\t' && (c < 32 || c > 126)) return error(path, number, "invalid byte");
                if (used == Arguments::limit) return error(path, number, "line too long");
                line[used++] = static_cast<char>(c);
            }
        }
    }
    if (cr) return error(path, number, "invalid line ending");
    return !used || dispatch();
}
}
