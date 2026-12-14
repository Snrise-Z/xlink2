#include "xlink2/xlink2OneEmitterMgr.h"

#include <cstring>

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

OneEmitterInstance* OneEmitterMgr::getOneEmitterInstance(OneEmitterInstanceHandle handle)
{
    return (handle.mInstance != nullptr && handle.mInstance->mCreateId == handle.mCreateId) ?
               handle.mInstance :
               nullptr;
}
}  // namespace xlink2
