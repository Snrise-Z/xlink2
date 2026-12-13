#include "xlink2/xlink2HoldMgr.h"

#include "xlink2/xlink2Error.h"
#include "xlink2/xlink2Event.h"
#include "xlink2/xlink2Locator.h"
#include "xlink2/xlink2User.h"
#include "xlink2/xlink2Util.h"

namespace xlink2 {
HoldMgr::HoldMgr(System* system, [[maybe_unused]] sead::Heap* heap) : mSystem(system)
{
    mHoldAssetInfoList.setBuffer(128, mHoldAssetInfoList.mWork);
    mCalcEnabled = true;
}

HoldMgr::~HoldMgr() = default;

// NON_MATCHING: the compiler merges the two zero stores of the freshly allocated entry into one
// and keeps the create id in a register instead of reloading it; the logic is identical.
u32 HoldMgr::searchAndHold(const char* asset_key_name, Handle* handle, UserInstance* user_instance)
{
    mCriticalSection.lock();

    u32 result {1};
    bool is_held {false};
    for (auto& info : mHoldAssetInfoList) {
        if (info.userInstance != user_instance)
            continue;

        Event* event {info.handle.getEvent()};
        if (event == nullptr || event->getCreateId() != info.handle.getCreateId())
            continue;

        const ResAssetCallTable* asset_ctb {event->getAssetCallTable()};
        if (asset_ctb == nullptr)
            continue;

        if (strcmp(solveOffset<char>(asset_ctb->keyNamePos), asset_key_name) != 0)
            continue;

        ++info.mHoldCount;
        if (handle != nullptr)
            *handle = info.handle;
        is_held = true;
        break;
    }

    if (!is_held) {
        Locator locator;
        user_instance->searchAsset(&locator, asset_key_name);
        if (locator.getAssetCallTable() == nullptr) {
            result = 1;
        }
        else {
            HoldAssetInfo* info {mHoldAssetInfoList.emplaceBack()};
            if (info == nullptr) {
                mSystem->addError(Error::Type::HoldAssetFull, user_instance->getUser(), "");
                result = 2;
            }
            else {
                user_instance->emitImpl(locator, handle);
                info->handle = *handle;
                info->userInstance = user_instance;
                info->mHoldCount = 1;
                result = 0;
            }
        }
    }

    mCriticalSection.unlock();
    return result;
}

// NON_MATCHING: the compiler loads the iterator's next node before the hold count instead of after,
// and tracks the list node rather than the entry pointer; the logic is identical.
void HoldMgr::calc()
{
    if (!mCalcEnabled)
        return;

    mCriticalSection.lock();

    auto it = mHoldAssetInfoList.begin();
    while (it != mHoldAssetInfoList.end()) {
        HoldAssetInfo& info = *it;
        ++it;

        if (info.mHoldCount-- <= 0) {
            Event* event {info.handle.getEvent()};
            if (event != nullptr && event->getCreateId() == info.handle.getCreateId())
                event->fade(-1);

            info.userInstance = nullptr;
            mHoldAssetInfoList.erase(&info);
        }
    }

    mCriticalSection.unlock();
}

}  // namespace xlink2
