#pragma once
#include <eveningos/vi/editor.hpp>

namespace evening::vi {
// Text lives on either side of [first, last). Navigation never copies bytes.
// Move the gap only on edits and compact in place for a whole-file save.
class Buffer {
    char* data;
    std::size_t first = 0, last = capacity;
    void seek(std::size_t pos);
public:
    static constexpr std::size_t capacity = sizeof(Workspace::bytes);
    explicit Buffer(Workspace& ws);
    std::size_t size() const;
    char operator[](std::size_t pos) const;
    bool insert(std::size_t pos, char c);
    void erase(std::size_t pos, std::size_t count);
    std::string_view contents();
    std::size_t start(std::size_t pos) const;
    std::size_t end(std::size_t pos) const;
};
}
