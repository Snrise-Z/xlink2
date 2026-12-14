#include "xlink2/xlink2SystemELink.h"
#include "xlink2/xlink2AssetExecutorELink.h"
#include "xlink2/xlink2ContainerCreator.h"
#include "xlink2/xlink2EventELink.h"
#include "xlink2/xlink2Handle.h"
#include "xlink2/xlink2LockProxy.h"
#include "xlink2/xlink2UserResourceELink.h"
#include "xlink2/xlink2Util.h"

#include <heap/seadUnitHeap.h>
#include <ptcl/seadEmitterSet.h>
#include <ptcl/seadPtclSystem.h>

namespace xlink2 {
SEAD_SINGLETON_DISPOSER_IMPL(SystemELink)

SystemELink::~SystemELink()
{
    if (mpEventPool != nullptr) {
        delete[] mpEventPool;
        mpEventPool = nullptr;
    }

    if (mIsAllocatedLock) {
        delete sLockProxy;
        sLockProxy = nullptr;
    }
}

void SystemELink::setPtclSystemState()
{
    sead::ptcl::PtclSystemStatistics& statistics {mPtclSystem->getStatistics()};

    mPtclSystemState.mEmitterSetCount = statistics.mEmitterSetCount;
    mPtclSystemState.mEmitterCount = statistics.mEmitterCount;
    mPtclSystemState.mParticleCount0 = statistics.mParticleCount0;
    mPtclSystemState.mParticleCount1 = statistics.mParticleCount1;
    mPtclSystemState.mParticleCount2 = statistics.mParticleCount2;
    mPtclSystemState.mParticleCount3 = statistics.mParticleCount3;
    mPtclSystemState.mParticleCount4 = statistics.mParticleCount4;

    for (s32 i = 0; i < 10; ++i)
        mPtclSystemState.mDebugState[i] = mPtclSystem->mDebugState[i];

    // sead::ptcl::Heap wraps the sead::Heap that the particle system uses for its data.
    mPtclSystemState.mHeapSize =
        reinterpret_cast<sead::Heap*>(mPtclSystem->mHeaps[2].mHeap)->getSize();
    mPtclSystemState.mHeapFreeSize =
        reinterpret_cast<sead::Heap*>(mPtclSystem->mHeaps[2].mHeap)->getFreeSize();
}

// NON_MATCHING: the compiler hoists the independent loads of the container heap size constant
// and the string vtable above the store of the event pool pointer; the emitted code is otherwise
// identical.
void SystemELink::initialize(sead::ptcl::PtclSystem* ptcl_system, sead::Heap* heap,
                             sead::Heap* primary_heap, u32 max_num_event_pool, ILockProxy* lock)
{
    heap->getFreeSize();
    if (primary_heap != nullptr)
        primary_heap->getFreeSize();

    mIsSLink = 0;
    initSystem_(heap, primary_heap, max_num_event_pool);

    mPtclSystem = ptcl_system;
    setPtclSystemState();

    if (lock == nullptr) {
        sLockProxy = new (heap) LockProxy<sead::SpinLock>();
        mIsAllocatedLock = true;
    }
    else {
        sLockProxy = lock;
    }

    mpEventPool = new (heap) EventELink[max_num_event_pool];

    mContainerHeap = sead::UnitHeap::create(
        max_num_event_pool * ContainerCreator::sContainerSizeMax * 2 + 0x108,
        sead::SafeString {"xlinkContainer"}, ContainerCreator::sContainerSizeMax, 4, heap, true);
    mAssetExecutorHeap = sead::UnitHeap::create(
        max_num_event_pool * sizeof(AssetExecutorELink) + 0x108,
        sead::SafeString {"xlinkAssetExecutor"}, sizeof(AssetExecutorELink), 4, heap, true);

    mEventCallback = nullptr;

    heap->getFreeSize();
    if (primary_heap != nullptr)
        primary_heap->getFreeSize();
}

void SystemELink::allocHandle(sead::Heap* heap)
{
    new (heap) Handle;
}

UserInstanceELink* SystemELink::createUserInstance(const UserInstance::CreateArg& arg,
                                                   sead::Heap* heap, u32 i1)
{
    {
        auto lock {sead::makeScopedLock(*sLockProxy)};
        User* user {searchUserOrCreate_(arg, heap, i1)};
        if (user != nullptr) {
            auto* user_instance = new (heap) UserInstanceELink(arg, this, user, heap);
            user->addInstance(user_instance);
            return user_instance;
        }
    }
    return nullptr;
}

UserResource* SystemELink::createUserResource(User* user, sead::Heap* heap)
{
    return new (heap) UserResourceELink(user, heap);
}

// NON-MATCHING
AssetExecutor* SystemELink::allocAssetExecutor(Event* event)
{
    auto* executor {
        static_cast<AssetExecutorELink*>(mAssetExecutorHeap->alloc(sizeof(AssetExecutorELink)))};
    if (executor != nullptr) {
        return executor;
    }
    addError(Error::Type::OutOfMemory, event->getUserInstance()->getUser(),
             "SystemELink::allocAssetExecutor failed.");
    return nullptr;
}

u32 SystemELink::getResourceVersion() const
{
    return 30;
}

sead::SafeString* SystemELink::getModuleName() const
{
    return &sModuleNameELink;
}

void SystemELink::genMessage([[maybe_unused]] sead::hostio::Context* ctx)
{
#ifdef SEAD_DEBUG
#endif
}

void SystemELink::listenPropertyEvent(
    [[maybe_unused]] const sead::hostio::PropertyEvent* property_event)
{
#ifdef SEAD_DEBUG
#endif
}

const sead::SafeString* SystemELink::getORIconString()
{
    return &sORIconStringELink;
}

Event* SystemELink::getEventFromPool_(u32 idx) const
{
    if (idx < mMaxNumEventPool)
        return &mpEventPool[idx];

    return nullptr;
}

void SystemELink::preDrawInformation_([[maybe_unused]] sead::TextWriter* text_writer) const
{
#ifdef SEAD_DEBUG
#endif
}

void SystemELink::postDrawInformation_([[maybe_unused]] sead::TextWriter* text_writer) const
{
#ifdef SEAD_DEBUG
#endif
}

void SystemELink::drawInformationSystemDetail_([[maybe_unused]] sead::TextWriter* text_writer) const
{
#ifdef SEAD_DEBUG
#endif
}

void SystemELink::drawInformationEvent_([[maybe_unused]] sead::TextWriter* text_writer) const
{
#ifdef SEAD_DEBUG
#endif
}

// NON_MATCHING: register allocation and instruction scheduling of the string temporaries differ,
// and the emitter position vector is read with one wide load in the original instead of two scalar
// loads; the control flow and the produced strings are identical.
void SystemELink::makeDebugAssetInformationString(s32 index, sead::BufferedSafeString* output,
                                                  sead::BufferedSafeString& message,
                                                  const sead::SafeString& filter_name, Event* event,
                                                  AssetExecutorELink* executor, bool is_fade) const
{
    const char* fade_mark {is_fade ? "(f)" : ""};
    sead::FixedSafeString<256> debug_info;
    sead::FixedSafeString<256> eset_info;

    sead::ptcl::EmitterSet* emitter_set {
        static_cast<sead::ptcl::EmitterSet*>(executor->getHandle().getResource())};

    if (emitter_set == nullptr ||
        executor->getHandle().getCreateId() != emitter_set->mEmitterSetId) {
        eset_info.appendWithFormat("(none)");
    }
    else {
        if (mEventCallback != nullptr)
            mEventCallback->drawEsetDebugInformation(&debug_info, emitter_set);

        sead::FormatFixedSafeString<128> emitter_info(
            " E:%-2d C:%-2d G:%-3d S:%-3d ", emitter_set->mEmitterCount,
            emitter_set->mParticleCount0, emitter_set->mParticleCount1,
            emitter_set->mParticleCount2);

        const ResAssetCallTable* event_asset {event->getAssetCallTable()};
        const ResAssetCallTable* executor_asset {executor->getAssetCallTable()};
        if (event_asset == executor_asset) {
            eset_info.appendWithFormat("%-23s %s%s", emitter_info.cstr(), fade_mark,
                                       solveOffset<char>(event_asset->keyNamePos));
        }
        else {
            eset_info.appendWithFormat("%-23s %s%s -> %s", emitter_info.cstr(), fade_mark,
                                       solveOffset<char>(event_asset->keyNamePos),
                                       solveOffset<char>(executor_asset->keyNamePos));
        }

        sead::Vector3f position {emitter_set->mPosition};
        sead::FormatFixedSafeString<128> position_info(" (%1.1f,%1.1f,%1.1f)", position.x,
                                                       position.y, position.z);
        eset_info.appendWithFormat(position_info.cstr());
    }

    if (filter_name.isEmpty() || message.findIndex(filter_name) != -1 ||
        eset_info.findIndex(filter_name) != -1) {
        if (index == 0) {
            output->format("%s %s %s\n", message.cstr(), eset_info.cstr(), debug_info.cstr());
        }
        else {
            sead::FixedSafeString<256> indent;
            s32 length {message.calcLength()};
            for (s32 i = 0; i < length; ++i)
                indent.appendWithFormat(" ");
            output->format("%s %s %s\n", indent.cstr(), eset_info.cstr(), debug_info.cstr());
        }
    }
}

u32 SystemELink::getUserParamNum() const
{
    return 0;
}

ILockProxy* SystemELink::getModuleLockObj() const
{
    return sLockProxy;
}

}  // namespace xlink2
