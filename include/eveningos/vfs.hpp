#pragma once
#include <array>
#include <string_view>

namespace evening::vfs {
using View = std::string_view;
enum class Error { ok, invalid, too_long, missing, exists, not_dir, is_dir,
                   not_empty, read_only, busy, full, too_large, io };
View message(Error error);

enum class Op { directory, list, read, write, mkdir, remove };
struct Output {
    void (*emit)(void*, View) = nullptr;
    void* context = nullptr;
    void operator()(View bytes) const { if (emit) emit(context, bytes); }
};

// Synchronous. Paths are canonical and relative to the mount, without a
// leading slash. An empty path is the volume root. Never retain input views.
struct Volume {
    virtual Error access(Op op, View path, View data, Output out) = 0;
protected:
    ~Volume() = default;
};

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
    [[nodiscard]] Error mkdir(View path) { return access(Op::mkdir, path, {}, {}); }
    [[nodiscard]] Error remove(View path) { return access(Op::remove, path, {}, {}); }
private:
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
