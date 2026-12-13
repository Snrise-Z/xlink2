#include <xlink2/xlink2UserInstanceSLink.h>

#include <xlink2/xlink2AssetExecutor.h>
#include <xlink2/xlink2AssetExecutorSLink.h>
#include <xlink2/xlink2Event.h>
#include <xlink2/xlink2HandleSLink.h>
#include <xlink2/xlink2HoldMgr.h>
#include <xlink2/xlink2ILockProxy.h>
#include <xlink2/xlink2System.h>
#include <xlink2/xlink2SystemSLink.h>
#include <xlink2/xlink2UserResourceSLink.h>

namespace {
// Bidirectional bubble sort with the swapped range narrowed on both ends.
template <typename Compare>
void sortAssetExecutors(xlink2::AssetExecutorSLink** asset_executors, s32 num,
                        const Compare& compare)
{
    s32 lower {0};
    s32 upper {num - 1};
    while (lower < upper) {
        s32 last_swap {lower};
        for (s32 i {lower}; i < upper; ++i) {
            if (compare(asset_executors[i], asset_executors[i + 1]) > 0) {
                xlink2::AssetExecutorSLink* tmp {asset_executors[i]};
                asset_executors[i] = asset_executors[i + 1];
                asset_executors[i + 1] = tmp;
                last_swap = i;
            }
        }

        upper = last_swap;
        if (lower >= upper)
            break;

        last_swap = upper;
        for (s32 i {upper}; i > lower; --i) {
            if (compare(asset_executors[i], asset_executors[i - 1]) < 0) {
                xlink2::AssetExecutorSLink* tmp {asset_executors[i - 1]};
                asset_executors[i - 1] = asset_executors[i];
                asset_executors[i] = tmp;
                last_swap = i;
            }
        }

        lower = last_swap;
    }
}
}  // namespace

