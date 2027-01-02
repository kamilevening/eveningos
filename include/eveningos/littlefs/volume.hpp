#pragma once
#include <eveningos/vfs/vfs.hpp>
#include <eveningos/storage/block_device.hpp>

namespace evening::vfs {
// One owning task. The device outlives this volume and all its open files.
class LittleVolume final : public Volume {
    struct State;
    // Inline storage keeps the vendor ABI private. Checked against State in volume.cpp.
    static constexpr std::size_t slots = Vfs::max_open + 1;
    static constexpr std::size_t bytes = 384 + 160 * slots +
        (slots + 2) * EVENINGOS_LFS_CACHE_BYTES;
    alignas(std::max_align_t) unsigned char memory[bytes];
    State& state();
    Error create_from(View, CopySource) override;
    Error save(View, View, const CopySource*);
    Error replace(View, View) override;
    Error access(Op, View, View, Output) override;
    Error rename(View, View, std::size_t) override;
    Error begin(Stream&, View) override;
    Transfer pull(Stream&, char*, std::size_t) override;
    Transfer push(Stream&, View) override;
    Error sync(Stream&) override;
    Error finish(Stream&) override;
public:
    LittleVolume();
    ~LittleVolume();
    LittleVolume(const LittleVolume&) = delete;
    LittleVolume& operator=(const LittleVolume&) = delete;
    [[nodiscard]] Error format(storage::BlockDevice&);
    [[nodiscard]] Error mount(storage::BlockDevice&);
};
}
