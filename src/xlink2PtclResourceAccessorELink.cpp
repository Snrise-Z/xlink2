#include <nn/vfx/Resource.h>
#include <nn/vfx/System.h>
#include <ptcl/seadPtclSystem.h>

#include <xlink2/xlink2PtclResourceAccessorELink.h>

namespace xlink2 {
bool PtclResourceAccessorELink::searchEmitterSetID(sead::ptcl::PtclSystem* ptcl_system,
                                                   const char* name, s32& emitter_set_index,
                                                   s32& emitter_set_id)
{
    emitter_set_index = -1;
    emitter_set_id = -1;

    s32 resource_count {ptcl_system->GetResourceCount()};
    for (s32 i = 0; i < resource_count; ++i) {
        nn::vfx::Resource* resource {ptcl_system->GetResource(i)};
        if (resource == nullptr)
            continue;

        if (!resource->IsValid())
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
