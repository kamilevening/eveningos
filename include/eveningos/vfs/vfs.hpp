#pragma once
#include <eveningos/vfs/file.hpp>
#include <array>

namespace evening::vfs {
#ifndef EVENINGOS_OPEN_FILES
#define EVENINGOS_OPEN_FILES 4
#endif
class Layout;
class Vfs {
public:
    Vfs() = default;
    ~Vfs();
    Vfs(const Vfs&) = delete;
    Vfs& operator=(const Vfs&) = delete;
    static constexpr std::size_t max_open = EVENINGOS_OPEN_FILES;
    static_assert(max_open > 0);
    bool has_open_files() const;
    // Close all returned files before this Vfs is destroyed.
    [[nodiscard]] File open(View path, Mode mode = Mode::read);
    static constexpr std::size_t max_path = 80;
    static constexpr std::size_t max_mounts = 4;
    // Mounts borrow volumes exclusively until this Vfs is destroyed.
    [[nodiscard]] Error mount(View name, Volume& volume);
    View cwd() const { return {current.data(), length}; }
    [[nodiscard]] Error cd(View path);
    [[nodiscard]] Error list(View path, Output out) { return access(Op::list, path, {}, out); }
    [[nodiscard]] Error read(View path, Output out) { return access(Op::read, path, {}, out); }
    [[nodiscard]] Error replace(View path, View bytes);
    [[nodiscard]] Error write(View path, View bytes) { return access(Op::write, path, bytes, {}); }
    [[nodiscard]] Error touch(View path) { return access(Op::touch, path, {}, {}); }
    [[nodiscard]] Error visit(View path, Entries entries) {
        if (!entries.visit) return Error::invalid;
        return access(Op::list, path, {}, {nullptr, entries.context, entries.visit});
    }
    [[nodiscard]] Error copy(View source, View destination);
    [[nodiscard]] Error remove_tree(View path);
    [[nodiscard]] Error move(View source, View destination);
    [[nodiscard]] Error mkdir(View path) { return access(Op::mkdir, path, {}, {}); }
    [[nodiscard]] Error remove(View path) { return access(Op::remove, path, {}, {}); }
private:
    friend class Layout;
    Error rollback(Error reason);
    Layout* layout = nullptr;
    struct Path {
        std::array<char, max_path> buffer{};
        std::size_t size = 0;
        std::size_t prefix = 0;
        Volume* volume = nullptr;
        bool directory_only = false;
        unsigned char pending = 0;
        View full() const { return {buffer.data(), size}; }
        bool root() const { return size == 1 || full().find('/', 1) == View::npos; }
        View relative() const { return size > prefix ? full().substr(prefix) : View{}; }
    };
    Error prepare_parent(const Path&);
    Error destination(const Path& from, Path& to);
    Error resolve(View path, Path& result) const;
    bool busy(View full) const;
    struct Slot {
        Stream stream;
        std::array<char, max_path> name{};
        std::size_t length = 0;
    };
    std::array<Slot, max_open> files{};
    bool locked(View path, bool path_read = false) const;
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
