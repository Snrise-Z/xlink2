#pragma once

#include <basis/seadTypes.h>

namespace nn::vfx {
class Resource;
}

namespace xlink2 {
/// View over the emitter resource table of the opaque `nn::vfx::System` that
/// `sead::ptcl::PtclSystem` derives from.
struct PtclSystemLayout {
    u8 _0[0x64];
    s32 mEmitterResourceCount;  // 0x64
    u8 _68[0x28];
    nn::vfx::Resource** mEmitterResources;  // 0x90
};
}  // namespace xlink2
