#include "xlink2/xlink2AssetExecutorSLink.h"

#include <math/seadMatrix.h>
#include <math/seadVector.h>

#include "aal/Emitter.h"
#include "aal/SoundParam.h"
#include "aal/SoundSource.h"
#include "aal/SpatialCalcResult.h"
#include "aal/SpatialSetting.h"
#include "xlink2/xlink2EventSLink.h"
#include "xlink2/xlink2ModelAssetConnection.h"
#include "xlink2/xlink2ResourceAccessor.h"
#include "xlink2/xlink2ResourceAccessorSLink.h"
#include "xlink2/xlink2System.h"
#include "xlink2/xlink2UserResource.h"
#include "xlink2/xlink2UserResourceParamSLink.h"
#include "xlink2/xlink2UserResourceSLink.h"
#include "xlink2/xlink2Util.h"

namespace xlink2 {
AssetExecutorSLink::~AssetExecutorSLink() = default;

void AssetExecutorSLink::updateParam_()
{
    auto* accessor {
        static_cast<UserResourceSLink*>(getUserInstance()->getUserResource())->getAccessorPtr()};
    u32 overwrite_param_pos = reinterpret_cast<u64>(mpTriggerOverwriteParam);
    if (mParamFlag.isOnBit(0)) {
        if (accessor->isParamOverwritten(overwrite_param_pos, 3))
            mVolume = accessor->getOverwriteVolume(overwrite_param_pos, mpUserInstance);
        else
            mVolume = accessor->getVolume(*mpAssetCallTable, mpUserInstance);
    }

    if (mParamFlag.isOnBit(1)) {
        mVolumeTv = accessor->getVolumeTv(*mpAssetCallTable, mpUserInstance);
    }

    if (mParamFlag.isOnBit(2)) {
        if (accessor->isParamOverwritten(overwrite_param_pos, 6))
            mPitch = accessor->getOverwritePitch(overwrite_param_pos, mpUserInstance);
        else
            mPitch = accessor->getPitch(*mpAssetCallTable, mpUserInstance);
    }

    if (mParamFlag.isOnBit(3)) {
        if (accessor->isParamOverwritten(overwrite_param_pos, 7))
            mLpf = accessor->getOverwriteLpf(overwrite_param_pos, mpUserInstance);
        else
            mLpf = accessor->getLpf(*mpAssetCallTable, mpUserInstance);
    }

    if (mParamFlag.isOnBit(5)) {
        if (accessor->isParamOverwritten(overwrite_param_pos, 13))
            mPriority = accessor->getOverwritePriority(overwrite_param_pos, mpUserInstance);
        else
            mPriority = accessor->getPriority(*mpAssetCallTable, mpUserInstance);
    }

    applyParam_(false);
}

bool AssetExecutorSLink::isLoopEvent() const
{
    if (!mpAssetCallTable)
        return false;

    auto* res_accessor = mpUserInstance->getUser()->getUserResource()->getAccessorPtr();
    return res_accessor->isLoopAsset(*mpAssetCallTable);
}

void AssetExecutorSLink::requestReEmit(bool check)
{
    if (check)
        mBitFlag.setBit(0);
    else
        mBitFlag.resetBit(0);
}

bool AssetExecutorSLink::isRequestReEmit() const
{
    return mBitFlag.isOnBit(0);
}

void AssetExecutorSLink::onFinalize_()
{
    mpModelAssetConnection = nullptr;
}

// NON_MATCHING: only codegen differences: the bone matrix provided by an IUser is transposed back
// with scalar loads and stores instead of the original's interleaved vector transpose, the
// parameter index is kept as a separate subtraction instead of being folded into the address, and
// the debug operation parameter is selected with a conditional select instead of a multiply-add.
// The control flow and the values computed are identical.
void AssetExecutorSLink::_updateParamFirst_()
{
    ResourceAccessor2 accessor {mpUserInstance, *mpAssetCallTable, 17,
                                reinterpret_cast<u64>(mpTriggerOverwriteParam)};
    EventSLink* event {getEventSLink()};

    const ResParam* res_param {};
    if (accessor.getResParam_(&res_param, 4, 9))
        mHandle.setFadeInTime(accessor.getValue_(*res_param));

    if (accessor.getAssetResParam_(&res_param, 10)) {
        aal::FadeCurveType fade_curve_type {accessor.getResParamValueInt_(*res_param)};
        mHandle.setFadeCurveType(fade_curve_type);
        mHandle.setReleaseCurveType(fade_curve_type);
    }

    if (accessor.isNeedObserve())
        mHandle.setVirtualizeMode(aal::VirtualizeMode::Auto);

    aal::SoundSource* sound_source {mHandle.getSoundSource()};
    if (sound_source != nullptr) {
        aal::SpatialSetting& spatial_setting {sound_source->getSpatialSetting()};

        if (accessor.isParamValueBitOn(2) ||
            static_cast<UserResourceParamSLink*>(getUserInstance()->getUserResource()->getParam())
                ->userParam.isNoPos) {
            spatial_setting.setPositioned(false);
            mBitFlag.setBit(1);
        }

        if (event->mBitFlag2.isOnBit(11)) {
            const bool no_position {event->mNoPosition};
            spatial_setting.setPositioned(!no_position);
            mBitFlag.changeBit(1, no_position);
        }

        if (accessor.isParamValueBitOn(0))
            mBitFlag.setBit(2);

        if (mBitFlag.isOffBit(1)) {
            if (accessor.getAssetResParam_(&res_param, 16)) {
                const char* attenuator_name {accessor.getResParamValueString_(*res_param)};
                if (attenuator_name[0] != '\0')
                    spatial_setting.setAttenuator(attenuator_name);
            }

            if (accessor.isParamValueBitOn(4))
                spatial_setting.setUnified(true);

            if (accessor.getAssetResParam_(&res_param, 14))
                spatial_setting.setDopplerFactor(accessor.getValue_(*res_param));

            sead::Matrix34f mtx {};
            if (mBoneMtx.rawMtx != nullptr)
                mBoneMtx.copyToMatrix34f(&mtx);
            else
                mpModelAssetConnection->mRootMtx.copyToMatrix34f(&mtx);

            if (event->mBitFlag2.isOnBit(8)) {
                spatial_setting.setActorPositioning(event->mPosition, sead::Vector3f::ones);
                mBitFlag.setBit(3);
            }
            else {
                spatial_setting.setActorMatrix(mtx);
                mVelocityX = mtx.m[0][3];
                mVelocityY = mtx.m[1][3];
                mVelocityZ = mtx.m[2][3];
            }
        }

        // The debug user flag forces the sound to be non-positional.
        if (mBitFlag.isOffBit(1)) {
            const DebugOperationParam& debug_param {
                getUserInstance()->getUser()->getSystem()->getDebugOperationParam()};
            if (debug_param.getDebugUserFlag().isOnBit(20))
                spatial_setting.setPositioned(false);
        }
    }

    if (accessor.getResParam_(&res_param, 0, 3)) {
        mVolume = accessor.getValue_(*res_param);
        if (res_param->getRefType() == ValueReferenceType::Curve)
            mParamFlag.setBit(0);
        mApplyParamFlag.setBit(0);
    }

    if (accessor.getAssetResParam_(&res_param, 4)) {
        mVolumeTv = accessor.getValue_(*res_param);
        if (res_param->getRefType() == ValueReferenceType::Curve)
            mParamFlag.setBit(1);
        mApplyParamFlag.setBit(1);
    }

    if (accessor.getResParam_(&res_param, 1, 6)) {
        mPitch = accessor.getValue_(*res_param);
        if (res_param->getRefType() == ValueReferenceType::Curve)
            mParamFlag.setBit(2);
        mApplyParamFlag.setBit(2);
    }

    if (accessor.getResParam_(&res_param, 2, 7)) {
        mLpf = accessor.getValue_(*res_param);
        if (res_param->getRefType() == ValueReferenceType::Curve)
            mParamFlag.setBit(3);
        mApplyParamFlag.setBit(3);
    }

    if (accessor.getResParam_(&res_param, 6, 13)) {
        mPriority = accessor.getValue_(*res_param);
        if (res_param->getRefType() == ValueReferenceType::Curve)
            mParamFlag.setBit(5);
    }
    else {
        mPriority = 0.5f;
    }

    mApplyParamFlag.setBit(5);

    _applyParam_(event->mBitFlag2);
}

void AssetExecutorSLink::updateParamFirst_()
{
    auto* accessor {
        static_cast<UserResourceSLink*>(getUserInstance()->getUserResource())->getAccessorPtr()};
    u32 overwrite_param_pos = reinterpret_cast<u64>(mpTriggerOverwriteParam);

    mHandle.setFadeInTime(accessor->getFadeInTimeWithOverwrite(
        *mpAssetCallTable, overwrite_param_pos, mpUserInstance));

    mHandle.setFadeCurveType(accessor->getFadeCurveType(*mpAssetCallTable));
    mHandle.setReleaseCurveType(accessor->getFadeCurveType(*mpAssetCallTable));

    mHandle.setVirtualizeMode(accessor->isNeedObserve(*mpAssetCallTable) ?
                                  aal::VirtualizeMode::Auto :
                                  aal::VirtualizeMode::Enable);

    if (mHandle.getSoundSource() != nullptr) {
        const char* attenuator_name {accessor->getDistanceParamSetName(*mpAssetCallTable)};
        if (attenuator_name[0] != '\0')
            mHandle.getSoundSource()->getSpatialSetting().setAttenuator(attenuator_name);

        mHandle.getSoundSource()->getSpatialSetting().setUnified(
            accessor->isUnified(*mpAssetCallTable));
        mHandle.getSoundSource()->getSpatialSetting().setDopplerFactor(
            accessor->getDopplerFactor(*mpAssetCallTable, mpUserInstance));
        if (accessor->isNoPos(*mpAssetCallTable))
            mHandle.getSoundSource()->getSpatialSetting().setPositioned(false);
    }

    if (accessor->isParamOverwritten(overwrite_param_pos, 3)) {
        mVolume = accessor->getOverwriteVolume(overwrite_param_pos, mpUserInstance);
        if (accessor->isOverwriteParamTypeEqual(ValueReferenceType::Curve, *mpTriggerOverwriteParam,
                                                3))
            mParamFlag.setBit(0);
    }
    else {
        mVolume = accessor->getVolume(*mpAssetCallTable, mpUserInstance);
        if (accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 3))
            mParamFlag.setBit(0);
    }

