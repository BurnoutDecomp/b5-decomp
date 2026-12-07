#include "GameSource/World/AI/BrnAIAggressiveness.h"

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT

// BrnAI::Aggressiveness -- the three speed-match setters (SetProximityToSpeedMatch / SetAcclerationRateForSpeedMatch /
// SetTimeForSpeedMatch) are header-inline now: ARTIST's asserts name BrnAIAggressiveness.h (lines 91 / 99 / 107) and stream
// the value (see the header). GetAggressionLevel below is the .cpp member (its assert names the unity path).

namespace BrnAI
{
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
