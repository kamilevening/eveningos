#pragma once
#include <eveningos/services.hpp>
#include <eveningos/shell.hpp>

namespace evening {
struct DemoService final : Service {
    bool online = false;
    bool start() override { online = true; return true; }
    void stop() override { online = false; }
    bool healthy() const override { return online; }
};

class Demo {
    DemoService sensor, telemetry;
    Services<2> registry;
public:
    Demo() {
        registry.add("telemetry", telemetry, {&sensor});
        registry.add("sensor", sensor);
        registry.start();
    }
    ~Demo() { registry.stop(); }
    void restart() {
        registry.stop();
        registry.start();
    }
    bool command(std::string_view cmd, Console& port) {
        if (cmd == "service stop") registry.stop();
        else if (cmd == "service restart") restart();
        else if (cmd == "service start") registry.start();
        else if (cmd != "service list") return false;
        registry.inspect([&](auto name, auto state) {
            port.write(name);
            port.write(" [demo] ");
            port.write(state);
            port.write("\n");
        });
        return true;
    }
};
}
