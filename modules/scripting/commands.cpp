#include <eveningos/scripting/engine.hpp>

namespace evening::scripting {
namespace {
struct Run {
    static constexpr CommandSpec spec{"run", "Run EveningOS commands", {"FILE.eos", 1, 1}};
    static Action execute(Engine& engine, Console&, const Arguments& args) {
        return engine.run(args[0]) ? Action::keep : Action::failed;
    }
};
}
Registration Engine::install() {
    return dispatcher.add(Command::bind<Run>(*this));
}
}
