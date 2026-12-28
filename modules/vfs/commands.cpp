#include <eveningos/vfs_commands.hpp>

namespace evening::vfs {
namespace {
enum class CommandId { pwd, cd, ls, mkdir, cat, write, rm };

template<CommandId id>
Action run(Console& out, View args, void* context) {
    auto& fs = *static_cast<Vfs*>(context);
    Output sink{[](void* c, View bytes) { static_cast<Console*>(c)->write(bytes); }, &out};
    Error error = Error::ok;
    if constexpr (id == CommandId::pwd) {
        out.write(fs.cwd());
        out.write("\n");
    } else if constexpr (id == CommandId::cd) error = fs.cd(args.empty() ? "/" : args);
    else if constexpr (id == CommandId::ls) error = fs.list(args.empty() ? "." : args, sink);
    else if constexpr (id == CommandId::mkdir) error = fs.mkdir(args);
    else if constexpr (id == CommandId::rm) error = fs.remove(args);
    else if constexpr (id == CommandId::cat) {
        error = fs.read(args, sink);
        if (error == Error::ok) out.write("\n");
    } else {
        const auto split = args.find_first_of(" \t");
        const auto start = args.find_first_not_of(" \t", split);
        if (start == View::npos) {
            out.write("Usage: write PATH TEXT\n");
            return Action::keep;
        }
        error = fs.write(args.substr(0, split), args.substr(start));
    }
    if (error != Error::ok) {
        out.write("vfs: ");
        out.write(message(error));
        out.write("\n");
    }
    return Action::keep;
}
}

Registration install(Shell& shell, Vfs& fs) {
    const Command commands[] = {
        {"pwd", "Show current directory", run<CommandId::pwd>, &fs},
        {"cd", "[DIR]  Change directory", run<CommandId::cd>, &fs, true},
        {"ls", "[DIR]  List entries", run<CommandId::ls>, &fs, true},
        {"mkdir", "DIR  Create directory", run<CommandId::mkdir>, &fs, true},
        {"cat", "FILE  Print contents", run<CommandId::cat>, &fs, true},
        {"write", "FILE TEXT  Replace contents", run<CommandId::write>, &fs, true},
        {"rm", "PATH  Remove file or empty directory", run<CommandId::rm>, &fs, true}
    };
    return shell.add_group(commands);
}
}
