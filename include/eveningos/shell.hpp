#pragma once
#include <cstdint>
#include <string_view>
#ifdef EVENINGOS_DEMO
#include "trial.hpp"
#endif

namespace evening {
struct Console {
    virtual void write(std::string_view bytes) = 0;
    virtual void diagnostics(bool memory) = 0;
    virtual bool extension(std::string_view) { return false; }
protected:
    ~Console() = default;
};

enum class Action { keep, reset, quit };

class Shell {
public:
    explicit Shell(Console& platform) : port(platform) {}
    Action execute(std::string_view command);
private:
    Console& port;
#ifdef EVENINGOS_DEMO
    Trial trial;
    void status();
#endif
};
}
