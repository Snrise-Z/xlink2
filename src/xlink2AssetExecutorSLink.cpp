#include "xlink2/xlink2AssetExecutorSLink.h"

#include "xlink2/xlink2ResourceAccessor.h"
#include "xlink2/xlink2ResourceAccessorSLink.h"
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