#include "common/entry.hpp"
#include <eveningos/config.hpp>
#include <eveningos/ram/volume.hpp>
#include <string>

TEST_ENTRY(config)() {
    using namespace evening;
    using namespace vfs;
    RamVolume<1, 300> volume;
    Vfs fs;
    config::Settings settings;
    constexpr auto path = "/flash/eveningos.conf";
    auto defaults = [&] { return !*settings.prompt && !settings.vi_rows && !fs.has_open_files(); };
    if (fs.mount("flash", volume) != Error::ok || config::load(fs, settings) != Error::ok ||
        !defaults()) return 1;
    auto read = [&](View text, Error expected = Error::ok) {
        return fs.replace(path, text) == Error::ok && config::load(fs, settings) == expected &&
               !fs.has_open_files();
    };
    if (!read("# boot\r\n prompt = my board> \r\n\tvi.rows=22") ||
        View(settings.prompt) != "my board> " || settings.vi_rows != 22) return 2;
    if (!read("vi.rows=1") || *settings.prompt || settings.vi_rows != 1) return 3;
    if (!read("") || !defaults()) return 4;
    for (auto text : {"prompt=ok\nvi.rows=0", "vi.rows=23", "vi.rows=-1", "vi.rows=3x",
                      "unknown=1", "prompt", "prompt= ", "prompt=a\nprompt=b",
                      "vi.rows=2\nvi.rows=3", "prompt=\033[2J", "prompt=ab\tcd"})
        if (!read(text, Error::invalid) || !defaults()) return 5;
    if (!read(View("prompt=a\0b", 10), Error::invalid) || !defaults()) return 6;
    if (!read("prompt=" + std::string(32, 'a')) || View(settings.prompt).size() != 33) return 7;
    if (!read("prompt=" + std::string(33, 'a'), Error::invalid) || !defaults()) return 8;
    if (!read("#" + std::string(255, 'x'))) return 9;
    if (!read("#" + std::string(256, 'x'), Error::too_large) || !defaults()) return 10;
    if (!read("prompt=ok")) return 11;
    auto held = fs.open(path);
    if (!held || config::load(fs, settings) != Error::busy || *settings.prompt) return 12;
    if (held.close() != Error::ok || fs.remove(path) != Error::ok ||
        config::load(fs, settings) != Error::ok || !defaults()) return 13;
    return 0;
}
