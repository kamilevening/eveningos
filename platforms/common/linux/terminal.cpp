#include "terminal.hpp"
#include <cerrno>
#include <cstdio>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace evening {

LinuxPort::~LinuxPort() {
    if (active) {
        flush();
        while (tcsetattr(STDIN_FILENO, TCSANOW, &saved) < 0 && errno == EINTR) {}
    }
}

bool LinuxPort::raw() {
    if (active) return true;
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO) ||
        tcgetattr(STDIN_FILENO, &saved) != 0) return false;
    auto mode = saved;
    cfmakeraw(&mode);
    mode.c_oflag = saved.c_oflag; // Retain the terminal's newline handling.
    active = tcsetattr(STDIN_FILENO, TCSANOW, &mode) == 0;
    return active;
}

ScreenSize LinuxPort::size() const {
    winsize window{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) == 0 &&
        window.ws_col && window.ws_row) return {window.ws_col, window.ws_row};
    return {};
}

int LinuxPort::read() {
    unsigned char c;
    ssize_t count;
    do { count = ::read(STDIN_FILENO, &c, 1); } while (count < 0 && errno == EINTR);
    return count == 1 ? c : count == 0 ? end : error;
}

int LinuxPort::read_for(unsigned ms) {
    pollfd input{STDIN_FILENO, POLLIN, 0};
    const int ready = ::poll(&input, 1, static_cast<int>(ms));
    return ready > 0 ? read() : ready == 0 ? timeout : error;
}

void LinuxPort::flush() {
    std::fflush(stdout);
}

void LinuxPort::write(std::string_view bytes) {
    std::fwrite(bytes.data(), 1, bytes.size(), stdout);
}
}
