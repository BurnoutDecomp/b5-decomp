#pragma once

#include "types.hpp"

// CgsNetwork::FloatQuantiser
//
// Canonical class home for the bounded-float bit quantiser. A value in the
// inclusive range [lfMin, lfMax] is packed into liNumBits by mapping it onto an
// integer increment across the range; the inverse recovers the float from the
// packed increment. Callee-declaration home for CgsSmartBitStream::GetQuantisedFloat
// (@ 0x8264AFA0), which calls UnPack(lpfValue, lfMin, lfMax, liNumBits, packed).
//
// Members/signatures are DWARF-shaped (CgsFloatQuantiser.h); the bodies live in the
// FloatQuantiser TU (not homed by this wave). Only the declarations are needed for
// the compile-only gate.
//
//   Pack   -- clamp value to [min,max] and emit the packed increment + bit width.
//   UnPack -- reconstruct *value from (min, max, numBits, packed).
//   GetNumBits / GetIncrement -- range<->bit-width helpers (GetIncrement private).

namespace CgsNetwork
{
    struct FloatQuantiser
    {
        static void Pack(float lfValue, float lfMin, float lfMax, s32 liNumBits,
                         u32* lpuPackedValue);
        static void UnPack(float* lpfValue, float lfMin, float lfMax, s32 liNumBits,
                           u32 luPackedValue);
        // Resolution form: one step is 2 * lfResolution, and the bit count is the smallest
        // that holds every step across [lfMin, lfMax] (reported through lpiNumBitsUsed).
        static void Pack(float lfValue, float lfMin, float lfMax, float lfResolution,
                         u32* lpuPackedValue, s32* lpiNumBitsUsed);
        static void UnPack(float* lpfValue, float lfMin, float lfMax, float lfResolution,
                           u32 luPackedValue);
        static s32  GetNumBits(float lfMin, float lfMax, float lfResolution);
        static bool PackAndUnPackTest(float lfValue, float lfMin, float lfMax,
                                      s32 liNumBits);

    private:
        static float GetIncrement(float lfMin, float lfMax, s32 liNumBits);
    };

    // DWARF CgsFloatQuantiser.h:90 declares GetNumBits and the .cpp dump holds no definition, so it is a
    // header-inline member (DWARF has no entry for it: the body is read from ARTIST's Pack 0x82882928 and the PS3
    // line table, CgsFloatQuantiser.h:131 / :134 / :136). The smallest bit count whose 2^n values cover
    // [lfMin, lfMax] at steps of twice the allowed error.
    inline s32 FloatQuantiser::GetNumBits(float lfMin, float lfMax, float lfResolution)
    {
        u32 luNumValues = static_cast<s32>((lfMax - lfMin) / (lfResolution * 2.0f) + 0.5) + 1;
        s32 liNumBits   = 0;
        if (luNumValues != 0)
        {
            do
            {
                ++liNumBits;
            }
            while ((1u << liNumBits) < luNumValues);
        }
        return liNumBits;
    }
}
