#pragma once

#include <math/seadVectorFwd.h>

namespace nn::vfx {
class EmitterSet;
}

namespace xlink2 {
class OneEmitterInstanceHandle;

class alignas(16) OneEmitterInstance {
public:
    OneEmitterInstance() { mName[0] = '\0'; }
    ~OneEmitterInstance() = default;

    void* initialize(const char*, u8);

    void emitParticle(const sead::Vector3f&, const sead::Vector4f&, const sead::Vector2f&);

    void release();

private:
    friend class OneEmitterMgr;
    s32 mEmitterSetId {-1};                       // 0x00
    s32 mEmitterId {-1};                          // 0x04
    u8 mFlag {0xff};                              // 0x08
    s32 mRefCount {0};                            // 0x0c
    s32 mCreateId {-1};                           // 0x10
    nn::vfx::EmitterSet* mHandle {};              // 0x18
    s32 mHandleCreateId {-1};                     // 0x20
    u32 _0x24;                                    // 0x24
    char mName[0x48];                             // 0x28
    alignas(16) u8 mEmitReservationInfo[0x1400];  // 0x70 (nn::vfx reservation data)
};
static_assert(sizeof(OneEmitterInstance) == 0x1470, "xlink2::OneEmitterInstance size mismatch");

}  // namespace xlink2
