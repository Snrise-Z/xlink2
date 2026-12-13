#include <prim/seadPtrUtil.h>

#include "xlink2/xlink2TriggerCtrlMgr.h"

#include "xlink2/xlink2ActionTriggerCtrl.h"
#include "xlink2/xlink2AlwaysTriggerCtrl.h"
#include "xlink2/xlink2Error.h"
#include "xlink2/xlink2IUser.h"
#include "xlink2/xlink2ModelTriggerConnection.h"
#include "xlink2/xlink2PropertyTriggerCtrl.h"
#include "xlink2/xlink2System.h"
#include "xlink2/xlink2TriggerCtrlParam.h"
#include "xlink2/xlink2UserInstance.h"
#include "xlink2/xlink2UserResource.h"
#include "xlink2/xlink2Util.h"

namespace xlink2 {
TriggerCtrlMgr::TriggerCtrlMgr() = default;

TriggerCtrlMgr::~TriggerCtrlMgr()
{
    destroy();
}

void TriggerCtrlMgr::destroy()
{
    for (auto& param : mParams) {
        if (param != nullptr) {
            freeCtrlParam_(param);
            param = nullptr;
        }
    }
}

void TriggerCtrlMgr::initialize(s32 /*unused*/, s32 /*unused*/, sead::Heap* /*unused*/) {}

void TriggerCtrlMgr::freeCtrlParam_(TriggerCtrlParam* param)
{
    param->actionTriggerConnectionBuffer.freeBuffer();
    param->propertyTriggerConnectionBuffer.freeBuffer();
    param->alwaysTriggerConnectionBuffer.freeBuffer();

    for (s32 i {0}; i < param->actionTriggerCtrlBuffer.size(); ++i) {
        if (param->actionTriggerCtrlBuffer[i] != nullptr) {
            delete param->actionTriggerCtrlBuffer[i];
            param->actionTriggerCtrlBuffer[i] = nullptr;
        }
    }
    param->actionTriggerCtrlBuffer.freeBuffer();

    for (s32 i {0}; i < param->localPropertyTriggerCtrlBuffer.size(); ++i) {
        if (param->localPropertyTriggerCtrlBuffer[i] != nullptr) {
            delete param->localPropertyTriggerCtrlBuffer[i];
            param->localPropertyTriggerCtrlBuffer[i] = nullptr;
        }
    }
    param->localPropertyTriggerCtrlBuffer.freeBuffer();

    for (s32 i {0}; i < param->globalPropertyTriggerCtrlBuffer.size(); ++i) {
        if (param->globalPropertyTriggerCtrlBuffer[i] != nullptr) {
            delete param->globalPropertyTriggerCtrlBuffer[i];
            param->globalPropertyTriggerCtrlBuffer[i] = nullptr;
        }
    }
    param->globalPropertyTriggerCtrlBuffer.freeBuffer();

    if (param->alwaysTriggerCtrl != nullptr) {
        delete param->alwaysTriggerCtrl;
        param->alwaysTriggerCtrl = nullptr;
    }

    param->allTriggerCtrls.freeBuffer();

    delete param;
}

// NON_MATCHING: identical logic; only register allocation and instruction scheduling differ.
void TriggerCtrlMgr::allocAndSetupCtrlParam(ResMode mode, sead::Heap* heap)
{
    s32 mode_idx {static_cast<s32>(mode)};

    if (mParams[mode_idx] != nullptr) {
        freeCtrlParam_(mParams[mode_idx]);
        mParams[mode_idx] = nullptr;
    }

    TriggerCtrlParam* param {new (heap, 8) TriggerCtrlParam};

    User* user {getUserInstance_()->getUser()};
    System* system {user->getSystem()};
    u16 num_local_property {user->getNumLocalProp()};
    s16 num_action_slot {user->getNumActionSlot()};
    UserResourceParam* user_resource_param {user->getUserResource()->getParam(mode)};
    ResUserHeader* res_user_header {user_resource_param->userBinParam.pResUserHeader};

    param->actionTriggerConnectionBuffer.tryAllocBuffer(res_user_header->numResActionTrigger, heap,
                                                        4);
    param->propertyTriggerConnectionBuffer.tryAllocBuffer(res_user_header->numResPropertyTrigger,
                                                          heap, 4);
    param->alwaysTriggerConnectionBuffer.tryAllocBuffer(res_user_header->numResAlwaysTrigger, heap,
                                                        4);

    param->actionTriggerCtrlBuffer.tryAllocBuffer(num_action_slot, heap);
    s32 num_action_ctrl {param->actionTriggerCtrlBuffer.size()};
    for (s32 i {0}; i < num_action_ctrl; ++i)
        param->actionTriggerCtrlBuffer(i) = nullptr;

    for (u32 i {0}; i < res_user_header->numResActionSlot; ++i) {
        ResActionSlot* action_slot {&user_resource_param->userBinParam.pResActionSlotTable[i]};
        const char* action_slot_name {solveOffset<const char>(action_slot->namePos)};
        s32 slot_idx {user->searchActionSlotPos(action_slot_name)};
        if (slot_idx < 0 || slot_idx >= num_action_slot) {
            system->addError(Error::Type::ActionSlotNotFound, user, "slot:%s", action_slot_name);
        }
        else {
            param->actionTriggerCtrlBuffer[slot_idx] = new (heap, 8) ActionTriggerCtrl(
                getUserInstance_(), &param->actionTriggerConnectionBuffer, action_slot);
        }
    }

    param->localPropertyTriggerCtrlBuffer.tryAllocBuffer(num_local_property, heap);
    s32 num_local_property_ctrl {param->localPropertyTriggerCtrlBuffer.size()};
    for (s32 i {0}; i < num_local_property_ctrl; ++i)
        param->localPropertyTriggerCtrlBuffer(i) = nullptr;

    param->globalPropertyTriggerCtrlBuffer.tryAllocBuffer(system->getNumGlobalProperty(), heap);
    s32 num_global_property_ctrl {param->globalPropertyTriggerCtrlBuffer.size()};
    for (s32 i {0}; i < num_global_property_ctrl; ++i)
        param->globalPropertyTriggerCtrlBuffer(i) = nullptr;

    for (u32 i {0}; i < res_user_header->numResProperty; ++i) {
        ResProperty* property {&user_resource_param->userBinParam.pResPropertyTable[i]};
        const char* property_name {solveOffset<const char>(property->watchPropertyNamePos)};
        if (property->isGlobal == 0) {
            u32 property_idx {user->searchPropertyIndex(property_name)};
            if (property_idx >= num_local_property) {
                system->addError(Error::Type::PropertyNotFound, user, "local property[%s]",
                                 property_name);
            }
            else {
                param->localPropertyTriggerCtrlBuffer[property_idx] = new (heap, 8)
                    PropertyTriggerCtrl(getUserInstance_(), &param->propertyTriggerConnectionBuffer,
                                        static_cast<s32>(property_idx), false, property, mode);
            }
        }
        else {
            s32 property_idx {system->searchGlobalPropertyIndex(property_name)};
            if (property_idx < 0 ||
                property_idx >= static_cast<s32>(system->getNumGlobalProperty())) {
                system->addError(Error::Type::PropertyNotFound, user, "global property[%s]",
                                 property_name);
            }
            else {
                param->globalPropertyTriggerCtrlBuffer[property_idx] = new (heap, 8)
                    PropertyTriggerCtrl(getUserInstance_(), &param->propertyTriggerConnectionBuffer,
                                        property_idx, true, property, mode);
            }
        }
    }

    if (res_user_header->numResAlwaysTrigger != 0) {
        param->alwaysTriggerCtrl = new (heap, 8)
            AlwaysTriggerCtrl(getUserInstance_(), &param->alwaysTriggerConnectionBuffer);
    }

    param->allTriggerCtrls.allocBuffer(
        res_user_header->numResActionSlot + res_user_header->numResProperty + 1, heap);

    for (s32 i {0}; i < param->actionTriggerCtrlBuffer.size(); ++i) {
        if (param->actionTriggerCtrlBuffer[i] != nullptr)
            param->allTriggerCtrls.pushBack(param->actionTriggerCtrlBuffer[i]);
    }

    for (s32 i {0}; i < param->localPropertyTriggerCtrlBuffer.size(); ++i) {
        if (param->localPropertyTriggerCtrlBuffer[i] != nullptr)
            param->allTriggerCtrls.pushBack(param->localPropertyTriggerCtrlBuffer[i]);
    }

    for (s32 i {0}; i < param->globalPropertyTriggerCtrlBuffer.size(); ++i) {
        if (param->globalPropertyTriggerCtrlBuffer[i] != nullptr)
            param->allTriggerCtrls.pushBack(param->globalPropertyTriggerCtrlBuffer[i]);
    }

    if (param->alwaysTriggerCtrl != nullptr)
        param->allTriggerCtrls.pushBack(param->alwaysTriggerCtrl);

    mParams[mode_idx] = param;
}

void TriggerCtrlMgr::calc()
{
    if (getParam() != nullptr) {
        for (auto& trigger_ctrl : getParam()->allTriggerCtrls)
            trigger_ctrl.calc();
    }
}

void TriggerCtrlMgr::reset()
{
    TriggerCtrlParam* param {getParam()};
    if (param != nullptr) {
        for (s32 i {0}; i < param->actionTriggerCtrlBuffer.size(); ++i) {
            if (param->actionTriggerCtrlBuffer[i] != nullptr)
                param->actionTriggerCtrlBuffer[i]->reset();
        }

        for (s32 i {0}; i < param->localPropertyTriggerCtrlBuffer.size(); ++i) {
            if (param->localPropertyTriggerCtrlBuffer[i] != nullptr)
                param->localPropertyTriggerCtrlBuffer[i]->reset();
        }

        for (s32 i {0}; i < param->globalPropertyTriggerCtrlBuffer.size(); ++i) {
            if (param->globalPropertyTriggerCtrlBuffer[i] != nullptr)
                param->globalPropertyTriggerCtrlBuffer[i]->reset();
        }
    }

    mActionNeedToCalcFlag = 0;
}

UserInstance* TriggerCtrlMgr::getUserInstance_() const
{
    return static_cast<UserInstance*>(
        sead::PtrUtil::addOffset(this, -offsetof(UserInstance, mTriggerCtrlMgr)));
}

void TriggerCtrlMgr::postChangeResource() {}

void TriggerCtrlMgr::changeAction(const char* name, s32 p2, s32 action_trigger_idx)
{
    s32 action_slot_num {getUserInstance_()->getUser()->getNumActionSlot()};
    if (getUserInstance_()->isDebugLogEnable(((DebugLogFlag)4))) {
        if (action_trigger_idx > -1 && action_trigger_idx < action_slot_num &&
            getUserInstance_()->getUser()->getActionSlotNameTable() == nullptr) {
            getUserInstance_()->getIUser()->getActionSlotName(action_trigger_idx);
        }
        getUserInstance_()->getUser()->getSystem();
    }

    if (action_trigger_idx >= 0 && action_trigger_idx < action_slot_num) {
        TriggerCtrlParam* param {getParam()};
        if (param != nullptr && param->actionTriggerCtrlBuffer.isBufferReady()) {
            auto* action_trigger_ctrl {param->actionTriggerCtrlBuffer[action_trigger_idx]};
            if (action_trigger_ctrl != nullptr) {
                action_trigger_ctrl->changeAction(name, p2);
                updateActionNeedToCalcFlag_(action_trigger_idx);
            }
        }
    }
}

void TriggerCtrlMgr::updateActionNeedToCalcFlag_(s32 action_trigger_idx)
{
    auto* param {getParam()};
    s32 action_idx {param->actionTriggerCtrlBuffer[action_trigger_idx]->getCurrentResActionIdx()};

    if (action_idx >= 0) {
        auto* user_resource_param {getUserInstance_()->getUserResource()->getParam()};
        bool action_need_to_calc {user_resource_param->actionNeedToCalcBuffer[action_idx]};

        if (action_need_to_calc)
            mActionNeedToCalcFlag.setBit(action_trigger_idx);
        else
            mActionNeedToCalcFlag.resetBit(action_trigger_idx);
    }
    else {
        mActionNeedToCalcFlag.resetBit(action_trigger_idx);
    }
}

void TriggerCtrlMgr::changeAction(s32 p1, s32 p2, s32 action_trigger_idx)
{
    if (action_trigger_idx >= 0 &&
        action_trigger_idx < getUserInstance_()->getUser()->getNumActionSlot()) {
        TriggerCtrlParam* param {getParam()};
        if (param != nullptr && param->actionTriggerCtrlBuffer.isBufferReady()) {
            auto* action_trigger_ctrl {param->actionTriggerCtrlBuffer[action_trigger_idx]};
            if (action_trigger_ctrl != nullptr) {
                action_trigger_ctrl->changeAction(p1, p2);
                updateActionNeedToCalcFlag_(action_trigger_idx);
            }
        }
    }
}

void TriggerCtrlMgr::setActionFrame(s32 frame, s32 action_trigger_idx)
{
    const UserInstance* user_instance {getUserInstance_()};

    if (action_trigger_idx >= 0 &&
        user_instance->getUser()->getNumActionSlot() > action_trigger_idx) {
        TriggerCtrlParam* param {getParam()};
        if (param != nullptr && param->actionTriggerCtrlBuffer.isBufferReady()) {
            ActionTriggerCtrl* action_trigger_ctrl {
                param->actionTriggerCtrlBuffer[action_trigger_idx]};
            if (action_trigger_ctrl != nullptr)
                action_trigger_ctrl->setActionFrame(frame);
        }
    }
}

void TriggerCtrlMgr::stopAction(s32 action_trigger_idx)
{
    if (action_trigger_idx > -1 &&
        action_trigger_idx < getUserInstance_()->getUser()->getNumActionSlot()) {
        TriggerCtrlParam* param {getParam()};
        if (param != nullptr && param->actionTriggerCtrlBuffer.isBufferReady()) {
            auto* action_trigger_ctrl {param->actionTriggerCtrlBuffer[action_trigger_idx]};
            if (action_trigger_ctrl != nullptr) {
                action_trigger_ctrl->stopAction();
                updateActionNeedToCalcFlag_(action_trigger_idx);
            }
        }
    }
}

// NON-MATCHING
bool TriggerCtrlMgr::isCurrentActionNeedToObserve(s32 action_trigger_idx) const
{
    bool need_to_observe {false};
    if (action_trigger_idx > -1 &&
        action_trigger_idx < getUserInstance_()->getUser()->getNumActionSlot()) {
        auto* param {getParam()};
        if (param != nullptr && param->actionTriggerCtrlBuffer.isBufferReady()) {
            auto* action_trigger_ctrl {param->actionTriggerCtrlBuffer[action_trigger_idx]};
            if (action_trigger_ctrl != nullptr)
                need_to_observe = action_trigger_ctrl->isActive();
        }
    }

    return need_to_observe;
}

s32 TriggerCtrlMgr::getCurrentResActionIdx(s32 action_trigger_idx) const
{
    if (action_trigger_idx >= 0 &&
        getUserInstance_()->getUser()->getNumActionSlot() > action_trigger_idx) {
        TriggerCtrlParam* param {getParam()};
        if (param != nullptr && param->actionTriggerCtrlBuffer.isBufferReady()) {
            ActionTriggerCtrl* action_trigger_ctrl {
                param->actionTriggerCtrlBuffer[action_trigger_idx]};
            if (action_trigger_ctrl != nullptr)
                return action_trigger_ctrl->getCurrentResActionIdx();
        }
    }
    return -1;
}

// NON-MATCHING: instruction missing
void TriggerCtrlMgr::notifyActive()
{
    if (getParam() != nullptr) {
        s16 action_slot_num {getUserInstance_()->getUser()->getNumActionSlot()};
        for (s32 i {0}; i < action_slot_num; ++i) {
            ActionTriggerCtrl* action_trigger_ctrl {getParam()->actionTriggerCtrlBuffer[i]};
            if (action_trigger_ctrl != nullptr)
                action_trigger_ctrl->notifyActive();
        }

        if (getParam()->alwaysTriggerCtrl != nullptr)
            getParam()->alwaysTriggerCtrl->notifyActive();
    }
}

void TriggerCtrlMgr::updateGlobalPropertyTriggerCtrl()
{
    TriggerCtrlParam* param {getParam()};
    if (param != nullptr) {
        s32 num_global_property {param->globalPropertyTriggerCtrlBuffer.size()};
        for (s32 i {0}; i < num_global_property; ++i) {
            PropertyTriggerCtrl* property_trigger_ctrl {
                getParam()->globalPropertyTriggerCtrlBuffer[i]};
            if (property_trigger_ctrl != nullptr)
                property_trigger_ctrl->calc();
        }
    }
}

s32 TriggerCtrlMgr::getCurrentActionFrame([[maybe_unused]] s32 action_idx) const
{
    return -1;
}

const char* TriggerCtrlMgr::getCurrentActionName([[maybe_unused]] s32 action_idx) const
{
    return nullptr;
}

void TriggerCtrlMgr::resetAllModelTriggerConnection()
{
    if (getParam() != nullptr) {
        for (s32 i {0}; i < getParam()->actionTriggerConnectionBuffer.size(); ++i)
            getParam()->actionTriggerConnectionBuffer[i].isActive = false;

        for (s32 i {0}; i < getParam()->propertyTriggerConnectionBuffer.size(); ++i)
            getParam()->propertyTriggerConnectionBuffer[i].isActive = false;

        for (s32 i {0}; i < getParam()->alwaysTriggerConnectionBuffer.size(); ++i)
            getParam()->alwaysTriggerConnectionBuffer[i].isActive = false;
    }
}

}  // namespace xlink2