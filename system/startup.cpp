#include <eveningos/system/startup.hpp>
#include <eveningos/scripting/engine.hpp>
#include <eveningos/system/commands.hpp>
#include <eveningos/vfs/commands.hpp>
#ifdef EVENINGOS_WITH_LUA
#include <eveningos/lua/commands.hpp>
#endif

namespace evening {
void startup(vfs::Vfs& fs, Console& out) {
    Dispatcher commands(out);
    scripting::Engine scripts(commands, fs, out);
    if (!register_system(commands) || vfs::install(commands, fs) != Registration::ok ||
#ifdef EVENINGOS_WITH_LUA
        lua::install(commands, fs) != Registration::ok ||
#endif
        scripts.install() != Registration::ok) {
        out.write("Startup command registration failed\n");
        return;
    }
    // Diagnostics are emitted by the runner. Leave recovery to the operator.
    (void)scripts.run("/etc/rc.eos", true);
}
}
