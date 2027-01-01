#pragma once
#include <eveningos/terminal.hpp>
#include <eveningos/vfs/vfs.hpp>

namespace evening::vi {
struct Workspace {
    char bytes[EVENINGOS_VI_BUFFER];
};

// Borrowed for one foreground session. A null keyboard denotes a pipe.
struct Context {
    Terminal& terminal;
    KeyReader* keys;
    vfs::Vfs& fs;
    Workspace& workspace;
    std::uint8_t rows = 0; // zero selects the default
};

void edit(Context&, std::string_view path);
}
