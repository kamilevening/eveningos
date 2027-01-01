#include <eveningos/vfs/commands.hpp>

namespace evening::vfs {
namespace {
Output sink(Console& out) {
    return {[](void* c, View bytes) { static_cast<Console*>(c)->write(bytes); }, &out};
}

Action report(Console& out, Error error) {
    if (error != Error::ok) {
        out.write("vfs: ");
        out.write(message(error));
        out.write("\n");
    }
    return Action::keep;
}

struct Pwd {
    static constexpr CommandSpec spec{"pwd", "Show current directory"};

    static Action execute(Vfs& fs, Console& out, View) {
        out.write(fs.cwd());
        out.write("\n");
        return Action::keep;
    }
};

struct Cd {
    static constexpr CommandSpec spec{"cd", "[DIR]  Change directory", true};

    static Action execute(Vfs& fs, Console& out, View args) {
        return report(out, fs.cd(args.empty() ? "/" : args));
    }
};

struct Ls {
    static constexpr CommandSpec spec{"ls", "[DIR]  List entries", true};

    static Action execute(Vfs& fs, Console& out, View args) {
        return report(out, fs.list(args.empty() ? "." : args, sink(out)));
    }
};

struct Mkdir {
    static constexpr CommandSpec spec{"mkdir", "DIR  Create directory", true};

    static Action execute(Vfs& fs, Console& out, View args) {
        return report(out, fs.mkdir(args));
    }
};

struct Cat {
    static constexpr CommandSpec spec{"cat", "FILE  Print contents", true};

    static Action execute(Vfs& fs, Console& out, View args) {
        const auto error = fs.read(args, sink(out));
        if (error == Error::ok) out.write("\n");
        return report(out, error);
    }
};

struct Write {
    static constexpr CommandSpec spec{"write", "FILE TEXT  Replace contents", true};

    static Action execute(Vfs& fs, Console& out, View args) {
        const auto split = args.find_first_of(" \t");
        const auto start = args.find_first_not_of(" \t", split);
        if (start == View::npos) {
            out.write("Usage: write PATH TEXT\n");
            return Action::keep;
        }
        return report(out, fs.write(args.substr(0, split), args.substr(start)));
    }
};

struct Touch {
    static constexpr CommandSpec spec{"touch", "FILE  Create if absent", true};

    static Action execute(Vfs& fs, Console& out, View args) {
        return report(out, fs.touch(args));
    }
};

struct Move {
    static constexpr CommandSpec spec{"mv", "SOURCE DEST  Move without overwrite", true};

    static Action execute(Vfs& fs, Console& out, View args) {
        const auto split = args.find_first_of(" \t");
        const auto start = args.find_first_not_of(" \t", split);
        if (start == View::npos || args.find_first_of(" \t", start) != View::npos) {
            out.write("Usage: mv SOURCE DEST\n");
            return Action::keep;
        }
        return report(out, fs.move(args.substr(0, split), args.substr(start)));
    }
};

struct Rm {
    static constexpr CommandSpec spec{"rm", "PATH  Remove file or empty directory", true};

    static Action execute(Vfs& fs, Console& out, View args) {
        return report(out, fs.remove(args));
    }
};
}

Registration install(Shell& shell, Vfs& fs) {
    const Command commands[] = {
        Command::bind<Pwd>(fs),
        Command::bind<Cd>(fs),
        Command::bind<Ls>(fs),
        Command::bind<Mkdir>(fs),
        Command::bind<Cat>(fs),
        Command::bind<Write>(fs),
        Command::bind<Touch>(fs),
        Command::bind<Move>(fs),
        Command::bind<Rm>(fs)
    };
    static_assert(sizeof commands / sizeof commands[0] == command_count, "Update vfs command count");
    return shell.add_group(commands);
}
}
