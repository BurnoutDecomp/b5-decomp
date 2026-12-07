#ifndef BRN_RACE_BALANCE_H
#define BRN_RACE_BALANCE_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include <cstring>

// =============================================================================
// BrnRaceBalance.h  (OWNING HEADER for BrnProgression::OpponentBalanceData)
//
// The 68-byte AI-balance graph record that ProgressionData::mpaAIBalances points
// at and that ProgressionData::GetInterpolatedAIBalanceGraph returns by value.
// Full layout taken from the DecFIGS DWARF (references/DecFIGS/dwarfdump/
// SharedClasses/Progression/BrnRaceBalance.h:52-89). The X360-baked asserts at
// "..\\..\\..\\SharedClasses\\Progression/BrnRaceBalance.h" lines 144/152/161/170
// originate in the four graph-point accessors below.
//
// RaceBalanceData (Array<OpponentBalanceData,7>) is also attested in this DWARF
// but no function in this batch touches it; add it here when a caller needs it --
// single owner, grow in place.
// =============================================================================

namespace BrnProgression
{
#define CGS_ARTIST_RACE_BALANCE_HEADER "..\\..\\..\\SharedClasses\\Progression/BrnRaceBalance.h"

struct OpponentBalanceData
{
    // DWARF BrnRaceBalance.h:85. Number of points on each catch-up graph.
    static const s32 KI_GRAPH_POINTS = 8;

    // DecFIGS maps Construct's memset to BrnRaceBalance.h:137. ARTIST inlines it at 0x826768AC–0x826768BC.
    void Construct()
    {
        std::memset(this, 0, sizeof(*this));
    }

    void FixUp();
    void FixDown();

    // ARTIST 0x82676908, 0x8267699C, 0x82676A30 and 0x82676A60 attest the four header locations.
    f32 GetAheadTime(s32 liPointIndex) const
    {
        CGS_ASSERT_AT(liPointIndex >= 0 && liPointIndex < KI_GRAPH_POINTS,
                      "liPointIndex>= 0 && liPointIndex < KI_GRAPH_POINTS", CGS_ARTIST_RACE_BALANCE_HEADER, 144);
        return mafAheadGraphPoints[liPointIndex];
    }
    f32 GetBehindTime(s32 liPointIndex) const
    {
        CGS_ASSERT_AT(liPointIndex >= 0 && liPointIndex < KI_GRAPH_POINTS,
                      "liPointIndex>= 0 && liPointIndex < KI_GRAPH_POINTS", CGS_ARTIST_RACE_BALANCE_HEADER, 152);
        return mafBehindGraphPoints[liPointIndex];
    }
    void SetAheadTime(s32 liPointIndex, f32 lfTime)
    {
        CGS_ASSERT_AT(liPointIndex >= 0 && liPointIndex < KI_GRAPH_POINTS,
                      "liPointIndex>= 0 && liPointIndex < KI_GRAPH_POINTS", CGS_ARTIST_RACE_BALANCE_HEADER, 161);
        mafAheadGraphPoints[liPointIndex] = lfTime;
    }
    void SetBehindTime(s32 liPointIndex, f32 lfTime)
    {
        CGS_ASSERT_AT(liPointIndex >= 0 && liPointIndex < KI_GRAPH_POINTS,
                      "liPointIndex>= 0 && liPointIndex < KI_GRAPH_POINTS", CGS_ARTIST_RACE_BALANCE_HEADER, 170);
        mafBehindGraphPoints[liPointIndex] = lfTime;
    }

    // ---- Layout (X360-faithful, 68 bytes) --------------------------------------------------
    f32 mafAheadGraphPoints[KI_GRAPH_POINTS];   // 0x00 (DWARF BrnRaceBalance.h:87)
    f32 mafBehindGraphPoints[KI_GRAPH_POINTS];  // 0x20 (DWARF :88)
    f32 mfCatchUpCutOffRatio;                   // 0x40 (DWARF :89)
};

#undef CGS_ARTIST_RACE_BALANCE_HEADER
}

#endif // BRN_RACE_BALANCE_H
