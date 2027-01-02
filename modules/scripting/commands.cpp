#include <eveningos/scripting/commands.hpp>
#include <eveningos/scripting/engine.hpp>

namespace evening::scripting {
namespace {
struct Run {
    static constexpr CommandSpec spec{"run", "Execute a Lua script", {"FILE.eos", 1, 1}};
    static Action execute(vfs::Vfs& fs, Console& out, const Arguments& args) {
        report(scripting::execute(fs, args[0], out), args[0], out);
        return Action::keep;
    }
};
}
Registration install(Shell& shell, vfs::Vfs& fs) {
    return shell.add(Command::bind<Run>(fs));
}
}
