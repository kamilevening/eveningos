#include "buffer.hpp"
#include <cstring>

namespace evening::vi {

void Buffer::seek(std::size_t pos) {
    if (pos < first) {
        last -= first - pos;
        std::memmove(data + last, data + pos, first - pos);
    } else if (pos > first) {
        std::memmove(data + first, data + last, pos - first);
        last += pos - first;
    }
    first = pos;
}

Buffer::Buffer(Workspace& ws) : data(ws.bytes) {}

std::size_t Buffer::size() const {
    return capacity - (last - first);
}

char Buffer::operator[](std::size_t pos) const {
    return data[pos < first ? pos : last + (pos - first)];
}

bool Buffer::insert(std::size_t pos, char c) {
    if (first == last || pos > size()) return false;
    seek(pos);
    data[first++] = c;
    return true;
}

void Buffer::erase(std::size_t pos, std::size_t count) {
    if (pos > size() || count > size() - pos) return;
    seek(pos);
    last += count;
}

std::string_view Buffer::contents() {
    seek(size());
    return {data, first};
}

std::size_t Buffer::start(std::size_t pos) const {
    while (pos && (*this)[pos-1] != '\n') --pos;
    return pos;
}

std::size_t Buffer::end(std::size_t pos) const {
    while (pos < size() && (*this)[pos] != '\n') ++pos;
    return pos;
}
}
