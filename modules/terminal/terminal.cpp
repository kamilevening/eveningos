#include <eveningos/terminal.hpp>

namespace evening {
Key KeyReader::next() {
    int c = pending;
    pending = Terminal::timeout;
    if (c == Terminal::timeout) c = port.read();
    if (after_cr && c == '\n') c = port.read();
    after_cr = c == '\r';
    if (c == Terminal::end) return {Key::eof};
    if (c < 0) return {Key::error};
    if (c == '\r' || c == '\n') return {Key::enter};
    if (c == 8 || c == 127) return {Key::backspace};
    if (c == 27) return escape_sequence();
    return {Key::byte, static_cast<unsigned char>(c)};
}

Key KeyReader::escape_sequence() {
    constexpr unsigned wait_ms = 50;
    const int prefix = port.read_for(wait_ms);
    if (prefix == Terminal::error) return {Key::error};
    if (prefix != '[' && prefix != 'O') {
        // Escape followed immediately by an ordinary key is two events.
        pending = prefix;
        return {Key::escape};
    }
    // Bound both the parameter length and the time spent on malformed input.
    int digit = 0;
    for (unsigned i = 0; i < 8; ++i) {
        const int c = port.read_for(wait_ms);
        if (c == Terminal::error) return {Key::error};
        if (c == Terminal::timeout) return {Key::unknown};
        if (c < 32 || c > 126) {
            pending = c;
            return {Key::unknown};
        }
        if (c < 64) {
            digit = c;
            continue;
        }
        if (i == 0) {
            switch (c) {
            case 'A': return {Key::up};
            case 'B': return {Key::down};
            case 'C': return {Key::right};
            case 'D': return {Key::left};
            case 'H': return {Key::home};
            case 'F': return {Key::end};
            }
        }
        if (prefix == '[' && i == 1 && c == '~') {
            if (digit == '1' || digit == '7') return {Key::home};
            if (digit == '4' || digit == '8') return {Key::end};
            if (digit == '3') return {Key::del};
        }
        break;
    }
    return {Key::unknown};
}

void ansi::clear(Console& out) { out.write("\033[2J\033[H"); }

void ansi::erase_line(Console& out) { out.write("\033[2K"); }

void ansi::erase_to_end(Console& out) { out.write("\033[K"); }

void ansi::cursor(Console& out, bool visible) {
    out.write(visible ? "\033[?25h" : "\033[?25l");
}

void ansi::move(Console& out, std::uint16_t row, std::uint16_t column) {
    char buffer[14]; // ESC [ 65535 ; 65535 H
    auto* end = buffer + sizeof buffer;
    auto* p = end;
    auto number = [&](unsigned n) {
        if (!n) n = 1;
        do {
            *--p = static_cast<char>('0' + n % 10);
            n /= 10;
        } while (n);
    };
    *--p = 'H';
    number(column);
    *--p = ';';
    number(row);
    *--p = '[';
    *--p = 27;
    out.write({p, static_cast<std::size_t>(end - p)});
}
}
