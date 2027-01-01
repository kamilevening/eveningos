#pragma once
#include <cstdint>
#include <string_view>

namespace evening {
struct Console {
    virtual void write(std::string_view bytes) = 0;
protected:
    ~Console() = default;
};

struct ScreenSize {
    std::uint16_t columns = 80;
    std::uint16_t rows = 24;
};

struct Terminal : Console {
    static constexpr int end = -1, error = -2, timeout = -3;
    virtual int read() = 0; // unsigned byte, end, or error
    // Optional bounded lookahead. Never block indefinitely on a lone Escape.
    virtual int read_for(unsigned /*milliseconds*/) { return timeout; }
    virtual ScreenSize size() const { return {}; }
    virtual void flush() {}
};

struct Key {
    enum Code : std::uint8_t {
        byte, enter, backspace, escape, up, down, left, right, home, end,
        del, unknown, eof, error
    } code;
    unsigned char value = 0;
};

class KeyReader {
public:
    explicit KeyReader(Terminal& input) : port(input) {}
    Key next();
private:
    Terminal& port;
    int pending = Terminal::timeout;
    bool after_cr = false;
    Key escape_sequence();
};

namespace ansi {
inline void clear(Console& out) { out.write("\033[2J\033[H"); }
inline void erase_line(Console& out) { out.write("\033[2K"); }
inline void erase_to_end(Console& out) { out.write("\033[K"); }
inline void cursor(Console& out, bool visible) {
    out.write(visible ? "\033[?25h" : "\033[?25l");
}
// Coordinates are one-based, as in ANSI CUP.
void move(Console& out, std::uint16_t row, std::uint16_t column);
}
}
