#include "GameShared/Jobs/TintBlend/TintBlend.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxtint.h"
#include <vectorintrinsics.h>
#include <cstddef>

// The cube loops and the dispatcher of the tint blend, ARTIST 0x82AD4170..0x82AD487C. The blend's parameter block is
// declared in components/include/postfx/rwgpfxtintblender.h (DWARF); this is that header's source.
// A translation unit of its own: TintBlendEntry 0x82AD2CE8 tail-calls the seven-instruction TintBlend instead of
// holding it inline, and the loops keep their pointers and weights in callee-saved registers (r28..r31, v126 / v127)
// across the VMXBlend calls, which the compiler does not do for a callee it has already compiled in the same unit.

namespace rw { namespace graphics { namespace postfx {
namespace {
CGS_STATIC_ASSERT(sizeof(TintBlendParameters) == 0x80, "ARTIST tint parameter block");
CGS_STATIC_ASSERT(offsetof(TintBlendParameters, numSources) == 4, "ARTIST tint variant");
CGS_STATIC_ASSERT(offsetof(TintBlendParameters, dst) == 0x10, "ARTIST tint destination");
CGS_STATIC_ASSERT(offsetof(TintBlendParameters, src) == 0x14, "ARTIST tint sources");
CGS_STATIC_ASSERT(offsetof(TintBlendParameters, factor) == 0x2C, "ARTIST tint factors");

inline __vector4 ReplicateWeight(f32 lfWeight)
{
    // The native wrappers load f32 and store the four replicated weight words.
    CGS_ALIGN(16) const f32 lafWeight[4] = { lfWeight, lfWeight, lfWeight, lfWeight };
    return __lvx(lafWeight, 0);
}

} // anonymous namespace

void Blend2Cubes(TintBlendParameters& lrParameters)
{
    const u32 luBlocks = lrParameters.size >> 4;
    u8* lpSlice = lrParameters.dst;
    const u8* lpSource0 = lrParameters.src[0];
    const __vector4 lvWeight0 = ReplicateWeight(lrParameters.factor[0]);
    const u8* lpSource1 = lrParameters.src[1];
    const __vector4 lvWeight1 = ReplicateWeight(lrParameters.factor[1]);
    for (u32 z = 0; z < lrParameters.size; ++z)
    {
        u8* lpRow = lpSlice;
        for (u32 y = 0; y < lrParameters.size; ++y)
        {
            u8* lpDestination = lpRow;
            for (u32 b = 0; b < luBlocks; ++b)
            {
                VMXBlend(lpDestination, lpSource0, lpSource1, lvWeight0, lvWeight1);
                lpSource0 += 48;
                lpSource1 += 48;
                lpDestination += 64;
            }
            lpRow += lrParameters.dstStride;
        }
        lpSlice += lrParameters.dstSliceStride;
    }
}

void Blend3Cubes(TintBlendParameters& lrParameters)
{
    const u32 luBlocks = lrParameters.size >> 4;
    u8* lpSlice = lrParameters.dst;
    const u8* lpSource0 = lrParameters.src[0];
    const __vector4 lvWeight0 = ReplicateWeight(lrParameters.factor[0]);
    const u8* lpSource1 = lrParameters.src[1];
    const __vector4 lvWeight1 = ReplicateWeight(lrParameters.factor[1]);
    const u8* lpSource2 = lrParameters.src[2];
    const __vector4 lvWeight2 = ReplicateWeight(lrParameters.factor[2]);
    for (u32 z = 0; z < lrParameters.size; ++z)
    {
        u8* lpRow = lpSlice;
        for (u32 y = 0; y < lrParameters.size; ++y)
        {
            u8* lpDestination = lpRow;
            for (u32 b = 0; b < luBlocks; ++b)
            {
                VMXBlend3(lpDestination, lpSource0, lpSource1, lpSource2, lvWeight0, lvWeight1, lvWeight2);
                lpSource0 += 48;
                lpSource1 += 48;
                lpSource2 += 48;
                lpDestination += 64;
            }
            lpRow += lrParameters.dstStride;
        }
        lpSlice += lrParameters.dstSliceStride;
    }
}

void Blend4Cubes(TintBlendParameters& lrParameters)
{
    const u32 luBlocks = lrParameters.size >> 4;
    u8* lpSlice = lrParameters.dst;
    const u8* lpSource0 = lrParameters.src[0];
    const __vector4 lvWeight0 = ReplicateWeight(lrParameters.factor[0]);
    const u8* lpSource1 = lrParameters.src[1];
    const __vector4 lvWeight1 = ReplicateWeight(lrParameters.factor[1]);
    const u8* lpSource2 = lrParameters.src[2];
    const __vector4 lvWeight2 = ReplicateWeight(lrParameters.factor[2]);
    const u8* lpSource3 = lrParameters.src[3];
    const __vector4 lvWeight3 = ReplicateWeight(lrParameters.factor[3]);
    for (u32 z = 0; z < lrParameters.size; ++z)
    {
        u8* lpRow = lpSlice;
        for (u32 y = 0; y < lrParameters.size; ++y)
        {
            u8* lpDestination = lpRow;
            for (u32 b = 0; b < luBlocks; ++b)
            {
                VMXBlend4(lpDestination, lpSource0, lpSource1, lpSource2, lpSource3, lvWeight0, lvWeight1, lvWeight2, lvWeight3);
                lpSource0 += 48;
                lpSource1 += 48;
                lpSource2 += 48;
                lpSource3 += 48;
                lpDestination += 64;
            }
            lpRow += lrParameters.dstStride;
        }
        lpSlice += lrParameters.dstSliceStride;
    }
}

void Blend5Cubes(TintBlendParameters& lrParameters)
{
    const u32 luBlocks = lrParameters.size >> 4;
    u8* lpSlice = lrParameters.dst;
    const u8* lpSource0 = lrParameters.src[0];
    const __vector4 lvWeight0 = ReplicateWeight(lrParameters.factor[0]);
    const u8* lpSource1 = lrParameters.src[1];
    const __vector4 lvWeight1 = ReplicateWeight(lrParameters.factor[1]);
    const u8* lpSource2 = lrParameters.src[2];
    const __vector4 lvWeight2 = ReplicateWeight(lrParameters.factor[2]);
    const u8* lpSource3 = lrParameters.src[3];
    const __vector4 lvWeight3 = ReplicateWeight(lrParameters.factor[3]);
    const u8* lpSource4 = lrParameters.src[4];
    const __vector4 lvWeight4 = ReplicateWeight(lrParameters.factor[4]);
    for (u32 z = 0; z < lrParameters.size; ++z)
    {
        u8* lpRow = lpSlice;
        for (u32 y = 0; y < lrParameters.size; ++y)
        {
            u8* lpDestination = lpRow;
            for (u32 b = 0; b < luBlocks; ++b)
            {
                VMXBlend5(lpDestination, lpSource0, lpSource1, lpSource2, lpSource3, lpSource4, lvWeight0, lvWeight1, lvWeight2, lvWeight3, lvWeight4);
                lpSource0 += 48;
                lpSource1 += 48;
                lpSource2 += 48;
                lpSource3 += 48;
                lpSource4 += 48;
                lpDestination += 64;
            }
            lpRow += lrParameters.dstStride;
        }
        lpSlice += lrParameters.dstSliceStride;
    }
}

void Blend6Cubes(TintBlendParameters& lrParameters)
{
    const u32 luBlocks = lrParameters.size >> 4;
    u8* lpSlice = lrParameters.dst;
    const u8* lpSource0 = lrParameters.src[0];
    const __vector4 lvWeight0 = ReplicateWeight(lrParameters.factor[0]);
    const u8* lpSource1 = lrParameters.src[1];
    const __vector4 lvWeight1 = ReplicateWeight(lrParameters.factor[1]);
    const u8* lpSource2 = lrParameters.src[2];
    const __vector4 lvWeight2 = ReplicateWeight(lrParameters.factor[2]);
    const u8* lpSource3 = lrParameters.src[3];
    const __vector4 lvWeight3 = ReplicateWeight(lrParameters.factor[3]);
    const u8* lpSource4 = lrParameters.src[4];
    const __vector4 lvWeight4 = ReplicateWeight(lrParameters.factor[4]);
    const u8* lpSource5 = lrParameters.src[5];
    const __vector4 lvWeight5 = ReplicateWeight(lrParameters.factor[5]);
    for (u32 z = 0; z < lrParameters.size; ++z)
    {
        u8* lpRow = lpSlice;
        for (u32 y = 0; y < lrParameters.size; ++y)
        {
            u8* lpDestination = lpRow;
            for (u32 b = 0; b < luBlocks; ++b)
            {
                VMXBlend6(lpDestination, lpSource0, lpSource1, lpSource2, lpSource3, lpSource4, lpSource5, lvWeight0, lvWeight1, lvWeight2, lvWeight3, lvWeight4, lvWeight5);
                lpSource0 += 48;
                lpSource1 += 48;
                lpSource2 += 48;
                lpSource3 += 48;
                lpSource4 += 48;
                lpSource5 += 48;
                lpDestination += 64;
            }
            lpRow += lrParameters.dstStride;
        }
        lpSlice += lrParameters.dstSliceStride;
    }
}

namespace {
typedef void (*TintBlendVariant)(TintBlendParameters&);
TintBlendVariant const gapTintBlendVariants[7] =
{
    0, &SetColour, &Blend2Cubes, &Blend3Cubes, &Blend4Cubes, &Blend5Cubes, &Blend6Cubes
};
}

// ARTIST 82AD4860 has no range/null gate or reporting side effect.
void TintBlend(TintBlendParameters& lrParameters)
{
    gapTintBlendVariants[lrParameters.numSources](lrParameters);
}
}}} // rw::graphics::postfx
