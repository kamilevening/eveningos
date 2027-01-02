#pragma once
#include <string_view>

namespace evening {
struct ShellSettings {
    static constexpr std::string_view legacy_prefix = "";
    static constexpr auto warning = "Ignoring invalid /etc/shell.config, using defaults";
    static constexpr auto path = "/etc/shell.config";
    char prompt[34]{}; // 32 printable characters, a space and terminator
    bool accept(std::string_view key, std::string_view value);
};
}
