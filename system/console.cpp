#include <eveningos/system/console.hpp>
#include <eveningos/branding.hpp>

#ifdef EVENINGOS_WITH_CONFIG
#include "config.hpp"
#endif

namespace evening {
SystemConsole::SystemConsole([[maybe_unused]] Warning warning)
#ifdef EVENINGOS_WITH_CONFIG
    : warn(warning)
#endif
{}

Session SystemConsole::run(Terminal& port, SystemStorage& storage, InputMode mode,
                          bool prompt) {
    return session(port, storage, mode, prompt, nullptr, 0);
}

Session SystemConsole::session(Terminal& port, [[maybe_unused]] SystemStorage& storage,
                               InputMode mode, bool show_prompt,
                               const Command* local, std::size_t count) {
    const char* prompt = brand::prompt;
#ifdef EVENINGOS_WITH_VFS
    if (!storage.fs) return Session::setup_error;
#endif
#ifdef EVENINGOS_WITH_CONFIG
    ConsoleSettings settings;
    settings.load(*storage.fs, warn);
    if (*settings.shell.prompt) prompt = settings.shell.prompt;
#endif
    Shell shell(port);
    if (!register_system(shell)) return Session::setup_error;
    for (std::size_t i = 0; i < count; ++i)
        if (shell.add(local[i]) != Registration::ok) return Session::setup_error;

#ifdef EVENINGOS_WITH_VFS
    if (vfs::install(shell, *storage.fs) != Registration::ok)
        return Session::setup_error;
#endif
    // The editor and shell share the decoder, including pending CRLF bytes.
    KeyReader keys(port);
#ifdef EVENINGOS_WITH_VI
    vi::Context editor{port, mode == InputMode::raw ? &keys : nullptr, *storage.fs, workspace};
#ifdef EVENINGOS_WITH_CONFIG
    editor.rows = settings.editor.rows;
#endif
    if (vi::install(shell, editor) != Registration::ok) return Session::setup_error;
#endif
    port.write(brand::banner);
    return run_session(shell, port, mode, show_prompt ? prompt : "", history, keys);
}
}
