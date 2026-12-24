// BrnTraffic::FuzzyEnvelopeSet4 -- the four trapezoidal fuzzy-membership envelopes packed one
// per SIMD lane. Construct @0x82752570 and SetEnvelope @0x82752598 are real X360 exports;
// CalcScores / CalcScore have no out-of-line body in either build (fully folded at every call
// site, and the PS3 DWARF for this .cpp lists only the other two), so they were header-inline
// originals -- recovered here from their inline expansions.

#include "SharedClasses/Traffic/BrnTrafficFuzzyEnvelopeSet.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h" // CgsDev::StrStream (streamed assert message)
#include "rw/math/vpu/vector4_operation.h"           // Min / Max / Splat / GetComponent / operators

// ARTIST's __FILE__ for this member of the traffic unity (string 0x820C1A58).
static const char KAC_FUZZY_ENVELOPE_SET_ASSERT_FILE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Traffic/BrnTrafficFuzzyEnvelopeSet.cpp";

namespace BrnTraffic
{
    // @0x82752570 (DWARF BrnTrafficFuzzyEnvelopeSet.cpp:39). Four Vector4::SetZero.
    void FuzzyEnvelopeSet4::Construct()
    {
        mAttackStart.SetZero();
        mDecayStop.SetZero();
        mAttackGradient.SetZero();
        mDecayGradient.SetZero();
    }

    // @0x82752598 (DWARF BrnTrafficFuzzyEnvelopeSet.cpp:60). Lane liEnvelope keeps the two ramp
    // corners the score subtracts from -- mAttackStart (0x827526EC) and mDecayStop (0x82752708),
    // note it is the STOP corner of the decay ramp -- plus the two reciprocal gradients
    // 1/(attackStop-attackStart) (0x827526C4) and 1/(decayStart-decayStop) (0x827526D4).
    // DWARF lists the inlined operator- / Reciprocal / Vector4::SetComponent(int, VecFloat) and
    // no locals; the out-of-range assert streams at :63 (strings 0x820C1A24 / 0x820C1A0C /
    // 0x8201DCC4). Each SetComponent is the swizzle-table permute (0x827526C8 lvx128 from
    // 0x8327F140 + 64 * liEnvelope).
    void FuzzyEnvelopeSet4::SetEnvelope(s32 liEnvelope, const VecFloat lfAttackStart, const VecFloat lfAttackStop,
                                        const VecFloat lfDecayStart, const VecFloat lfDecayStop)
    {
        CGS_ASSERT_AT(liEnvelope >= 0, "liEnvelope >= 0", KAC_FUZZY_ENVELOPE_SET_ASSERT_FILE, 62);
        CGS_ASSERT_STREAM_AT(liEnvelope < KI_MAX_ENVELOPES,
                             "Tried to set out-of-range envelope " << liEnvelope
                             << " in envelope set (max " << KI_MAX_ENVELOPES << ")",
                             KAC_FUZZY_ENVELOPE_SET_ASSERT_FILE, 63);

        mAttackStart.SetComponent(liEnvelope, lfAttackStart);
        mDecayStop.SetComponent(liEnvelope, lfDecayStop);
        mAttackGradient.SetComponent(liEnvelope, rw::math::vpu::Reciprocal(lfAttackStop - lfAttackStart));
        mDecayGradient.SetComponent(liEnvelope, rw::math::vpu::Reciprocal(lfDecayStart - lfDecayStop));
    }

    // Inline expansion: UpdateVehiclesJob::ProcessSwervingRules @0x82918828..0x829188EC evaluates
    // four sets this way. Both ramps are (value - startCorner) * gradient; the decay gradient is
    // negative, so its term falls as the value passes mDecayStop.
    Vector4 FuzzyEnvelopeSet4::CalcScores(VecFloat lfValue) const
    {
        const Vector4 lAttack = (lfValue - mAttackStart) * mAttackGradient;
        const Vector4 lDecay  = (lfValue - mDecayStop)   * mDecayGradient;

        return rw::math::vpu::Clamp(rw::math::vpu::Min(lAttack, lDecay),
                                    rw::math::vpu::GetVector4_Zero(),
                                    rw::math::vpu::GetVector4_One());
    }

    // Inline expansion: UpdateVehiclesJob::CalcSwerveAmount @0x8291D14C..0x8291D168 -- CalcScores
    // followed by a vperm that broadcasts lane liEnvelope.
    VecFloat FuzzyEnvelopeSet4::CalcScore(s32 liEnvelope, VecFloat lfValue) const
    {
        return VecFloat(
                   rw::math::vpu::GetComponent(CalcScores(lfValue), liEnvelope));
    }
}