    mVolumeTv = accessor->getVolumeTv(*mpAssetCallTable, mpUserInstance);
    if (accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 4) ||
        accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 5))
        mParamFlag.setBit(1);

    if (accessor->isParamOverwritten(overwrite_param_pos, 6)) {
        mPitch = accessor->getOverwritePitch(overwrite_param_pos, mpUserInstance);
        if (accessor->isOverwriteParamTypeEqual(ValueReferenceType::Curve, *mpTriggerOverwriteParam,
                                                6))
            mParamFlag.setBit(2);
    }
    else {
        mPitch = accessor->getPitch(*mpAssetCallTable, mpUserInstance);
        if (accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 6))
            mParamFlag.setBit(2);
    }

    if (accessor->isParamOverwritten(overwrite_param_pos, 7)) {
        mLpf = accessor->getOverwriteLpf(overwrite_param_pos, mpUserInstance);
        if (accessor->isOverwriteParamTypeEqual(ValueReferenceType::Curve, *mpTriggerOverwriteParam,
                                                7))
            mParamFlag.setBit(3);
    }
    else {
        mLpf = accessor->getLpf(*mpAssetCallTable, mpUserInstance);
        if (accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 7))
            mParamFlag.setBit(3);
    }

    if (accessor->isParamOverwritten(overwrite_param_pos, 13)) {
        mPriority = accessor->getOverwritePriority(overwrite_param_pos, mpUserInstance);
        if (accessor->isOverwriteParamTypeEqual(ValueReferenceType::Curve, *mpTriggerOverwriteParam,
                                                13))
            mParamFlag.setBit(5);
    }
    else {
        mPriority = accessor->getPriority(*mpAssetCallTable, mpUserInstance);
        if (accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 13))
            mParamFlag.setBit(5);
    }

    applyParam_(true);
}

