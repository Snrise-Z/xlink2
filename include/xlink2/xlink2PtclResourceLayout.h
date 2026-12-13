#pragma once

#include <basis/seadTypes.h>

namespace xlink2 {
/// View over the members of the opaque `nn::vfx::Resource` that xlink2 reads.
struct PtclResourceLayout {
    void* _0;       // 0x0
    u8 _8;          // 0x8
    bool mIsValid;  // 0x9
};
}  // namespace xlink2
