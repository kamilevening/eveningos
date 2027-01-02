#include "editor.hpp"
#include <algorithm>

namespace evening::vi {

Editor::Editor(Context& c, std::string_view name) : ctx(c), path(name), text(c.workspace) {}

void Editor::clamp() {
    if (mode != Mode::insert && pos == text.end(pos) && pos > text.start(pos)) --pos;
}

void Editor::insert(char c) {
    if (!text.insert(pos, c)) {
        message = "Buffer full";
        return;
    }
    ++pos;
    dirty = true;
    update = c == '\n' ? Update::screen : Update::line;
}

void Editor::erase(std::size_t offset, std::size_t count) {
    if (!count) return;
    update = count > 1 || text[offset] == '\n' ? Update::screen : Update::line;
    text.erase(offset, count);
    pos = offset;
    dirty = true;
    clamp();
}

void Editor::normal(char c) {
    const auto begin = text.start(pos), end = text.end(pos);
    const auto prefix = pending;
    pending = 0;
    if (prefix == 'g' && c == 'g') { pos = 0; return; }
    if (prefix == 'd' && c == 'd') {
        if (end < text.size()) {
            erase(begin, end - begin + 1);
            if (begin && begin == text.size()) pos = text.start(begin - 1);
        } else if (begin) {
            erase(begin - 1, end - begin + 1);
            pos = text.start(pos);
        } else erase(0, end);
        update = Update::screen;
        return;
    }
    switch (c) {
    case 'g': case 'd': pending = c; break;
    case 'i': mode = Mode::insert; break;
    case 'a': if (pos < end) ++pos; mode = Mode::insert; break;
    case 'o':
        if (text.size() == Buffer::capacity) { message = "Buffer full"; break; }
        pos = end;
        mode = Mode::insert;
        insert('\n');
        break;
    case 'x': if (pos < end) erase(pos, 1); break;
    case 'G':
        pos = text.start(text.size() ? text.size() - 1 : 0);
        break;
    case ':': mode = Mode::command; used = 0; break;
    }
}

bool Editor::execute() {
    const std::string_view cmd(command, used);
    mode = Mode::normal;
    if (cmd == "q!") return true;
    if (cmd == "q") {
        if (!dirty) return true;
        message = "Unsaved changes. Use :w or :q!";
    } else if (cmd == "w" || cmd == "wq") {
        const auto result = ctx.fs.replace(path, text.contents());
        if (result != vfs::Error::ok) {
            message = vfs::message(result);
            return false;
        }
        dirty = false;
        message = "Written";
        return cmd == "wq";
    } else message = "Unknown command";
    return false;
}

bool Editor::input(Key key) {
    message = {};
    const char c = key.code == Key::byte ? static_cast<char>(key.value) : 0;
    if (key.code == Key::escape || c == 3) {
        if (mode == Mode::insert && pos > text.start(pos)) --pos;
        mode = Mode::normal;
        pending = 0;
        return false;
    }
    if (mode == Mode::command) {
        if (key.code == Key::enter) return execute();
        if (key.code == Key::backspace) {
            if (used) --used;
            else mode = Mode::normal;
        } else if (c >= 32 && key.value <= 126 && used < sizeof command) {
            command[used++] = c;
        } else {
            mode = Mode::normal;
            message = "Invalid command";
        }
        return false;
    }
    const auto begin = text.start(pos), end = text.end(pos);
    const bool ins = mode == Mode::insert;
    if (key.code != Key::byte || (c != 'd' && c != 'g')) pending = 0;
    if (key.code == Key::left || (!ins && c == 'h')) {
        if (pos > begin) --pos;
    } else if (key.code == Key::right || (!ins && c == 'l')) {
        if (pos < end) ++pos;
    } else if (key.code == Key::home || (!ins && c == '0')) pos = begin;
    else if (key.code == Key::end || (!ins && c == '$')) pos = end;
    else if (key.code == Key::up || (!ins && c == 'k')) {
        if (begin) pos = std::min(begin - 1, text.start(begin - 1) + (pos - begin));
    } else if (key.code == Key::down || (!ins && c == 'j')) {
        if (end + (ins ? 0 : 1) < text.size()) pos = std::min(text.end(end + 1), end + 1 + (pos - begin));
    } else if (key.code == Key::del) {
        if (pos < (ins ? text.size() : end)) erase(pos, 1);
    } else if (!ins) normal(c);
    else if (key.code == Key::enter) insert('\n');
    else if (key.code == Key::backspace) {
        if (pos) erase(pos - 1, 1);
    } else if ((c >= 32 && key.value <= 126) || c == '\t') insert(c);
    clamp();
    return false;
}

void edit(Context& ctx, std::string_view path) {
    auto& out = ctx.terminal;
    if (path.empty()) { out.write("Usage: vi FILE\n"); return; }
    if (!ctx.keys) { out.write("vi: interactive terminal required\n"); return; }
    Editor e(ctx, path);
    auto load = [](void* ptr, vfs::View bytes) {
        auto& ed = *static_cast<Editor*>(ptr);
        if (!ed.message.empty()) return;
        for (unsigned char c : bytes) {
            if ((c < 32 && c != '\n' && c != '\t') || c > 126) {
                ed.message = "Only ASCII text with LF line endings is supported";
                break;
            }
            if (!ed.text.insert(ed.text.size(), static_cast<char>(c))) {
                ed.message = "File too large";
                break;
            }
        }
    };
    const auto rc = ctx.fs.read(path, {load, &e});
    if (rc == vfs::Error::missing) e.message = "New file";
    else if (rc != vfs::Error::ok || !e.message.empty()) {
        out.write("vi: ");
        out.write(rc == vfs::Error::ok ? e.message : vfs::message(rc));
        out.write("\n");
        return;
    }
    out.write("\033[?1049h");
    ansi::clear(out);
    for (;;) {
        e.draw();
        out.flush();
        const auto key = ctx.keys->next();
        if (key.code == Key::error || key.code == Key::eof || e.input(key)) break;
    }
    // Clear the final command before restoring the shell. Some serial
    // terminals ignore the alternate-screen switch or retain its contents.
    ansi::clear(out);
    ansi::cursor(out, true);
    out.write("\033[?1049l");
    out.flush();
}
}
