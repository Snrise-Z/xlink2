#include <xlink2/xlink2UserResourceSLink.h>

#include <prim/seadBitUtil.h>
#include <prim/seadScopedLock.h>

#include <aal/AssetInfo.h>
#include <aal/Emitter.h>
#include <aal/LoopAssetListReader.h>
#include <aal/System.h>
#include <aal/SystemAccessor.h>

#include "xlink2/xlink2UserInstanceSLink.h"
#include "xlink2/xlink2Util.h"

namespace xlink2 {
UserResourceSLink::UserResourceSLink(User* user, [[maybe_unused]] sead::Heap* heap)
    : UserResource(user)
{
    mAccessor.setSystem(getSystem());
    mAccessor.setUserResource(this);
}

UserResourceSLink::~UserResourceSLink() = default;

const UserResourceParamSLink::UserParamSLink* UserResourceSLink::getUserParam() const
{
    auto* param {static_cast<UserResourceParamSLink*>(getParam())};
    if (param != nullptr && param->isSetup)
        return &param->userParam;

    return nullptr;
}

void UserResourceSLink::solveIsLoop(aal::IAssetInfoReadable* reader)
{
    if (reader == nullptr)
        return;

    auto lock {sead::makeScopedLock(*SystemSLink::sLockProxy)};

    if (mParams[0] != nullptr && mParams[0]->isSetup) {
        solveIsLoop_(mParams[0], getSystem()->getParamDefineTable(ResMode::Rom), reader);
        solveNeedObserveFlag_(mParams[0]);
    }

    if (mParams[1] != nullptr && mParams[1]->isSetup) {
        solveIsLoop_(mParams[1], getSystem()->getParamDefineTable(ResMode::Editor), reader);
        solveNeedObserveFlag_(mParams[1]);
    }
}

// NON_MATCHING: register allocation differs and the inlined "@Blank" string comparison is
// unrolled by the compiler instead of using the specialised first-character check of the original.
void UserResourceSLink::solveIsLoop_(UserResourceParam* param, const ParamDefineTable* pdt,
                                     aal::IAssetInfoReadable* reader)
{
    u32 name_table_pos {param->pCommonResourceParam->nameTablePos};
    if (name_table_pos == 0)
        return;

    aal::LoopAssetListReader* loop_asset_list_reader {
        aal::SystemAccessor::getSystem()->getLoopAssetListReader()};

    u32 num_call_table {param->userBinParam.pResUserHeader->numCallTable};
    if (num_call_table == 0)
        return;

    s32* direct_value_table {param->pCommonResourceParam->directValueTable};

    for (u32 i {0}; i < num_call_table; ++i) {
        ResAssetCallTable& asset_ctb {param->userBinParam.pResAssetCallTable[i]};
        if (asset_ctb.flag.isOnBit(0))
            continue;

        const ResParam* asset_flag_param {
            mAccessor.getResParamFromAssetParamPos(asset_ctb.paramStartPos, 17)};
        if (asset_flag_param != nullptr &&
            (direct_value_table[asset_flag_param->getValue()] & 0x40) != 0) {
            param->callTableParamBuffer[i].bitFlag.setBit(0);
            continue;
        }

        const ResParam* asset_name_param {
            mAccessor.getResParamFromAssetParamPos(asset_ctb.paramStartPos, 1)};
        const char* asset_name;
        if (asset_name_param != nullptr)
            asset_name = solveOffset<const char>(asset_name_param->getValue() + name_table_pos);
        else
            asset_name = pdt->getAssetParamDefaultValueString(1);

        sead::SafeString asset_name_string {asset_name};
        if (asset_name_string != "@Blank") {
            bool is_loop;
            if (loop_asset_list_reader->getNum() < 1) {
                aal::AssetInfo asset_info;
                if (aal::Emitter::searchAssetInfo(&asset_info, reader, asset_name_string, true)) {
                    is_loop = asset_info.mIsLoop;
                }
                else {
                    SystemSLink::instance()->addError(
                        Error::Type::AssetNotFound, mUser, "key[%s],asset[%s]",
                        solveOffset<const char>(asset_ctb.keyNamePos), asset_name_string.cstr());
                    continue;
                }
            }
            else {
                is_loop = loop_asset_list_reader->contains(asset_name_string);
            }

            if (is_loop)
                param->callTableParamBuffer[i].bitFlag.setBit(0);
            else
                param->callTableParamBuffer[i].bitFlag.resetBit(0);
        }
    }
}

void UserResourceSLink::onSetupResourceParam_(UserResourceParam* param, const ParamDefineTable* pdt,
                                              [[maybe_unused]] sead::Heap* heap)
{
    auto* slink_param {static_cast<UserResourceParamSLink*>(param)};

    u32 name_table_pos {param->pCommonResourceParam->nameTablePos};
    if (name_table_pos == 0)
        return;

    if (param->userBinParam.userParamArray != nullptr) {
        ResParam* user_params {param->userBinParam.userParamArray};
        s32* direct_value_table {param->pCommonResourceParam->directValueTable};
        u32 ex_region_pos {param->pCommonResourceParam->exRegionPos};

        const char* group_name {
            solveOffset<const char>(user_params[0].getValue() + name_table_pos)};
        slink_param->userParam.groupName = *group_name != '\0' ? group_name : nullptr;
        const char* distance_param_set_name {
            solveOffset<const char>(user_params[1].getValue() + name_table_pos)};
        slink_param->userParam.distanceParamSetName =
            *distance_param_set_name != '\0' ? distance_param_set_name : nullptr;
        slink_param->userParam.limitType = direct_value_table[user_params[2].getValue()];
        slink_param->userParam.playableLimitNum = direct_value_table[user_params[3].getValue()];
        slink_param->userParam.priority =
            sead::BitUtil::bitCast<f32>(direct_value_table[user_params[4].getValue()]);
        slink_param->userParam.isNoPos = (direct_value_table[user_params[7].getValue()] & 1) != 0;
        slink_param->userParam.dopplerFactor =
            sead::BitUtil::bitCast<f32>(direct_value_table[user_params[5].getValue()]);

        u32* arrange_group_data {solveOffset<u32>(user_params[6].getValue() + ex_region_pos)};
        slink_param->userParam.numArrangeGroupParam = arrange_group_data[0];
        slink_param->userParam.arrangeGroupParams =
            reinterpret_cast<ArrangeGroupParam*>(arrange_group_data + 1);
    }

    aal::LoopAssetListReader* loop_asset_list_reader {
        aal::SystemAccessor::getSystem()->getLoopAssetListReader()};
    auto* leader_instance {static_cast<UserInstanceSLink*>(mUser->getLeaderInstance())};
    aal::IAssetInfoReadable* reader {leader_instance->getAssetInfoReader()};

    if (reader == nullptr && loop_asset_list_reader->getNum() < 1)
        return;

    solveIsLoop_(param, pdt, reader);
    solveNeedObserveFlag_(param);
}

UserResourceParamSLink* UserResourceSLink::allocResourceParam_(sead::Heap* heap)
{
    auto* param {new (heap) UserResourceParamSLink};
    param->accessor = &mAccessor;
    return param;
}

void UserResourceSLink::freeResourceParam_(UserResourceParam* param)
{
    auto* slink_param {static_cast<UserResourceParamSLink*>(param)};
    if (slink_param != nullptr) {
        UserResource::freeResourceParam_(slink_param);
        delete param;
    }
}

const ResourceAccessorSLink& UserResourceSLink::getAccessor() const
{
    return mAccessor;
}

ResourceAccessorSLink* UserResourceSLink::getAccessorPtr()
{
    return &mAccessor;
}

SystemSLink* UserResourceSLink::getSystem() const
{
    return SystemSLink::instance();
}
}  // namespace xlink2