void AssetExecutorSLink::_applyParam_(sead::BitFlag16 param)
{
    aal::SoundParam* sound_param {mHandle.getDefaultParamPtr()};
    if (sound_param == nullptr)
        return;

    aal::SoundSource* sound_source {mHandle.getSoundSource()};
    EventSLink* event {getEventSLink()};

    // The parameters updated by the asset executor and the parameters the event overrides are
    // both applied; the angle and the biquad filter only exist on the event.
    if (mApplyParamFlag.isOnBit(0) || param.isOnBit(0)) {
        f32 volume {mVolume * event->mVolumeScale};
        sound_param->setVolume(volume < 0.0f ? 0.0f : volume);
    }

    if (mApplyParamFlag.isOnBit(1) || param.isOnBit(1)) {
        f32 device_volume {mVolumeTv};
        const f32 scale {event->mVolumeTvScale};
        if (scale >= 0.0f) {
            if (device_volume >= 0.0f)
                device_volume *= scale;
            else
                device_volume = scale;
        }
        sound_param->setDeviceVolume(aal::DeviceType::TV, device_volume);
    }

    if (mApplyParamFlag.isOnBit(2) || param.isOnBit(2))
        sound_param->setPitch(mPitch * event->mPitchScale);

    if (mApplyParamFlag.isOnBit(3) || param.isOnBit(3))
        sound_param->setLpf(mLpf + event->mLpfScale);

    if (mApplyParamFlag.isOnBit(5) || param.isOnBit(5))
        sound_source->setPriority(mPriority * event->mPriorityScale);

    if (param.isOnBit(4))
        sound_param->setAngle(event->mAngle);

    if (param.isOnBit(6))
        sound_param->setBiquadType(event->mBiquadType);

    if (param.isOnBit(7))
        sound_param->setBiquadValue(event->mBiquadValue);

    mApplyParamFlag.makeAllZero();
}

