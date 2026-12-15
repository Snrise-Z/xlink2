#pragma once

#include <container/seadPtrArray.h>

#include "xlink2/xlink2Event.h"

namespace aal {
class Handle;
}

namespace xlink2 {
class AssetExecutorSLink;
class EventSLink : public Event {
public:
    ~EventSLink() override = default;

    void initializeImpl_() override;

    bool getPos(sead::Vector3f*) const;
    const sead::Vector3f& getVelocity() const;

    AssetExecutorSLink* getAliveAssetExecutor() const;
    s32 getAliveAssetExecutor(sead::PtrArray<AssetExecutorSLink>*) const;

    s32 getSoundHandle(sead::PtrArray<aal::Handle>*) const;

    /// Sets the event's world position and marks it as set (see getPos).
    void setPos(const sead::Vector3f& pos)
    {
        mPosition = pos;
        mBitFlag2.setBit(8);
        mBitFlag3.setBit(8);
    }

private:
    alignas(4) sead::BitFlag16 mBitFlag2 {0};
    sead::BitFlag16 mBitFlag3 {0};
    f32 mVolumeScale {1.0};
    f32 mVolumeTvScale {-1.0};
    f32 mPitchScale {1.0};
    f32 mLpfScale {0.0};
    f32 mAngle {0.0};
    f32 mPriorityScale {1.0};
    u32 mBiquadType {0};
    f32 mBiquadValue {0.0};
    sead::Vector3f mPosition {0, 0, 0};
    sead::Vector3f mVelocity {0, 0, 0};
    void* _0xd8 {};
    u16 _0xe0 {0};
};
static_assert(sizeof(EventSLink) == 0xe8, "xlink2::EventSLink size mismatch");

}  // namespace xlink2