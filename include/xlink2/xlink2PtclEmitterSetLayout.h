#pragma once

#include <basis/seadTypes.h>

namespace sead::ptcl {
class EmitterSet;
}

namespace xlink2 {
/// View over the flag bytes of the emitter set that xlink2 toggles.  `nn::vfx::EmitterSet` does
/// not declare mIsFollow / mIsCalc / mIsActive yet, so they are accessed through this view.
struct PtclEmitterSetLayout {
    u8 _0[0xa];      // 0x0 (opaque)
    bool mIsFollow;  // 0xa
    bool mIsCalc;    // 0xb
    bool mIsActive;  // 0xc
};
}  // namespace xlink2
