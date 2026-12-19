#pragma once

#include <basis/seadTypes.h>

namespace sead::ptcl {
class EmitterSet;
}

namespace xlink2 {
/// View over the header state of `sead::ptcl::EmitterSet` that xlink2 toggles.
struct PtclEmitterSetLayout {
    u8 _0[0xa];      // 0x0 (opaque)
    bool mIsFollow;  // 0xa
    bool mIsCalc;    // 0xb
    bool mIsActive;  // 0xc
};
}  // namespace xlink2
