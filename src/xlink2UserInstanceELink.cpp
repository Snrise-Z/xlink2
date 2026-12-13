#include <xlink2/xlink2UserInstanceELink.h>

#include <prim/seadScopedLock.h>

#include <xlink2/xlink2AssetExecutorELink.h>
#include <xlink2/xlink2HandleELink.h>
#include <xlink2/xlink2HoldMgr.h>
#include <xlink2/xlink2ILockProxy.h>
#include <xlink2/xlink2IUser.h>
#include <xlink2/xlink2SystemELink.h>
#include <xlink2/xlink2UserInstance.h>
#include <xlink2/xlink2UserInstanceParam.h>
#include <xlink2/xlink2UserResourceELink.h>
#include <xlink2/xlink2Util.h>

namespace xlink2 {
UserInstanceELink::UserInstanceELink(const UserInstance::CreateArg& arg, System* system, User* user,
                                     sead::Heap* heap)
    : UserInstance(arg, system, user, heap)
{
}

UserInstanceELink::~UserInstanceELink() = default;

HandleELink UserInstanceELink::searchAndEmit(const char* asset_key_name)
{
    return {static_cast<UserInstance*>(this), asset_key_name};
}

void UserInstanceELink::searchAndEmit(const char* asset_key_name, HandleELink* handle)
{
    searchAndEmitImpl(asset_key_name, handle);
}

HandleELink UserInstanceELink::emit(const Locator& locator)
{
    return {this, locator};
}

void UserInstanceELink::emit(const Locator& locator, HandleELink* handle)
{
    emitImpl(locator, handle);
}

HandleELink UserInstanceELink::searchAndHold(const char* name)
{
    return {this, name};
}

void UserInstanceELink::searchAndHold(const char* name, HandleELink* handle)
{
    auto* system {mUser->getSystem()};
    system->getHoldMgr()->searchAndHold(name, handle, this);
}

void UserInstanceELink::fadeIfLoopEffect()
{
    {
        auto lock {sead::makeScopedLock(*SystemELink::sLockProxy)};
        for (auto& event : mEventList)
            event.fadeBySystem();
    }

    mTriggerCtrlMgr.reset();
}

const ResourceAccessorELink& UserInstanceELink::getResourceAccessor() const
{
    return getResourceELink()->getResourceAccessor();
}

UserResourceELink* UserInstanceELink::getResourceELink() const
{
    return static_cast<UserResourceELink*>(mUser->getUserResource());
}

// NON-MATCHING
void UserInstanceELink::onPostCalc_()
{
    for (auto& event : mEventList.robustRange()) {
        if (event.calc())
            mUser->getSystem()->freeEvent(&event, &mEventList);
    }
}

void UserInstanceELink::onReset_()
{
    mBitFlag.resetBit(6);
    _0xf8 = -1;
}

void UserInstanceELink::onDestroy_() {}

UserInstanceParam* UserInstanceELink::allocInstanceParam_(sead::Heap* heap)
{
    return new (heap) UserInstanceParam;
}

void UserInstanceELink::freeInstanceParam_(UserInstanceParam* param, ResMode mode)
{
    if (param != nullptr) {
        UserInstance::freeInstanceParam_(param, mode);
        delete param;
    }
}

void UserInstanceELink::onSetupInstanceParam_(ResMode res_mode, sead::Heap* heap)
{
    initModelAssetConnection_(res_mode, mUser->getSystem()->getParamDefineTable(res_mode), heap);
}

// NON_MATCHING: only register allocation and stack slot assignment differ (the accessor and the
// asset parameter index are rematerialised in a different order); the logic is identical.
void UserInstanceELink::initModelAssetConnection_(ResMode res_mode, const ParamDefineTable* pdt,
                                                  [[maybe_unused]] sead::Heap* heap)
{
    UserInstanceParam* instance_param {getParam(res_mode)};
    UserResourceParam* resource_param {getResourceELink()->getParam(res_mode)};
    const CommonResourceParam* common_res_param {resource_param->pCommonResourceParam};

    u32 name_table_pos {common_res_param->nameTablePos};
    s32* direct_value_table {common_res_param->directValueTable};

    if (mRootMtx.rawMtx == nullptr)
        mRootMtx.reset();

    bool need_root_mtx {false};
    const UserBinParam& bin_param {resource_param->userBinParam};
    for (u32 i {0}; i < bin_param.pResUserHeader->numCallTable; ++i) {
        ResAssetCallTable& asset_ctb {bin_param.pResAssetCallTable[i]};
        if (asset_ctb.flag.isOnBit(0))
            continue;

        ModelAssetConnection& connection {
            instance_param->modelAssetConnectionBuffer[asset_ctb.assetId]};

        const ResParam* bone_param {
            getResourceAccessor().getResParamFromAssetParamPos(asset_ctb.paramStartPos, 11)};
        const char* bone_name {bone_param != nullptr ?
                                   solveOffset<char>(name_table_pos + bone_param->getValue()) :
                                   pdt->getAssetParamDefaultValueString(11)};

        if (bone_name[0] != '\0') {
            sead::Matrix34f* bone_mtx {getIUser()->getBoneWorldMtxPtr(bone_name)};
            connection.mRootMtx.setRawMtx(bone_mtx, 1);
            if (bone_mtx == nullptr) {
                SystemELink::instance()->addError(Error::Type::BoneNotFound, mUser,
                                                  "bone:%s(key:%s)", bone_name,
                                                  solveOffset<char>(asset_ctb.keyNamePos));
                connection.mRootMtx = mRootMtx;
            }
        }
        else {
            connection.mRootMtx = mRootMtx;

            const ResParam* mtx_set_type_param {
                getResourceAccessor().getResParamFromAssetParamPos(asset_ctb.paramStartPos, 9)};
            need_root_mtx |= (mtx_set_type_param != nullptr ?
                                  direct_value_table[mtx_set_type_param->getValue()] :
                                  pdt->getAssetParamDefaultValueInt(9)) != 0;
        }

        const ResParam* rotate_source_type_param {
            getResourceAccessor().getResParamFromAssetParamPos(asset_ctb.paramStartPos, 10)};
        need_root_mtx |= (rotate_source_type_param != nullptr ?
                              direct_value_table[rotate_source_type_param->getValue()] :
                              pdt->getAssetParamDefaultValueInt(10)) == 1;
    }

    if (need_root_mtx && mRootMtx.isNullMtxPtr() && mRootPos == nullptr)
        SystemELink::instance()->addError(Error::Type::RootMtxNotInput, mUser, "");
}

// NON_MATCHING: only stack slot colouring and register allocation differ (the scratch safe strings
// live at different frame offsets and some are shared differently); all logic and string content is
// identical.
void UserInstanceELink::makeDebugStringEvent(sead::BufferedSafeString* event_name,
                                             const sead::SafeString& filter_name) const
{
    if (event_name == nullptr)
        return;

    if (filter_name.isEmpty())
        event_name->appendWithFormat("-- EventELink(%d) --\n", mEventList.size());
    else
        event_name->appendWithFormat("-- EventELink(%d) (filter [%s]) --\n", mEventList.size(),
                                     filter_name.cstr());

    auto lock = sead::makeScopedLock(*SystemELink::sLockProxy);

    for (Event& event : mEventList) {
        if (event.getBitFlag().isOnBit(2))
            break;

        sead::FixedSafeString<128> asset_name(
            solveOffset<char>(event.getAssetCallTable()->keyNamePos));
        sead::FixedSafeString<256> debug_info;
        sead::FixedSafeString<256> message;
        if (event.getAliveAssetExecutors().size() == 0 &&
            event.getFadeBySystemExecutors().size() == 0) {
            message.appendWithFormat("%d:!%s", event.getCreateId(),
                                     solveOffset<char>(event.getAssetCallTable()->keyNamePos));
            if (filter_name.isEmpty() || message.findIndex(filter_name) != -1)
                event_name->appendWithFormat("%s\n", message.cstr());
            continue;
        }

        sead::FixedSafeString<512> output;
        message.appendWithFormat("%d: ", event.getCreateId());

        s32 index {0};
        for (AssetExecutor& executor : event.getAliveAssetExecutors()) {
            if (executor.getAssetCallTable() == nullptr)
                continue;

            sead::FixedSafeString<128> executor_asset_name(
                solveOffset<char>(executor.getAssetCallTable()->keyNamePos));
            static_cast<SystemELink*>(mUser->getSystem())
                ->makeDebugAssetInformationString(index, &output, message, filter_name, &event,
                                                  static_cast<AssetExecutorELink*>(&executor),
                                                  false);
            event_name->appendWithFormat("%s", output.cstr());
            ++index;
        }

        index = 0;
        for (AssetExecutor& executor : event.getFadeBySystemExecutors()) {
            if (executor.getAssetCallTable() == nullptr)
                continue;

            sead::FixedSafeString<128> executor_asset_name(
                solveOffset<char>(executor.getAssetCallTable()->keyNamePos));
            static_cast<SystemELink*>(mUser->getSystem())
                ->makeDebugAssetInformationString(index, &output, message, filter_name, &event,
                                                  static_cast<AssetExecutorELink*>(&executor),
                                                  false);
            event_name->appendWithFormat("%s", output.cstr());
            ++index;
        }
    }
}

u32 UserInstanceELink::getDefaultGroup() const
{
    return mDefaultGroup;
}
}  // namespace xlink2