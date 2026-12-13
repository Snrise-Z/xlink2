#include <xlink2/xlink2UserResourceELink.h>

#include <cstring>

#include <nn/vfx/vfx_Resource.h>
#include <ptcl/seadPtclSystem.h>

#include <xlink2/xlink2PtclResourceAccessorELink.h>
#include <xlink2/xlink2PtclResourceLayout.h>
#include <xlink2/xlink2PtclSystemLayout.h>
#include <xlink2/xlink2SystemELink.h>
#include <xlink2/xlink2Util.h>

namespace xlink2 {
UserResourceELink::UserResourceELink(User* user, [[maybe_unused]] sead::Heap* heap)
    : UserResource(user)
{
    mAccessor.setSystem(getSystem());
    mAccessor.setUserResource(this);
    mHasOneEmitterInstance = false;
}

UserResourceELink::~UserResourceELink() = default;

SolvedAssetParamELink*
UserResourceELink::getSolvedAssetParameterELink(const ResAssetCallTable& asset_ctb) const
{
    auto* param {getParamWithSetupCheck()};
    if (param != nullptr && asset_ctb.assetId > -1) {
        auto& buffer = static_cast<UserResourceParamELink*>(param)->solvedAssetParamBuffer;
        return &buffer[asset_ctb.assetId];
    }
    return nullptr;
}

void UserResourceELink::solveResourceForChangeEset()
{
    auto* param {static_cast<UserResourceParamELink*>(getParam())};
    if (param != nullptr && param->isSetup) {
        auto* user_instance {static_cast<UserInstanceELink*>(mUser->getLeaderInstance())};
        auto* ptcl_accessor {user_instance->getPtclResourceAccessor()};
        auto* instance_param {static_cast<UserResourceParamELink*>(getParam())};
        auto* pdt {getSystem()->getParamDefineTable(mResMode)};
        solveAssetParam_(instance_param, pdt, ptcl_accessor);
        solveNeedObserveFlag_(getParam());
    }
}

// NON_MATCHING: the compiler hoists the fallback accessor selection out of the loop and schedules a
// few loads differently; the emitted checks, calls and stores are otherwise identical.
void UserResourceELink::solveAssetParam_(UserResourceParamELink* param, const ParamDefineTable* pdt,
                                         PtclResourceAccessorELink* ptcl_accessor)
{
    u32 name_table_pos = param->pCommonResourceParam->nameTablePos;
    if (name_table_pos == 0)
        return;

    const s32* direct_value_table = param->pCommonResourceParam->directValueTable;
    ResUserHeader* user_header = param->userBinParam.pResUserHeader;

    sead::ptcl::PtclSystem* ptcl_system = getSystem()->getPtclSystem();

    for (u32 i = 0; i < user_header->numCallTable; ++i) {
        ResAssetCallTable* asset_ctb = &param->userBinParam.pResAssetCallTable[i];
        if (asset_ctb->flag & 1)
            continue;

        const ResParam* bitflag_param =
            mAccessor.getResParamFromAssetParamPos(asset_ctb->paramStartPos, 0x1c);
        if (bitflag_param != nullptr && (direct_value_table[bitflag_param->getValue()] & 8) != 0)
            param->callTableParamBuffer[i].bitFlag.setBit(0);

        const ResParam* name_param =
            mAccessor.getResParamFromAssetParamPos(asset_ctb->paramStartPos, 1);
        const char* asset_name;
        if (name_param != nullptr)
            asset_name = solveOffset<const char>(name_table_pos + name_param->getValue());
        else
            asset_name = pdt->getAssetParamDefaultValueString(1);

        if (asset_name != nullptr) {
            PtclResourceAccessorELink default_accessor;
            PtclResourceAccessorELink* accessor = ptcl_accessor;
            if (accessor == nullptr)
                accessor = &default_accessor;

            s32 emitter_set_index = -1;
            s32 emitter_set_id = -1;
            if (accessor->searchEmitterSetID(ptcl_system, asset_name, emitter_set_index,
                                             emitter_set_id)) {
                auto& solved_asset_param = param->solvedAssetParamBuffer[asset_ctb->assetId];
                solved_asset_param.esetVal =
                    static_cast<u16>(emitter_set_index) |
                    (static_cast<u32>(static_cast<u16>(emitter_set_id)) << 16);

                nn::vfx::Resource* resource = reinterpret_cast<PtclSystemLayout*>(ptcl_system)
                                                  ->mEmitterResources[emitter_set_index];
                // The fade check is run even when the emitter resource is missing or invalid.
                if (resource != nullptr &&
                    reinterpret_cast<const PtclResourceLayout*>(resource)->mIsValid) {
                    if (resource->IsNeedFade(emitter_set_id))
                        param->callTableParamBuffer[i].bitFlag.setBit(0);
                }
                else {
                    resource = nullptr;
                    if (resource->IsNeedFade(emitter_set_id))
                        param->callTableParamBuffer[i].bitFlag.setBit(0);
                }

                if (param->callTableParamBuffer[i].bitFlag.isOffBit(0)) {
                    s32 clip_type;
                    const ResParam* clip_param =
                        mAccessor.getResParamFromAssetParamPos(asset_ctb->paramStartPos, 7);
                    if (clip_param != nullptr)
                        clip_type = direct_value_table[clip_param->getValue()];
                    else
                        clip_type = pdt->getAssetParamDefaultValueInt(7);

                    if (clip_type ==
                            static_cast<s32>(ResourceAccessorELink::ClipType::NeedObserve) ||
                        clip_type == static_cast<s32>(ResourceAccessorELink::ClipType::Unknown))
                        getSystem()->addError(
                            Error::Type::OneTimeShouldBeClipNoneOrKill, mUser, "key[%s],eset[%s]",
                            solveOffset<const char>(asset_ctb->keyNamePos), asset_name);
                }
            }

            if (param->solvedAssetParamBuffer[asset_ctb->assetId].esetVal == 0xffff) {
                if (asset_name[0] != '\0' && strncmp(asset_name, "@Blank", 6) != 0)
                    getSystem()->addError(
                        Error::Type::EmitterSetNotFound, mUser, "key[%s],eset[%s]",
                        solveOffset<const char>(asset_ctb->keyNamePos), asset_name);
            }
        }

        s32 group_id = 0;
        GroupTable* group_table = SystemELink::instance()->getGroupTable();
        if (group_table != nullptr) {
            const ResParam* group_param =
                mAccessor.getResParamFromAssetParamPos(asset_ctb->paramStartPos, 3);
            const char* group_name;
            if (group_param != nullptr)
                group_name = solveOffset<const char>(name_table_pos + group_param->getValue());
            else
                group_name = pdt->getAssetParamDefaultValueString(3);

            group_id = group_table->getId(group_name);
            param->solvedAssetParamBuffer[asset_ctb->assetId].groupId = static_cast<s8>(group_id);
        }

        if (asset_name != nullptr) {
            s32 one_emitter_flag;
            const ResParam* one_emitter_param =
                mAccessor.getResParamFromAssetParamPos(asset_ctb->paramStartPos, 0x1c);
            if (one_emitter_param != nullptr)
                one_emitter_flag = direct_value_table[one_emitter_param->getValue()];
            else
                one_emitter_flag = pdt->getAssetParamDefaultValueInt(0x1c);

            if ((one_emitter_flag & 4) != 0) {
                getSystem()->getOneEmitterMgr()->createOneEmitterInstance(
                    asset_name, static_cast<u8>(group_id));
                mHasOneEmitterInstance = true;
            }
        }
    }
}

UserResourceParamELink* UserResourceELink::allocResourceParam_(sead::Heap* heap)
{
    auto* param {new (heap) UserResourceParamELink};
    param->accessor = &mAccessor;
    return param;
}

void UserResourceELink::freeResourceParam_(UserResourceParam* param)
{
    auto* elink_param {static_cast<UserResourceParamELink*>(param)};
    if (elink_param != nullptr) {
        auto* local_param {static_cast<UserResourceParamELink*>(getParam())};
        auto* pdt {getSystem()->getParamDefineTable(mResMode)};
        releaseOneEmitterInstance_(local_param, pdt);
        UserResource::freeResourceParam_(elink_param);
        elink_param->solvedAssetParamBuffer.freeBuffer();
        delete param;
    }
}

// WIP: Needs more of SystemELink and possibly OneEmitterMgr
void UserResourceELink::releaseOneEmitterInstance_(UserResourceParamELink* param,
                                                   const ParamDefineTable* pdt)
{
    if (mHasOneEmitterInstance && mResMode != ResMode::Editor) {
        mHasOneEmitterInstance = false;
        u32 name_table_pos {param->pCommonResourceParam->nameTablePos};
        if (name_table_pos != 0) {
            auto* user_header {param->userBinParam.pResUserHeader};
            for (u32 i {0}; i < user_header->numCallTable; ++i) {
                auto& asset_ctb_item {param->userBinParam.pResAssetCallTable[i]};
                if ((asset_ctb_item.flag & 1) == 0) {
                    auto* res_param {
                        mAccessor.getResParamFromAssetParamPos(asset_ctb_item.paramStartPos, 1)};
                    const char* runtime_asset_name {};
                    if (res_param != nullptr)
                        runtime_asset_name = solveOffset<const char>(res_param->getValue());
                    else
                        runtime_asset_name = pdt->getAssetParamDefaultValueString(1);

                    if (runtime_asset_name != nullptr &&
                        getAccessor().isUseOneEmitter(asset_ctb_item)) {
                        // OneEmitterMgr* one_emitter_mgr {getSystem()->getOneEmitterMgr()};
                        // one_emitter_mgr->releaseOneEmitterInstance(runtime_asset_name);
                    }
                }
            }
        }
    }
}

void UserResourceELink::onSetupResourceParam_(UserResourceParam* param, const ParamDefineTable* pdt,
                                              sead::Heap* heap)
{
    auto* elink_param {static_cast<UserResourceParamELink*>(param)};
    u32 num_asset {elink_param->userBinParam.pResUserHeader->numAsset};
    if (num_asset > 0)
        elink_param->solvedAssetParamBuffer.allocBufferAssert(num_asset, heap);

    auto* leader_instance {static_cast<UserInstanceELink*>(mUser->getLeaderInstance())};
    solveAssetParam_(elink_param, pdt, leader_instance->getPtclResourceAccessor());
    solveNeedObserveFlag_(param);
}

const ResourceAccessorELink& UserResourceELink::getAccessor() const
{
    return mAccessor;
}

ResourceAccessorELink* UserResourceELink::getAccessorPtr()
{
    return &mAccessor;
}

SystemELink* UserResourceELink::getSystem() const
{
    return SystemELink::instance();
}
}  // namespace xlink2