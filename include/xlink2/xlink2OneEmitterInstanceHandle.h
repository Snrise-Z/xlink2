#pragma once

#include <basis/seadTypes.h>

namespace xlink2 {
class OneEmitterInstance;

class OneEmitterInstanceHandle {
public:
    OneEmitterInstance* mInstance {};
    s32 mCreateId {-1};
};
static_assert(sizeof(OneEmitterInstanceHandle) == 0x10,
              "xlink2::OneEmitterInstanceHandle size mismatch");
}  // namespace xlink2
