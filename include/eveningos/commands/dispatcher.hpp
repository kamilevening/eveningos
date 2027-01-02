#pragma once
#include <eveningos/terminal.hpp>
#include <eveningos/commands/arguments.hpp>
#include <array>
#include <string_view>

#ifndef EVENINGOS_COMMAND_CAPACITY
#define EVENINGOS_COMMAND_CAPACITY 24
#endif

namespace evening {

enum class Action { keep, reset, quit, failed };
using Handler = Action (*)(Console&, std::string_view args, void* context);

struct Command {
    using Invoke = Action (*)(Console&, const Arguments&, void*);
    struct Definition {
        CommandSpec spec;
        Invoke invoke;
    };

    Command() = default;
#ifndef EVENINGOS_STATIC_COMMANDS
    // Runtime callback registrations retain the old borrowed-string contract.
    Command(std::string_view name, std::string_view description, Handler handler,
            void* state = nullptr, bool accepts = false)
        : context(state), raw{name, description, handler, accepts} {}
#endif

    template<class T>
    static Command bind() {
        static constexpr Definition entry{T::spec,
            [](Console& out, const Arguments& args, void*) -> Action {
                if constexpr (T::spec.operands.legacy) return T::execute(out, args[0]);
                else return T::execute(out, args);
            }};
        return Command(entry, nullptr);
    }

    template<class T, class Context>
    static Command bind(Context& state) {
        static constexpr Definition entry{T::spec,
            [](Console& out, const Arguments& args, void* ptr) -> Action {
                auto& ctx = *static_cast<Context*>(ptr);
                if constexpr (T::spec.operands.legacy) return T::execute(ctx, out, args[0]);
                else return T::execute(ctx, out, args);
            }};
        return Command(entry, &state);
    }

private:
    friend class Dispatcher;
    Command(const Definition& def, void* ptr) : definition(&def), context(ptr) {}
    const Definition* definition = nullptr;
    void* context = nullptr;
#ifndef EVENINGOS_STATIC_COMMANDS
    struct Callback {
        std::string_view name, description;
        Handler handler;
        bool accepts;
    } raw{};
#endif
    std::string_view name() const;
    std::string_view description() const;
};

enum class Registration { ok, invalid, duplicate, full };

class Dispatcher {
public:
    static constexpr std::size_t builtin_count = 1; // help
    static constexpr std::size_t capacity = EVENINGOS_COMMAND_CAPACITY;
    static_assert(capacity > 0);
    explicit Dispatcher(Console& console);
    Dispatcher(const Dispatcher&) = delete;
    Dispatcher& operator=(const Dispatcher&) = delete;
    // Descriptors are copied. Referenced text and context remain caller-owned.
    [[nodiscard]] Registration add(Command command);
    template<std::size_t N>
    [[nodiscard]] Registration add_group(const Command (&group)[N]) {
        // A failed module install must leave both the command names and the
        // capacity available to the next module.
        const auto before = count;
        for (const auto& cmd : group) {
            const auto result = add(cmd);
            if (result != Registration::ok) {
                while (count > before) commands[--count] = {};
                return result;
            }
        }
        return Registration::ok;
    }
    Action execute(std::string_view line);
    [[nodiscard]] Action execute_script(std::string_view line);
private:
    Action evaluate(std::string_view line, bool scripted);
    Console& port;
    std::array<Command, capacity> commands{};
    std::size_t count = 0;
    const Command* find(std::string_view name) const;
    Action dispatch(const Command&, std::string_view input, bool show_help);
    struct Help;
};
}
