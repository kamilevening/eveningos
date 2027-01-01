#pragma once
#include <cassert>
#include <cstddef>
#include <string_view>

namespace evening::vfs {
using View = std::string_view;
enum class Error { ok, invalid, too_long, missing, exists, not_dir, is_dir,
                   not_empty, read_only, busy, full, too_large, io, cross_volume, closed, mode, unsupported, handles, scratch_conflict };
View message(Error error);

enum class Op { directory, list, read, write, mkdir, remove, touch };
// Entry names are borrowed for one call. Return false to stop enumeration.
// Do not mutate the directory from the callback.
struct Entries {
    bool (*visit)(void*, View name, bool directory);
    void* context = nullptr;
};
struct Output {
    void (*emit)(void*, View) = nullptr;
    void* context = nullptr;
    bool (*visit)(void*, View, bool) = nullptr;
    bool entry(View name, bool directory) const {
        if (visit) return visit(context, name, directory);
        (*this)(name);
        (*this)(directory ? "/\n" : "\n");
        return true;
    }
    void operator()(View bytes) const { if (emit) emit(context, bytes); }
};

// Synchronous. Paths are canonical and relative to the mount, without a
// leading slash. An empty path is the volume root. Never retain input views.
enum class Mode { read, truncate, append, update };
struct Transfer {
    Error error;
    std::size_t count;
    bool eof = false;
};

struct Volume;
struct CopySource {
    Volume& volume;
    View path;
    Error read(Output out) const;
};
struct Stream {
    Volume* owner = nullptr;
    void* native = nullptr;
    Mode mode{};
    std::size_t pos = 0, length = 0;
};

// begin sets native and length, cleaning up on failure. The VFS maintains
// pos and length from transfer counts, including partial transfers on error.
// Do not retain Stream references. finish must release resources even on error.
struct Volume {
private:
    friend class Vfs;
    // All mounts and I/O run on the same owning task. This is a lifetime
    // invariant, not an inter-task lock or the backend's device mount state.
    bool claimed = false;
public:
    Volume() = default;
    Volume(const Volume&) = delete;
    Volume& operator=(const Volume&) = delete;
    virtual Error begin(Stream&, View) { return Error::unsupported; }
    virtual Transfer pull(Stream&, char*, std::size_t) { return {Error::unsupported, 0}; }
    virtual Transfer push(Stream&, View) { return {Error::unsupported, 0}; }
    virtual Error sync(Stream&) { return Error::ok; }
    virtual Error finish(Stream&) { return Error::ok; }
    // Whole-file replacement. Never expose a partly written target.
    virtual Error replace(View, View) { return Error::unsupported; }
    // Stage streamed bytes and publish only after a complete read. Never overwrite.
    virtual Error create_from(View, CopySource) { return Error::read_only; }
    virtual Error access(Op op, View path, View data, Output out) = 0;
    // Exact destination, never overwrite. Reject before modifying any node
    // if a descendant's new relative path would exceed the supplied limit.
    virtual Error rename(View, View, std::size_t) { return Error::read_only; }
protected:
    ~Volume() { assert(!claimed && "A mounted volume must outlive its Vfs"); }
};
inline Error CopySource::read(Output out) const {
    return volume.access(Op::read, path, {}, out);
}
}
