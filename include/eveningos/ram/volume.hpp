#pragma once
#include <eveningos/vfs/vfs.hpp>
#include <array>

namespace evening::vfs {
namespace detail {
struct RamNode {
    std::array<char, Vfs::max_path> key{};
    std::size_t size = 0;
    bool directory = false;
    View name() const { return key.data(); }
};

template<std::size_t Nodes, std::size_t Bytes>
struct RamStorage {
    static_assert(!Nodes || Bytes <= static_cast<std::size_t>(-1) / Nodes);
    std::array<RamNode, Nodes> nodes{};
    std::array<char, Nodes * Bytes> bytes{};
};

class RamVolumeBase : public Volume {
protected:
    RamVolumeBase(RamNode*, std::size_t, char*, std::size_t, bool);
    ~RamVolumeBase() = default;
private:
    RamNode* nodes;
    std::size_t count;
    char* bytes;
    std::size_t capacity;
    bool virtual_roots;

    RamNode* find(View);
    char* payload(RamNode&);
    Error check_parent(View);
    Error rename(View, View, std::size_t) override;
    Error begin(Stream&, View) override;
    Transfer pull(Stream&, char*, std::size_t) override;
    Transfer push(Stream&, View) override;
    Error create_from(View, CopySource) override;
    Error replace(View, View) override;
    Error access(Op, View, View, Output) override;
};
}

// Storage is constructed first and outlives the implementation borrowing it.
template<std::size_t Nodes = 12, std::size_t Bytes = 256, bool VirtualRoots = false>
class RamVolume final : private detail::RamStorage<Nodes, Bytes>, public detail::RamVolumeBase {
    using Storage = detail::RamStorage<Nodes, Bytes>;
public:
    RamVolume() : RamVolumeBase(Storage::nodes.data(), Nodes, Storage::bytes.data(),
                                Bytes, VirtualRoots) {}
};
}
