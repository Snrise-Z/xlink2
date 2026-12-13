#pragma once

#include <basis/seadTypes.h>

namespace sead::ptcl {
class PtclSystem;
}

namespace xlink2 {
class PtclResourceAccessorELink {
public:
    virtual bool searchEmitterSetID(sead::ptcl::PtclSystem*, const char*, s32&, s32&);
};
}  // namespace xlink2
