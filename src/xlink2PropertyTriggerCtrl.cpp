#include <xlink2/xlink2PropertyTriggerCtrl.h>

#include <prim/seadBitUtil.h>

#include <xlink2/xlink2EnumPropertyDefinition.h>
#include <xlink2/xlink2Event.h>
#include <xlink2/xlink2ModelTriggerConnection.h>
#include <xlink2/xlink2PropertyDefinition.h>
#include <xlink2/xlink2ResourceAccessor.h>
#include <xlink2/xlink2System.h>
#include <xlink2/xlink2User.h>
#include <xlink2/xlink2UserResource.h>
#include <xlink2/xlink2Util.h>

namespace xlink2 {
// NON-MATCHING
PropertyTriggerCtrl::PropertyTriggerCtrl(UserInstance* user_instance,
                                         sead::Buffer<ModelTriggerConnection>* mtc_buffer,
                                         s32 property_index, bool is_global_property,
                                         const ResProperty* res_property, ResMode mode)
    : TriggerCtrl(user_instance, mtc_buffer), mResProperty {res_property},
      mPropertyIndex {property_index}, mIsGlobalProperty {is_global_property}
{
    const PropertyDefinition* prop_define {};
    if (is_global_property) {
        prop_define = user_instance->getUser()->getSystem()->getPropertyDefinition(mPropertyIndex);
        is_global_property = mIsGlobalProperty;
        user_instance = mUserInstance;
    }
    else
        prop_define = user_instance->getUser()->getPropertyDefinition(property_index);

    if (is_global_property)
        mPropertyValue = user_instance->getUser()->getSystem()->getPropertyValue(mPropertyIndex);
    else
        mPropertyValue = user_instance->getPropertyValue(property_index);

    if (!mResProperty->isGlobal && prop_define->getType() == PropertyType::Enum) {
        auto* enum_prop_define {static_cast<const EnumPropertyDefinition*>(prop_define)};
        s32 trigger_start_idx {mResProperty->triggerStartIdx};
        s32 trigger_end_idx {mResProperty->triggerEndIdx};
        auto* resource_param {mUserInstance->getUserResource()->getParam(mode)};

        for (s32 i {trigger_start_idx - 1}; i < trigger_end_idx; ++i) {
            auto* condition_param {solveOffset<ResSwitchCondition>(
                resource_param->userBinParam.pResPropertyTriggerTable[i].condition)};
            const char* enum_name {solveOffset<const char>(
                resource_param->pCommonResourceParam
                    ->localPropertyEnumNameRefTable[condition_param->localPropertyEnumNameIdx])};
            getModelTriggerConnection_(i)->entryValue =
                enum_prop_define->searchEntryValueByKey(enum_name);
        }
    }
}

// NON-MATCHING
PropertyTriggerCtrl::~PropertyTriggerCtrl() = default;

void PropertyTriggerCtrl::reset()
{
    mPropertyValue.valueInt = 0;
    mIsDirty = true;
    TriggerCtrl::resetIsOnceCheck_();
}

// NON_MATCHING: the optimizer shares the identical integer comparison tails of the Enum and S32
// branches and keeps the watched property value live instead of reloading it from the resource, so
// only block layout and register allocation differ.
void PropertyTriggerCtrl::calc()
{
    PropertyValueType property_value;
    const PropertyDefinition* property_definition;
    if (mIsGlobalProperty) {
        property_value = mUserInstance->getUser()->getSystem()->getPropertyValue(mPropertyIndex);
        property_definition =
            mUserInstance->getUser()->getSystem()->getPropertyDefinition(mPropertyIndex);
    }
    else {
        property_value = mUserInstance->getPropertyValue(mPropertyIndex);
        property_definition = mUserInstance->getUser()->getPropertyDefinition(mPropertyIndex);
    }

    UserResource* user_resource {mUserInstance->getUser()->getUserResource()};
    ResPropertyTrigger* trigger_table {
        user_resource->getParam()->userBinParam.pResPropertyTriggerTable};
    PropertyType property_type {property_definition->getType()};

    for (s32 i {mResProperty->triggerStartIdx}; i < mResProperty->triggerEndIdx; ++i) {
        const ResAssetCallTable* asset_ctb {
            solveOffset<ResAssetCallTable>(trigger_table[i].assetCtbPos)};
        bool need_observe {user_resource->getAccessor().isNeedObserve(*asset_ctb)};

        if (property_value.valueInt == mPropertyValue.valueInt && !need_observe && !mIsDirty)
            continue;

        ModelTriggerConnection& connection {(*mConnectionBuffer)[i]};

        bool is_match {false};
        if (trigger_table[i].condition != 0) {
            switch (property_type) {
            case PropertyType::Enum: {
                const ResSwitchCondition* condition {
                    solveOffset<ResSwitchCondition>(trigger_table[i].condition)};
                s32 target {mResProperty->isGlobal ? condition->localPropertyEnumNameIdx :
                                                     connection.entryValue};
                switch (condition->compareType) {
                case CompareType::Equal:
                    is_match = property_value.valueInt == target;
                    break;
                case CompareType::GreaterThan:
                    is_match = property_value.valueInt > target;
                    break;
                case CompareType::GreaterThanOrEqual:
                    is_match = property_value.valueInt >= target;
                    break;
                case CompareType::LessThan:
                    is_match = property_value.valueInt < target;
                    break;
                case CompareType::LessThanOrEqual:
                    is_match = property_value.valueInt <= target;
                    break;
                case CompareType::NotEqual:
                    is_match = property_value.valueInt != target;
                    break;
                default:
                    break;
                }
                break;
            }
            case PropertyType::S32: {
                const ResSwitchCondition* condition {
                    solveOffset<ResSwitchCondition>(trigger_table[i].condition)};
                switch (condition->compareType) {
                case CompareType::Equal:
                    is_match = property_value.valueInt == condition->value;
                    break;
                case CompareType::GreaterThan:
                    is_match = property_value.valueInt > condition->value;
                    break;
                case CompareType::GreaterThanOrEqual:
                    is_match = property_value.valueInt >= condition->value;
                    break;
                case CompareType::LessThan:
                    is_match = property_value.valueInt < condition->value;
                    break;
                case CompareType::LessThanOrEqual:
                    is_match = property_value.valueInt <= condition->value;
                    break;
                case CompareType::NotEqual:
                    is_match = property_value.valueInt != condition->value;
                    break;
                default:
                    break;
                }
                break;
            }
            case PropertyType::F32: {
                const ResSwitchCondition* condition {
                    solveOffset<ResSwitchCondition>(trigger_table[i].condition)};
                f32 target {sead::BitUtil::bitCast<f32>(condition->value)};
                switch (condition->compareType) {
                case CompareType::Equal:
                    is_match = property_value.valueFloat == target;
                    break;
                case CompareType::GreaterThan:
                    is_match = property_value.valueFloat > target;
                    break;
                case CompareType::GreaterThanOrEqual:
                    is_match = property_value.valueFloat >= target;
                    break;
                case CompareType::LessThan:
                    is_match = property_value.valueFloat < target;
                    break;
                case CompareType::LessThanOrEqual:
                    is_match = property_value.valueFloat <= target;
                    break;
                case CompareType::NotEqual:
                    is_match = property_value.valueFloat != target;
                    break;
                default:
                    break;
                }
                break;
            }
            default:
                break;
            }
        }

        if (is_match) {
            if (need_observe) {
                Event* event {connection.handle.getEvent()};
                if (event != nullptr && event->getCreateId() == connection.handle.getCreateId())
                    continue;
            }
            else if (connection.isActive)
                continue;

            emitByTriggerImpl_(TriggerType::Property, i, trigger_table[i].overwriteParamPos,
                               asset_ctb);
            connection.isActive = true;
        }
        else if (connection.isActive) {
            fadeByTrigger_(i);
            connection.isActive = false;
        }
    }

    mPropertyValue = property_value;
    mIsDirty = false;
}
}  // namespace xlink2