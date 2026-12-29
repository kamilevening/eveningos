#include <eveningos/branding.hpp>
#include <eveningos/shell.hpp>
#include "host.hpp"
#include <cstdio>
#include <sys/resource.h>
#include <unistd.h>

#ifdef EVENINGOS_WITH_VFS
#include <eveningos/vfs/commands.hpp>
#endif
using namespace evening;
class LinuxPort final : public Console {
public:
    void write(std::string_view bytes) override {
        std::fwrite(bytes.data(), 1, bytes.size(), stdout);
    }
};

struct Processes {
    static constexpr CommandSpec spec{"ps", "Linux process ID"};
    static Action execute(Console& out, std::string_view) {
        char text[80];
        std::snprintf(text, sizeof text, "Linux PID %ld  eveningos shell\n", static_cast<long>(getpid()));
        out.write(text);
        return Action::keep;
    }
};

struct Memory {
    static constexpr CommandSpec spec{"free", "Linux process peak RSS"};
    static Action execute(Console& out, std::string_view) {
        rusage usage{};
        if (getrusage(RUSAGE_SELF, &usage) == 0) {
            char text[80];
            std::snprintf(text, sizeof text, "Linux process peak RSS: %ld KiB\n", usage.ru_maxrss);
            out.write(text);
        } else out.write("Memory data unavailable\n");
        return Action::keep;
    }
};

enum class Session { closed, reboot, input_error, setup_error };

static Session session(LinuxPort& port, Host& host) {
    Shell shell(port);
    if (!register_system(shell) ||
        shell.add(Command::bind<Processes>()) != Registration::ok ||
        shell.add(Command::bind<Memory>()) != Registration::ok) return Session::setup_error;
#ifdef EVENINGOS_DEMO
    if (!host.demo.install(shell)) return Session::setup_error;
#else
    (void)host;
#endif
#ifdef EVENINGOS_WITH_VFS
    if (vfs::install(shell, *host.fs) != Registration::ok) return Session::setup_error;
#endif
    port.write(brand::banner);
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
            if (action == Action::quit) return Session::closed;
            if (action == Action::reset) return Session::reboot;
        }
        if (c == EOF) return std::ferror(stdin) ? Session::input_error : Session::closed;
    }
}

static int failure(RuntimeResult result) {
    if (result.error == RuntimeError::prepare)
        std::fputs("Cannot prepare storage. Check path, lock, size or corruption. Existing images are never reformatted.\n", stderr);
    else if (result.error == RuntimeError::cleanup)
        std::fputs("Storage still busy or sync failed.\n", stderr);
    else if (!result.service.empty())
        std::fprintf(stderr, "Service failed to start: %.*s\n", int(result.service.size()), result.service.data());
    else std::fputs("Cannot transition system state.\n", stderr);
    return 3;
}

int main(int argc, char** argv) {
    static Host host;
#ifdef EVENINGOS_FLASH
    if (argc == 3 && std::string_view(argv[1]) == "--format-flash") {
        if (host.image.emplace().create(argv[2]) &&
            host.disk.emplace().format(*host.image) == vfs::Error::ok) return 0;
        std::fputs("Cannot create flash image. Choose a new, writable path.\n", stderr);
        return 3;
    }
    if (argc == 3 && std::string_view(argv[1]) == "--flash") host.path = argv[2];
    else if (argc != 1) {
        std::fputs("Usage: eveningos [--format-flash NEW_FILE | --flash FILE]\n", stderr);
        return 2;
    }
#else
    (void)argv;
    if (argc != 1) return 2;
#endif
#ifdef EVENINGOS_DEMO
    if (!host.demo.configure()) return 2;
#endif
    Runtime runtime(host.services(), &host);
    if (auto result = runtime.boot(); !result) return failure(result);

    LinuxPort port;
    for (;;) {
        // The session and all command bindings expire before storage does.
        const auto end = session(port, host);
        if (end != Session::reboot) {
            // The Linux process serves a single console. Firmware can keep running.
            if (auto result = runtime.shutdown(); !result) return failure(result);
            if (end == Session::setup_error) return 2;
            return end == Session::input_error ? 1 : 0;
        }
        if (!runtime.request(SystemRequest::reboot)) return 3;
        if (auto result = runtime.process(); !result) return failure(result);
#ifdef EVENINGOS_DEMO
        host.demo.status(port);
#endif
    }
}
