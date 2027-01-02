#pragma once
#include <eveningos/shell/config.hpp>
#include <eveningos/vfs/vfs.hpp>
#ifdef EVENINGOS_WITH_VI
#include <eveningos/vi/config.hpp>
#endif

namespace evening {
struct ConsoleSettings {
    ShellSettings shell;
#ifdef EVENINGOS_WITH_VI
    vi::Settings editor;
#endif
    void load(vfs::Vfs&, void (*warn)(const char*));
};
}
