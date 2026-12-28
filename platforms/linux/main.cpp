#include <eveningos/branding.hpp>
#include <eveningos/shell.hpp>
#include <eveningos/osal.hpp>
#include <cstdio>
#include <sys/resource.h>
#include <unistd.h>

#ifdef EVENINGOS_DEMO
#include "demo.hpp"
#endif
using namespace evening;
class LinuxPort final : public Console {
public:
    void reset() {
        osal::reset_epoch();
        write(brand::banner);
    }
    void write(std::string_view bytes) override {
        std::fwrite(bytes.data(), 1, bytes.size(), stdout);
    }
};

static Action processes(Console&, std::string_view, void*) {
    std::printf("Linux PID %ld  eveningos shell\n", static_cast<long>(getpid()));
    return Action::keep;
}

static Action memory(Console& out, std::string_view, void*) {
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0)
        std::printf("Linux process peak RSS: %ld KiB\n", usage.ru_maxrss);
    else out.write("Memory data unavailable\n");
    return Action::keep;
}

int main() {
    LinuxPort port;
#ifdef EVENINGOS_DEMO
    Demo demo;
#endif
    Shell shell(port);
    if (!register_system(shell) ||
        shell.add({"ps", "Linux process ID", processes}) != Registration::ok ||
        shell.add({"free", "Linux process peak RSS", memory}) != Registration::ok) return 2;
#ifdef EVENINGOS_DEMO
    if (!demo.install(shell)) return 2;
#endif
    port.reset();
    for (;;) {
        if (isatty(STDIN_FILENO)) port.write(brand::prompt);
        std::fflush(stdout);
        char line[96];
        std::size_t used = 0;
        bool invalid = false;
        int c;
        while ((c = std::getchar()) != EOF && c != '\n') {
            if (used == sizeof line || (c < 32 && c != '\t' && c != '\r') || c > 126)
                invalid = true;
            else line[used++] = static_cast<char>(c);
        }
        if (used && line[used-1] == '\r') --used;
        if (invalid || used > 95) port.write("Invalid line (95 printable ASCII bytes max)\n");
        else {
            auto action = shell.execute({line, used});
            if (action == Action::quit) return 0;
            if (action == Action::reset) {
#ifdef EVENINGOS_DEMO
                demo.reset(port);
#endif
                port.reset();
            }
        }
        if (c == EOF) return std::ferror(stdin) ? 1 : 0;
    }
}
