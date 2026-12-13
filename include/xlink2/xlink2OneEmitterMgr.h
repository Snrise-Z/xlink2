#pragma once

#include <gfx/seadTextWriter.h>

#include "xlink2/xlink2OneEmitterInstance.h"

namespace xlink2 {
class OneEmitterInstanceHandle;

class OneEmitterMgr {
public:
    void* createOneEmitterInstance(const char*, u8);
    void* searchOneEmitterInstanceHandle(const char*);

    s32 createOneEmitterInstanceImpl(const char*, u8);

    void releaseOneEmitterInstance(const char*);

    OneEmitterInstance* getOneEmitterInstance(OneEmitterInstanceHandle);
    OneEmitterInstance* getFreeOneEmitterInstance();

    void drawDebugInformation(sead::TextWriter*);

private:
    OneEmitterInstance mInstances[64];  // 0x0000
    u32 mCounter {};                    // 0x51c00
    u8 _0x51c04[0xc];                   // 0x51c04
};
static_assert(sizeof(OneEmitterMgr) == 0x51c10, "xlink2::OneEmitterMgr size mismatch");

}  // namespace xlink2
