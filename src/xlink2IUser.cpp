#include "xlink2/xlink2IUser.h"

#include <cstring>

namespace xlink2 {
const char* IUser::getActionSlotName([[maybe_unused]] s32 action_slot_idx) const
{
    return nullptr;
}

void* IUser::getDebugDrawCamera() const
{
    return nullptr;
}

void* IUser::getDebugDrawProjection() const
{
    return nullptr;
}

char* IUser::getDebugUserName() const
{
    return nullptr;
}

const char* IUser::getUserInformation() const
{
    return nullptr;
}

// NON_MATCHING: the transposed copy is emitted as scalar loads/stores instead of the original's
// vectorised transpose sequence; the copied values are identical.
bool IUser::getBoneWorldMtx(const char* name, sead::Matrix34f* mtx) const
{
    if (mtx == nullptr || getBoneWorldMtxPtr(name) == nullptr)
        return false;

    sead::Matrix44f tmp;
    tmp.setTranspose(*reinterpret_cast<const sead::Matrix44f*>(getBoneWorldMtxPtr(name)));
    memcpy(mtx, tmp.m, sizeof(sead::Matrix34f));
    return true;
}

void IUser::getReservedAssetName([[maybe_unused]] ToolConnectionContext* ctx) const {}

u32 IUser::getNumAction([[maybe_unused]] s32) const
{
    return 0;
}

char* IUser::getActionName([[maybe_unused]] s32, [[maybe_unused]] s32) const
{
    return nullptr;
}

sead::Matrix34f IUser::getAutoInputMtxSource() const
{
    return sead::Matrix34f::ident;
}

sead::Matrix34f IUser::getMtxCorrectingDrawBone() const
{
    return sead::Matrix34f::ident;
}
}  // namespace xlink2