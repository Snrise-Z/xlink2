#include "xlink2/xlink2OneEmitterInstance.h"

#include <nn/vfx/EmitterSet.h>
#include <nn/vfx/Handle.h>
#include <nn/vfx/System.h>
#include <ptcl/seadEmitterSet.h>

#include "xlink2/xlink2PtclEmitterSetLayout.h"
#include "xlink2/xlink2PtclSystemLayout.h"
#include "xlink2/xlink2SystemELink.h"

namespace xlink2 {
// NON_MATCHING: register allocation, stack frame and basic-block layout differ (the original
// keeps the critical-section and reservation pointers live across the lock); the control flow
// and the validity checks are identical.
void OneEmitterInstance::emitParticle(const sead::Vector3f& position,
                                      [[maybe_unused]] const sead::Vector4f& color,
                                      [[maybe_unused]] const sead::Vector2f& scale)
{
    sead::ptcl::EmitterSet* emitter_set {reinterpret_cast<sead::ptcl::EmitterSet*>(mHandle)};

    if (mEmitterSetId != -1 &&
        (emitter_set == nullptr || mHandleCreateId != emitter_set->mEmitterSetId)) {
        auto* ptcl_system {SystemELink::instance()->getPtclSystem()};
        auto* layout {reinterpret_cast<PtclSystemLayout*>(ptcl_system)};
        auto* vfx_system {reinterpret_cast<nn::vfx::System*>(ptcl_system)};
        auto* handle {reinterpret_cast<nn::vfx::Handle*>(&mHandle)};
        auto* reservation {reinterpret_cast<nn::vfx::EmitReservationInfo*>(mEmitReservationInfo)};

        layout->mCriticalSection.lock();
        vfx_system->CreateManualEmitterSetId(handle, mEmitterSetId, mEmitterId, mFlag, 0x100, 0x40,
                                             reservation, nullptr, nullptr, -1);
        layout->mCriticalSection.unlock();
    }

    emitter_set = reinterpret_cast<sead::ptcl::EmitterSet*>(mHandle);
    auto* layout {reinterpret_cast<PtclEmitterSetLayout*>(emitter_set)};
    if (emitter_set != nullptr && mHandleCreateId == emitter_set->mEmitterSetId &&
        emitter_set->mEmitterCount > 0 && layout->mIsActive) {
        sead::Vector4f particle_position {position.x, position.y, position.z, 0.0f};
        mHandle->EmitParticle(
            reinterpret_cast<const nn::util::neon::Vector3fType&>(particle_position), nullptr);
    }
}
}  // namespace xlink2
