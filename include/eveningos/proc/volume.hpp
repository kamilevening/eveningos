#pragma once
#include <eveningos/vfs/volume.hpp>

namespace evening::vfs {
class ProcVolume final : public Volume {
    Error replace(View, View) override { return Error::read_only; }
    Error access(Op, View, View, Output) override;
};
}
