#include <eveningos/scripting/engine.hpp>
#include <cstring>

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
    if (!depth) {
        remaining = max_commands;
        for (auto& binding : bindings) binding.name[0] = 0;
    }
    ++depth;
    const bool ok = execute(file, path);
    --depth;
    if (file && file.close() != vfs::Error::ok) return error(path, 0, "close failed");
    return ok;
}

bool Engine::lookup(const void* context, View name, View& value) {
    for (const auto& binding : static_cast<const Engine*>(context)->bindings) {
        if (name == binding.name) {
            value = binding.value;
            return true;
        }
    }
    return false;
}

// Control flow belongs to one file. A child may share variables but cannot
// close a block opened by its caller.
struct Engine::Conditions {
    struct Block { bool active, seen_else; };
    Block blocks[max_conditions];
    unsigned count = 0;
    bool active() const { return !count || blocks[count - 1].active; }
};

bool Engine::directive(View path, unsigned number, View text, Conditions& flow, bool& invoke) {
    invoke = false;
    const auto split = text.find_first_of(" \t");
    const auto word = text.substr(0, split);
    const auto tail = split == View::npos ? View{} : text.substr(split);
    const Variables vars{this, lookup};
    if (word == "else" || word == "endif") {
        if (!flow.count || !tail.empty()) return error(path, number, "invalid branch");
        auto& block = flow.blocks[flow.count - 1];
        if (word == "endif") {
            --flow.count;
        } else {
            if (block.seen_else) return error(path, number, "duplicate else");
            block.seen_else = true;
            const bool parent = flow.count == 1 || flow.blocks[flow.count - 2].active;
            block.active = parent && !block.active;
        }
        return true;
    }
    if (word == "if") {
        if (flow.count == max_conditions) return error(path, number, "condition limit");
        bool take = false;
        if (flow.active()) {
            Arguments args;
            const auto rc = args.decode({"", 3, 3}, tail, vars);
            if (rc == Arguments::Result::variable) return error(path, number, "undefined variable");
            if (rc != Arguments::Result::ok || (args[1] != "==" && args[1] != "!="))
                return error(path, number, "expected if LEFT == RIGHT or if LEFT != RIGHT");
            take = (args[0] == args[2]) == (args[1] == "==");
        }
        flow.blocks[flow.count++] = {take, false};
        return true;
    }
    if (!flow.active()) return true;
    if (word == "set") {
        Arguments args;
        const auto rc = args.decode({"", 2, 2, true}, tail, vars);
        if (rc == Arguments::Result::variable) return error(path, number, "undefined variable");
        if (rc != Arguments::Result::ok || !Variables::valid_name(args[0]))
            return error(path, number, "expected set NAME VALUE");
        if (args[0].size() > max_name || args[1].size() > max_value)
            return error(path, number, "variable too long");
        for (auto& binding : bindings) {
            if (*binding.name && args[0] != binding.name) continue;
            std::memcpy(binding.name, args[0].data(), args[0].size() + 1);
            std::memcpy(binding.value, args[1].data(), args[1].size() + 1);
            return true;
        }
        return error(path, number, "variable limit");
    }
    invoke = true;
    return true;
}

bool Engine::execute(vfs::File& file, View path) {
    Conditions flow;
    unsigned number = 1;
    char line[Arguments::limit + 1];
    std::size_t used = 0;
    auto dispatch = [&] {
        const View text(line, used);
        const auto first = text.find_first_not_of(" \t");
        if (first == View::npos || text[first] == '#') return true;
        if (!remaining) return error(path, number, "command limit");
        --remaining;
        const auto last = text.find_last_not_of(" \t");
        const auto command = text.substr(first, last - first + 1);
        // Release directive parsing scratch before a nested run enters the dispatcher.
        bool invoke;
        if (!directive(path, number, command, flow, invoke)) return false;
        return !invoke || dispatcher.execute_script(command, {this, lookup}) == Action::keep ||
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
    if (used && !dispatch()) return false;
    return !flow.count || error(path, number, "missing endif");
}
}
