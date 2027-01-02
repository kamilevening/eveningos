#pragma once
#include <eveningos/session.hpp>
#include <eveningos/system/storage.hpp>
#include <eveningos/system/commands.hpp>
#ifdef EVENINGOS_WITH_VFS
#include <eveningos/vfs/commands.hpp>
#endif
#ifdef EVENINGOS_WITH_VI
#include <eveningos/vi/commands.hpp>
#endif

namespace evening {
// Give each terminal its own buffers. A board can place these in static
// storage without retaining any command context across a reboot.
class SystemConsole {
    HistoryBuffer history;
#ifdef EVENINGOS_WITH_VI
    vi::Workspace workspace;
#endif
    static constexpr auto required = Shell::builtin_count + system_command_count
#ifdef EVENINGOS_WITH_VFS
        + vfs::command_count
#endif
#ifdef EVENINGOS_WITH_VI
        + vi::command_count
#endif
        ;
    static_assert(Shell::capacity >= required, "Increase EVENINGOS_COMMAND_CAPACITY");
    Session session(Terminal&, SystemStorage&, InputMode, bool, const Command*, std::size_t);
public:
    [[nodiscard]] Session run(Terminal& port, SystemStorage& storage, InputMode mode,
                              bool prompt = true) {
        return session(port, storage, mode, prompt, nullptr, 0);
    }

    template<std::size_t N>
    [[nodiscard]] Session run(Terminal& port, SystemStorage& storage, InputMode mode,
                              bool prompt, const Command (&local)[N]) {
        static_assert(Shell::capacity >= required + N, "No room for platform commands");
        return session(port, storage, mode, prompt, local, N);
    }
};
}
