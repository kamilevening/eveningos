#pragma once
#include <cstdint>
#include <string_view>

namespace evening::vi {
struct Settings {
    static constexpr auto path = "/etc/vi.config";
    std::uint8_t rows = 0; // zero selects the renderer default
    bool accept(std::string_view key, std::string_view value);
};
}
