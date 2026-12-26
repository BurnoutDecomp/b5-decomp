// BrnTraffic::FuzzyEnvelopeSet4 -- the four trapezoidal fuzzy-membership envelopes packed one
// per SIMD lane. Construct @0x82752570 and SetEnvelope @0x82752598 are real X360 exports;
// CalcScores / CalcScore are header-inline (BrnTrafficFuzzyEnvelopeSet.h).

#include "SharedClasses/Traffic/BrnTrafficFuzzyEnvelopeSet.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h" // CgsDev::StrStream (streamed assert message)
#include "rw/math/vpu/vector4_operation.h"           // Min / Max / Splat / GetComponent / operators

// ARTIST's __FILE__ for this member of the traffic unity (string 0x820C1A58).
#define CGS_FUZZY_ENVELOPE_SET_ASSERT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Traffic/BrnTrafficFuzzyEnvelopeSet.cpp"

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
        CGS_ASSERT_AT(liEnvelope >= 0, "liEnvelope >= 0", CGS_FUZZY_ENVELOPE_SET_ASSERT_FILE, 62);
        CGS_ASSERT_STREAM_AT(liEnvelope < KI_MAX_ENVELOPES,
                             "Tried to set out-of-range envelope " << liEnvelope
                             << " in envelope set (max " << KI_MAX_ENVELOPES << ")",
                             CGS_FUZZY_ENVELOPE_SET_ASSERT_FILE, 63);

        mAttackStart.SetComponent(liEnvelope, lfAttackStart);
        mDecayStop.SetComponent(liEnvelope, lfDecayStop);
        mAttackGradient.SetComponent(liEnvelope, rw::math::vpu::Reciprocal(lfAttackStop - lfAttackStart));
        mDecayGradient.SetComponent(liEnvelope, rw::math::vpu::Reciprocal(lfDecayStart - lfDecayStop));
    }
}
