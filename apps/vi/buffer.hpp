#pragma once
#include <eveningos/vi/editor.hpp>
#include <cstring>

namespace evening::vi {
// Text lives on either side of [first, last). Navigation never copies bytes.
// Move the gap only on edits and compact in place for a whole-file save.
class Buffer {
    char* data;
    std::size_t first = 0, last = capacity;
    void seek(std::size_t pos) {
        if (pos < first) {
            last -= first - pos;
            std::memmove(data + last, data + pos, first - pos);
        } else if (pos > first) {
            std::memmove(data + first, data + last, pos - first);
            last += pos - first;
        }
        first = pos;
    }
public:
    static constexpr std::size_t capacity = sizeof(Workspace::bytes);
    explicit Buffer(Workspace& ws) : data(ws.bytes) {}
    std::size_t size() const { return capacity - (last - first); }
    char operator[](std::size_t pos) const {
        return data[pos < first ? pos : last + (pos - first)];
    }
    bool insert(std::size_t pos, char c) {
        if (first == last || pos > size()) return false;
        seek(pos);
        data[first++] = c;
        return true;
    }
    void erase(std::size_t pos, std::size_t count) {
        if (pos > size() || count > size() - pos) return;
        seek(pos);
        last += count;
    }
    std::string_view contents() {
        seek(size());
        return {data, first};
    }
    std::size_t start(std::size_t pos) const {
        while (pos && (*this)[pos-1] != '\n') --pos;
        return pos;
    }
    std::size_t end(std::size_t pos) const {
        while (pos < size() && (*this)[pos] != '\n') ++pos;
        return pos;
    }
};
}
