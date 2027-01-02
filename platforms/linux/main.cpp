#include <eveningos/system/console.hpp>
#include <linux/platform.hpp>
#include <linux/terminal.hpp>
#include <cstdio>
#include <sys/resource.h>
#include <unistd.h>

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
    static LinuxPlatform platform;
#ifdef EVENINGOS_FLASH
    if (argc == 3 && std::string_view(argv[1]) == "--format-flash") {
        if (platform.image.emplace().create(argv[2]) &&
            platform.storage.disk.emplace().format(*platform.image) == vfs::Error::ok) return 0;
        std::fputs("Cannot create flash image. Choose a new, writable path.\n", stderr);
        return 3;
    }
    if (argc == 3 && std::string_view(argv[1]) == "--flash") platform.path = argv[2];
    else if (argc != 1) {
        std::fputs("Usage: eveningos [--format-flash NEW_FILE | --flash FILE]\n", stderr);
        return 2;
    }
#else
    (void)argv;
    if (argc != 1) return 2;
#endif
    Runtime runtime(&platform);
    if (auto result = runtime.boot(); !result) return failure(result);

    LinuxPort port;
    static SystemConsole console([](const char* message) { std::fprintf(stderr, "%s\n", message); });
    const Command local[] = {Command::bind<Processes>(), Command::bind<Memory>()};
    for (;;) {
        // The session and all command bindings expire before storage does.
        const auto mode = port.raw() ? InputMode::raw : InputMode::cooked;
        const auto end = console.run(port, platform.storage, mode, isatty(STDIN_FILENO), local);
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
