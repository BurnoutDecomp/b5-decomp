#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/Apt/AptExport.h"
#include "SDKs/EATech/include/Apt/AptStd/AptCXForm.h"

class AptMath
{
public:
    // PS3 names it in AptMath::MatMul2d(Mat44_t*, const Mat44_t*, const Mat44_t*) @0x7DFE8C. The alignment is the clip
    // transform's: ARTIST copies it eight bytes at a time (0x82AD5D4C).
    struct __declspec(align(16)) Mat44_t
    {
        f32 mafElements[16];
    };

    // ARTIST ClipStackGetTop (0x82AD5D08) strides 0x70 bytes. ClipStackInit
    // aligns the array to 16 bytes. MakeUnit places the color helpers at 0x40
    // and 0x54, with their channel data four bytes into each helper.
    struct __declspec(align(16)) ClipTransformT
    {
        Mat44_t mMatrix;
        AptColorHelperScale vColorMul4;
        AptColorHelperTranslate vColorAdd4;
    };

    static void ClipStackInit(u32 nMaxTransforms);
    static void ClipStackShutdown();
    APT_EXPORT static ClipTransformT* ClipStackGetTop();
    APT_EXPORT static ClipTransformT* ClipStackPush();
    // 0x82AD5D28 (export 0x02D, between ClipStackGetTop and ClipStackPop) tests the count against zero. No build
    // keeps its name; the order allows only ClipStackG.. to ClipStackP...
    APT_EXPORT static bool ClipStackIsEmpty() { return m_nStackCount == 0; }
    APT_EXPORT static ClipTransformT* ClipStackPop();
    static void ClipStackMakeUnit();

    static void MatMul2d(Mat44_t* pResult, const Mat44_t* pLeft, const Mat44_t* pRight);

private:
    static const u8 m_nMinimumAlignment = 0x10;
    static ClipTransformT* m_pStackBase;
    static ClipTransformT* m_pAllocatedBase;
    static u16 m_nStackCapacity;
    static u16 m_nStackCount;
};
