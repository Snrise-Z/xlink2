#pragma once

#include <basis/seadTypes.h>
#include <thread/seadCriticalSection.h>

namespace nn::vfx {
class Resource;
}

namespace xlink2 {
/// View over the emitter resource table and lock of the opaque `nn::vfx::System` (and the
/// `sead::ptcl::PtclSystem` that derives from it) that xlink2 reads.
struct PtclSystemLayout {
    u8 _0[0x64];
    s32 mEmitterResourceCount;  // 0x64
    u8 _68[0x28];
    nn::vfx::Resource** mEmitterResources;  // 0x90
    u8 _98[0x2950 - 0x98];
    sead::CriticalSection mCriticalSection;  // 0x2950
};
}  // namespace xlink2
