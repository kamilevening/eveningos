#pragma once
#include <eveningos/vfs/volume.hpp>
#include <array>

namespace evening::vfs {
class Vfs {
public:
    static constexpr std::size_t max_path = 80;
    static constexpr std::size_t max_mounts = 4;
    [[nodiscard]] Error mount(View name, Volume& volume);
    View cwd() const { return {current.data(), length}; }
    [[nodiscard]] Error cd(View path);
    [[nodiscard]] Error list(View path, Output out) { return access(Op::list, path, {}, out); }
    [[nodiscard]] Error read(View path, Output out) { return access(Op::read, path, {}, out); }
    [[nodiscard]] Error write(View path, View bytes) { return access(Op::write, path, bytes, {}); }
    [[nodiscard]] Error touch(View path) { return access(Op::touch, path, {}, {}); }
    [[nodiscard]] Error move(View source, View destination);
    [[nodiscard]] Error mkdir(View path) { return access(Op::mkdir, path, {}, {}); }
    [[nodiscard]] Error remove(View path) { return access(Op::remove, path, {}, {}); }
private:
    struct Path {
        std::array<char, max_path> buffer{};
        std::size_t size = 0;
        std::size_t prefix = 0;
        Volume* volume = nullptr;
        bool directory_only = false;
        View full() const { return {buffer.data(), size}; }
        View relative() const { return size > prefix ? full().substr(prefix) : View{}; }
    };
    Error resolve(View path, Path& result) const;
    bool busy(View full) const;
    struct Mount {
        std::array<char, 16> name{};
        Volume* volume = nullptr;
    };
    std::array<Mount, max_mounts> mounts{};
    std::array<char, max_path> current{'/'};
    std::size_t length = 1;
    Error access(Op, View, View, Output);
};
}
