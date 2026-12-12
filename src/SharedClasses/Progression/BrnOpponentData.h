#ifndef BRN_OPPONENT_DATA_H
#define BRN_OPPONENT_DATA_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // CgsID
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (GetCarOpponent's bounds assert)

// ARTIST's baked header path (0x820229D8).
#ifndef BRN_OPPONENT_DATA_ASSERT_FILE
#define BRN_OPPONENT_DATA_ASSERT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\progression\\BrnOpponentData.h"
#endif

// =============================================================================
// BrnOpponentData.h  (OWNING HEADER for BrnProgression::CarOpponent / CarOpponentSet)
//
// DWARF home: SharedClasses/Progression/BrnOpponentData.h. A CarOpponentSet is the per-car,
// per-rank table of AI opponents the race setup pulls from. This is a MINIMAL OWNING SLICE:
// the full DWARF data layout (so ProgressionData::FindCarOpponentSet lands mPlayerCarId at
// byte +0x80, miRank at +0x88 and the 144-byte stride lines up by name) plus the GetRank /
// GetPlayerCarId accessors that lookup reads. The remaining attested API is declared-only;
// bodies land with the OpponentData TU. Single owner -- grow here, do not fork.
//
// LAYOUT is X360-faithful (DWARF BrnOpponentData.h). CarOpponent is a CgsID + s32; CgsID's
// 8-byte alignment pads it to a 16-byte stride, so maCarOpponents[8] occupies 0x00..0x7F and
// the trailing scalars follow (mPlayerCarId 0x80, miRank 0x88, miOpponentCount 0x8C ->
// sizeof 0x90 == 144).
// =============================================================================

namespace BrnProgression
{

struct CarOpponent
{
    CgsID GetCarId() const { return mCarId; }
    s32   GetPersonalityIndex() const { return miPersonalityIndex; }

    // ---- Remaining attested API (bodies in the OpponentData TU; declaration-only) ----
    void  Construct(CgsID lCarId, s32 liPersonalityIndex);
    void  FixDown();
    void  FixUp();

private:
    CgsID mCarId;               // 0x00 (DWARF BrnOpponentData.h:67)
    s32   miPersonalityIndex;   // 0x08 (DWARF :68)
};

struct CarOpponentSet
{
    // DWARF BrnOpponentData.h:31. Maximum opponents in a set.
    static const s32 KI_MAXIMUM_NUMBER_OF_CAR_OPPONENTS = 8;

    // X360 ProgressionData::FindCarOpponentSet reads these two fields.
    CgsID GetPlayerCarId() const { return mPlayerCarId; }
    s32   GetRank() const { return miRank; }

    // ---- Remaining attested API (bodies in the OpponentData TU; declaration-only) ----
    void               Construct(CgsID lPlayerCarId, s32 liRank, s32 liOpponentCount);
    void               SetCarOpponent(s32 liIndex, const CarOpponent* lpCarOpponent);

    // DEFINED INLINE (DWARF BrnOpponentData.h:110 / :113, no .cpp entry): the X360 emits NO call for either, at
    // GameStateModule::OnPlayerCarChange @0x82396B88 or ModeManager::SetupOpponentData @0x82329348. GetCarOpponent
    // carries the bounds assert ARTIST fires at the call sites (`li r5,0xE0` at 0x82396CA0, the header's line 224)
    // under the header's own path (0x820229D8); callers must not restate it.
    // ⚠️ FLAG: if the OpponentData TU later recovers out-of-line bodies for these two, move them
    // there and delete these -- do not end up with both.
    const CarOpponent* GetCarOpponent(s32 liCarOpponentIndex) const
    {
        CGS_ASSERT_AT(liCarOpponentIndex >= 0 && liCarOpponentIndex < miOpponentCount,
                      "liCarOpponentIndex >= 0 && liCarOpponentIndex < miOpponentCount",
                      BRN_OPPONENT_DATA_ASSERT_FILE, 224);
        return &maCarOpponents[liCarOpponentIndex];
    }
    s32                GetOpponentCount() const          { return miOpponentCount; }

private:
    CarOpponent maCarOpponents[KI_MAXIMUM_NUMBER_OF_CAR_OPPONENTS]; // 0x00 (DWARF :116)
    CgsID       mPlayerCarId;                                       // 0x80 (DWARF :117)
    s32         miRank;                                             // 0x88 (DWARF :118)
    s32         miOpponentCount;                                    // 0x8C (DWARF :119)
};

}

#endif // BRN_OPPONENT_DATA_H
