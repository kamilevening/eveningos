#include <eveningos/system/startup.hpp>
#include <eveningos/scripting/engine.hpp>

namespace evening {
void startup(vfs::Vfs& fs, Console& out) {
    constexpr auto path = "/etc/rc.eos";
    const auto result = scripting::execute(fs, path, out);
    // A missing script is normal. Keep the console available for recovery.
    if (result != scripting::Result::missing) scripting::report(result, path, out);
}
}
