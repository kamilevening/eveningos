#include <eveningos/system/console.hpp>
#include <eveningos/branding.hpp>

namespace evening {
Session SystemConsole::run(Terminal& port, SystemStorage& storage, InputMode mode,
                          bool prompt) {
    return session(port, storage, mode, prompt, nullptr, 0);
}

Session SystemConsole::session(Terminal& port, [[maybe_unused]] SystemStorage& storage,
                               InputMode mode, bool show_prompt,
                               const Command* local, std::size_t count) {
    const char* prompt = brand::prompt;
#ifdef EVENINGOS_WITH_CONFIG
    if (*storage.settings.prompt) prompt = storage.settings.prompt;
#endif
    Shell shell(port);
    if (!register_system(shell)) return Session::setup_error;
    for (std::size_t i = 0; i < count; ++i)
        if (shell.add(local[i]) != Registration::ok) return Session::setup_error;

#ifdef EVENINGOS_WITH_VFS
    if (!storage.fs || vfs::install(shell, *storage.fs) != Registration::ok)
        return Session::setup_error;
#endif
    // The editor and shell share the decoder, including pending CRLF bytes.
    KeyReader keys(port);
#ifdef EVENINGOS_WITH_VI
    vi::Context editor{port, mode == InputMode::raw ? &keys : nullptr, *storage.fs, workspace};
#ifdef EVENINGOS_WITH_CONFIG
    editor.rows = storage.settings.vi_rows;
#endif
    if (vi::install(shell, editor) != Registration::ok) return Session::setup_error;
#endif
    port.write(brand::banner);
    return run_session(shell, port, mode, show_prompt ? prompt : "", history, keys);
}
}
