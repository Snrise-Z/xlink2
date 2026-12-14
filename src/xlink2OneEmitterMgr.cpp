#include "xlink2/xlink2OneEmitterMgr.h"

#include <cstring>
#include <nn/vfx/EmitterSet.h>
#include <nn/vfx/System.h>
#include <ptcl/seadEmitterSet.h>

#include "xlink2/xlink2PtclSystemLayout.h"
#include "xlink2/xlink2SystemELink.h"

namespace xlink2 {
OneEmitterInstanceHandle OneEmitterMgr::searchOneEmitterInstanceHandle(const char* name)
{
    OneEmitterInstanceHandle handle {};
    for (s32 i {0}; i < 64; ++i) {
        OneEmitterInstance& instance {mInstances[i]};
        if (strcmp(instance.mName, name) == 0) {
            handle.mInstance = &instance;
            handle.mCreateId = instance.mCreateId;
            break;
        }
    }
    return handle;
}

// NON_MATCHING: register allocation and basic-block layout differ; the control flow and the
// reference counting are identical.
OneEmitterInstanceHandle OneEmitterMgr::createOneEmitterInstance(const char* name, u8 group)
{
    OneEmitterInstanceHandle handle {searchOneEmitterInstanceHandle(name)};
    OneEmitterInstance* instance {getOneEmitterInstance(handle)};

    if (instance == nullptr) {
        for (s32 i {0}; i < 64; ++i) {
            if (mInstances[i].mName[0] == '\0') {
                instance = &mInstances[i];
                break;
            }
        }

        if (instance == nullptr)
            return handle;

        auto* ptcl_system {SystemELink::instance()->getPtclSystem()};
        auto* vfx_system {reinterpret_cast<nn::vfx::System*>(ptcl_system)};
        s32 num_emitter_resource {
            reinterpret_cast<PtclSystemLayout*>(ptcl_system)->mEmitterResourceCount};
        u8 flag {static_cast<u8>(group == 0xff ? 0 : group)};

        for (s32 i {0}; i < num_emitter_resource; ++i) {
            strcpy(instance->mName, name);
            instance->mEmitterSetId = vfx_system->SearchEmitterSetId(instance->mName, i);
            if (instance->mEmitterSetId != -1) {
                instance->mEmitterId = i;
                instance->mFlag = flag;
                instance->mCreateId = mCounter++;
                if (mCounter < 0)
                    mCounter = 0;

                handle.mInstance = instance;
                handle.mCreateId = instance->mCreateId;
                break;
            }
        }
    }

    if (getOneEmitterInstance(handle) != nullptr)
        ++handle.mInstance->mRefCount;

    return handle;
}

// NON_MATCHING: the compiler chooses a different field base pointer for the released instance
// and schedules the reference-count decrement differently; the logic is identical.
void OneEmitterMgr::releaseOneEmitterInstance(const char* name)
{
    OneEmitterInstanceHandle handle {searchOneEmitterInstanceHandle(name)};
    OneEmitterInstance* instance {handle.mInstance};
    if (instance == nullptr)
        return;

    if (instance->mRefCount == 0)
        return;

    --instance->mRefCount;
    if (instance->mRefCount != 0)
        return;

    auto* emitter_set {reinterpret_cast<sead::ptcl::EmitterSet*>(instance->mHandle)};
    if (emitter_set != nullptr && instance->mHandleCreateId == emitter_set->mEmitterSetId)
        instance->mHandle->Kill(true);

    instance->mRefCount = 0;
    instance->mCreateId = -1;
    instance->mName[0] = '\0';
}

OneEmitterInstance* OneEmitterMgr::getOneEmitterInstance(OneEmitterInstanceHandle handle)
{
    return (handle.mInstance != nullptr && handle.mInstance->mCreateId == handle.mCreateId) ?
               handle.mInstance :
               nullptr;
}
}  // namespace xlink2
