#include "editor.hpp"
#include <algorithm>
#include <charconv>

namespace evening::vi {
void Editor::draw() {
    auto& out = ctx.terminal;
    auto size = out.size();
    // Keep UART redraws short. Reserve two rows for status and commands.
    const std::uint16_t text_rows = ctx.rows ? ctx.rows : 8;
    if (size.rows > text_rows + 2) size.rows = text_rows + 2;
    if (size.rows != screen.rows || size.columns != screen.columns) update = Update::screen;
    screen = size;
    // Leave the final column unused to avoid auto-wrap on a serial terminal.
    const std::size_t width = size.columns > 1 ? size.columns - 1 : 1;
    const std::size_t height = size.rows > 2 ? size.rows - 2 : 1;
    const auto begin = text.start(pos);
    const auto col = pos - begin;
    std::size_t row = 0;
    for (std::size_t i = 0; i < begin; ++i) if (text[i] == '\n') ++row;
    if (row < top || row >= top + height || col < left || col >= left + width) {
        if (row < top) top = row;
        if (row >= top + height) top = row - height + 1;
        if (col < left) left = col;
        if (col >= left + width) left = col - width + 1;
        update = Update::screen;
    }
    auto line = [&](std::size_t y, std::size_t offset) {
        ansi::move(out, y + 1, 1);
        ansi::erase_line(out);
        if (offset > text.size()) { out.write("~"); return; }
        char chunk[64];
        std::size_t n = 0;
        const auto end = text.end(offset);
        for (auto i = offset + left; i < end && i < offset + left + width; ++i) {
            chunk[n++] = text[i] == '\t' ? ' ' : text[i];
            if (n == sizeof chunk) { out.write({chunk, n}); n = 0; }
        }
        if (n) out.write({chunk, n});
    };

    ansi::cursor(out, false);
    if (update == Update::screen) {
        std::size_t offset = 0;
        for (std::size_t y = 0; y < top; ++y) offset = text.end(offset) + 1;
        for (std::size_t y = 0; y < height; ++y) {
            line(y, offset);
            if (offset <= text.size()) offset = text.end(offset) + 1;
        }
    } else if (update == Update::line) line(row - top, begin);
    update = Update::cursor;

    ansi::move(out, height + 1, 1);
    ansi::erase_line(out);
    // Two positions are bounded by the workspace size + 1 (five digits).
    // Avoid pulling the formatted I/O library into the firmware.
    char status[16] = "[+] ";
    auto* limit = status + sizeof status;
    auto* p = std::to_chars(status + (dirty ? 4 : 0), limit, row + 1).ptr;
    *p++ = ',';
    p = std::to_chars(p, limit, col + 1).ptr;
    *p++ = ' ';
    const auto prefix = std::string_view(status, p - status).substr(0, width);
    out.write(prefix);
    out.write(path.substr(0, width - prefix.size()));
    ansi::move(out, height + 2, 1);
    ansi::erase_line(out);
    if (mode == Mode::command) {
        out.write(":");
        out.write({command, std::min(used, width - 1)});
    } else {
        const auto label = mode == Mode::insert ? "-- INSERT --" : "-- NORMAL --";
        out.write((message.empty() ? std::string_view(label) : message).substr(0, width));
        ansi::move(out, row - top + 1, col - left + 1);
    }
    ansi::cursor(out, true);
}
}
