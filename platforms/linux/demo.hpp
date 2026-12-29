#pragma once
#include <eveningos/services/commands.hpp>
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
        return register_services(shell, registry) == Registration::ok &&
               shell.add(Command::bind<Update>(*this)) == Registration::ok;
    }
private:
    Trial trial;
    struct Update {
        static constexpr CommandSpec spec{"demo", "A/B model: status | stage | confirm", true};
        static Action execute(Demo& demo, Console& out, std::string_view arg) {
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
    };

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
