#include "xlink2/xlink2ContainerCreator.h"

#include "xlink2/xlink2BlendContainer.h"
#include "xlink2/xlink2Error.h"
#include "xlink2/xlink2Event.h"
#include "xlink2/xlink2MonoContainer.h"
#include "xlink2/xlink2RandomContainer.h"
#include "xlink2/xlink2ResourceUtil.h"
#include "xlink2/xlink2SequenceContainer.h"
#include "xlink2/xlink2SwitchContainer.h"
#include "xlink2/xlink2System.h"
#include "xlink2/xlink2User.h"
#include "xlink2/xlink2UserInstance.h"

namespace xlink2 {
// NON_MATCHING: the compiler hoists the load of the independent sContainerSizeMax constant above
// the container heap's vtable load; the emitted code is otherwise identical.
ContainerBase* ContainerCreator::CreateContainer(Event* event, const ResAssetCallTable& asset_ctb)
{
    ResContainerParam* container_param {ResourceUtil::getResContainerParam(asset_ctb)};
    ContainerType container_type {container_param != nullptr ?
                                      static_cast<ContainerType>(container_param->type) :
                                      ContainerType_Asset};

    sead::Heap* heap {event->getUserInstance()->getUser()->getSystem()->getContainerHeap()};

    ContainerBase* container {static_cast<ContainerBase*>(heap->alloc(sContainerSizeMax, 8))};
    if (container != nullptr) {
        switch (container_type) {
        case ContainerType_Switch:
            container = new (container) SwitchContainer;
            break;
        case ContainerType_Random:
            container = new (container) RandomContainer;
            break;
        case ContainerType_Random2:
            container = new (container) RandomContainer2;
            break;
        case ContainerType_Blend:
            container = new (container) BlendContainer;
            break;
        case ContainerType_Sequence:
            container = new (container) SequenceContainer;
            break;
        case ContainerType_Asset:
            container = new (container) MonoContainer;
            break;
        default:
            container = nullptr;
            break;
        }
    }
    UserInstance* user_instance {event->getUserInstance()};
    System* system {user_instance->getUser()->getSystem()};
    if (container != nullptr) {
        system->updateContainerCount(container_type, 1);
        container->initialize(event, asset_ctb);
    }
    else {
        system->addError(Error::Type::OutOfMemory, user_instance->getUser(),
                         "CreateContainer failed.[%s]", solveOffset<char>(asset_ctb.keyNamePos));
        user_instance->printLogEmitFailed(*event, "alloc container[%s] failed",
                                          solveOffset<char>(asset_ctb.keyNamePos));
    }

    return container;
}

}  // namespace xlink2
