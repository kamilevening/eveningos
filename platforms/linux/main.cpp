#include <eveningos/branding.hpp>
#include <eveningos/shell.hpp>
#include <eveningos/osal.hpp>
#include <cstdio>
#include <sys/resource.h>
#include <unistd.h>

#ifdef EVENINGOS_DEMO
#include "demo.hpp"
#endif
#ifdef EVENINGOS_WITH_VFS
#include <eveningos/vfs/commands.hpp>
#endif
#ifdef EVENINGOS_RAMFS
#include <eveningos/ram/volume.hpp>
#endif
#ifdef EVENINGOS_PROCFS
#include <eveningos/proc/volume.hpp>
#endif
#ifdef EVENINGOS_FLASH
#include "image.hpp"
#include <eveningos/littlefs/volume.hpp>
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

int main(int argc, char** argv) {
#ifdef EVENINGOS_FLASH
    static FlashImage image;
    static vfs::LittleVolume disk;
    const bool persistent = argc == 3 && std::string_view(argv[1]) == "--flash";
    if (argc == 3 && std::string_view(argv[1]) == "--format-flash") {
        if (image.create(argv[2]) && disk.format(image) == vfs::Error::ok) return 0;
        std::fprintf(stderr, "Cannot create flash image. Choose a new, writable path.\n");
        return 3;
    }
    if (persistent && (!image.attach(argv[2]) || disk.mount(image) != vfs::Error::ok)) {
        std::fprintf(stderr,"Cannot mount flash image. Check path, lock, size or corruption. Existing images are never reformatted.\n");
        return 3;
    }
    if (!persistent && argc != 1) {
        std::fprintf(stderr, "Usage: eveningos [--format-flash NEW_FILE | --flash FILE]\n");
        return 2;
    }
#else
    (void)argv;
    if (argc!=1) return 2;
#endif
    LinuxPort port;
#ifdef EVENINGOS_DEMO
    Demo demo;
#endif
    Shell shell(port);
    if (!register_system(shell) ||
        shell.add(Command::bind<Processes>()) != Registration::ok ||
        shell.add(Command::bind<Memory>()) != Registration::ok) return 2;
#ifdef EVENINGOS_DEMO
    if (!demo.install(shell)) return 2;
#endif
#ifdef EVENINGOS_WITH_VFS
#ifdef EVENINGOS_RAMFS
    static vfs::RamVolume<> data;
#endif
#ifdef EVENINGOS_PROCFS
    vfs::ProcVolume proc;
#endif
    vfs::Vfs fs;
#ifdef EVENINGOS_FLASH
    if (persistent && fs.mount("flash", disk) != vfs::Error::ok) return 2;
#endif
#ifdef EVENINGOS_RAMFS
    if (fs.mount("data", data) != vfs::Error::ok) return 2;
#endif
#ifdef EVENINGOS_PROCFS
    if (fs.mount("proc", proc) != vfs::Error::ok) return 2;
#endif
    if (vfs::install(shell, fs) != Registration::ok) return 2;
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
#ifdef EVENINGOS_WITH_VFS
                if (fs.cd("/") != vfs::Error::ok) return 2;
#endif
                port.reset();
            }
        }
        if (c == EOF) return std::ferror(stdin) ? 1 : 0;
    }
}
