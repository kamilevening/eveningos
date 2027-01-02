#include <eveningos/lua/commands.hpp>
#include <eveningos/lua/engine.hpp>

namespace evening::lua {
namespace {
struct Lua {
    static constexpr CommandSpec spec{"lua", "Execute a Lua script", {"FILE.lua", 1, 1}};
    static Action execute(vfs::Vfs& fs, Console& out, const Arguments& args) {
        const auto result = lua::execute(fs, args[0], out);
        report(result, args[0], out);
        return result == Result::ok ? Action::keep : Action::failed;
    }
};
}
Registration install(Dispatcher& dispatcher, vfs::Vfs& fs) {
    return dispatcher.add(Command::bind<Lua>(fs));
}
}
