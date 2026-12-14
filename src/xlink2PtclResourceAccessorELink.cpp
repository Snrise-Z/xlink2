#include <nn/vfx/vfx_Resource.h>
#include <ptcl/seadPtclSystem.h>

#include <xlink2/xlink2PtclResourceAccessorELink.h>
#include <xlink2/xlink2PtclResourceLayout.h>
#include <xlink2/xlink2PtclSystemLayout.h>

namespace xlink2 {
bool PtclResourceAccessorELink::searchEmitterSetID(sead::ptcl::PtclSystem* ptcl_system,
                                                   const char* name, s32& emitter_set_index,
                                                   s32& emitter_set_id)
{
    emitter_set_index = -1;
    emitter_set_id = -1;

    auto* system_layout {reinterpret_cast<PtclSystemLayout*>(ptcl_system)};
    s32 resource_count {system_layout->mEmitterResourceCount};
    for (s32 i = 0; i < resource_count; ++i) {
        nn::vfx::Resource* resource {system_layout->mEmitterResources[i]};
        if (resource == nullptr)
            continue;

        if (!reinterpret_cast<const PtclResourceLayout*>(resource)->mIsValid)
            continue;

        s32 id {ptcl_system->SearchEmitterSetId(name, i)};
        if (id >= 0) {
            emitter_set_index = i;
            emitter_set_id = id;
            return true;
        }
    }

    return false;
}
}  // namespace xlink2
