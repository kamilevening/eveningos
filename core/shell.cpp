#include <eveningos/shell.hpp>

namespace evening {
struct Shell::Help {
    static constexpr CommandSpec spec{"help", "List registered commands"};
    static Action execute(Shell& shell, Console& out, std::string_view) {
        for (std::size_t i = 0; i < shell.count; ++i) {
            const auto& cmd = shell.commands[i];
            out.write(cmd.name);
            out.write(" - ");
            out.write(cmd.description);
            out.write("\n");
        }
        return Action::keep;
    }
};

Shell::Shell(Console& console) : port(console) {
    commands[count++] = Command::bind<Help>(*this);
}

Registration Shell::add(Command command) {
    if (!command.handler || command.name.empty() || command.description.empty())
        return Registration::invalid;
    for (unsigned char ch : command.name)
        if (ch < 33 || ch > 126) return Registration::invalid;
    for (std::size_t i = 0; i < count; ++i)
        if (commands[i].name == command.name) return Registration::duplicate;
    if (count == capacity) return Registration::full;
    commands[count++] = command;
    return Registration::ok;
}

Action Shell::execute(std::string_view line) {
    const auto first = line.find_first_not_of(" \t");
    if (first == line.npos) return Action::keep;
    line = line.substr(first, line.find_last_not_of(" \t") - first + 1);
    const auto end = line.find_first_of(" \t");
    const auto name = line.substr(0, end);
    const auto start = line.find_first_not_of(" \t", end);
    const auto args = start == line.npos ? std::string_view{} : line.substr(start);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& cmd = commands[i];
        if (cmd.name != name) continue;
        if (!args.empty() && !cmd.accepts_args) {
            port.write("Unexpected arguments. Try help.\n");
            return Action::keep;
        }
        return cmd.handler(port, args, cmd.context);
    }
    port.write("Unknown command. Try help.\n");
    return Action::keep;
}
}
