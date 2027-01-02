#include <eveningos/config.hpp>
#include <eveningos/shell/config.hpp>
#ifdef EVENINGOS_WITH_VI
#include <eveningos/vi/config.hpp>
#endif
#include <eveningos/ram/volume.hpp>
#include <string>

int check_console_config() {
    using namespace evening;
    using namespace vfs;
    RamVolume<3, 300> etc;
    Vfs fs;
    if (fs.mount("etc", etc) != Error::ok) return 1;
    ShellSettings settings;
#ifdef EVENINGOS_WITH_VI
    vi::Settings viewport;
#endif
    static unsigned warnings;
    auto check = [&](View prompt, unsigned errors) {
        warnings = 0;
        auto warn = [](const char*) { ++warnings; };
        config::load_scoped(fs, settings, warn);
#ifdef EVENINGOS_WITH_VI
        config::load_scoped(fs, viewport, warn);
#endif
        return warnings == errors && View(settings.prompt) == prompt && !fs.has_open_files();
    };
    if (!check("", 0)) return 2;
#ifdef EVENINGOS_WITH_VI
    if (fs.replace("/etc/eveningos.conf", "prompt=ok\nvi.rows=99") != Error::ok ||
        !check("ok ", 1) || viewport.rows) return 14;
    if (fs.replace("/etc/eveningos.conf", "prompt=bad\tprompt\nvi.rows=7") != Error::ok ||
        !check("", 1) || viewport.rows != 7) return 15;
#endif
    if (fs.replace("/etc/eveningos.conf", "prompt=lab\nvi.rows=4") != Error::ok ||
        !check("lab ", 0)) return 3;
    const auto shell = ShellSettings::path;
    if (fs.replace(shell, "prompt=" + std::string(32, 'a')) != Error::ok ||
        !check(std::string(32, 'a') + " ", 0)) return 4;
    for (auto text : {"prompt=123456789012345678901234567890123", "prompt=ab\tcd",
                      "prompt=x\nprompt=y", "vi.rows=4", "rows=3"})
        if (fs.replace(shell, text) != Error::ok || !check("", 1)) return 5;
    if (fs.replace(shell, "prompt=new>") != Error::ok || !check("new> ", 0)) return 6;
#ifdef EVENINGOS_WITH_VI
    if (viewport.rows != 4) return 7;
    const auto editor = vi::Settings::path;
    for (auto text : {"rows=0", "rows=23", "rows=-1", "rows=3x", "rows=1\nrows=2",
                      "rows=001", "prompt=x", "vi.rows=3"})
        if (fs.replace(editor, text) != Error::ok || !check("new> ", 1) ||
            viewport.rows) return 8;
    if (fs.replace(editor, "rows=22") != Error::ok || !check("new> ", 0) ||
        viewport.rows != 22) return 9;
    if (fs.replace(shell, "bad") != Error::ok || !check("", 1) ||
        viewport.rows != 22) return 10;
    if (fs.remove(shell) != Error::ok || fs.replace(editor, "rows=1") != Error::ok ||
        !check("lab ", 0) || viewport.rows != 1) return 11;
    if (fs.replace(editor, "") != Error::ok || !check("lab ", 0) || viewport.rows) return 12;
#else
    if (fs.replace("/etc/vi.config", "invalid") != Error::ok || !check("new> ", 0)) return 13;
#endif
    return 0;
}
