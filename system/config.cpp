#include "config.hpp"
#include <eveningos/config.hpp>

namespace evening {
namespace {
using vfs::Error;

// Compatibility for the combined pre-0.5.17 format only. New settings belong
// to their owner and never need entries in this adapter.
struct Legacy : ConsoleSettings {
    bool accept(vfs::View key, vfs::View value) {
        if (key == "vi.rows") {
#ifdef EVENINGOS_WITH_VI
            return editor.accept("rows", value);
#else
            return true; // Preserve prompts on devices built without the editor.
#endif
        }
        return shell.accept(key, value);
    }
};
}

void ConsoleSettings::load(vfs::Vfs& fs, void (*warn)(const char*)) {
    const auto shell_rc = config::load(fs, ShellSettings::path, shell);
    bool need_legacy = shell_rc == Error::missing;
    if (shell_rc != Error::missing && shell_rc != Error::ok && warn)
        warn("Ignoring invalid /etc/shell.config, using defaults");
#ifdef EVENINGOS_WITH_VI
    const auto vi_rc = config::load(fs, vi::Settings::path, editor);
    need_legacy = need_legacy || vi_rc == Error::missing;
    if (vi_rc != Error::missing && vi_rc != Error::ok && warn)
        warn("Ignoring invalid /etc/vi.config, using defaults");
#endif
    if (!need_legacy) return;

    Legacy old{};
    auto rc = config::load(fs, "/etc/eveningos.conf", old);
    if (rc == Error::missing) rc = config::load(fs, "/flash/eveningos.conf", old);
    if (rc == Error::missing) return;
    if (rc != Error::ok) {
        if (warn) warn("Ignoring invalid boot configuration, using defaults");
        return;
    }
    if (shell_rc == Error::missing) shell = old.shell;
#ifdef EVENINGOS_WITH_VI
    if (vi_rc == Error::missing) editor = old.editor;
#endif
}
}
