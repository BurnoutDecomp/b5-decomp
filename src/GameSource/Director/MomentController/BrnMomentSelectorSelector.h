#pragma once

// =============================================================================
// BrnDirector::Selector<T, N>  --  a small fixed-capacity weighted-random picker.
//
// Reconstructed from the game's own declaration of
// 'struct BrnDirector::Selector<uint32_t,10u>' plus the console build
// bodies of its only instantiation. The demangler collapsed the class name to the
// template fragment 'int,10>' (both Selector<uint32_t,10> and its embedded
// Array<uint32_t,10> mangle through the same suffix); the declaration is authoritative for the
// real name, member layout, and method shapes.
//
// Used by BrnDirector::MomentSelector::SelectBestRandomMomentWithExclusion, which builds a
// local Selector<uint32_t,10>, AddElement()s each candidate moment's {weight, index}, then
// GetSelection(Random&) picks one weighted-randomly.
//
// LAYOUT (declaration-authoritative, console-confirmed by the +0x2C / +0x58 / +0x80 offsets
// across AddElement, CalculateIntervals and GetSelection):
//   +0x00  Array<u32,10> mOutputArray      (maElements[10] 40B + miCount @+0x28 -> this+0x28)
//   +0x2C  Array<f32,10> mOriginalWeights  (maElements[10] 40B + miCount @+0x28 -> this+0x54)
//   +0x58  Array<f32,9>  mIntervalEnds     (maElements[9]  36B + miCount @+0x24 -> this+0x7C)
//   +0x80  bool          mbNormalised
// The two f32 interval/weight arrays are mutable because GetSelection() (const) lazily
// (re)builds them via CalculateIntervals() (const).
//
// Bodies are kept INLINE in this header (mirrors how CgsArray.h bodies its generics): the
// sole <uint32_t,10> instantiation lives in CgsArrayU32_10.cpp (the mOutputArray member) plus
// the already-committed CgsArrayFloat10.cpp / CgsArrayFloat9.cpp (weights / intervals).
// =============================================================================

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Containers/CgsArray.h"        // Array<T,N>
#include "GameShared/GameClasses/Numeric/CgsRandom.h"          // CgsNumeric::Random (GetSelection draw)
#include "rw/math/fpu/scalar_operation.h"                      // rw::math::fpu::IsZero (CalculateIntervals assert)

// DWARF homes Selector<T,N> in BrnMomentSelector.h; ARTIST's asserts cite that path
// (0x820039C8) at its lines 329/330 (AddElement 0x82213D50), 670 (GetSelection 0x8222EE38) and
// 704/715 (CalculateIntervals 0x822142D8).
#define CGS_ARTIST_BRNMOMENTSELECTOR_H_FILE "..\\..\\..\\GameSource\\Director/MomentController/BrnMomentSelector.h"
// GetSelection (0x8222EE38, line 670) and CalculateIntervals (0x822142D8, lines 704 / 715) load the .cpp spelling.
#define CGS_ARTIST_BRNMOMENTSELECTOR_CPP_FILE "..\\..\\..\\GameSource\\Director/MomentController/BrnMomentSelector.cpp"

namespace BrnDirector
{

// Only ever instantiated at <uint32_t, 10u>.
template <typename T, u32 N>
class Selector
{
public:
    // Bring all three embedded arrays to their
    // empty-but-usable state and mark the interval cache stale.
    // DWARF BrnMomentSelector.h:54. ARTIST SelectBestRandomMomentWithExclusion 0x8223A6A4..0x8223A6B4
    // zeroes the weight and interval counts before the output count (+0xB4, +0xDC, +0x88, +0xE0).
    void Construct()
    {
        mOriginalWeights.Construct();
        mIntervalEnds.Construct();
        mOutputArray.Construct();
        mbNormalised = false;
    }

    //   (console). Add one candidate
    // {weight in (0,1], output value}: append the weight, append the value, invalidate cache.
    void AddElement(f32 lfWeight0To1, const T& lrElement)
    {
        CGS_ASSERT_AT(lfWeight0To1 > 0.0f, "lfWeight0To1 > 0.0f", CGS_ARTIST_BRNMOMENTSELECTOR_H_FILE, 329);
        CGS_ASSERT_AT(lfWeight0To1 <= 1.0f, "lfWeight0To1 <= 1.0f", CGS_ARTIST_BRNMOMENTSELECTOR_H_FILE, 330);
        mOriginalWeights.Append(lfWeight0To1);
        mOutputArray.Append(lrElement);
        mbNormalised = false;
    }

    //   (console). Weighted-random pick over the
    // added elements: draw a uniform [0,1) value and map it through the cumulative
    // interval table.
    const T& GetSelection(CgsNumeric::Random& lrRandom) const
    {
        CGS_ASSERT_AT(mOriginalWeights.GetLength() > 0, "mOriginalWeights.GetLength() > 0",
                      CGS_ARTIST_BRNMOMENTSELECTOR_CPP_FILE, 670);

        if (!mbNormalised)
        {
            CalculateIntervals();
        }

        const f32 lfRandom = lrRandom.RandomFloat();

        for (u32 luIndex = 0; luIndex < mIntervalEnds.GetLength(); ++luIndex)
        {
            if (lfRandom < mIntervalEnds[luIndex])
            {
                return mOutputArray[luIndex];
            }
        }

        // Random fell in the final (fallthrough) bucket: return the last output value.
        return mOutputArray[mOutputArray.GetLength() - 1];
    }

    // Number of candidates added so far.
    u32 GetLength() const { return mOutputArray.GetLength(); }

private:
    //   (console). Normalise the accumulated weights
    // into a running cumulative-distribution table (mIntervalEnds). Lazily invoked by
    // GetSelection when mbNormalised is false. const because it only mutates the mutable
    // interval cache + mbNormalised flag.
    void CalculateIntervals() const
    {
        CGS_ASSERT_AT(mOriginalWeights.GetLength() > 0, "mOriginalWeights.GetLength() > 0",
                      CGS_ARTIST_BRNMOMENTSELECTOR_CPP_FILE, 704);

        f32 lfWeightsSum = 0.0f;
        for (u32 luIndex = 0; luIndex < mOriginalWeights.GetLength(); ++luIndex)
        {
            lfWeightsSum += mOriginalWeights[luIndex];
        }

        CGS_ASSERT_AT(!rw::math::fpu::IsZero(lfWeightsSum), "!rw::math::fpu::IsZero(lfWeightsSum)",
                      CGS_ARTIST_BRNMOMENTSELECTOR_CPP_FILE, 715);

        const f32 lfInverseSum = 1.0f / lfWeightsSum;
        f32 lfRunningTotal = 0.0f;
        mIntervalEnds.Clear();
        // Only N-1 interval ends are needed for N buckets (the final bucket is fallthrough).
        for (u32 luIndex = 0; luIndex < mOriginalWeights.GetLength() - 1; ++luIndex)
        {
            lfRunningTotal += mOriginalWeights[luIndex] * lfInverseSum;
            mIntervalEnds.Append(lfRunningTotal);
        }

        mbNormalised = true;
    }

    CgsContainers::Array<T,   N>             mOutputArray;      // +0x00
    CgsContainers::Array<f32, N>             mOriginalWeights;  // +0x2C (read only here: CalculateIntervals calls the const GetItem 0x822012F0)
    mutable CgsContainers::Array<f32, N - 1> mIntervalEnds;     // +0x58 (cumulative-distribution cache)
    mutable bool              mbNormalised;      // +0x80 (cache-valid flag)
};

} // namespace BrnDirector
