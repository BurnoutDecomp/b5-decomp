#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsFloatQuantiser.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"          // CgsDev::StrStream (streamed asserts)
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Clamp (DWARF: Pack calls Clamp<float>)
#define CGS_ARTIST_CGSFLOATQUANTISER_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\Packeting\\BitStream\\CgsFloatQuantiser.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX (Hex-Rays "local variable allocation
// failed" here, so this is decoded from the ASSEMBLY, not the pseudocode).
//   CgsNetwork::FloatQuantiser::Pack -- the forward direction; see its own banner below.
//   CgsNetwork::FloatQuantiser::UnPack @ 0x82882B40 -- reconstruct a bounded float
//     from its packed increment across [min,max] with (1<<numBits)-1 divisions:
//       value = min + packed * (max - min) / ((1 << numBits) - 1)
//     The asm asserts packed < (1<<numBits) (CgsFloatQuantiser.cpp:116), then that the
//     reconstructed value sits within ONE increment of [min,max] (streams the original
//     "Value <v> is outside the range <min>:<max>", :125), then clamps with four fsels
//     -- into [min-inc, max+inc] and then into [min, max] (net [min,max]).
//   CgsNetwork::FloatQuantiser::GetIncrement -- (max-min)/((1<<numBits)-1); the per-step
//     size. The X360 INLINES it into UnPack (fdivs f26, (max-min), (float)((1<<numBits)-1)
//     @0x82882BE4); extracted here per its private declaration.

namespace CgsNetwork
{
    // ---- GetIncrement ----------------------------------------------------------
    // Float step per packed unit across [min,max]. Divisor is the UNSIGNED
    // (1<<numBits)-1 (the asm's f12 path: clrldi + fcfid).
    float FloatQuantiser::GetIncrement(float lfMin, float lfMax, s32 liNumBits)
    {
        const u32 luDivisor = (1u << liNumBits) - 1u;
        return (lfMax - lfMin) / static_cast<float>(luDivisor);
    }

    // ---- Pack ------------------------------------------------------------------
    // The inverse of UnPack: map a value in [lfMin, lfMax] onto an integer increment
    // across ((1 << liNumBits) - 1) divisions. Decoded from the assembly; the ORDER
    // below is the assembly's order, which is not the order UnPack would suggest:
    //   1. assert the value is already inside [min, max] (streams
    //      "Value <v> is outside the range <min>:<max>");
    //   2. clamp anyway, with two fsels, LOWER bound first, then upper -- so a value
    //      that failed the assert is still packed, not left to overflow;
    //   3. normalise (clamped - min) / (max - min);
    //   4. scale by the SIGNED (1 << numBits) - 1 (the asm's extsw + fcfid + frsp
    //      path, i.e. the divisor is converted through a 64-bit signed integer and
    //      rounded to single) -- the same signed divisor UnPack uses for the value,
    //      NOT GetIncrement's unsigned one;
    //   5. round by ADDING 0.5 and truncating TOWARD ZERO (fmadds then fctidz), which
    //      is round-half-up for the non-negative operand this always is, not the
    //      round-half-to-even a plain cast-with-rint would give;
    //   6. store the packed value UNCONDITIONALLY, and only then assert it fits in
    //      liNumBits.
    // Step 5's multiply-add is fused on the console and is not here; that is a
    // sub-ULP difference in the last quantisation step, and the assert in step 6
    // bounds it.
    void FloatQuantiser::Pack(float lfValue, float lfMinValue, float lfMaxValue, s32 liNumBitsUsed,
                              u32* lpuPackedValue)
    {
        // DWARF CgsFloatQuantiser.cpp:52 lists one local, `lfFraction` (:57), the Clamp<float> call and the
        // streamed assert's StrStream (:54).
        float lfFraction;

        CGS_ASSERT_STREAM_AT(lfValue >= lfMinValue && lfValue <= lfMaxValue,
                             "Value " << lfValue << " is outside the range " << lfMinValue << ":" << lfMaxValue << "\n",
                             CGS_ARTIST_CGSFLOATQUANTISER_FILE, 54);

        lfValue = rw::math::fpu::Clamp(lfValue, lfMinValue, lfMaxValue);

        lfFraction = (lfValue - lfMinValue) / (lfMaxValue - lfMinValue);

        *lpuPackedValue = static_cast<u32>(lfFraction * static_cast<float>((1 << liNumBitsUsed) - 1) + 0.5f);

        CGS_ASSERT_AT(*lpuPackedValue < static_cast<u32>(1 << liNumBitsUsed),
                   "*lpuPackedValue < static_cast<uint32_t>(1 << liNumBitsUsed)", CGS_ARTIST_CGSFLOATQUANTISER_FILE, 62);
    }

