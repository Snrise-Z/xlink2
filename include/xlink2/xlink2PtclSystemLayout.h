#pragma once

#include <basis/seadTypes.h>

namespace nn::vfx {
class Resource;
}

namespace xlink2 {
/// View over the emitter resource table of the opaque `nn::vfx::System` that
/// `sead::ptcl::PtclSystem` derives from.
struct PtclSystemLayout {
    u8 _0[0x90];
    nn::vfx::Resource** mEmitterResources;  // 0x90
};
}  // namespace xlink2
