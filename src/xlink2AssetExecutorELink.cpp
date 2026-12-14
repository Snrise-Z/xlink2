#include "xlink2/xlink2AssetExecutorELink.h"

#include "xlink2/xlink2ELinkAssetParamId.h"
#include "xlink2/xlink2ELinkEventParam.h"
#include "xlink2/xlink2PtclEmitterSetLayout.h"
#include "xlink2/xlink2ResourceAccessorELink.h"
#include "xlink2/xlink2SystemELink.h"
#include "xlink2/xlink2UserInstanceELink.h"

namespace xlink2 {
AssetExecutorELink::~AssetExecutorELink() = default;

const ResourceAccessorELink& AssetExecutorELink::getResourceAccessor_() const
{
    return static_cast<UserInstanceELink*>(mpUserInstance)->getResourceAccessor();
}

bool AssetExecutorELink::isLoopEvent() const
{
    if (!mpAssetCallTable)
        return false;

    auto& res_accessor {getResourceAccessor_()};
    return res_accessor.isLoopAsset(*mpAssetCallTable);
}

void AssetExecutorELink::_callEffectDeletedCallback()
{
    auto* system_callback {SystemELink::instance()->getEventCallback()};
    auto* user_instance {getUserInstanceELink()};
    if (system_callback != nullptr) {
        IEventCallbackELink::EventArg event_arg;
        event_arg.pAssetCallTable = mpAssetCallTable;
        event_arg.pUserInstance = user_instance;
        event_arg.pHandle = &mHandle;
        event_arg.pAssetExecutor = this;
        event_arg.pEvent = getEventELink();
        system_callback->eventDeleted(event_arg);
    }

    if (user_instance != nullptr && user_instance->getEventCallback() != nullptr) {
        IEventCallbackELink::EventArg event_arg;
        event_arg.pAssetCallTable = mpAssetCallTable;
        event_arg.pUserInstance = user_instance;
        event_arg.pHandle = &mHandle;
        event_arg.pAssetExecutor = this;
        event_arg.pEvent = getEventELink();
        user_instance->getEventCallback()->eventDeleted(event_arg);
    }
}

void AssetExecutorELink::onResetOverwriteParam_()
{
    if (mpAssetCallTable) {
        if (getResourceAccessor_().isFollow(*mpAssetCallTable))
            mBitFlag.setBit(0);
    }
}

void AssetExecutorELink::requestReEmit(bool param1)
{
    if (param1)
        mBitFlag.setBit(5);
    else
        mBitFlag.resetBit(5);
}

bool AssetExecutorELink::isRequestReEmit() const
{
    return mBitFlag.isOnBit(5);
}

void AssetExecutorELink::onFinalize_() {}

// NON_MATCHING: register allocation and stack frame layout differ (the original keeps the asset
// call table in a callee-saved register across the callback); the control flow is identical.
void AssetExecutorELink::fadeBySystem()
{
    if (mpAssetCallTable == nullptr)
        return;

    _callEffectDeletedCallback();

    const ResourceAccessorELink& accessor {getUserInstanceELink()->getResourceAccessor()};
    if (accessor.isLoopAsset(*mpAssetCallTable) || accessor.isAutoOneTimeFade(*mpAssetCallTable)) {
        if (!isAssetValid())
            mContainerType = ContainerType_Asset;
        else
            fade(-1);
    }
}

// NON_MATCHING: basic block layout and register allocation differ; the control flow and the state
// transitions are identical to the original.
bool AssetExecutorELink::activateImpl_()
{
    if (mpUserInstance == nullptr)
        return false;

    if (mpAssetCallTable == nullptr)
        return false;

    mColor = sead::Color4f(1.0f, 1.0f, 1.0f, 1.0f);

    const ResourceAccessorELink& accessor {getUserInstanceELink()->getResourceAccessor()};
    ResourceAccessorELink::ClipType clip_type {accessor.getClipType(*mpAssetCallTable)};
    mClipState = 0;

    if (getUserInstanceELink()->getBitFlag().isOnBit(6)) {
        if (clip_type == ResourceAccessorELink::ClipType::NeedObserve) {
            mContainerType = ContainerType_Blend;
            mClipState = 1;
            return true;
        }

        if (clip_type == ResourceAccessorELink::ClipType::Kill) {
            mpUserInstance->printLogEmitFailed(*getEventELink(), "instance is clipped");
            return false;
        }
    }

    u32 overwrite_param_pos = reinterpret_cast<u64>(mpTriggerOverwriteParam);
    f32 delay {
        accessor.getDelayWithOverwrite(*mpAssetCallTable, overwrite_param_pos, mpUserInstance)};
    mOverwriteDelay = delay;

    if (delay <= 0.0f) {
        if (!emitEffect_())
            return false;

        mBitFlag.setBit(3);
        mContainerType = ContainerType_Blend;
    }
    else {
        mContainerType = ContainerType_Random2;
    }

    auto* system_callback {SystemELink::instance()->getEventCallback()};
    UserInstanceELink* user_instance {getUserInstanceELink()};
    if (system_callback != nullptr) {
        IEventCallbackELink::EventArg event_arg;
        event_arg.pAssetCallTable = mpAssetCallTable;
        event_arg.pUserInstance = user_instance;
        event_arg.pHandle = &mHandle;
        event_arg.pAssetExecutor = this;
        event_arg.pEvent = getEventELink();
        system_callback->eventActivated(event_arg);
    }

    if (user_instance != nullptr && user_instance->getEventCallback() != nullptr) {
        IEventCallbackELink::EventArg event_arg;
        event_arg.pAssetCallTable = mpAssetCallTable;
        event_arg.pUserInstance = user_instance;
        event_arg.pHandle = &mHandle;
        event_arg.pAssetExecutor = this;
        event_arg.pEvent = getEventELink();
        user_instance->getEventCallback()->eventActivated(event_arg);
    }

    return true;
}

// NON_MATCHING: basic block layout and register allocation differ; the control flow and the state
// machine are identical to the original.
u32 AssetExecutorELink::calc()
{
    if (mContainerType < ContainerType_Random2 || mContainerType == ContainerType_Asset)
        return 1;

    if (mContainerType == ContainerType_Random2) {
        f32 decrement {mpEvent->getDelayScale() *
                       mpEvent->getUserInstance()->getUser()->getSystem()->getTimeScale()};
        mOverwriteDelay -= decrement;

        if (mOverwriteDelay <= 0.0f) {
            if (!emitEffect_())
                return 2;

            mContainerType = ContainerType_Blend;
        }
    }

    if (static_cast<u32>(mContainerType - ContainerType_Blend) < 2) {
        const ResourceAccessorELink& accessor {getUserInstanceELink()->getResourceAccessor()};
        ResourceAccessorELink::ClipType clip_type {accessor.getClipType(*mpAssetCallTable)};
        s32 clip_state;

        if (!getUserInstanceELink()->getBitFlag().isOnBit(6)) {
            clip_state = mClipState;
            if (clip_state == 2) {
                if (isAssetValid()) {
                    auto* emitter {reinterpret_cast<PtclEmitterSetLayout*>(mHandle.getResource())};
                    emitter->mIsFollow = true;
                    emitter->mIsCalc = true;
                }

                mClipState = 0;
                clip_state = 0;
            }
            else if (clip_state == 1) {
                if (!emitEffect_())
                    return 2;

                mClipState = 0;
                clip_state = 0;
            }
        }
        else {
            if (clip_type == ResourceAccessorELink::ClipType::Kill) {
                kill();
                mContainerType = ContainerType_Asset;
            }

            clip_state = mClipState;
            if (clip_state == 0) {
                if (clip_type == ResourceAccessorELink::ClipType::Unknown) {
                    if (isAssetValid()) {
                        auto* emitter {
                            reinterpret_cast<PtclEmitterSetLayout*>(mHandle.getResource())};
                        emitter->mIsFollow = false;
                        emitter->mIsCalc = false;
                    }

                    mClipState = 2;
                    clip_state = 1;
                }
                else if (clip_type == ResourceAccessorELink::ClipType::NeedObserve) {
                    kill();
                    mContainerType = mContainerType == ContainerType_Sequence ?
                                         ContainerType_Asset :
                                         ContainerType_Blend;
                    mClipState = 1;
                    clip_state = 1;
                }
                else {
                    clip_state = 0;
                }
            }
        }

        if ((mContainerType == ContainerType_Sequence || clip_state == 0) && !isAssetValid())
            mContainerType = ContainerType_Asset;
    }

    updateParam_();

    auto* system_callback {SystemELink::instance()->getEventCallback()};
    UserInstanceELink* user_instance {getUserInstanceELink()};
    if (system_callback != nullptr) {
        IEventCallbackELink::EventArg event_arg;
        event_arg.pAssetCallTable = mpAssetCallTable;
        event_arg.pUserInstance = user_instance;
        event_arg.pHandle = &mHandle;
        event_arg.pAssetExecutor = this;
        event_arg.pEvent = getEventELink();
        system_callback->eventCalced(event_arg);
    }

    if (user_instance != nullptr && user_instance->getEventCallback() != nullptr) {
        IEventCallbackELink::EventArg event_arg;
        event_arg.pAssetCallTable = mpAssetCallTable;
        event_arg.pUserInstance = user_instance;
        event_arg.pHandle = &mHandle;
        event_arg.pAssetExecutor = this;
        event_arg.pEvent = getEventELink();
        user_instance->getEventCallback()->eventCalced(event_arg);
    }

    mEmitted = false;
    return mContainerType == ContainerType_Asset;
}
}  // namespace xlink2