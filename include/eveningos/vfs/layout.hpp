#pragma once
#include <eveningos/vfs/vfs.hpp>

namespace evening::vfs {
// Owns the device namespace. Keep this and the backing volumes alive until
// the VFS is destroyed. Install once on a fresh VFS before opening files.
class Layout {
    friend class Vfs;
    static constexpr View roots[] = {"bin", "etc", "var", "tmp"};
    static constexpr unsigned root_count = sizeof roots / sizeof roots[0];
    Volume* storage = nullptr;
    Volume* temporary = nullptr;
    unsigned char exposed = 0, pending = 0;
    bool persistent = false;
    bool route(Vfs::Path&) const;
    void list(const Vfs&, Output) const;
    Error prepare(const Vfs::Path&);

    class Devices final : public Volume {
        Error access(Op, View, View, Output) override;
        Error begin(Stream&, View) override;
        Transfer push(Stream&, View bytes) override { return {Error::ok, bytes.size()}; }
    } devices;
public:
    [[nodiscard]] Error install(Vfs&, Volume* ram, Volume* persistent, Volume* proc = nullptr);
};
}
