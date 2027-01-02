#pragma once
#include <eveningos/commands/dispatcher.hpp>
#include <eveningos/vfs/vfs.hpp>

namespace evening::scripting {
inline constexpr std::size_t command_count = 1;

// One runner per dispatcher. Nested files share a command budget to bound
// fan-out even when every individual file and nesting level is small.
class Engine {
public:
    static constexpr unsigned max_depth = 3, max_commands = 256, max_source = 4096;
    Engine(Dispatcher&, vfs::Vfs&, Console&);
    [[nodiscard]] Registration install();
    [[nodiscard]] bool run(vfs::View path, bool optional = false);
private:
    Dispatcher& dispatcher;
    vfs::Vfs& fs;
    Console& out;
    unsigned depth = 0, remaining = 0;
    bool execute(vfs::File&, vfs::View);
    bool error(vfs::View path, unsigned line, vfs::View reason);
};
}
