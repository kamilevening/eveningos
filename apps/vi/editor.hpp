#pragma once
#include "buffer.hpp"

namespace evening::vi {
enum class Mode { normal, insert, command };
enum class Update { cursor, line, screen };

struct Editor {
    Context& ctx;
    std::string_view path;
    Buffer text;
    std::size_t pos = 0, top = 0, left = 0;
    ScreenSize screen{};
    Mode mode = Mode::normal;
    Update update = Update::screen;
    bool dirty = false;
    char pending = 0;
    char command[16]{};
    std::size_t used = 0;
    std::string_view message{};

    Editor(Context& c, std::string_view name) : ctx(c), path(name), text(c.workspace) {}
    void draw();
    bool input(Key);
    bool execute();
    void normal(char);
    void insert(char);
    void erase(std::size_t offset, std::size_t count);
    void clamp();
};
}
