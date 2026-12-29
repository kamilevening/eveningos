#pragma once
#include <array>
#include <string_view>

#ifndef EVENINGOS_COMMAND_CAPACITY
#define EVENINGOS_COMMAND_CAPACITY 24
#endif

namespace evening {
struct Console {
    virtual void write(std::string_view bytes) = 0;
protected:
    ~Console() = default;
};

enum class Action { keep, reset, quit };
using Handler = Action (*)(Console&, std::string_view args, void* context);

struct CommandSpec {
    std::string_view name;
    std::string_view description;
    bool accepts_args = false;
};

struct Command {
    std::string_view name;
    std::string_view description;
    Handler handler;
    void* context = nullptr;
    bool accepts_args = false;

    // Stateless commands share the same descriptor and dispatch path.
    template<class T>
    static Command bind() {
        constexpr CommandSpec spec = T::spec;
        return {spec.name, spec.description,
                [](Console& out, std::string_view args, void*) -> Action {
                    return T::execute(out, args);
                },
                nullptr, spec.accepts_args};
    }

    // Bind an existing context without storing an additional command object.
    // The caller keeps it alive at a stable address for the shell session.
    template<class T, class Context>
    static Command bind(Context& state) {
        constexpr CommandSpec spec = T::spec;
        return {spec.name, spec.description,
                [](Console& out, std::string_view args, void* ptr) -> Action {
                    return T::execute(*static_cast<Context*>(ptr), out, args);
                },
                &state, spec.accepts_args};
    }
};

enum class Registration { ok, invalid, duplicate, full };

class Shell {
public:
    static constexpr std::size_t capacity = EVENINGOS_COMMAND_CAPACITY;
    static_assert(capacity > 0);
    explicit Shell(Console& console);
    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;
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
private:
    Console& port;
    std::array<Command, capacity> commands{};
    std::size_t count = 0;
    struct Help;
};

[[nodiscard]] bool register_system(Shell& shell);
}
