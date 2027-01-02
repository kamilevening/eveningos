// Compile the same client against one module at a time. Discover any command
// headers that leaked through transitive includes and exercise their linkage.
#include <eveningos/commands/dispatcher.hpp>
#include <string>

#if __has_include(<eveningos/system/commands.hpp>)
#include <eveningos/system/commands.hpp>
#include <cstdint>
namespace evening::osal {
std::uint64_t uptime_ms() { return 42; }
}
#endif
#if __has_include(<eveningos/services/commands.hpp>)
#include <eveningos/services/commands.hpp>
#endif
#if __has_include(<eveningos/vfs/commands.hpp>)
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
#if __has_include(<eveningos/session.hpp>)
    if (module != "shell") return 10;
#else
    if (module == "shell") return 11;
#endif
#if __has_include(<eveningos/services/commands.hpp>)
    Services<1> registry;
#endif
#if __has_include(<eveningos/vfs/commands.hpp>)
    vfs::Vfs fs;
#endif
    Capture out;
    Dispatcher shell(out);
    shell.execute("help");
    if (out.text != "help - List registered commands\n") return 2;
    out.text.clear();

#if __has_include(<eveningos/system/commands.hpp>)
    if (module != "system_commands" || !register_system(shell)) return 3;
    shell.execute("uptime");
    if (out.text != "42 ms\n") return 4;
#endif
#if __has_include(<eveningos/services/commands.hpp>)
    if (module != "service_commands" || register_services(shell, registry) != Registration::ok) return 5;
    shell.execute("service status absent");
    if (out.text != "Unknown service: absent\n") return 6;
#endif
#if __has_include(<eveningos/vfs/commands.hpp>)
    if (module != "vfs_commands" || vfs::install(shell, fs) != Registration::ok) return 7;
    shell.execute("pwd");
    if (out.text != "/\n") return 8;
#endif
    // A missing adapter header would leave just the bare shell.
    if (module != "shell" && out.text.empty()) return 9;
    return 0;
}
