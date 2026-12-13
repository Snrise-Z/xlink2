#include "xlink2/xlink2HandleELink.h"

#include <math/seadMathCalcCommon.h>
#include <math/seadVector.h>

#include "xlink2/xlink2EventELink.h"

namespace xlink2 {
// NON_MATCHING: register allocation of the intermediate basis vectors differs (the compiler keeps
// more of them in callee-saved registers); the floating point computation is identical.
HandleELink* HandleELink::setMtxZ(const sead::Vector3f& vec1, const sead::Vector3f& vec2, f32 scale)
{
    EventELink* event {static_cast<EventELink*>(getEvent())};
    if (event == nullptr || event->getCreateId() != getCreateId())
        return this;

    sead::Vector3f up(0.0f, 1.0f, 0.0f);
    if (sead::Mathf::abs(vec1.dot(up)) > 0.999f)
        up.set(1.0f, 0.0f, 0.0f);

    sead::Vector3f x_axis {up.cross(vec1)};
    x_axis.normalize();

    sead::Vector3f y_axis {vec1.cross(x_axis)};
    y_axis.normalize();

    sead::Matrix34f& matrix {event->mDelayEmitParam.matrix34f};
    matrix.setRow(0, sead::Vector4f(x_axis.x, y_axis.x, vec1.x, vec2.x));
    matrix.setRow(1, sead::Vector4f(x_axis.y, y_axis.y, vec1.y, vec2.y));
    matrix.setRow(2, sead::Vector4f(x_axis.z, y_axis.z, vec1.z, vec2.z));

    event->mDelayEmitParam.scale.set(scale, scale, scale);
    event->mDelayEmitParam.flag1.setBit(3);

    return this;
}

}  // namespace xlink2
