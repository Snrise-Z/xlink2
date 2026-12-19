#pragma once

#include <prim/seadSafeString.h>

#include "aal/Handle.h"
#include "xlink2/xlink2AssetExecutor.h"
#include "xlink2/xlink2EventSLink.h"
#include "xlink2/xlink2UserInstanceSLink.h"

namespace xlink2 {
class AssetExecutorSLink : public AssetExecutor {
public:
    explicit AssetExecutorSLink(Event* event) : AssetExecutor(event) {}

    ~AssetExecutorSLink() override;

    u32 calc() override;
    void* emitSound();

    void _updateParam_();
    void updateParam_();

    bool isLoopEvent() const override;

    void fade(s32) override;
    void kill() override;
    void fadeBySystem() override;

    s32 getPriority() const;
    s32 getPriority_Spatial() const;

    f32 getPlayingTime() const;

    bool activateImpl_() override;

    void _updateParamFirst_();
    void updateParamFirst_();

    void _applyParam_(sead::BitFlag16);
    void applyParam_(bool);

    void onResetOverwriteParam_() override;

    void appendAalInfoStr(sead::BufferedSafeString*);

    bool isAssetValid() const override;

    void requestReEmit(bool) override;
    bool isRequestReEmit() const override;

    void onFinalize_() override;

    UserInstanceSLink* getUserInstance() { return static_cast<UserInstanceSLink*>(mpUserInstance); }
    EventSLink* getEventSLink() { return static_cast<EventSLink*>(mpEvent); }
    aal::Handle* getHandle() { return &mHandle; }

private:
    sead::BitFlag8 mBitFlag;
    u32 _8;
    ModelAssetConnection* mpModelAssetConnection {};
    aal::Emitter* mpEmitter {};
    aal::Handle mHandle {};
    /// Parameters that must be evaluated again on every update because they are driven by a
    /// curve.
    sead::BitFlag16 mParamFlag;
    /// Parameters that have been evaluated but still have to be applied to the sound.
    sead::BitFlag16 mApplyParamFlag;
    f32 mVolume {1.0f};
    f32 mVolumeTv {-1.0f};
    f32 mPitch {1.0f};
    f32 mLpf {0.0f};
    f32 mPriority {1.0f};
    f32 mVelocityX;
    f32 mVelocityY;
    f32 mVelocityZ;
    u8 p[0x8];
};
static_assert(sizeof(AssetExecutorSLink) == 0xa8, "xlink2::AssetExecutorSLink size mismatch");
}  // namespace xlink2
