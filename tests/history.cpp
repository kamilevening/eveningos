#include "common/entry.hpp"
#include <eveningos/session.hpp>
#include <string>

namespace {
using namespace evening;
struct TestPort final : Terminal {
    std::string_view input;
    std::string results;
    int read() override {
        if (input.empty()) return end;
        const auto c = static_cast<unsigned char>(input.front());
        input.remove_prefix(1);
        return c;
    }
    int read_for(unsigned) override { return input.empty() ? timeout : read(); }
    void write(std::string_view) override {}
    ScreenSize size() const override { return {14, 5}; }
};
}

TEST_ENTRY(history)() {
    TestPort port;
    Shell shell(port);
    HistoryBuffer buffer;
    if (shell.add({"e", "record", [](Console&, std::string_view args, void* ctx) {
        auto& results = static_cast<TestPort*>(ctx)->results;
        results += args;
        results += '|';
        return Action::keep;
    }, &port, true}) != Registration::ok) return 1;
    auto run = [&](std::string_view input, std::string_view expected) {
        port.input = input;
        port.results.clear();
        return run_session(shell, port, InputMode::raw, ">", buffer) == Session::closed &&
               port.input.empty() && port.results == expected;
    };

    constexpr auto depth = HistoryBuffer::capacity;
    if (!run("e ac\033[D\033[A\033[Bb\r", "abc|")) return 2; // empty history
    if (!depth) return run("e a\r\033[A\r", "a|") ? 0 : 3;
    // Preserve draft text and insertion position through Up and Down.
    if (!run("e last\re ac\033[D\033[A\033[Bb\r", "last|abc|")) return 4;
    if (!run("e x\r\033[Ay\r", "x|xy|")) return 5;
    if (depth > 1 && !run("e x\r\033[Ay\r\033[A\033[A\r", "x|xy|x|")) return 6;
    if (!run("e keep\r  \re bad\033[9~\re cancel\003\033[A\r", "keep|keep|")) return 7;
    // No automatic execution on recall. Reusing storage must start empty.
    if (!run("e saved\r\033[A", "saved|") || !run("\033[A\r", "")) return 8;
    const std::string full(93, 'x');
    if (!run("e " + full + "\r\033[A\r", full + "|" + full + "|")) return 9;

    std::string input, expected;
    for (std::size_t i = 0; i < depth + 2; ++i) {
        const auto value = std::to_string(i);
        input += "e " + value + "\r";
        expected += value + "|";
    }
    // Overwrite two entries, clamp at the oldest entry and move forward one.
    for (std::size_t i = 0; i < depth + 1; ++i) input += "\033[A";
    if (depth > 1) input += "\033[B";
    return run(input + "\r", expected + (depth > 1 ? "3|" : "2|")) ? 0 : 10;
}
