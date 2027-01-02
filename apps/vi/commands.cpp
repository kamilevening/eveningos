#include <eveningos/vi/commands.hpp>
#ifdef EVENINGOS_WITH_CONFIG
#include <eveningos/config.hpp>
#include <eveningos/vi/config.hpp>
#endif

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
        "  :q / :q!   Quit / discard changes", true};
    static Action execute(Context& ctx, Console&, const Arguments& args) {
        edit(ctx, args[0]);
        return Action::keep;
    }
};
}

Registration install(Dispatcher& dispatcher, Context& ctx, [[maybe_unused]] void (*warn)(const char*)) {
#ifdef EVENINGOS_WITH_CONFIG
    Settings settings;
    config::load_scoped(ctx.fs, settings, warn);
    ctx.rows = settings.rows;
#endif
    const Command commands[] = {Command::bind<Vi>(ctx)};
    static_assert(sizeof commands / sizeof commands[0] == command_count, "Update vi command count");
    return dispatcher.add_group(commands);
}
}
