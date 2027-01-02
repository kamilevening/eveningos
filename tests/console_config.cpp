#include "../system/config.hpp"
#include <eveningos/ram/volume.hpp>
#include <string>

int check_console_config() {
    using namespace evening;
    using namespace vfs;
    RamVolume<3, 300> etc;
    RamVolume<1, 300> flash;
    Vfs fs;
    if (fs.mount("etc", etc) != Error::ok || fs.mount("flash", flash) != Error::ok) return 1;
    ConsoleSettings settings;
    static unsigned warnings;
    auto check = [&](View prompt, unsigned errors) {
        warnings = 0;
        settings.load(fs, [](const char*) { ++warnings; });
        return warnings == errors && View(settings.shell.prompt) == prompt && !fs.has_open_files();
    };
    if (!check("", 0) || fs.replace("/flash/eveningos.conf", "prompt=old") != Error::ok ||
        !check("old ", 0)) return 2;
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
    if (settings.editor.rows != 4) return 7;
    const auto editor = vi::Settings::path;
    for (auto text : {"rows=0", "rows=23", "rows=-1", "rows=3x", "rows=1\nrows=2",
                      "rows=001", "prompt=x", "vi.rows=3"})
        if (fs.replace(editor, text) != Error::ok || !check("new> ", 1) ||
            settings.editor.rows) return 8;
    if (fs.replace(editor, "rows=22") != Error::ok || !check("new> ", 0) ||
        settings.editor.rows != 22) return 9;
    if (fs.replace(shell, "bad") != Error::ok || !check("", 1) ||
        settings.editor.rows != 22) return 10;
    if (fs.remove(shell) != Error::ok || fs.replace(editor, "rows=1") != Error::ok ||
        !check("lab ", 0) || settings.editor.rows != 1) return 11;
    if (fs.replace(editor, "") != Error::ok || !check("lab ", 0) || settings.editor.rows) return 12;
#else
    if (fs.replace("/etc/vi.config", "invalid") != Error::ok || !check("new> ", 0)) return 13;
#endif
    return 0;
}
