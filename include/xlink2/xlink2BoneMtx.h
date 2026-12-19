#pragma once

#include <math/seadMatrix.h>

namespace xlink2 {
struct BoneMtx {
    BoneMtx() = default;

    void reset()
    {
        rawMtx = &sead::Matrix34f::ident;
        isTransposed = 0;
    }

    const sead::Matrix34f* getMatrix34fRawPtr() const { return rawMtx; }

    void setRawMtx(const sead::Matrix34f* mtx, u8 transposed)
    {
        rawMtx = mtx;
        isTransposed = transposed;
    }

    bool isNullMtxPtr() { return rawMtx == nullptr; }

    /// Copies the matrix into a plain sead 3x4 matrix. Bone matrices coming from an IUser are
    /// transposed 4x4 matrices, so those have to be transposed back first.
    void copyToMatrix34f(sead::Matrix34f* dst) const
    {
        if (isTransposed == 0) {
            *dst = *rawMtx;
            return;
        }

        sead::Matrix44f transposed;
        transposed.setTranspose(*reinterpret_cast<const sead::Matrix44f*>(rawMtx));
        dst->setRow(0, transposed.getRow(0));
        dst->setRow(1, transposed.getRow(1));
        dst->setRow(2, transposed.getRow(2));
    }

    const sead::Matrix34f* rawMtx {&sead::Matrix34f::ident};
    /// Non-zero when rawMtx points to a transposed 4x4 bone matrix instead of a 3x4 matrix.
    u8 isTransposed {};
};
}  // namespace xlink2
