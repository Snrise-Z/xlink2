#include "xlink2/xlink2SwitchContainer.h"
#include "xlink2/xlink2Event.h"
#include "xlink2/xlink2PropertyDefinition.h"
#include "xlink2/xlink2ResourceAccessor.h"
#include "xlink2/xlink2ResourceUtil.h"
#include "xlink2/xlink2System.h"
#include "xlink2/xlink2UserResource.h"

namespace xlink2 {
SwitchContainer::~SwitchContainer() = default;

// NON_MATCHING: the property-value buffer is selected with a conditional move inside the loop and
// the property type is reloaded later than in the original, so only block layout and register
// allocation differ.
const ResAssetCallTable* SwitchContainer::getConditionMatchChildCallTable_()
{
    UserInstance* user_instance {mpEvent->getUserInstance()};
    ResSwitchContainerParam* param {static_cast<ResSwitchContainerParam*>(
        ResourceUtil::getResContainerParam(*mpAssetCallTable))};

    s32 local_property_name_idx {param->localPropertyNameIdx};
    s32 prop_idx {};
    const PropertyDefinition* prop_define {};
    System* system {};

    if (param->isGlobal) {
        if (local_property_name_idx < 0)
            return nullptr;

        prop_idx = local_property_name_idx;
        system = user_instance->getUser()->getSystem();
        prop_define = system->getPropertyDefinition(prop_idx);
        if (prop_define == nullptr)
            return nullptr;
    }
    else {
        if (local_property_name_idx < 0)
            return nullptr;

        UserResource* user_resource {user_instance->getUserResource()};
        prop_idx = user_resource->getParam()->localPropertyIdxBuffer[local_property_name_idx];
        if (prop_idx < 0)
            return nullptr;

        prop_define = user_instance->getUser()->getPropertyDefinition(prop_idx);
        if (prop_define == nullptr)
            return nullptr;
    }

    s32 start_idx {param->childrenStartIndex};
    s32 end_idx {param->childrenEndIndex};
    if (start_idx > end_idx)
        return nullptr;

    UserResource* user_resource {user_instance->getUserResource()};

    for (s32 i {start_idx}; i <= end_idx; ++i) {
        const ResAssetCallTable* child {user_resource->getAssetCallTableItem(i)};
        if (child->conditionPos == 0)
            return child;

        const ResSwitchCondition* condition {solveOffset<ResSwitchCondition>(child->conditionPos)};

        bool is_match {};
        switch (prop_define->getType()) {
        case PropertyType::Enum: {
            s32 target {};
            if (param->isGlobal)
                target = condition->localPropertyEnumNameIdx;
            else
                target = user_resource->getParam()->callTableParamBuffer[i].assetId;

            s32 prop_value {param->isGlobal ? system->getPropertyValue(prop_idx).valueInt :
                                              user_instance->getPropertyValue(prop_idx).valueInt};
            switch (condition->compareType) {
            case CompareType::Equal:
                is_match = prop_value == target;
                break;
            case CompareType::GreaterThan:
                is_match = prop_value > target;
                break;
            case CompareType::GreaterThanOrEqual:
                is_match = prop_value >= target;
                break;
            case CompareType::LessThan:
                is_match = prop_value < target;
                break;
            case CompareType::LessThanOrEqual:
                is_match = prop_value <= target;
                break;
            case CompareType::NotEqual:
                is_match = prop_value != target;
                break;
            default:
                break;
            }
            break;
        }
        case PropertyType::S32: {
            s32 prop_value {param->isGlobal ? system->getPropertyValue(prop_idx).valueInt :
                                              user_instance->getPropertyValue(prop_idx).valueInt};
            switch (condition->compareType) {
            case CompareType::Equal:
                is_match = prop_value == condition->value;
                break;
            case CompareType::GreaterThan:
                is_match = prop_value > condition->value;
                break;
            case CompareType::GreaterThanOrEqual:
                is_match = prop_value >= condition->value;
                break;
            case CompareType::LessThan:
                is_match = prop_value < condition->value;
                break;
            case CompareType::LessThanOrEqual:
                is_match = prop_value <= condition->value;
                break;
            case CompareType::NotEqual:
                is_match = prop_value != condition->value;
                break;
            default:
                break;
            }
            break;
        }
        case PropertyType::F32: {
            f32 prop_value {param->isGlobal ? system->getPropertyValue(prop_idx).valueFloat :
                                              user_instance->getPropertyValue(prop_idx).valueFloat};
            f32 target {sead::BitUtil::bitCast<f32>(condition->value)};
            switch (condition->compareType) {
            case CompareType::Equal:
                is_match = prop_value == target;
                break;
            case CompareType::GreaterThan:
                is_match = prop_value > target;
                break;
            case CompareType::GreaterThanOrEqual:
                is_match = prop_value >= target;
                break;
            case CompareType::LessThan:
                is_match = prop_value < target;
                break;
            case CompareType::LessThanOrEqual:
                is_match = prop_value <= target;
                break;
            case CompareType::NotEqual:
                is_match = prop_value != target;
                break;
            default:
                break;
            }
            break;
        }
        default:
            break;
        }

        if (is_match)
            return child;
    }

    return nullptr;
}

// NON-MATCHING
bool SwitchContainer::calc()
{
    bool check1 {false};
    if (mpEvent->getBitFlag().isOffBit(4)) {
        auto& accessor {mpEvent->getUserInstance()->getUser()->getUserResource()->getAccessor()};
        bool need_observe {accessor.isNeedObserve(*mpAssetCallTable)};
        bool bit_3_on {mpEvent->getBitFlag().isOnBit(3)};
        check1 = need_observe && !bit_3_on;

        // if goes here, not sure on the order of checks, so it's left out for now
        {
            auto* asset_ctb {getConditionMatchChildCallTable_()};
            if (mpChild != nullptr) {
                if (mpChild->getAssetCallTable() != asset_ctb) {
                    mpChild->fadeBySystem();
                    mpChild->destroy();
                    mpChild = nullptr;
                    
                    if (asset_ctb != nullptr)
                        createChildContainer_(*asset_ctb, nullptr);
                }
            }
            else if (asset_ctb != nullptr) {
                createChildContainer_(*asset_ctb, nullptr);
            }
        }

    }

    bool check2 {true};
    if (mpChild != nullptr) {
        if (mpChild->calc()) {
            mpChild->destroy();
            mpChild = nullptr;
            check2 = assetFinished();
        }
        else {
            check2 = false;
        }
    }

    return !check1 && check2;
}

bool SwitchContainer::start_(const ResAssetCallTable* asset_ctb)
{
    if (asset_ctb == nullptr) {
        UserInstance* user_instance {mpEvent->getUserInstance()};
        auto& accessor {user_instance->getUserResource()->getAccessor()};
        bool need_observe {accessor.isNeedObserve(*mpAssetCallTable)};
        u32 bit_flag {mpEvent->getBitFlag().getDirect()};
        if (!need_observe || bit_flag & 8) {
            const char* key_name {solveOffset<const char>(mpAssetCallTable->keyNamePos)};
            user_instance->printLogEmitFailed(*mpEvent, "switch container[%s] doesn't select child", key_name);
            return false;
        }
        
        return true;
    }

    return createChildContainer_(*asset_ctb, nullptr) != nullptr;
}

bool SwitchContainer::start()
{
    return start_(getConditionMatchChildCallTable_());
}

void SwitchContainer::printChildSelect_([[maybe_unused]] const ResAssetCallTable* asset_ctb) const
{
#ifdef SEAD_DEBUG
#endif 
}
} // namespace xlink2