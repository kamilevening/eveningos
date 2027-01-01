#include "common/entry.hpp"
#include <eveningos/terminal.hpp>
#include <string>

namespace {
using namespace evening;
struct Fake final : Terminal {
    std::string_view input;
    std::string output;
    int fallback = timeout;
    int read() override {
        if (input.empty()) return end;
        const auto c = static_cast<unsigned char>(input.front());
        input.remove_prefix(1);
        return c;
    }
    int read_for(unsigned ms) override {
        if (!ms || ms > 100) return error;
        return input.empty() ? fallback : read();
    }
    void write(std::string_view bytes) override { output += bytes; }
};
}

TEST_ENTRY(terminal)() {
    Fake io;
    KeyReader keys(io);
    if (io.size().columns != 80 || io.size().rows != 24) return 1;
    io.input = "\033[A\033[B\033[C\033[D\033OH\033OF\033[3~\033[1~\033[4~\b\177\r\n\n";
    for (auto code : {Key::up, Key::down, Key::right, Key::left, Key::home, Key::end,
                      Key::del, Key::home, Key::end, Key::backspace, Key::backspace,
                      Key::enter, Key::enter, Key::eof})
        if (keys.next().code != code) return 2;
    io.input = "\033";
    if (keys.next().code != Key::escape) return 3;
    io.input = "\033:q";
    if (keys.next().code != Key::escape || keys.next().value != ':' ||
        keys.next().value != 'q') return 4;
    io.input = "\033[";
    if (keys.next().code != Key::unknown) return 5;
    io.input = "\033[9~\033[\r";
    if (keys.next().code != Key::unknown || keys.next().code != Key::unknown ||
        keys.next().code != Key::enter) return 6;
    io.input = "\033[";
    io.fallback = Terminal::error;
    if (keys.next().code != Key::error) return 7;

    ansi::clear(io);
    ansi::cursor(io, false);
    ansi::move(io, 0, 0);
    ansi::erase_line(io);
    ansi::move(io, 65535, 65535);
    ansi::erase_to_end(io);
    ansi::cursor(io, true);
    if (io.output != "\033[2J\033[H\033[?25l\033[1;1H\033[2K\033[65535;65535H\033[K\033[?25h")
        return 8;
    return 0;
}
