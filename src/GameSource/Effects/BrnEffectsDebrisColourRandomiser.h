#pragma once

// =============================================================================
// BrnEffectsDebrisColourRandomiser.h  (OWNING HEADER for
//                                      BrnEffects::Utils::DebrisColourRandomiser)
//
// The per-spawn debris colour randomiser. A sibling of the Vector3/Vector4
// randomisers in BrnEffectsUtils.h: it holds a base/range Vector4 pair, draws
// straight from a CgsNumeric::Random LCG ring (reused BY NAME via the existing
// friend grant in CgsRandom.h) and interpolates a colour out of that pair.
//
// The struct used to live inside BrnEffectsDebrisColourRandomiser.cpp, which made
// it unreachable from the caller the banner there names --
// BrnParticle::ParticleModule::SpawnDebris. It is declared here instead; the
// bodies stay in that .cpp.
// =============================================================================

#include "BrnCommonTypes.h"                            // Vector4
#include "GameShared/GameClasses/Numeric/CgsRandom.h"  // CgsNumeric::Random
#include "rw/math/vpu/vector4_operation.h"              // Dot / Lerp / operator- (Prepare(Vector4))

namespace BrnEffects
{
namespace Utils
{

struct DebrisColourRandomiser
{
public:
    // DecFIGS BrnEffectsUtils.h:183 (header-inline; locals :185 lIntensity, :186 lGrey): the saturation window of one
    // base colour. The grey is the colour's dot with (0.33333, 0.33333, 0.33333, 0); the low and high bounds Lerp from
    // the grey toward the colour by MINSATURATION / MAXSATURATION and carry MINBRIGHTNESS / MAXBRIGHTNESS in w; the
    // second vector stored is the span between them (ARTIST expands this inside ParticleModule::SpawnDebris
    // 0x8228A3E8 and HandleFireDebrisBurstEvent 0x8229A660).
    void Prepare(Vector4 lBaseColour)
    {
        const VecFloat lIntensity = Dot(lBaseColour, K_VECTOR4_ONETHIRD_ONETHIRD_ONETHIRD_ZERO);
        const Vector4 lGrey(lIntensity);
        mMinSaturationBrightness = Lerp(lGrey, lBaseColour, K_VECFLOAT_MINSATURATION);
        mDiffSaturationBrightness = Lerp(lGrey, lBaseColour, K_VECFLOAT_MAXSATURATION);
        mMinSaturationBrightness.SetW(K_VECFLOAT_MINBRIGHTNESS);
        mDiffSaturationBrightness.SetW(K_VECFLOAT_MAXBRIGHTNESS);
        // The high bound is built in the span's own slot (ARTIST stores it there at 0x8228A680), then the low bound is
        // taken off it (0x8228A688, stored at 0x8228A694). DWARF names this step operator-=.
        mDiffSaturationBrightness = mDiffSaturationBrightness - mMinSaturationBrightness;
    }

    // Store the minimum colour and high-minus-low span consumed by ARTIST's
    // `minimum + span * draw` fused vector operation.
    void Prepare(Vector4 lvLow, Vector4 lvHigh)
    {
        mMinSaturationBrightness = lvLow;
        mDiffSaturationBrightness.mV = __vsubfp(lvHigh.mV, lvLow.mV);
    }

    // Returns the native Vector4 result; X360 passes the hidden result pointer in r3.
    Vector4 Randomise(CgsNumeric::Random& lrRandom);

private:
    // DecFIGS BrnEffectsUtils.h:215..:219: the five private statics Prepare(Vector4) shapes the colour with, defined in
    // BrnEffectsUtils.cpp:31..:35 (ARTIST CRT slots 0x82CD0298..0x82CD02A8, thunks 0x82C49FD8..0x82C4A088).
    static const Vector4 K_VECTOR4_ONETHIRD_ONETHIRD_ONETHIRD_ZERO;
    static const VecFloat K_VECFLOAT_MINSATURATION;
    static const VecFloat K_VECFLOAT_MAXSATURATION;
    static const VecFloat K_VECFLOAT_MINBRIGHTNESS;
    static const VecFloat K_VECFLOAT_MAXBRIGHTNESS;

    // DecFIGS BrnEffectsUtils.h:221; ARTIST reads this vector at this+0x00.
    Vector4 mMinSaturationBrightness;
    // DecFIGS BrnEffectsUtils.h:222; ARTIST reads this vector at this+0x10.
    Vector4 mDiffSaturationBrightness;

};

} // namespace Utils
} // namespace BrnEffects
