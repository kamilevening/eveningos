#include <eveningos/shell/config.hpp>
#include <algorithm>

namespace evening {
bool ShellSettings::accept(std::string_view key, std::string_view value) {
    if (key != "prompt" || *prompt || value.empty() || value.size() > sizeof prompt - 2 ||
        value.find('\t') != std::string_view::npos) return false;
    std::copy(value.begin(), value.end(), prompt);
    prompt[value.size()] = ' ';
    return true;
}
}
