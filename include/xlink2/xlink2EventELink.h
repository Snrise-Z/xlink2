#pragma once

#include "gfx/seadColor.h"

#include "xlink2/xlink2Event.h"
#include "xlink2/xlink2UserInstanceELink.h"

namespace xlink2 {
class AssetExecutorELink;

class EventELink : public Event {
public:
    ~EventELink() override = default;

    // Parameters used to override an emitted emitter.  The flag words select which fields are
    // applied; see AssetExecutorELink::setDelayParam.
    struct DelayEmitParam {
        sead::Color4f color;           // 0x00
        sead::Vector3f position;       // 0x10
        sead::Vector3f scale;          // 0x1c
        sead::Matrix34f matrix34f;     // 0x28
        void* _0x58;                   // 0x58
        u32 _0x60;                     // 0x60
        f32 emissionIntervalScale;     // 0x64
        u8 _0x68[0xc];                 // 0x68
        sead::Vector3f emissionScale;  // 0x74
        f32 directionalVel;            // 0x80
        u8 _0x84[44];                  // 0x84
        sead::Color4f color0;          // 0xb0
        sead::Color4f color1;          // 0xc0
        u8 _0xd0[8];                   // 0xd0
        u32 _0xd8;                     // 0xd8
        s32 forceCalc;                 // 0xdc (nn::vfx::EmitterSet::ForceCalculate, flag1 bit 21)
        bool _0xe0;                    // 0xe0
        s32 particleCount;             // 0xe4
        sead::BitFlag32 flag1;         // 0xe8
        sead::BitFlag32 flag2;         // 0xec
        u8 _0xf0;                      // 0xf0
        void* _0xf8;                   // 0xf8
    };
    static_assert(sizeof(DelayEmitParam) == 0x100,
                  "'xlink2::EventELink::DelayEmitParam' size mismatch");

    void callEventCreateCallback_() override;
    void callEventDestroyCallback_() override;

    void initializeImpl_() override;
    void doFinalize_() override;

    void fixDelayParam_() override;

    s32 getMtxSetType();

    void setManualParticleEmission(bool);
    void setManualParticleEmissionWithParticleCount(int);

    void emitParticle(sead::Vector3f&);
    AssetExecutorELink* getAliveAssetExecutor() const;

    UserInstanceELink* getUserInstanceELink() const
    {
        return static_cast<UserInstanceELink*>(mpUserInstance);
    }

    DelayEmitParam& getDelayEmitParam() { return mDelayEmitParam; }
    const DelayEmitParam& getDelayEmitParam() const { return mDelayEmitParam; }

private:
    friend class HandleELink;

    DelayEmitParam mDelayEmitParam;
};
static_assert(sizeof(EventELink) == 0x198, "xlink2::EventELink size mismatch");

}  // namespace xlink2