namespace xlink2 {
UserInstanceSLink::CreateArgSLink::CreateArgSLink(const char* name, IUser* iuser)
    : UserInstance::CreateArg(name, iuser)
{
}

UserInstanceSLink::CreateArgSLink::CreateArgSLink(const UserInstance::CreateArg& other)
    : UserInstance::CreateArg(other)
{
}

UserInstanceSLink::CreateArgSLink::CreateArgSLink(const CreateArgSLink& other)
    : UserInstance::CreateArg(other), noEmitter(other.noEmitter), emitterHeap(other.emitterHeap)
{
}

UserInstanceSLink::AssetLimiter::AssetLimiter(s32 num_param, sead::Heap* heap)
{
    mParamBuffer.allocBufferAssert(num_param, heap);
}

UserInstanceSLink::AssetLimiter::~AssetLimiter()
{
    mParamBuffer.freeBuffer();
}

void UserInstanceSLink::AssetLimiter::clear()
{
    for (int i {0}; i < mParamBuffer.size(); ++i)
        mParamBuffer[i].assetExecutorPtrs.clear();
}

void UserInstanceSLink::AssetLimiter::initialize(s32 param_idx, const char* group_name,
                                                 const ArrangeGroupParam& group_param)
{
    mParamBuffer[param_idx].groupName = group_name;
    mParamBuffer[param_idx].limitType = group_param.limitType;
    mParamBuffer[param_idx].limitThreshold = group_param.limitThreshold;
    mParamBuffer[param_idx].mCheckContainerType = !group_param.limitAllContainers;
}

void UserInstanceSLink::AssetLimiter::append(const Event& event,
                                             const ResourceAccessorSLink& accessor, User* user)
{
    Event& event_mutable {const_cast<Event&>(event)};
    const sead::OffsetList<AssetExecutor>* lists[2] {
        &event_mutable.getAliveAssetExecutors(),
        &event_mutable.getFadeBySystemExecutors(),
    };

    for (s32 list_idx {0}; list_idx < 2; ++list_idx) {
        for (AssetExecutor& executor : *lists[list_idx]) {
            if (!executor.isAssetValid())
                continue;

            const char* group_name {accessor.getGroupName(*executor.getAssetCallTable())};

            AssetLimiterParam* param {nullptr};
            for (s32 i {0}; i < mParamBuffer.size(); ++i) {
                if (mParamBuffer[i].groupName == group_name) {
                    param = &mParamBuffer[i];
                    break;
                }
            }

            if (param == nullptr)
                continue;

            if (param->mCheckContainerType && executor.getContainerType() > ContainerType_Blend)
                continue;

            if (param->limitThreshold == 0) {
                executor.fade(-1);
                continue;
            }

            auto* executor_slink {static_cast<AssetExecutorSLink*>(&executor)};
            if (!param->assetExecutorPtrs.isFull()) {
                param->assetExecutorPtrs.pushBack(executor_slink);
                continue;
            }

            System* system {user->getSystem()};
            system->addError(Error::Type::TargetOverSoundLimit, user, "Check Console Log\n");

            AssetExecutorSLink** executors_end {param->assetExecutorPtrs.data() +
                                                param->assetExecutorPtrs.size()};
            for (AssetExecutorSLink** it {param->assetExecutorPtrs.data()}; it != executors_end;
                 ++it)
                accessor.getKeyName(*(*it)->getAssetCallTable());
            accessor.getKeyName(*executor_slink->getAssetCallTable());

            executor_slink->fade(-1);
        }
    }
}

// NON_MATCHING: the sort helper is inlined into all eight limit-type cases but the register
// allocation and stack spilling around the bidirectional bubble passes differ; the two operands of
// each comparator call are also evaluated in the opposite order.
void UserInstanceSLink::AssetLimiter::limit()
{
    for (s32 param_idx {0}; param_idx < mParamBuffer.size(); ++param_idx) {
        AssetLimiterParam& param {mParamBuffer[param_idx]};
        s32 num {param.assetExecutorPtrs.size()};
        if (num <= param.limitThreshold)
            continue;

        AssetExecutorSLink** executors {param.assetExecutorPtrs.data()};
        switch (param.limitType) {
        case 1:
            sortAssetExecutors(
                executors, num, [](AssetExecutorSLink* lhs, AssetExecutorSLink* rhs) {
                    s32 diff {rhs->getPriority() - lhs->getPriority()};
                    if (diff == 0)
                        diff = static_cast<s32>(rhs->getPlayingTime() - lhs->getPlayingTime());
                    return diff;
                });
            break;

        case 2:
            sortAssetExecutors(
                executors, num, [](AssetExecutorSLink* lhs, AssetExecutorSLink* rhs) {
                    s32 diff {rhs->getPriority() - lhs->getPriority()};
                    if (diff == 0)
                        diff = static_cast<s32>(lhs->getPlayingTime() - rhs->getPlayingTime());
                    return diff;
                });
            break;

        case 3:
            sortAssetExecutors(
                executors, num, [](AssetExecutorSLink* lhs, AssetExecutorSLink* rhs) {
                    s32 diff {static_cast<s32>(rhs->getPlayingTime() - lhs->getPlayingTime())};
                    if (diff == 0)
                        diff = rhs->getPriority() - lhs->getPriority();
                    return diff;
                });
            break;

        case 4:
            sortAssetExecutors(
                executors, num, [](AssetExecutorSLink* lhs, AssetExecutorSLink* rhs) {
                    s32 diff {static_cast<s32>(lhs->getPlayingTime() - rhs->getPlayingTime())};
                    if (diff == 0)
                        diff = rhs->getPriority() - lhs->getPriority();
                    return diff;
                });
            break;

        case 5:
            sortAssetExecutors(
                executors, num, [](AssetExecutorSLink* lhs, AssetExecutorSLink* rhs) {
                    s32 diff {rhs->getPriority_Spatial() - lhs->getPriority_Spatial()};
                    if (diff == 0)
                        diff = static_cast<s32>(rhs->getPlayingTime() - lhs->getPlayingTime());
                    return diff;
                });
            break;

        case 6:
            sortAssetExecutors(
                executors, num, [](AssetExecutorSLink* lhs, AssetExecutorSLink* rhs) {
                    s32 diff {rhs->getPriority_Spatial() - lhs->getPriority_Spatial()};
                    if (diff == 0)
                        diff = static_cast<s32>(lhs->getPlayingTime() - rhs->getPlayingTime());
                    return diff;
                });
            break;

        case 7:
            sortAssetExecutors(
                executors, num, [](AssetExecutorSLink* lhs, AssetExecutorSLink* rhs) {
                    s32 diff {static_cast<s32>(rhs->getPlayingTime() - lhs->getPlayingTime())};
                    if (diff == 0)
                        diff = rhs->getPriority_Spatial() - lhs->getPriority_Spatial();
                    return diff;
                });
            break;

        case 8:
            sortAssetExecutors(
                executors, num, [](AssetExecutorSLink* lhs, AssetExecutorSLink* rhs) {
                    s32 diff {static_cast<s32>(lhs->getPlayingTime() - rhs->getPlayingTime())};
                    if (diff == 0)
                        diff = rhs->getPriority_Spatial() - lhs->getPriority_Spatial();
                    return diff;
                });
            break;
        }

        for (s32 i {0}; i < num; ++i) {
            if (i >= param.limitThreshold)
                executors[i]->fade(-1);
        }
    }
}

UserInstanceSLink::~UserInstanceSLink() = default;

HandleSLink UserInstanceSLink::searchAndEmit(const char* asset_key_name)
{
    return {static_cast<UserInstance*>(this), asset_key_name};
}

void UserInstanceSLink::searchAndEmit(const char* asset_key_name, HandleSLink* handle)
{
    searchAndEmitImpl(asset_key_name, handle);
}

HandleSLink UserInstanceSLink::emit(const Locator& locator)
{
    return {this, locator};
}

void UserInstanceSLink::emit(const ResAssetCallTable& asset_ctb, HandleSLink* handle)
{
    Locator locator {asset_ctb};
    emitImpl(locator, handle);
}

HandleSLink UserInstanceSLink::emit(const ResAssetCallTable& asset_ctb)
{
    return {this, asset_ctb};
}

void UserInstanceSLink::emit(const Locator& locator, HandleSLink* handle)
{
    emitImpl(locator, handle);
}

HandleSLink UserInstanceSLink::searchAndHold(const char* asset_key_name)
{
    return {this, asset_key_name};
}

void UserInstanceSLink::searchAndHold(const char* asset_key_name, HandleSLink* handle)
{
    auto* system {mUser->getSystem()};
    system->getHoldMgr()->searchAndHold(asset_key_name, handle, this);
}

void UserInstanceSLink::stopAllEvent(s32 fade_param)
{
    {
        auto lock {sead::makeScopedLock(*SystemSLink::sLockProxy)};
        for (auto& event : mEventList)
            event.fade(fade_param);
    }
}

void UserInstanceSLink::fadeIfLoopSound()
{
    {
        auto lock {sead::makeScopedLock(*SystemSLink::sLockProxy)};
        for (auto& event : mEventList)
            event.fadeBySystem();
    }

    mTriggerCtrlMgr.reset();
}

const ResourceAccessorSLink& UserInstanceSLink::getResourceAccessor() const
{
    return getResourceSLink()->getResourceAccessor();
}

UserResourceSLink* UserInstanceSLink::getResourceSLink() const
{
    return static_cast<UserResourceSLink*>(mUser->getUserResource());
}

UserInstanceParamSLink* UserInstanceSLink::allocInstanceParam_(sead::Heap* heap)
{
    return new (heap) UserInstanceParamSLink;
}

bool UserInstanceSLink::doEventActivatingCallback_(const Locator& locator)
{
    auto* system {SystemSLink::instance()};
    auto* event_callback {system->getEventCallback()};

    bool is_activating {false};

    if (event_callback != nullptr) {
        IEventCallbackSLink::EventArg event_arg;
        event_arg.pUserInstance = this;
        event_arg.pAssetCallTable = locator.getAssetCallTable();
        is_activating = event_callback->eventActivating(event_arg);
    }

    bool is_event_activating {false};

    event_callback = mpEventCallback;
    if (event_callback != nullptr) {
        IEventCallbackSLink::EventArg event_arg;
        event_arg.pUserInstance = this;
        event_arg.pAssetCallTable = locator.getAssetCallTable();
        is_event_activating = event_callback->eventActivating(event_arg);
        is_activating = is_event_activating || is_activating;
    }

    return is_activating;
}

void UserInstanceSLink::doEventActivatedCallback_(const Locator& locator, Event* event)
{
    auto* system {SystemSLink::instance()};
    auto* event_callback {system->getEventCallback()};
    if (event_callback != nullptr) {
        IEventCallbackSLink::EventArg event_arg;
        event_arg.pUserInstance = this;
        event_arg.pAssetCallTable = locator.getAssetCallTable();
        event_arg.pEvent = static_cast<EventSLink*>(event);
        event_callback->eventActivated(event_arg);
    }

    event_callback = mpEventCallback;
    if (event_callback != nullptr) {
        IEventCallbackSLink::EventArg event_arg;
        event_arg.pUserInstance = this;
        event_arg.pAssetCallTable = locator.getAssetCallTable();
        event_arg.pEvent = static_cast<EventSLink*>(event);
        event_callback->eventActivated(event_arg);
    }
}

}  // namespace xlink2