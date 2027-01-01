#include <eveningos/vi/commands.hpp>

namespace evening::vi {
namespace {
struct Vi {
    static constexpr CommandSpec spec{
        "vi", "Edit a text file", {"FILE", 1, 1}, {},
        "Editor commands:\n"
        "  i / a / o  Insert, append, open line\n"
        "  Esc        Return to normal mode\n"
        "  h j k l    Move (or use arrows)\n"
        "  gg / G     First / last line\n"
        "  0 / $      Start / end of line\n"
        "  x / dd     Delete character / line\n"
        "  :w / :wq   Save / save and quit\n"
        "  :q / :q!   Quit / discard changes"};
    static Action execute(Context& ctx, Console&, const Arguments& args) {
        edit(ctx, args[0]);
        return Action::keep;
    }
};
}

Registration install(Shell& shell, Context& ctx) {
    const Command commands[] = {Command::bind<Vi>(ctx)};
    static_assert(sizeof commands / sizeof commands[0] == command_count, "Update vi command count");
    return shell.add_group(commands);
}
}
