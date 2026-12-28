#pragma once
#include "vfs.hpp"

namespace evening::vfs {
class ProcVolume final : public Volume {
    Error access(Op, View, View, Output) override;
};
}
