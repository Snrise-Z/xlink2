#pragma once

#include <basis/seadTypes.h>
#include <thread/seadCriticalSection.h>

namespace xlink2 {
/// View over the lock of `sead::ptcl::PtclSystem` (which the sead header keeps private) that
/// xlink2 holds while it creates a manual emitter set.
struct PtclSystemLayout {
    u8 _0[0x2950];                           // 0x0 (opaque)
    sead::CriticalSection mCriticalSection;  // 0x2950
};
}  // namespace xlink2
