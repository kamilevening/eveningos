#pragma once
#include <array>
#include <string_view>

#ifndef EVENINGOS_COMMAND_CAPACITY
#define EVENINGOS_COMMAND_CAPACITY 16
#endif

namespace evening {
struct Console {
    virtual void write(std::string_view bytes) = 0;
protected:
    ~Console() = default;
};

enum class Action { keep, reset, quit };
using Handler = Action (*)(Console&, std::string_view args, void* context);

struct Command {
    std::string_view name;
    std::string_view description;
    Handler handler;
    void* context = nullptr;
    bool accepts_args = false;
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
    static Action help(Console&, std::string_view, void*);
};

[[nodiscard]] bool register_system(Shell& shell);
}
