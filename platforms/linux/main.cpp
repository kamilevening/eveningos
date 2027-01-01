#include <eveningos/branding.hpp>
#include <eveningos/session.hpp>
#ifdef EVENINGOS_WITH_VI
#include <eveningos/vi/commands.hpp>
#endif
#include <eveningos/system/commands.hpp>
#include "host.hpp"
#include "terminal.hpp"
#include <cstdio>
#include <sys/resource.h>
#include <unistd.h>

#ifdef EVENINGOS_WITH_VFS
#include <eveningos/vfs/commands.hpp>
#endif
using namespace evening;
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

static Session session(LinuxPort& port, [[maybe_unused]] Host& host) {
    const char* prompt = brand::prompt;
#ifdef EVENINGOS_WITH_CONFIG
    if (*host.settings.prompt) prompt = host.settings.prompt;
#endif
    Shell shell(port);
    const Command local[] = {Command::bind<Processes>(), Command::bind<Memory>()};
    constexpr auto required = Shell::builtin_count + system_command_count
        + sizeof local / sizeof local[0]
#ifdef EVENINGOS_WITH_VFS
        + vfs::command_count
#endif
#ifdef EVENINGOS_WITH_VI
        + vi::command_count
#endif
        ;
    static_assert(Shell::capacity >= required, "Increase EVENINGOS_COMMAND_CAPACITY");
    if (!register_system(shell) || shell.add_group(local) != Registration::ok)
        return Session::setup_error;
#ifdef EVENINGOS_WITH_VFS
    if (vfs::install(shell, *host.fs) != Registration::ok) return Session::setup_error;
#endif
    const auto mode = port.raw() ? InputMode::raw : InputMode::cooked;
    HistoryBuffer history;
    KeyReader keys(port);
#ifdef EVENINGOS_WITH_VI
    static vi::Workspace workspace;
    vi::Context editor{port, mode == InputMode::raw ? &keys : nullptr, *host.fs, workspace};
#ifdef EVENINGOS_WITH_CONFIG
    editor.rows = host.settings.vi_rows;
#endif
    if (vi::install(shell, editor) != Registration::ok) return Session::setup_error;
#endif
    port.write(brand::banner);
    return run_session(shell, port, mode, isatty(STDIN_FILENO) ? prompt : "", history, keys);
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
    Runtime runtime(&host);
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
    }
}
