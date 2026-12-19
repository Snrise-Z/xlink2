#include "xlink2/xlink2RandomContainer.h"
#include "xlink2/xlink2Event.h"
#include "xlink2/xlink2ResourceUtil.h"
#include "xlink2/xlink2System.h"
#include "xlink2/xlink2UserResource.h"

namespace xlink2 {
RandomContainer::~RandomContainer() = default;

// WIP
bool RandomContainer::calc()
{
    auto* child {mpChild};
    bool result {child->calc()};
    if (result != CalcResult::Failure) {
        child->destroy();
        mpChild = nullptr;
        return assetFinished();
    }
    return CalcResult(!result);
}

bool RandomContainer::start()
{
    UserInstance* user_instance {mpEvent->getUserInstance()};
    ResContainerParam* param {ResourceUtil::getResContainerParam(*mpAssetCallTable)};
    s32 child_start_idx {param->childrenStartIndex};
    s32 child_end_idx {param->childrenEndIndex};

    f32 total_weight {0};
    UserResource* user_resource {user_instance->getUserResource()};

    bool condition {child_start_idx <= child_end_idx};
    for (s32 i {child_start_idx}; condition; ++i) {
        ResAssetCallTable* asset_ctb_item {user_resource->getAssetCallTableItem(i)};
        if (asset_ctb_item->conditionPos != 0) {
            auto* condition_param {solveOffset<ResRandomCondition>(asset_ctb_item->conditionPos)};
            total_weight += condition_param->weight;
        }
        condition = i < child_end_idx;
    }

    if (total_weight > 0) {
        f32 weight {0};
        auto* system {mpEvent->getUserInstance()->getUser()->getSystem()};
        f32 random_f32 {(system->getRandom()->getF32() * total_weight) + 0.0f};

        bool condition {child_end_idx >= child_start_idx};
        for (s32 j {child_start_idx}; condition; ++j) {
            ResAssetCallTable* asset_ctb_item {user_resource->getAssetCallTableItem(j)};
            if (asset_ctb_item->conditionPos != 0) {
                auto* condition_param {
                    solveOffset<ResRandomCondition>(asset_ctb_item->conditionPos)};
                weight += condition_param->weight;

                if (random_f32 < weight)
                    return createChildContainer(*asset_ctb_item, user_instance, nullptr) != nullptr;
            }
            condition = j < child_end_idx;
        }
    }

    return false;
}

RandomContainer2::~RandomContainer2() = default;

// NON_MATCHING: the single-child case is written out explicitly and the optimizer assigns the
// random-history and user-resource temporaries to opposite registers, so only block layout and
// register allocation differ.
bool RandomContainer2::start()
{
    UserInstance* user_instance {mpEvent->getUserInstance()};

    if (sRandomContainerCallbackFunc != nullptr) {
        ResAssetCallTable* callback_result {
            sRandomContainerCallbackFunc(user_instance, mpAssetCallTable)};
        if (callback_result != nullptr)
            return createChildContainer_(*callback_result, nullptr) != nullptr;
    }

    ResContainerParam* param {ResourceUtil::getResContainerParam(*mpAssetCallTable)};
    s32 child_start_idx {param->childrenStartIndex};
    s32 child_end_idx {param->childrenEndIndex};
    u32 random_history {user_instance->searchRandomHistory(mpAssetCallTable->keyNamePos)};
    UserResource* user_resource {user_instance->getUserResource()};

    f32 total_weight {0};
    if (child_start_idx == child_end_idx) {
        ResAssetCallTable* asset_ctb_item {user_resource->getAssetCallTableItem(child_start_idx)};
        if (asset_ctb_item->conditionPos != 0) {
            auto* condition_param {solveOffset<ResRandomCondition>(asset_ctb_item->conditionPos)};
            total_weight += condition_param->weight;
        }
    }
    else {
        for (s32 i {child_start_idx}; i <= child_end_idx; ++i) {
            ResAssetCallTable* asset_ctb_item {user_resource->getAssetCallTableItem(i)};
            if (asset_ctb_item->conditionPos != 0 && asset_ctb_item->keyNamePos != random_history) {
                auto* condition_param {
                    solveOffset<ResRandomCondition>(asset_ctb_item->conditionPos)};
                total_weight += condition_param->weight;
            }
        }
    }

    if (total_weight > 0) {
        f32 weight {0};
        auto* system {user_instance->getUser()->getSystem()};
        f32 random_f32 {(system->getRandom()->getF32() * total_weight) + 0.0f};

        if (child_start_idx == child_end_idx) {
            ResAssetCallTable* asset_ctb_item {
                user_resource->getAssetCallTableItem(child_start_idx)};
            if (asset_ctb_item->conditionPos != 0) {
                auto* condition_param {
                    solveOffset<ResRandomCondition>(asset_ctb_item->conditionPos)};
                weight += condition_param->weight;

                if (random_f32 < weight) {
                    if (createChildContainer(*asset_ctb_item, user_instance, nullptr) != nullptr) {
                        user_instance->setRandomHistory(mpAssetCallTable->keyNamePos,
                                                        asset_ctb_item->keyNamePos);
                        return true;
                    }
                    return false;
                }
            }
        }
        else {
            for (s32 i {child_start_idx}; i <= child_end_idx; ++i) {
                ResAssetCallTable* asset_ctb_item {user_resource->getAssetCallTableItem(i)};
                if (asset_ctb_item->conditionPos != 0 &&
                    asset_ctb_item->keyNamePos != random_history) {
                    auto* condition_param {
                        solveOffset<ResRandomCondition>(asset_ctb_item->conditionPos)};
                    weight += condition_param->weight;

                    if (random_f32 < weight) {
                        if (createChildContainer(*asset_ctb_item, user_instance, nullptr) !=
                            nullptr) {
                            user_instance->setRandomHistory(mpAssetCallTable->keyNamePos,
                                                            asset_ctb_item->keyNamePos);
                            return true;
                        }
                        return false;
                    }
                }
            }
        }
    }

    return false;
}
}  // namespace xlink2