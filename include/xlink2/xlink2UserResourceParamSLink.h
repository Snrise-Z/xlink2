#pragma once

#include "xlink2/xlink2ArrangeGroup.h"
#include "xlink2/xlink2UserResourceParam.h"

namespace xlink2 {
struct UserResourceParamSLink : public UserResourceParam {
    /// SLink specific user parameters, resolved from the user binary resource.
    struct UserParamSLink {
        const char* groupName {};                  // 0x00
        const char* distanceParamSetName {};       // 0x08
        s32 limitType {0};                         // 0x10
        s32 playableLimitNum {-1};                 // 0x14
        f32 priority {1.0};                        // 0x18
        bool isNoPos {false};                      // 0x1c
        f32 dopplerFactor {-1.0};                  // 0x20
        u32 numArrangeGroupParam {0};              // 0x24
        ArrangeGroupParam* arrangeGroupParams {};  // 0x28
    };

    UserParamSLink userParam;
};
static_assert(sizeof(UserResourceParamSLink) == 0xe0,
              "'xlink2::UserResourceParamSLink' size mismatch");
}  // namespace xlink2
