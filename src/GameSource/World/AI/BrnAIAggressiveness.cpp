#include "GameSource/World/AI/BrnAIAggressiveness.h"

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT

// BrnAI::Aggressiveness -- the three speed-match setters (SetProximityToSpeedMatch / SetAcclerationRateForSpeedMatch /
// SetTimeForSpeedMatch) are header-inline now: ARTIST's asserts name BrnAIAggressiveness.h (lines 91 / 99 / 107) and stream
// the value (see the header). GetAggressionLevel below is the .cpp member (its assert names the unity path).

namespace BrnAI
{
    // DWARF BrnAIAggressiveness.cpp:54; no ARTIST copy, inlined in AICar::OnModeStart (0x8277BEA0 `stb 1,0x1410`).
    bool Aggressiveness::Prepare()
    {
        mbAggressionLevelSet = true;
        return true;
    }

    // DWARF BrnAIAggressiveness.cpp:70; no out-of-line copy in ARTIST, inlined at every call site
    // (AICar::Reset 0x8279297C, OnModeStart 0x8277BEC8 / 0x8277BF60, SetRoadRageMadness 0x8276ECCC).
    void Aggressiveness::SetAggression(f32 lfAggressionLevel)
    {
        mfAggressionLevel    = lfAggressionLevel;   // stfs +0x00
        mbAggressionLevelSet = true;                // stb 1,+0x04
    }

    // @0x82766A80 -- return the cached aggression level (mfAggressionLevel, this+0x00).
    // The X360 asserts the level has been set first: it reads mbAggressionLevelSet
    // (lbz 4(r28)) and, when clear, streams "Aggression levels need to be set up\n" into
    // the assert buffer (CgsDev::StrStream into gpcMessageBuffer) and fires the baked
    // assert (BrnAIAggressiveness.cpp:86). Then it loads and returns the float at +0x00
    // (lfs f1, 0(r28)) regardless. CGS_ASSERT folds the Begin/Stream/Fire/End sequence and
    // forwards the message directly (dropping the StrStream and the baked d:\p4 file/line).
    // Called by AIAggression::DecideToAttack / GetMaxOvertakeSpeed / StopAttacking and the
    // AIDebugComponent state-table draws.
    f32 Aggressiveness::GetAggressionLevel() const
    {
        CGS_ASSERT_STREAM_AT(mbAggressionLevelSet, "Aggression levels need to be set up\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnAIAggressiveness.cpp", 86);
        return mfAggressionLevel;
    }
}
