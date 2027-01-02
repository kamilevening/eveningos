// Public headers share a root. Exercise each adapter with just its own link dependencies.
#include <eveningos/commands/dispatcher.hpp>
#include <string>
#ifdef CHECK_SHELL
#include <eveningos/session.hpp>
#endif
#if __has_include(<eveningos/vi/commands.hpp>) || __has_include(<eveningos/lua/commands.hpp>) || \
    __has_include(<eveningos/system/console.hpp>)
#error "A module exported application or composition headers"
#endif

#ifdef CHECK_SYSTEM_COMMANDS
#include <eveningos/system/commands.hpp>
#include <cstdint>
namespace evening::osal {
std::uint64_t uptime_ms() { return 42; }
}
#endif
#ifdef CHECK_SERVICE_COMMANDS
#include <eveningos/services/commands.hpp>
#endif
#ifdef CHECK_VFS_COMMANDS
#include <eveningos/vfs/commands.hpp>
#endif

using namespace evening;
struct Capture final : Console {
    std::string text;
    void write(std::string_view bytes) override { text += bytes; }
};

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const std::string_view module = argv[1];
#ifdef CHECK_SHELL
    if (module != "shell") return 10;
#else
    if (module == "shell") return 11;
#endif
#ifdef CHECK_SERVICE_COMMANDS
    Services<1> registry;
#endif
#ifdef CHECK_VFS_COMMANDS
    vfs::Vfs fs;
#endif
    Capture out;
    Dispatcher shell(out);
    shell.execute("help");
    if (out.text != "help - List registered commands\n") return 2;
    out.text.clear();

#ifdef CHECK_SYSTEM_COMMANDS
    if (module != "system_commands" || !register_system(shell)) return 3;
    shell.execute("uptime");
    if (out.text != "42 ms\n") return 4;
#endif
#ifdef CHECK_SERVICE_COMMANDS
    if (module != "service_commands" || register_services(shell, registry) != Registration::ok) return 5;
    shell.execute("service status absent");
    if (out.text != "Unknown service: absent\n") return 6;
#endif
#ifdef CHECK_VFS_COMMANDS
    if (module != "vfs_commands" || vfs::install(shell, fs) != Registration::ok) return 7;
    shell.execute("pwd");
    if (out.text != "/\n") return 8;
#endif
    // A missing adapter header would leave just the bare shell.
    if (module != "shell" && out.text.empty()) return 9;
    return 0;
}
