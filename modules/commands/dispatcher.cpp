#include <eveningos/commands/dispatcher.hpp>

namespace evening {
namespace {
void usage(Console& out, const CommandSpec& spec) {
    out.write("Usage: ");
    out.write(spec.name);
    if (spec.options.size) out.write(" [OPTIONS]");
    if (!spec.operands.usage.empty()) {
        out.write(" ");
        out.write(spec.operands.usage);
    }
    out.write("\n");
}

void describe(Console& out, const CommandSpec& spec) {
    out.write(spec.name);
    out.write(" - ");
    out.write(spec.description);
    out.write("\n");
    usage(out, spec);
    out.write("Options:\n");
    for (std::size_t i = 0; i < spec.options.size; ++i) {
        const auto& opt = spec.options.data[i];
        out.write("  -");
        out.write({&opt.short_name, 1});
        out.write(", --");
        out.write(opt.long_name);
        out.write("  ");
        out.write(opt.description);
        out.write("\n");
    }
    out.write("  -h, --help  Show this help\n");
    if (!spec.details.empty()) {
        out.write(spec.details);
        out.write("\n");
    }
}
}

std::string_view Command::name() const {
#ifndef EVENINGOS_STATIC_COMMANDS
    if (!definition) return raw.name;
#endif
    return definition->spec.name;
}

std::string_view Command::description() const {
#ifndef EVENINGOS_STATIC_COMMANDS
    if (!definition) return raw.description;
#endif
    return definition->spec.description;
}

struct Dispatcher::Help {
    static constexpr CommandSpec spec{"help", "List registered commands", {"[COMMAND]", 0, 1}};
    static Action execute(Dispatcher& dispatcher, Console& out, const Arguments& args) {
        if (args.count()) {
            if (auto* cmd = dispatcher.find(args[0])) return dispatcher.dispatch(*cmd, {}, true);
            out.write("Unknown command. Try help.\n");
            return Action::failed;
        }
        for (std::size_t i = 0; i < dispatcher.count; ++i) {
            const auto& cmd = dispatcher.commands[i];
            out.write(cmd.name());
            out.write(" - ");
            out.write(cmd.description());
            out.write("\n");
        }
        return Action::keep;
    }
};

Dispatcher::Dispatcher(Console& console) : port(console) {
    commands[count++] = Command::bind<Help>(*this);
}

const Command* Dispatcher::find(std::string_view name) const {
    for (std::size_t i = 0; i < count; ++i)
        if (commands[i].name() == name) return &commands[i];
    return nullptr;
}

Registration Dispatcher::install(const Command* group, std::size_t size) {
    // A failed module install must leave both the command names and the
    // capacity available to the next module.
    const auto before = count;
    for (std::size_t i = 0; i < size; ++i) {
        const auto result = add(group[i]);
        if (result != Registration::ok) {
            while (count > before) commands[--count] = {};
            return result;
        }
    }
    return Registration::ok;
}

Registration Dispatcher::add(Command command) {
    if (command.definition) {
        const auto& spec = command.definition->spec;
        if (spec.operands.minimum > spec.operands.maximum || !spec.options.valid())
            return Registration::invalid;
    } else {
#ifndef EVENINGOS_STATIC_COMMANDS
        if (!command.raw.handler) return Registration::invalid;
#else
        return Registration::invalid;
#endif
    }
    if (command.name().empty() || command.description().empty()) return Registration::invalid;
    for (unsigned char ch : command.name())
        if (ch < 33 || ch > 126) return Registration::invalid;
    if (find(command.name())) return Registration::duplicate;
    if (count == capacity) return Registration::full;
    commands[count++] = command;
    return Registration::ok;
}

Action Dispatcher::dispatch(const Command& cmd, std::string_view input, bool show_help, Variables vars) {
#ifndef EVENINGOS_STATIC_COMMANDS
    const CommandSpec fallback{cmd.raw.name, cmd.raw.description, cmd.raw.accepts};
    const auto& spec = cmd.definition ? cmd.definition->spec : fallback;
#else
    const auto& spec = cmd.definition->spec;
#endif
    Arguments args;
    using Result = Arguments::Result;
    switch (show_help ? Result::help : args.parse(spec, input, vars)) {
    case Result::help:
        describe(port, spec);
        return Action::keep;
    case Result::variable:
        port.write("Undefined variable.\n");
        break;
    case Result::overflow:
        port.write("Expanded arguments too long.\n");
        break;
    case Result::quote:
        port.write("Unclosed quote.\n");
        break;
    case Result::option:
        port.write("Unknown option. Try ");
        port.write(spec.name);
        port.write(" -h.\n");
        break;
    case Result::arity:
        if (!spec.operands.maximum) port.write("Unexpected arguments. Try help.\n");
        else usage(port, spec);
        break;
    case Result::ok:
#ifndef EVENINGOS_STATIC_COMMANDS
        if (!cmd.definition) return cmd.raw.handler(port, args[0], cmd.context);
#endif
        return cmd.definition->invoke(port, args, cmd.context);
    }
    return Action::failed;
}

Action Dispatcher::execute(std::string_view line) {
    const auto result = evaluate(line, false);
    return result == Action::failed ? Action::keep : result;
}

Action Dispatcher::execute_script(std::string_view line, Variables vars) {
    return evaluate(line, true, vars);
}

Action Dispatcher::evaluate(std::string_view line, bool scripted, Variables vars) {
    if (line.size() > Arguments::limit || line.find('\0') != line.npos) {
        port.write("Invalid line (95 printable ASCII bytes max)\n");
        return Action::failed;
    }
    const auto first = line.find_first_not_of(" \t");
    if (first == line.npos) return Action::keep;
    line = line.substr(first, line.find_last_not_of(" \t") - first + 1);
    const auto end = line.find_first_of(" \t");
    const auto name = line.substr(0, end);
    if (const auto* cmd = find(name)) {
        if (scripted && cmd->definition && cmd->definition->spec.interactive_only) {
            port.write("Interactive command only.\n");
            return Action::failed;
        }
        const auto start = line.find_first_not_of(" \t", end);
        return dispatch(*cmd, start == line.npos ? std::string_view{} : line.substr(start), false, vars);
    }
    port.write("Unknown command. Try help.\n");
    return Action::failed;
}
}
