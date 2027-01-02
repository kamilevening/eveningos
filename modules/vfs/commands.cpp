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
        return Action::failed;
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
    static constexpr CommandSpec spec{"cd", "Change directory", {"[DIR]", 0, 1}};

    static Action execute(Vfs& fs, Console& out, const Arguments& args) {
        return report(out, fs.cd(args.count() ? args[0] : "/"));
    }
};

struct Ls {
    static constexpr CommandSpec spec{"ls", "List entries", {"[DIR]", 0, 1}};

    static Action execute(Vfs& fs, Console& out, const Arguments& args) {
        return report(out, fs.list(args.count() ? args[0] : ".", sink(out)));
    }
};

struct Mkdir {
    static constexpr CommandSpec spec{"mkdir", "Create directory", {"DIR", 1, 1}};

    static Action execute(Vfs& fs, Console& out, const Arguments& args) {
        return report(out, fs.mkdir(args[0]));
    }
};

struct Cat {
    static constexpr CommandSpec spec{"cat", "Print contents", {"FILE", 1, 1}};

    static Action execute(Vfs& fs, Console& out, const Arguments& args) {
        const auto error = fs.read(args[0], sink(out));
        if (error == Error::ok) out.write("\n");
        return report(out, error);
    }
};

struct Write {
    static constexpr CommandSpec spec{"write", "Replace contents", {"PATH TEXT", 2, 2, true}};

    static Action execute(Vfs& fs, Console& out, const Arguments& args) {
        return report(out, fs.write(args[0], args[1]));
    }
};

struct Touch {
    static constexpr CommandSpec spec{"touch", "Create if absent", {"FILE", 1, 1}};

    static Action execute(Vfs& fs, Console& out, const Arguments& args) {
        return report(out, fs.touch(args[0]));
    }
};

struct Move {
    static constexpr CommandSpec spec{"mv", "Move without overwrite", {"SOURCE DEST", 2, 2}};

    static Action execute(Vfs& fs, Console& out, const Arguments& args) {
        return report(out, fs.move(args[0], args[1]));
    }
};

struct Copy {
    static constexpr CommandSpec spec{"cp", "Copy a file without overwrite", {"SOURCE DEST", 2, 2},
        {}, "DEST may be an existing directory or a new filename on any writable volume."};

    static Action execute(Vfs& fs, Console& out, const Arguments& args) {
        return report(out, fs.copy(args[0], args[1]));
    }
};

struct Rm {
    enum : std::uint32_t { Recursive = 1 };
    static constexpr OptionSpec options[] = {
        {'r', "recursive", "Remove a directory and its contents", Recursive}
    };
    static constexpr CommandSpec spec{"rm", "Remove file or empty directory", {"PATH", 1, 1}, options};

    static Action execute(Vfs& fs, Console& out, const Arguments& args) {
        return report(out, args.has(Recursive) ? fs.remove_tree(args[0]) : fs.remove(args[0]));
    }
};
}

Registration install(Dispatcher& dispatcher, Vfs& fs) {
    const Command commands[] = {
        Command::bind<Pwd>(fs),
        Command::bind<Cd>(fs),
        Command::bind<Ls>(fs),
        Command::bind<Mkdir>(fs),
        Command::bind<Cat>(fs),
        Command::bind<Write>(fs),
        Command::bind<Touch>(fs),
        Command::bind<Move>(fs),
        Command::bind<Copy>(fs),
        Command::bind<Rm>(fs)
    };
    static_assert(sizeof commands / sizeof commands[0] == command_count, "Update vfs command count");
    return dispatcher.add_group(commands);
}
}
