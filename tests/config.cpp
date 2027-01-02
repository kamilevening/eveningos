#include "common/entry.hpp"
#include <eveningos/config.hpp>
#include <eveningos/ram/volume.hpp>
#include <string>

TEST_ENTRY(config)() {
    using namespace evening;
    using namespace vfs;
    struct Example {
        std::string name;
        bool accept(View key, View value) {
            if (key != "name" || !name.empty()) return false;
            name.assign(value.data(), value.size());
            return true;
        }
    } settings;
    RamVolume<1, 300> volume;
    Vfs fs;
    constexpr auto path = "/etc/example.config";
    auto load = [&] { return config::load(fs, path, settings); };
    if (fs.mount("etc", volume) != Error::ok || load() != Error::missing) return 1;
    auto read = [&](View text, Error expected = Error::ok) {
        return fs.replace(path, text) == Error::ok && load() == expected &&
               !fs.has_open_files();
    };
    if (!read("# example\r\n\tname = a=b \t\r\n") || settings.name != "a=b") return 2;
    if (!read("") || !settings.name.empty()) return 3;
    for (auto text : {"name=x\nname=y", "unknown=1", "name", "name= ", "=x",
                      "name=\033[2J", "name=x\ninvalid", "name=a\r", "name=\x80"})
        if (!read(text, Error::invalid) || !settings.name.empty()) return 4;
    if (!read(View("name=a\0b", 8), Error::invalid)) return 5;
    if (!read("#" + std::string(255, 'x'))) return 6;
    if (!read("#" + std::string(256, 'x'), Error::too_large)) return 7;
    if (!read("name=ok")) return 8;
    auto held = fs.open(path);
    if (!held || load() != Error::busy || !settings.name.empty()) return 9;
    if (held.close() != Error::ok || fs.remove(path) != Error::ok ||
        load() != Error::missing || fs.has_open_files()) return 10;
    return 0;
}
