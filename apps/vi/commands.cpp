#include <eveningos/vi/commands.hpp>

namespace evening::vi {
namespace {
struct Vi {
    static constexpr CommandSpec spec{"vi", "FILE  Edit a text file", true};
    static Action execute(Context& ctx, Console&, std::string_view path) {
        edit(ctx, path);
        return Action::keep;
    }
};
}

Registration install(Shell& shell, Context& ctx) {
    return shell.add(Command::bind<Vi>(ctx));
}
}
