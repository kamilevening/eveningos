#include <eveningos/vi/config.hpp>

namespace evening::vi {
bool Settings::accept(std::string_view key, std::string_view value) {
    if (key != "rows" || rows || value.empty() || value.size() > 2) return false;
    unsigned number = 0;
    for (char c : value) {
        if (c < '0' || c > '9') return false;
        number = number * 10 + (c - '0');
    }
    if (!number || number > 22) return false;
    rows = static_cast<std::uint8_t>(number);
    return true;
}
}
