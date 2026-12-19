#include <cstring>

#include "xlink2/xlink2EditorBuffer.h"
#include "xlink2/xlink2EnumPropertyDefinition.h"
#include "xlink2/xlink2ResourceAccessor.h"
#include "xlink2/xlink2ResourceBuffer.h"
#include "xlink2/xlink2ResourceParamCreator.h"
#include "xlink2/xlink2ResourceUtil.h"
#include "xlink2/xlink2UserResource.h"
#include "xlink2/xlink2Util.h"

namespace xlink2 {
UserResource::UserResource(User* user) : mUser(user) {}

void UserResource::setup(sead::Heap* heap)
{
    sead::Heap* user_heap;
    System* sys;

    if (mParams[0] == nullptr || !mParams[0]->isSetup) {
        sys = mUser->getSystem();
        user_heap = sys->getUserHeap();
        if (!user_heap || user_heap->getFreeSize() / 1024 < 5) {
            user_heap = heap;
        }
        setupRomResourceParam_(user_heap);
    }

    sys = getSystem();

    if (sys->getEditorBuffer() && sys->isServerConnecting()) {
        EditorResourceParam* editor_res_param {
            sys->getEditorBuffer()->searchEditorResourceParam(mUser->getUserName())};
        if (editor_res_param) {
            sead::Heap* primary_heap {sys->getPrimaryHeap()};
            if (mParams[1])
                freeResourceParam_(mParams[1]);

            UserResourceParam* res_param {allocResourceParam_(primary_heap)};
            mParams[1] = res_param;
            ResUserHeader* user_header {editor_res_param->pResUserHeader};

            System* new_res_system {getSystem()};
            setupResourceParam_(res_param, user_header, editor_res_param,
                                new_res_system->getEditorBuffer()->getParamDefineTable(),
                                primary_heap);

            this->mResMode = ResMode::Editor;
        }
    }
}

void UserResource::setupRomResourceParam_(sead::Heap* heap)
{
    if (mParams[0] == nullptr) {
        UserResourceParam* param {allocResourceParam_(heap)};
        mParams[0] = param;
        System* system {getSystem()};
        ResourceBuffer* resource_buffer {system->getResourceBuffer()};
        ResUserHeader* user_header {resource_buffer->searchResUserHeader(mUser->getUserName())};
        RomResourceParam* rom_resource_param {};
        if (user_header == nullptr) {
            getSystem();

            ResUserHeader* dummy_header {ResourceBuffer::getEmptyUserHeader()};
            dummy_header->isSetup = true;
            user_header = dummy_header;

            RomResourceParam* dummy_param {ResourceBuffer::getEmptyRomResourceParam()};
            dummy_param->isInitialized = true;
            rom_resource_param = dummy_param;
        }
        else {
            rom_resource_param =
                const_cast<RomResourceParam*>(&resource_buffer->getRomResourceParam());
        }
        setupResourceParam_(mParams[0], user_header, rom_resource_param,
                            resource_buffer->getParamDefineTable(), heap);
    }
}

void UserResource::setupEditorResourceParam(EditorResourceParam* param, sead::Heap* heap)
{
    if (mParams[1] != nullptr)
        freeResourceParam_(mParams[1]);

    mParams[1] = allocResourceParam_(heap);

    setupResourceParam_(mParams[1], param->pResUserHeader, param,
                        getSystem()->getEditorBuffer()->getParamDefineTable(), heap);
}

// NON_MATCHING: register allocation only. The original spills the resource param and the user
// header to the stack and reloads them, while this build keeps them in callee-saved registers; the
// instruction sequence, constants and control flow are otherwise identical.
void UserResource::setupResourceParam_(UserResourceParam* param, ResUserHeader* user_header,
                                       const CommonResourceParam* common_param,
                                       const ParamDefineTable* pdt, sead::Heap* heap)
{
    ResourceParamCreator::createUserBinParam(&param->userBinParam, user_header, pdt);
    param->pCommonResourceParam = common_param;

    if (common_param->numLocalPropertyNameRefTable != 0) {
        param->localPropertyIdxBuffer.allocBufferAssert(common_param->numLocalPropertyNameRefTable,
                                                        heap);
        s32 size {param->localPropertyIdxBuffer.size()};
        for (s32 i {0}; i < size; ++i)
            param->localPropertyIdxBuffer(i) = -1;
    }

    if (user_header->numCallTable != 0)
        param->callTableParamBuffer.allocBufferAssert(user_header->numCallTable, heap);

    if (user_header->numResAction != 0)
        param->actionNeedToCalcBuffer.allocBufferAssert(user_header->numResAction, heap);

    param->accessor->setUserHeader(user_header);

    u16 num_local_prop {mUser->getNumLocalProp()};
    for (u32 i {0}; i < num_local_prop; ++i) {
        PropertyDefinition* prop_define {mUser->getPropertyDefinition(i)};
        if (prop_define == nullptr)
            continue;

        s32 idx;
        if (doBinarySearchToNameArray_(&idx, prop_define->getPropertyName()->cstr(),
                                       common_param->localPropertyNameRefTable,
                                       common_param->numLocalPropertyNameRefTable)) {
            param->localPropertyIdxBuffer[idx] = static_cast<s8>(i);
            if (doBinarySearchToNameArray_(&idx, prop_define->getPropertyName()->cstr(),
                                           param->userBinParam.pLocalPropertyNameRefTable,
                                           user_header->numLocalProperty))
                param->bitFlag.setBit(i);
        }
    }

    for (s32 i {0}; i < user_header->numCallTable; ++i) {
        ResSwitchContainerParam* switch_param {
            ResourceUtil::getResSwitchContainerParam(param->userBinParam.pResAssetCallTable[i])};
        if (switch_param == nullptr || switch_param->isGlobal)
            continue;

        s16 local_prop_idx {switch_param->localPropertyNameIdx};
        if (local_prop_idx < 0)
            continue;

        s8 user_prop_idx {param->localPropertyIdxBuffer[local_prop_idx]};
        if (user_prop_idx < 0)
            continue;

        PropertyDefinition* prop_define {mUser->getPropertyDefinition(user_prop_idx)};
        if (prop_define->getType() != PropertyType::Enum)
            continue;

        auto* enum_prop_define {static_cast<EnumPropertyDefinition*>(prop_define)};
        for (s32 j {switch_param->childrenStartIndex}; j <= switch_param->childrenEndIndex; ++j) {
            ResAssetCallTable* child {&param->userBinParam.pResAssetCallTable[j]};
            if (child->conditionPos == 0)
                continue;

            ResSwitchCondition* condition {solveOffset<ResSwitchCondition>(child->conditionPos)};
            const char* enum_name {solveOffset<const char>(
                common_param->localPropertyEnumNameRefTable[condition->localPropertyEnumNameIdx])};
            param->callTableParamBuffer[j].assetId =
                static_cast<s16>(enum_prop_define->searchEntryValueByKey(enum_name));
        }
    }

    for (s32 i {0}; i < user_header->numResAction; ++i) {
        ResAction* action {&param->userBinParam.pResActionTable[i]};
        for (s32 j {action->triggerStartIdx}; j <= action->triggerEndIdx; ++j) {
            if (ResourceUtil::getActionTriggerType(param->userBinParam.pResActionTriggerTable[j]) ==
                TriggerType::Action) {
                param->actionNeedToCalcBuffer[i] = true;
                break;
            }
        }
    }

    onSetupResourceParam_(param, pdt, heap);
    param->isSetup = true;
}

const ResUserHeader* UserResource::getUserHeader() const
{
    auto* param = mParams[int(mResMode)];

    if (param != nullptr && param->isSetup)
        return param->userBinParam.pResUserHeader;
    return nullptr;
}

bool UserResource::searchAssetCallTableByName(Locator* locator, const char* name) const
{
    ResAssetCallTable* asset_ctb {doBinarySearchAsset_(name, TriggerType::Action)};

    locator->setAssetCallTable(asset_ctb);
    return asset_ctb != nullptr;
}

ResAssetCallTable* UserResource::searchAssetCallTableByName(const char* name) const
{
    return doBinarySearchAsset_(name, TriggerType::Action);
}

ResAssetCallTable* UserResource::doBinarySearchAsset_(const char* name,
                                                      [[maybe_unused]] TriggerType type) const
{
    UserResourceParam* param {getParam()};
    if (param != nullptr && param->isSetup) {
        if (param->userBinParam.pResUserHeader->numCallTable == 0)
            return nullptr;

        s32 a {0};
        s32 b = static_cast<s32>(param->userBinParam.pResUserHeader->numCallTable) - 1;
#ifdef MATCHING_HACK_NX_CLANG
        asm("");
#endif

        while (a <= b) {
            const s32 m = (a + b) / 2;
            auto* asset_param {
                &param->userBinParam
                     .pResAssetCallTable[param->userBinParam.pSortedAssetIdTable[m]]};
            if (asset_param == nullptr)
                return nullptr;

            char* key_name {solveOffset<char>(asset_param->keyNamePos)};

            const s32 c {strcmp(name, key_name)};
            if (c == 0)
                return asset_param;

            if (c > 0)
                a = m + 1;
            else
                b = m - 1;
        }
    }

    return nullptr;
}

bool UserResource::searchAssetCallTableByHash(Locator* locator, u32 name_hash) const
{
    UserResourceParam* param {getParam()};
    if (param != nullptr && param->isSetup &&
        param->userBinParam.pResUserHeader->numCallTable != 0) {
        for (u32 i {0}; i < param->userBinParam.pResUserHeader->numCallTable; ++i) {
            if (param->userBinParam.pResAssetCallTable[i].keyNameHash == name_hash) {
                locator->setAssetCallTable(&param->userBinParam.pResAssetCallTable[i]);
                return true;
            }
        }
    }

    return false;
}

ResAssetCallTable* UserResource::getAssetCallTableItem(s32 idx) const
{
    UserResourceParam* param = getParamWithSetupCheck();

    if (param && param->isSetup) {
        if (idx >= 0 && static_cast<s32>(param->userBinParam.pResUserHeader->numCallTable) > idx)
            return &param->userBinParam.pResAssetCallTable[idx];
    }
    return nullptr;
}

ResActionTrigger* UserResource::getActionTriggerTableItem(s32 idx) const
{
    UserResourceParam* param = getParamWithSetupCheck();

    if (param != nullptr && param->isSetup) {
        if (idx >= 0 &&
            static_cast<s32>(param->userBinParam.pResUserHeader->numResActionTrigger) > idx)
            return &param->userBinParam.pResActionTriggerTable[idx];
    }
    return nullptr;
}

ResPropertyTrigger* UserResource::getPropertyTriggerTableItem(s32 idx) const
{
    UserResourceParam* param = getParamWithSetupCheck();

    if (param != nullptr && param->isSetup) {
        if (idx >= 0 &&
            static_cast<s32>(param->userBinParam.pResUserHeader->numResPropertyTrigger) > idx)
            return &param->userBinParam.pResPropertyTriggerTable[idx];
    }
    return nullptr;
}

ResAlwaysTrigger* UserResource::getAlwaysTriggerTableItem(s32 idx) const
{
    UserResourceParam* param = getParamWithSetupCheck();

    if (param != nullptr && param->isSetup) {
        if (idx >= 0 &&
            static_cast<s32>(param->userBinParam.pResUserHeader->numResAlwaysTrigger) > idx)
            return &param->userBinParam.pResAlwaysTriggerTable[idx];
    }
    return nullptr;
}

void UserResource::destroy()
{
    if (mParams[0] != nullptr)
        this->freeResourceParam_(mParams[0]);

    if (mParams[1] != nullptr)
        this->freeResourceParam_(mParams[1]);
}

void UserResource::freeResourceParam_(UserResourceParam* param)
{
    param->localPropertyIdxBuffer.freeBuffer();
    param->callTableParamBuffer.freeBuffer();
    param->actionNeedToCalcBuffer.freeBuffer();
}

bool UserResource::doBinarySearchToNameArray_(s32* value_idx, const char* name, u32* name_refs,
                                              u32 num_item)
{
    s32 a {0};
    s32 b = num_item - 1;

    while (a <= b) {
        const s32 m = (a + b) / 2;
        char* key_name {solveOffset<char>(name_refs[m])};

        const s32 c {strcmp(name, key_name)};
        if (c == 0) {
            *value_idx = m;
            return true;
        }

        if (c > 0)
            a = m + 1;
        else
            b = m - 1;
    }

    return false;
}

void UserResource::solveNeedObserveFlag_(UserResourceParam* param)
{
    ResUserHeader* user_header {param->userBinParam.pResUserHeader};

    if (user_header->numCallTable != 0) {
        ResAssetCallTable* asset_ctb {param->userBinParam.pResAssetCallTable};

        for (u32 i {0}; i < user_header->numCallTable; ++i) {
            s32 parent_index {asset_ctb[i].parentIndex};
            if (parent_index < 0 || asset_ctb[parent_index].flag.isOffBit(0))
                solveNeedObserveFlagImpl_(i, &asset_ctb[i], param, user_header);
        }
    }
}

// NON-MATCHING
bool UserResource::solveNeedObserveFlagImpl_(u32 ctb_idx, ResAssetCallTable* asset_ctb,
                                             UserResourceParam* user_resource_param,
                                             ResUserHeader* user_header)
{
    CallTableParam* ctb_param {&user_resource_param->callTableParamBuffer[ctb_idx]};

    if (asset_ctb->flag.isOnBit(0)) {
        auto* container_param {ResourceUtil::getResContainerParam(*asset_ctb)};
        bool solved_need_observe {false};
        if (container_param != nullptr && container_param->childrenStartIndex >= 0 &&
            container_param->childrenEndIndex >= 0) {
            for (s32 i {container_param->childrenStartIndex};
                 i <= container_param->childrenEndIndex; ++i) {
                solved_need_observe = solveNeedObserveFlagImpl_(
                    i, &user_resource_param->userBinParam.pResAssetCallTable[i],
                    user_resource_param, user_header);
            }
        }

        if (asset_ctb->duration >= 0) {
            ctb_param->bitFlag.resetBit(1);
            return false;
        }

        if (solved_need_observe) {
            ctb_param->bitFlag.setBit(1);
            return true;
        }
    }
    else if (asset_ctb->duration >= 0) {
        if (ctb_param->bitFlag.isOffBit(0)) {
            ctb_param->bitFlag.resetBit(1);
            return false;
        }
    }

    ctb_param->bitFlag.setBit(1);
    return true;
}

ResAssetCallTable* UserResource::searchAssetAllResource(const char* name) const
{
    UserResourceParam* param {getParam()};
    if (param != nullptr && param->isSetup &&
        param->userBinParam.pResUserHeader->numCallTable != 0) {
        for (u64 i {0}; i < param->userBinParam.pResUserHeader->numCallTable; ++i) {
            char* key_name {
                solveOffset<char>(param->userBinParam.pResAssetCallTable[i].keyNamePos)};
            if (strcmp(name, key_name) == 0)
                return &param->userBinParam.pResAssetCallTable[i];
        }
    }

    return nullptr;
}

bool UserResource::hasGlobalPropertyTrigger() const
{
    UserResourceParam* param {getParam()};

    if (param != nullptr && param->isSetup) {
        for (u32 i {0}; i < param->userBinParam.pResUserHeader->numResProperty; ++i) {
            if (param->userBinParam.pResPropertyTable[i].isGlobal)
                return true;
        }
    }

    return false;
}

sead::DateTime* UserResource::getEditorSetupTime() const
{
    return nullptr;
}

void UserResource::checkAndAddErrorMultipleKeyByTrigger(const ResAssetCallTable& /*unused*/,
                                                        TriggerType /*unused*/)
{
}

bool UserResource::searchAssetCallTableByGuid(Locator* locator, s32 guid) const
{
    locator->reset();
    UserResourceParam* param {getParam()};
    if (param != nullptr && param->isSetup) {
        for (u32 i {0}; i < param->userBinParam.pResUserHeader->numCallTable; ++i) {
            if (param->userBinParam.pResAssetCallTable[i].guid == guid) {
                locator->setAssetCallTable(&param->userBinParam.pResAssetCallTable[i]);
                return true;
            }
        }
    }
    return false;
}

void UserResource::onSetupResourceParam_(UserResourceParam* /*unused*/,
                                         const ParamDefineTable* /*unused*/, sead::Heap* /*unused*/)
{
}
}  // namespace xlink2