// NON_MATCHING: only codegen differences: the bone matrix is transposed back with scalar loads and
// stores instead of the original's interleaved vector transpose, the translation components are
// kept in general purpose registers instead of being reloaded from the stack, and the velocity
// override test is emitted with the opposite branch direction. The control flow and the values
// computed are identical.
void AssetExecutorSLink::applyParam_(bool param)
{
    auto* accessor {
        static_cast<UserResourceSLink*>(getUserInstance()->getUserResource())->getAccessorPtr()};
    aal::SoundParam* sound_param {mHandle.getDefaultParamPtr()};
    aal::SoundSource* sound_source {mHandle.getSoundSource()};

    if (sound_param == nullptr)
        return;

    EventSLink* event {getEventSLink()};
    const sead::BitFlag16 event_flag {event->mBitFlag2};

    f32 volume {mVolume};
    if (event_flag.isOnBit(0))
        volume *= event->mVolumeScale;
    sound_param->setVolume(volume);

    f32 device_volume {mVolumeTv};
    if (event_flag.isOnBit(1)) {
        const f32 scale {event->mVolumeTvScale};
        if (scale >= 0.0f) {
            if (device_volume >= 0.0f)
                device_volume *= scale;
            else
                device_volume = scale;
        }
    }
    sound_param->setDeviceVolume(aal::DeviceType::TV, device_volume);

    f32 pitch {mPitch};
    if (event_flag.isOnBit(2))
        pitch *= event->mPitchScale;
    sound_param->setPitch(pitch);

    f32 lpf {mLpf};
    if (event_flag.isOnBit(3))
        lpf += event->mLpfScale;
    sound_param->setLpf(lpf);

    f32 priority {mPriority};
    if (event_flag.isOnBit(5))
        priority *= event->mPriorityScale;
    sound_source->setPriority(priority);

    if (event_flag.isOnBit(4))
        sound_param->setAngle(event->mAngle);

    if (event_flag.isOnBit(6))
        sound_param->setBiquadType(event->mBiquadType);

    if (event_flag.isOnBit(7))
        sound_param->setBiquadValue(event->mBiquadValue);

    sead::Matrix34f mtx {};
    if (mBoneMtx.rawMtx != nullptr)
        mBoneMtx.copyToMatrix34f(&mtx);
    else
        mpModelAssetConnection->mRootMtx.copyToMatrix34f(&mtx);

    if (event_flag.isOnBit(9)) {
        sound_source->getSpatialSetting().setVelocity(event->getVelocity());
    }
    else if (mpEmitter != nullptr) {
        sead::Vector3f velocity {mtx.m[0][3] - mVelocityX, mtx.m[1][3] - mVelocityY,
                                 mtx.m[2][3] - mVelocityZ};
        mpEmitter->getSpatialSetting().setVelocity(velocity);
    }

    if (event_flag.isOnBit(8)) {
        if (!accessor->isUserNoPos() && !accessor->isNoPos(*mpAssetCallTable)) {
            aal::SpatialSetting& spatial_setting {sound_source->getSpatialSetting()};
            spatial_setting.setPositioned(true);
            spatial_setting.setActorPositioning(event->mPosition, sead::Vector3f::ones);
        }
    }
    else {
        mVelocityX = mtx.m[0][3];
        mVelocityY = mtx.m[1][3];
        mVelocityZ = mtx.m[2][3];

        if (accessor->isFollow(*mpAssetCallTable)) {
            if (mpEmitter != nullptr)
                mpEmitter->getSpatialSetting().setActorMatrix(mtx);
        }
        else if (param) {
            sound_source->getSpatialSetting().setActorMatrix(mtx);
        }
    }

    if (event_flag.isOnBit(11))
        sound_source->getSpatialSetting().setPositioned(!event->mNoPosition);
}

