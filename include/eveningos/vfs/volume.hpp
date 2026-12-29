#pragma once
#include <cstddef>
#include <string_view>

namespace evening::vfs {
using View = std::string_view;
enum class Error { ok, invalid, too_long, missing, exists, not_dir, is_dir,
                   not_empty, read_only, busy, full, too_large, io, cross_volume };
View message(Error error);

enum class Op { directory, list, read, write, mkdir, remove, touch };
struct Output {
    void (*emit)(void*, View) = nullptr;
    void* context = nullptr;
    void operator()(View bytes) const { if (emit) emit(context, bytes); }
};

// Synchronous. Paths are canonical and relative to the mount, without a
// leading slash. An empty path is the volume root. Never retain input views.
struct Volume {
    virtual Error access(Op op, View path, View data, Output out) = 0;
    // Exact destination, never overwrite. Reject before modifying any node
    // if a descendant's new relative path would exceed the supplied limit.
    virtual Error rename(View, View, std::size_t) { return Error::read_only; }
protected:
    ~Volume() = default;
};
}
