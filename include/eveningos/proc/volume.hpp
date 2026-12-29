#pragma once
#include <eveningos/vfs/volume.hpp>

namespace evening::vfs {
class ProcVolume final : public Volume {
    Error access(Op, View, View, Output) override;
};
}
