#include <eveningos/session.hpp>
#include <cstring>

namespace evening {
namespace {
constexpr auto limit = HistoryBuffer::limit;
constexpr auto invalid_line = "Invalid line (95 printable ASCII bytes max)\n";

Session dispatch(Shell& shell, std::string_view line) {
    const auto action = shell.execute(line);
    if (action == Action::quit) return Session::closed;
    if (action == Action::reset) return Session::reboot;
    return Session::next;
}

// Keep pipes byte-oriented. An escape sequence in a script is invalid input.
Session cooked(Shell& shell, Terminal& port) {
    char line[limit + 1];
    std::size_t used = 0;
    bool invalid = false;
    int c;
    while ((c = port.read()) >= 0 && c != '\n') {
        if (used == sizeof line || (c < 32 && c != '\t' && c != '\r') || c > 126)
            invalid = true;
        else line[used++] = static_cast<char>(c);
    }
    if (c < 0 && c != Terminal::end) return Session::input_error;
    if (used && line[used-1] == '\r') --used;
    if (invalid || used > limit) port.write(invalid_line);
    else {
        auto result = dispatch(shell, {line, used});
        if (result != Session::next) return result;
    }
    return c == Terminal::end ? Session::closed : Session::next;
}

// The next free slot doubles as a draft until Enter commits the line.
struct History {
    HistoryBuffer& buffer;
    std::size_t next = 0, count = 0;

    void save(const char* line, std::size_t used) {
        auto& entry = buffer.entries[next];
        std::memcpy(entry.data, line, used);
        entry.size = static_cast<std::uint8_t>(used);
    }

    void remember(std::string_view line) {
        if (line.find_first_not_of(" ") == line.npos) return;
        save(line.data(), line.size());
        next = (next + 1) % (HistoryBuffer::capacity + 1);
        if (count != HistoryBuffer::capacity) ++count;
    }
};

Session raw(Shell& shell, Terminal& port, KeyReader& keys, std::size_t prompt, History& history) {
    std::size_t age = 0, draft_cursor = 0;
    char line[limit];
    std::size_t used = 0, cursor = 0;
    bool invalid = false;
    // Reserve the final column to avoid terminal auto-wrap while editing.
    const auto columns = port.size().columns;
    const std::size_t width = columns > prompt + 1 ? columns - prompt - 1 : 1;
    std::size_t start = 0;
    for (;;) {
        port.flush();
        const auto key = keys.next();
        if (key.code == Key::error) return Session::input_error;
        if (key.code == Key::eof) return Session::closed;
        if (key.code == Key::enter) {
            port.write("\n");
            if (!invalid) {
                if constexpr (HistoryBuffer::capacity) history.remember({line, used});
                return dispatch(shell, {line, used});
            }
            port.write(invalid_line);
            return Session::next;
        }
        if (key.code == Key::byte && key.value == 3) {
            port.write("^C\n");
            return Session::next;
        }
        // Discard the entire invalid command, including any valid suffix.
        if (invalid) continue;
        const auto previous = cursor;
        const auto length = used;
        switch (key.code) {
        case Key::byte:
            if (key.value == 4 && !used) return Session::closed;
            if (used == limit || (key.value < 32 && key.value != '\t') || key.value > 126) {
                invalid = true;
                continue;
            }
            std::memmove(line + cursor + 1, line + cursor, used - cursor);
            line[cursor++] = key.value == '\t' ? ' ' : static_cast<char>(key.value);
            ++used;
            break;
        case Key::home: cursor = 0; break;
        case Key::end: cursor = used; break;
        case Key::left: if (cursor) --cursor; break;
        case Key::right: if (cursor < used) ++cursor; break;
        case Key::backspace:
            if (!cursor) continue;
            --cursor;
            [[fallthrough]];
        case Key::del:
            if (cursor == used) continue;
            --used;
            std::memmove(line + cursor, line + cursor + 1, used - cursor);
            break;
        case Key::up:
        case Key::down: {
            if constexpr (!HistoryBuffer::capacity) continue;
            if (key.code == Key::up) {
                if (age == history.count) continue;
                if (!age) {
                    history.save(line, used);
                    draft_cursor = cursor;
                }
                ++age;
            } else {
                if (!age) continue;
                --age;
            }
            constexpr auto slots = HistoryBuffer::capacity + 1;
            const auto& entry = history.buffer.entries[(history.next + slots - age) % slots];
            used = entry.size;
            std::memcpy(line, entry.data, used);
            cursor = age ? used : draft_cursor;
            break;
        }
        case Key::escape: continue;
        default: invalid = true; continue;
        }

        const bool recalled = key.code == Key::up || key.code == Key::down;
        if (!recalled && cursor == used && previous == length && used <= start + width &&
            cursor >= start && used != length) {
            if (used > length) port.write({line + previous, 1});
            else port.write("\b \b");
            continue;
        }
        // Redraw just the visible text, keeping the prompt untouched.
        for (auto pos = previous; pos > start; --pos) port.write("\b");
        if (recalled) start = 0;
        if (cursor < start) start = cursor;
        if (cursor > start + width) start = cursor - width;
        ansi::erase_to_end(port);
        const auto visible = used - start < width ? used - start : width;
        port.write({line + start, visible});
        for (auto pos = start + visible; pos > cursor; --pos) port.write("\b");
    }
}
}

Session run_session(Shell& shell, Terminal& port, InputMode mode, std::string_view prompt) {
    HistoryBuffer buffer;
    return run_session(shell, port, mode, prompt, buffer);
}

Session run_session(Shell& shell, Terminal& port, InputMode mode, std::string_view prompt,
                    HistoryBuffer& buffer) {
    KeyReader keys(port);
    return run_session(shell, port, mode, prompt, buffer, keys);
}

Session run_session(Shell& shell, Terminal& port, InputMode mode, std::string_view prompt,
                    HistoryBuffer& buffer, KeyReader& keys) {
    History history{buffer};
    for (;;) {
        if (!prompt.empty()) port.write(prompt);
        port.flush();
        const auto result = mode == InputMode::raw ? raw(shell, port, keys, prompt.size(), history)
                                                   : cooked(shell, port);
        if (result != Session::next) return result;
    }
}
}
