#include <eveningos/proc/volume.hpp>
#include <eveningos/branding.hpp>
#include <eveningos/osal.hpp>

namespace evening::vfs {
Error ProcVolume::access(Op op, View path, View, Output out) {
    if (op == Op::touch || op == Op::mkdir || op == Op::remove || op == Op::write) return Error::read_only;
    if (path.empty()) {
        if (op == Op::list && out.entry("version", false)) out.entry("uptime_ms", false);
        return Error::ok;
    }
    if (path != "version" && path != "uptime_ms") return Error::missing;
    if (op != Op::read) return Error::not_dir;
    if (path == "version") {
        View version = brand::version;
        out(version.substr(0, version.size()-1));
    } else {
        auto ms = osal::uptime_ms();
        char buffer[20];
        auto* end = buffer + sizeof buffer;
        auto* p = end;
        do {
            *--p = static_cast<char>('0' + ms % 10);
            ms /= 10;
        } while (ms);
        out({p, static_cast<std::size_t>(end-p)});
    }
    return Error::ok;
}
}
