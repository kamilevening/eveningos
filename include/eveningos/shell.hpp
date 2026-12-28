#pragma once
#include <array>
#include <string_view>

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
    static constexpr std::size_t capacity = 16;
    explicit Shell(Console& console);
    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;
    // Descriptors are copied. Referenced text and context remain caller-owned.
    [[nodiscard]] Registration add(Command command);
    Action execute(std::string_view line);
private:
    Console& port;
    std::array<Command, capacity> commands{};
    std::size_t count = 0;
    static Action help(Console&, std::string_view, void*);
};

[[nodiscard]] bool register_system(Shell& shell);
}
