#pragma once
#include <eveningos/services.hpp>
#include <eveningos/trial.hpp>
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
    void reset(Console& out) {
        restart();
        trial.reset();
        status(out);
    }
    bool install(Shell& shell) {
        return shell.add({"service", "list | stop | start | restart (demo)", service, this, true}) == Registration::ok &&
               shell.add({"demo", "A/B model: status | stage | confirm", update, this, true}) == Registration::ok;
    }
private:
    Trial trial;
    static Action service(Console& out, std::string_view arg, void* self) {
        auto& demo = *static_cast<Demo*>(self);
        if (arg == "stop") demo.registry.stop();
        else if (arg == "restart") demo.restart();
        else if (arg == "start") demo.registry.start();
        else if (arg != "list") {
            out.write("Usage: service list | stop | start | restart\n");
            return Action::keep;
        }
        demo.registry.inspect([&](auto name, auto state) {
            out.write(name);
            out.write(" [demo] ");
            out.write(state);
            out.write("\n");
        });
        return Action::keep;
    }

    static Action update(Console& out, std::string_view arg, void* self) {
        auto& demo = *static_cast<Demo*>(self);
        if (arg == "stage") {
            if (!demo.trial.stage()) out.write("Busy: image already pending\n");
        } else if (arg == "confirm") {
            if (!demo.trial.confirm()) out.write("No running trial\n");
        } else if (arg != "status") {
            out.write("Usage: demo status | stage | confirm\n");
            return Action::keep;
        }
        demo.status(out);
        return Action::keep;
    }

    void status(Console& out) const {
        const char slots[]{trial.running(), trial.confirmed()};
        out.write("model running=");
        out.write({slots, 1});
        out.write(" confirmed=");
        out.write({slots + 1, 1});
        switch (trial.state()) {
            case Trial::State::stable: out.write(" stable\n"); break;
            case Trial::State::staged: out.write(" staged\n"); break;
            case Trial::State::testing: out.write(" trial\n"); break;
        }
    }
};
}
