#pragma once
#include <eveningos/terminal.hpp>
#include <termios.h>

namespace evening {
class LinuxPort final : public Terminal {
    termios saved{};
    bool active = false;
public:
    LinuxPort() = default;
    LinuxPort(const LinuxPort&) = delete;
    LinuxPort& operator=(const LinuxPort&) = delete;
    ~LinuxPort();
    bool raw();
    ScreenSize size() const override;
    int read() override;
    int read_for(unsigned ms) override;
    void flush() override;
    void write(std::string_view bytes) override;
};
}
