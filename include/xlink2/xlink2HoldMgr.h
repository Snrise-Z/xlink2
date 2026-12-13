#pragma once

#include <container/seadObjList.h>

#include "xlink2/xlink2Handle.h"
#include "xlink2/xlink2System.h"

namespace xlink2 {
class HoldMgr : sead::hostio::Node {
public:
    HoldMgr(System*, sead::Heap*);
    virtual ~HoldMgr();

    struct HoldAssetInfo {
        Handle handle;               // 0x0
        UserInstance* userInstance;  // 0x10
        s32 mHoldCount {-1};         // 0x18
    };

    u32 searchAndHold(const char*, Handle*, UserInstance*);

    void fade(const char*, UserInstance*, s32);
    void fade_(HoldAssetInfo*, s32);
    void fade(UserInstance*, s32);
    void fadeAll();

    void calc();

    void genMessage(sead::hostio::Context*);

private:
    // List whose item storage is embedded in the manager itself.
    struct HoldAssetInfoList : sead::ObjList<HoldAssetInfo> {
        u8 mWork[calculateWorkBufferSize(128)];  // 0x2c
    };

    System* mSystem;                         // 0x8
    sead::CriticalSection mCriticalSection;  // 0x10
    HoldAssetInfoList mHoldAssetInfoList;    // 0x50
    bool mCalcEnabled;                       // 0x1880
};
static_assert(sizeof(HoldMgr) == 0x1888, "xlink2::HoldMgr size mismatch");

}  // namespace xlink2