    // ---- UnPack @ 0x82882B40 ---------------------------------------------------
    void FloatQuantiser::UnPack(float* lpfValue, float lfMin, float lfMax, s32 liNumBits,
                                u32 luPackedValue)
    {
        const s32 liRange = 1 << liNumBits;   // 2^numBits (asm r31 = slw 1, numBits)

        // The packed increment must fit in numBits.
        CGS_ASSERT_AT(static_cast<s32>(luPackedValue) < liRange,
                   "(int32_t)luPackedValue < (1 << liNumBitsUsed)", CGS_ARTIST_CGSFLOATQUANTISER_FILE, 116);

        // increment = (max-min)/((1<<numBits)-1); value = min + packed*(max-min)/divisor.
        // The value divisor is the SIGNED (1<<numBits)-1 (asm f11: extsw + fcfid); for
        // numBits < 31 it equals GetIncrement's unsigned divisor.
        const float fIncrement = GetIncrement(lfMin, lfMax, liNumBits);
        const float fValue = static_cast<float>(luPackedValue) * (lfMax - lfMin)
                                 / static_cast<float>(liRange - 1) + lfMin;

        // The reconstructed value must sit within one increment of the range (the X360
        // streams "Value <v> is outside the range <min>:<max>" and fires the assert).
        CGS_ASSERT_STREAM_AT(fValue >= (lfMin - fIncrement) && fValue <= (lfMax + fIncrement),
                             "Value " << fValue << " is outside the range " << (lfMin - fIncrement) << ":"
                                      << (lfMax + fIncrement) << "\n",
                             CGS_ARTIST_CGSFLOATQUANTISER_FILE, 125);

        // Four-fsel clamp: into [min-inc, max+inc], then into [min, max].
        float fClamped = (((lfMin - fIncrement) - fValue) >= 0.0f) ? (lfMin - fIncrement) : fValue;
        fClamped       = (((lfMax + fIncrement) - fClamped) >= 0.0f) ? fClamped : (lfMax + fIncrement);
        fClamped       = ((lfMin - fClamped) >= 0.0f) ? lfMin : fClamped;
        fClamped       = ((lfMax - fClamped) >= 0.0f) ? fClamped : lfMax;
        *lpfValue = fClamped;
    }

    // ---- Pack (resolution form) --------------------------------------------------
    // DWARF CgsFloatQuantiser.cpp:81: one local, lfIncrement (:83), the Clamp<float> and GetNumBits calls and the
    // streamed assert's StrStream (:85). ARTIST keeps no out-of-line GetNumBits (the header-inline member is
    // expanded here, the PS3 line table shows its body under CgsFloatQuantiser.h:131..136).
    void FloatQuantiser::Pack(float lfValue, float lfMinValue, float lfMaxValue, float lfMaxAcceptableError,
                              u32* lpuPackedValue, s32* lpiNumBitsUsed)
    {
        float lfIncrement;

        CGS_ASSERT_STREAM_AT(!(lfValue < lfMinValue) && lfValue <= lfMaxValue,
                             "Value " << lfValue << " is outside the range " << lfMinValue << ":" << lfMaxValue << "\n",
                             CGS_ARTIST_CGSFLOATQUANTISER_FILE, 85);

        lfIncrement = lfMaxAcceptableError * 2.0f;
        lfValue     = rw::math::fpu::Clamp(lfValue, lfMinValue, lfMaxValue);

        CGS_ASSERT_AT(lfIncrement > 0.0f, "lfIncrement > 0.0f", CGS_ARTIST_CGSFLOATQUANTISER_FILE, 88);

        *lpuPackedValue = static_cast<u32>((lfValue - lfMinValue) / lfIncrement + 0.5f);
        *lpiNumBitsUsed = GetNumBits(lfMinValue, lfMaxValue, lfMaxAcceptableError);

        CGS_ASSERT_AT(*lpuPackedValue < (1u << *lpiNumBitsUsed),
                   "*lpuPackedValue < static_cast<uint32_t>( 1 << *lpiNumBitsUsed )", CGS_ARTIST_CGSFLOATQUANTISER_FILE, 94);
    }

    // ---- UnPack (resolution form) ------------------------------------------------
    // DWARF CgsFloatQuantiser.cpp:147: locals lfIncrement (:149) and lfValue (:150), the Clamp<float> call and the
    // streamed assert's StrStream (:156). value = min + packed * (2 * resolution) (one fused multiply-add on the
    // console), asserted inside [min, max], then clamped: two fsels, then the explicit bound checks.
    void FloatQuantiser::UnPack(float* lpfValue, float lfMinValue, float lfMaxValue, float lfMaxAcceptableError,
                                u32 luPackedValue)
    {
        float lfIncrement;
        float lfValue;

        lfIncrement = lfMaxAcceptableError * 2.0f;
        lfValue     = lfIncrement * static_cast<float>(luPackedValue) + lfMinValue;

        CGS_ASSERT_STREAM_AT(!(lfValue < lfMinValue) && lfValue <= lfMaxValue,
                             "Value " << lfValue << " is outside the range " << lfMinValue << ":" << lfMaxValue << "\n",
                             CGS_ARTIST_CGSFLOATQUANTISER_FILE, 156);

        lfValue = rw::math::fpu::Clamp(lfValue, lfMinValue, lfMaxValue);

        if (lfValue < lfMinValue)
        {
            *lpfValue = lfMinValue;
        }
        else if (lfValue > lfMaxValue)
        {
            *lpfValue = lfMaxValue;
        }
        else
        {
            *lpfValue = lfValue;
        }
    }
}
