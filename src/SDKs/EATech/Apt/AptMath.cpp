#include "SDKs/EATech/Apt/AptMath.h"

#include "SDKs/EATech/include/Apt/AptSharedPtr.h"
#include "SDKs/EATech/Apt/DogmaAllocator.h"

typedef char ClipTransformSizeMustBe112Bytes[sizeof(AptMath::ClipTransformT) == 0x70 ? 1 : -1];

AptMath::ClipTransformT* AptMath::m_pStackBase = 0;
AptMath::ClipTransformT* AptMath::m_pAllocatedBase = 0;
u16 AptMath::m_nStackCapacity = 0;
u16 AptMath::m_nStackCount = 0;

AptMath::ClipTransformT* AptMath::ClipStackGetTop()
{
    return &m_pStackBase[m_nStackCount];
}

AptMath::ClipTransformT* AptMath::ClipStackPush()
{
    ++m_nStackCount;
    return &m_pStackBase[m_nStackCount];
}

AptMath::ClipTransformT* AptMath::ClipStackPop()
{
    --m_nStackCount;
    return &m_pStackBase[m_nStackCount];
}

// @0x82ADC548 -- write the unit transform + opaque-white colour to the top entry.
//
// flt_82001C98 = 1.0, flt_82001CC0 = 0.0, flt_82010C20 = 255.0. The store set is
// reproduced verbatim from the asm (16-float identity at +0x00..+0x3C, the four
// 255.0 colour-scale stores at +0x44/+0x48/+0x4C/+0x50 -- written +0x48,+0x4C,
// +0x50 then +0x44 -- and the four 0.0 colour-translate stores at +0x58..+0x64,
// written +0x5C,+0x60,+0x64 then +0x58). The +0x40 and +0x54 gaps stay untouched.
void AptMath::ClipStackMakeUnit()
{
    ClipTransformT* lpEntry = &m_pStackBase[m_nStackCount];

    const f32 lfOne  = 1.0f;   // flt_82001C98
    const f32 lfZero = 0.0f;   // flt_82001CC0
    const f32 lf255  = 255.0f; // flt_82010C20

    lpEntry->mMatrix.mafElements[0]  = lfOne;
    lpEntry->mMatrix.mafElements[1]  = lfZero;
    lpEntry->mMatrix.mafElements[2]  = lfZero;
    lpEntry->mMatrix.mafElements[3]  = lfZero;
    lpEntry->mMatrix.mafElements[4]  = lfZero;
    lpEntry->mMatrix.mafElements[5]  = lfOne;
    lpEntry->mMatrix.mafElements[6]  = lfZero;
    lpEntry->mMatrix.mafElements[7]  = lfZero;
    lpEntry->mMatrix.mafElements[8]  = lfZero;
    lpEntry->mMatrix.mafElements[9]  = lfZero;
    lpEntry->mMatrix.mafElements[10] = lfOne;
    lpEntry->mMatrix.mafElements[11] = lfZero;
    lpEntry->mMatrix.mafElements[12] = lfZero;
    lpEntry->mMatrix.mafElements[13] = lfZero;
    lpEntry->mMatrix.mafElements[14] = lfZero;
    lpEntry->mMatrix.mafElements[15] = lfOne;

    lpEntry->vColorMul4.SetValuef(AptColorHelper::Red, lf255);   // +0x48
    lpEntry->vColorMul4.SetValuef(AptColorHelper::Green, lf255);   // +0x4C
    lpEntry->vColorMul4.SetValuef(AptColorHelper::Blue, lf255);   // +0x50
    lpEntry->vColorMul4.SetValuef(AptColorHelper::Alpha, lf255);   // +0x44

    lpEntry->vColorAdd4.SetValuef(AptColorHelper::Red, lfZero);  // +0x5C
    lpEntry->vColorAdd4.SetValuef(AptColorHelper::Green, lfZero);  // +0x60
    lpEntry->vColorAdd4.SetValuef(AptColorHelper::Blue, lfZero);  // +0x64
    lpEntry->vColorAdd4.SetValuef(AptColorHelper::Alpha, lfZero);  // +0x58
}

// ARTIST 0x82AE2470 keeps the raw allocation and its aligned entry base.
void AptMath::ClipStackInit(u32 nMaxTransforms)
{
    m_pAllocatedBase = static_cast<ClipTransformT*>(
        gpAptSharedPtrPool->Allocate(sizeof(ClipTransformT) * nMaxTransforms + m_nMinimumAlignment));

    uintptr_t luBase = reinterpret_cast<uintptr_t>(m_pAllocatedBase);
    if (luBase & (m_nMinimumAlignment - 1))
        luBase = (luBase + m_nMinimumAlignment) & ~(m_nMinimumAlignment - 1);
    m_pStackBase = reinterpret_cast<ClipTransformT*>(luBase);

    m_nStackCapacity = static_cast<u16>(nMaxTransforms);
    m_nStackCount = 0;
    ClipStackMakeUnit();
}

// ARTIST 0x82AE24E8 deallocates the raw block and clears the aligned base.
void AptMath::ClipStackShutdown()
{
    if (m_pStackBase)
    {
        gpAptSharedPtrPool->Deallocate(
            m_pAllocatedBase, sizeof(ClipTransformT) * m_nStackCapacity + m_nMinimumAlignment);
    }
    m_pStackBase = 0;
}

// @0x82AD5D40 -- 2D product of two 4x4 clip matrices. Both operands are copied to the stack first
// (0x82AD5D40..0x82AD5D80), so the result may be one of them. Only the linear 2x2 and the x and y
// of the translation row are written; the rest of the result keeps what the caller put there.
void AptMath::MatMul2d(Mat44_t* pResult, const Mat44_t* pLeft, const Mat44_t* pRight)
{
    const Mat44_t left  = *pLeft;
    const Mat44_t right = *pRight;

    pResult->mafElements[0]  = right.mafElements[0] * left.mafElements[0] + right.mafElements[1] * left.mafElements[4];
    pResult->mafElements[1]  = right.mafElements[0] * left.mafElements[1] + right.mafElements[1] * left.mafElements[5];
    pResult->mafElements[4]  = right.mafElements[4] * left.mafElements[0] + right.mafElements[5] * left.mafElements[4];
    pResult->mafElements[5]  = right.mafElements[4] * left.mafElements[1] + right.mafElements[5] * left.mafElements[5];
    pResult->mafElements[12] = right.mafElements[12] * left.mafElements[0] + right.mafElements[13] * left.mafElements[4] + left.mafElements[12];
    pResult->mafElements[13] = right.mafElements[12] * left.mafElements[1] + right.mafElements[13] * left.mafElements[5] + left.mafElements[13];
}
