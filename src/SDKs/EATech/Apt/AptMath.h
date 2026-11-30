#pragma once

#include "types.hpp"
#include "SDKs/EATech/include/Apt/AptStd/AptCXForm.h"

class AptMath
{
public:
    // ARTIST ClipStackGetTop (0x82AD5D08) strides 0x70 bytes. ClipStackInit
    // aligns the array to 16 bytes. MakeUnit places the color helpers at 0x40
    // and 0x54, with their channel data four bytes into each helper.
    struct __declspec(align(16)) ClipTransformT
    {
        f32 mafMatrix[16];
        AptColorHelperScale vColorMul4;
        AptColorHelperTranslate vColorAdd4;
    };

    static void ClipStackInit(u32 nMaxTransforms);
    static void ClipStackShutdown();
    static ClipTransformT* ClipStackGetTop();
    static ClipTransformT* ClipStackPush();
    static ClipTransformT* ClipStackPop();
    static void ClipStackMakeUnit();

    static f32* MatMul2d(f32* result, const f32* a2, const f32* a3);

private:
    static const u8 m_nMinimumAlignment = 0x10;
    static ClipTransformT* m_pStackBase;
    static ClipTransformT* m_pAllocatedBase;
    static u16 m_nStackCapacity;
    static u16 m_nStackCount;
};
