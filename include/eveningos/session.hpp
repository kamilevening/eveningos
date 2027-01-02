#pragma once
#include <eveningos/shell.hpp>

#ifndef EVENINGOS_HISTORY_SIZE
#define EVENINGOS_HISTORY_SIZE 5
#endif

namespace evening {
enum class Session { closed, reboot, input_error, setup_error, next };
enum class InputMode { cooked, raw };

// Supply static storage on boards with a small task stack. The extra slot
// holds the current draft. Navigation state always belongs to one session.
struct HistoryBuffer {
    static constexpr std::size_t limit = Arguments::limit;
    struct Entry {
        char data[limit];
        std::uint8_t size;
    };
    static constexpr std::size_t capacity = EVENINGOS_HISTORY_SIZE;
    std::array<Entry, capacity ? capacity + 1 : 0> entries;
};

// Raw streams need local echo and editing. Cooked streams supply complete lines.
[[nodiscard]] Session run_session(Shell&, Terminal&, InputMode, std::string_view prompt);
[[nodiscard]] Session run_session(Shell&, Terminal&, InputMode, std::string_view prompt,
                                  HistoryBuffer&);
// Share the input decoder with foreground apps, including pending CRLF bytes.
[[nodiscard]] Session run_session(Shell&, Terminal&, InputMode, std::string_view prompt,
                                  HistoryBuffer&, KeyReader&);
}