// NON_MATCHING: the compiler addresses the parameter flag directly from the asset executor instead
// of keeping a pointer to it in a callee-saved register; the instructions are otherwise identical.
void AssetExecutorSLink::onResetOverwriteParam_()
{
    if (!mpAssetCallTable)
        return;

    auto* accessor {
        static_cast<UserResourceSLink*>(getUserInstance()->getUserResource())->getAccessorPtr()};
    u32 overwrite_param_pos = reinterpret_cast<u64>(mpTriggerOverwriteParam);

    if (accessor->isParamOverwritten(overwrite_param_pos, 3)) {
        mVolume = accessor->getOverwriteVolume(overwrite_param_pos, mpUserInstance);
        if (accessor->isOverwriteParamTypeEqual(ValueReferenceType::Curve, *mpTriggerOverwriteParam,
                                                3))
            mParamFlag.setBit(0);
        else
            mParamFlag.resetBit(0);
    }
    else {
        mVolume = accessor->getVolume(*mpAssetCallTable, mpUserInstance);
        if (accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 3))
            mParamFlag.setBit(0);
        else
            mParamFlag.resetBit(0);
    }

    if (accessor->isParamOverwritten(overwrite_param_pos, 6)) {
        mPitch = accessor->getOverwritePitch(overwrite_param_pos, mpUserInstance);
        if (accessor->isOverwriteParamTypeEqual(ValueReferenceType::Curve, *mpTriggerOverwriteParam,
                                                6))
            mParamFlag.setBit(2);
        else
            mParamFlag.resetBit(2);
    }
    else {
        mPitch = accessor->getPitch(*mpAssetCallTable, mpUserInstance);
        if (accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 6))
            mParamFlag.setBit(2);
        else
            mParamFlag.resetBit(2);
    }

    if (accessor->isParamOverwritten(overwrite_param_pos, 7)) {
        mLpf = accessor->getOverwriteLpf(overwrite_param_pos, mpUserInstance);
        if (accessor->isOverwriteParamTypeEqual(ValueReferenceType::Curve, *mpTriggerOverwriteParam,
                                                7))
            mParamFlag.setBit(3);
        else
            mParamFlag.resetBit(3);
    }
    else {
        mLpf = accessor->getLpf(*mpAssetCallTable, mpUserInstance);
        if (accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 7))
            mParamFlag.setBit(3);
        else
            mParamFlag.resetBit(3);
    }

    if (accessor->isParamOverwritten(overwrite_param_pos, 13)) {
        mPriority = accessor->getOverwritePriority(overwrite_param_pos, mpUserInstance);
        if (accessor->isOverwriteParamTypeEqual(ValueReferenceType::Curve, *mpTriggerOverwriteParam,
                                                13))
            mParamFlag.setBit(5);
        else
            mParamFlag.resetBit(5);
    }
    else {
        mPriority = accessor->getPriority(*mpAssetCallTable, mpUserInstance);
        if (accessor->isParamTypeEqual(ValueReferenceType::Curve, *mpAssetCallTable, 13))
            mParamFlag.setBit(5);
        else
            mParamFlag.resetBit(5);
    }
}

