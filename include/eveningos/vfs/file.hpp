#pragma once
#include <eveningos/vfs/volume.hpp>

namespace evening::vfs {
// The VFS owns each slot. A File transfers only the right to use it.
class File {
    friend class Vfs;
    Stream* slot = nullptr;
    Error status = Error::closed;
    explicit File(Error error) : status(error) {}
    explicit File(Stream& stream) : slot(&stream), status(Error::ok) {}
public:
    File() = default;
    ~File();
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    File(File&& other) noexcept;
    File& operator=(File&& other) noexcept;
    explicit operator bool() const { return slot != nullptr; }
    Error open_error() const { return status; }
    std::size_t tell() const { return slot ? slot->pos : 0; }
    std::size_t size() const { return slot ? slot->length : 0; }
    [[nodiscard]] Error seek(std::size_t offset);
    [[nodiscard]] Transfer read(char* buffer, std::size_t capacity);
    [[nodiscard]] Transfer write(View data);
    [[nodiscard]] Error flush();
    Error close();
};
}