void AssetExecutorSLink::appendAalInfoStr(sead::BufferedSafeString* info_str)
{
    aal::SoundSource* sound_source {mHandle.getSoundSource()};
    if (sound_source == nullptr)
        return;

    aal::SpatialCalcResult* calc_result {sound_source->getSpatialCalcResult(0)};
    if (calc_result == nullptr)
        return;

    info_str->appendWithFormat(" 3Ddist=%.2f, 3Dvol=%.2f\n", calc_result->distance3D,
                               calc_result->volume);
}

bool AssetExecutorSLink::isAssetValid() const
{
    return mHandle.isActive();
}

ResourceAccessor2::ResourceAccessor2(const UserInstance* user_instance,
                                     const ResAssetCallTable& asset_ctb, s32 param_idx,
                                     u64 overwrite_param_pos)
{
    mpUserInstance = user_instance;
    mpUserResource = user_instance->getUser()->getUserResource();
    mpAssetCallTable = &asset_ctb;
    mpOverwriteParam = nullptr;
    mParamValue = 0;
    mIsNeedObserve = false;

    sead::BitFlag64* mask {solveOffset<sead::BitFlag64>(asset_ctb.paramStartPos)};
    if (mask->isOnBit(param_idx)) {
        s32 param_position {mask->countRightOnBit(param_idx) - 1};
        const ResParam* asset_param {&reinterpret_cast<ResParam*>(mask + 1)[param_position]};
        mParamValue = mpUserResource->getParam()
                          ->pCommonResourceParam->directValueTable[asset_param->getValue()];
    }

    UserResourceParam* user_param {mpUserResource->getParam()};
    s64 call_table_idx {&asset_ctb - user_param->userBinParam.pResAssetCallTable};
    mIsNeedObserve = user_param->callTableParamBuffer[call_table_idx].bitFlag.isOnBit(1);

    u32 param_start_pos {static_cast<u32>(overwrite_param_pos)};
    if (param_start_pos != 0)
        mpOverwriteParam = solveOffset<ResTriggerOverwriteParam>(param_start_pos);
}

// NON_MATCHING: the floating-point exponent and the random-table pointer are set up for the helper
// calls in a different order; the instructions are otherwise identical.
f32 ResourceAccessor2::getValue_(const ResParam& res_param) const
{
    switch (res_param.getRefType()) {
    case ValueReferenceType::Direct:
        return sead::BitUtil::bitCast<f32>(
            mpUserResource->getParam()
                ->pCommonResourceParam->directValueTable[res_param.getValue()]);

    case ValueReferenceType::Curve:
        return getCurveValue_(res_param);

    case ValueReferenceType::Random:
        return getRandomValue_(*getResRandomCallTable_(res_param));

    case ValueReferenceType::Random2Pow:
        return getRandomValue_(*getResRandomCallTable_(res_param), 2.0f);

    case ValueReferenceType::Random3Pow:
        return getRandomValue_(*getResRandomCallTable_(res_param), 3.0f);

    case ValueReferenceType::Random4Pow:
        return getRandomValue_(*getResRandomCallTable_(res_param), 4.0f);

    case ValueReferenceType::Random1Point5Pow:
        return getRandomValue_(*getResRandomCallTable_(res_param), 1.5f);

    case ValueReferenceType::Random2PowWeightMin:
        return getRandomValueWeightMin_(*getResRandomCallTable_(res_param), 2.0f);

    case ValueReferenceType::Random3PowWeightMin:
        return getRandomValueWeightMin_(*getResRandomCallTable_(res_param), 3.0f);

    case ValueReferenceType::Random4PowWeightMin:
        return getRandomValueWeightMin_(*getResRandomCallTable_(res_param), 4.0f);

    case ValueReferenceType::Random1Point5PowWeightMin:
        return getRandomValueWeightMin_(*getResRandomCallTable_(res_param), 1.5f);

    case ValueReferenceType::Random2PowWeightMax:
        return getRandomValueWeightMax_(*getResRandomCallTable_(res_param), 2.0f);

    case ValueReferenceType::Random3PowWeightMax:
        return getRandomValueWeightMax_(*getResRandomCallTable_(res_param), 3.0f);

    case ValueReferenceType::Random4PowWeightMax:
        return getRandomValueWeightMax_(*getResRandomCallTable_(res_param), 4.0f);

    case ValueReferenceType::Random1Point5PowWeightMax:
        return getRandomValueWeightMax_(*getResRandomCallTable_(res_param), 1.5f);

    default:
        return 0.0f;
    }
}
}  // namespace xlink2
