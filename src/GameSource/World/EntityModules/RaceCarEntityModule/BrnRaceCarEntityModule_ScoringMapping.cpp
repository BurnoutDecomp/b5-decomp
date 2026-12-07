// ============================================================================
// BrnWorld::RaceCarEntityModule -- player-scoring mapping + game-mode-flag query.
//
// This TU bodies the self-contained, fully-asm-grounded slice of the
// class:BrnWorld::RaceCarEntityModule work item:
//   ClearAllActiveRaceCarToPlayerScoringMappings        X360 0x822A3760
//   ClearActiveRaceCarToPlayerScoringMapping            X360 0x822A37C8
//   SetActiveRaceCarForPlayerScoringIndex               X360 0x822A3888
//   CopyActiveRaceCarToPlayerScoringMappingToOutput     X360 0x822A3918
//   GetGameModeFlag                                     X360 0x822A3A20
//
// All five touch only the module's game-mode/scoring tail
// (mxGameModeFlags @+0x18358, maActiveRaceCarForPlayerScoringIndex @+0x187BC) and the
// active-race-car output interface, so they reconstruct cleanly BY NAME without
// modelling the full ~100KB object. The remaining three functions on the work item
// (the whole-object constructor @0x827E5160, GetPlayerRaceCar @0x822BA068, and
// UpdateRaceCarCollisionTagging @0x822D2280) need the full class layout / a not-yet-
// homed vtable'd traffic-density interface and are deliberately NOT bodied here.
//
// The sentinel that marks "this player has no active race car" is
// E_ACTIVE_RACE_CAR_INDEX_COUNT (8) -- the literal the X360 stores (`li r10,8` /
// `li r27,8`), NOT an invented value.
// ============================================================================
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"   // EPlayerScoringIndex
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT

// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form changes the order in which
// the XDK hoists the assert literals.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\BrnRaceCarEntityModule.h"


namespace BrnWorld
{

// X360 0x822A3760. Reset every player-scoring slot to the "no mapping" sentinel
// (E_ACTIVE_RACE_CAR_INDEX_COUNT == 8). The X360 walks the 8-wide array with the
// range-guarded EActiveRaceCarIndex post-increment, which is what fires the
// "leEnumIndex <= E_PLAYER_SCORING_INDEX_COUNT" assert when the index runs past the end.
void RaceCarEntityModule::ClearAllActiveRaceCarToPlayerScoringMappings()
{
    for (s32 liPlayerScoringIndex = 0;
         liPlayerScoringIndex < BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT;
         ++liPlayerScoringIndex)
    {
        maActiveRaceCarForPlayerScoringIndex[liPlayerScoringIndex] =
            E_ACTIVE_RACE_CAR_INDEX_COUNT;
    }
}

// X360 0x822A37C8. Find the (single) player slot currently mapped to
// leActiveRaceCarIndex and reset it to the sentinel. The X360 scans the array for the
// first cell equal to the index; if none matches it falls out of the loop and stores
// nothing. (asm: `cmpw r11,r27` / `beq` -> store 8 at the matching slot.)
void RaceCarEntityModule::ClearActiveRaceCarToPlayerScoringMapping(
    EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_AT(leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID &&
                   leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
               "(leActiveRaceCarIndex<E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_FILE, 1182);

    for (s32 liPlayerScoringIndex = 0;
         liPlayerScoringIndex < BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT;
         ++liPlayerScoringIndex)
    {
        if (maActiveRaceCarForPlayerScoringIndex[liPlayerScoringIndex] == leActiveRaceCarIndex)
        {
            maActiveRaceCarForPlayerScoringIndex[liPlayerScoringIndex] =
                E_ACTIVE_RACE_CAR_INDEX_COUNT;
            return;
        }
    }
}

// X360 0x822A3888. Map one player-scoring slot to an active-race-car slot.
void RaceCarEntityModule::SetActiveRaceCarForPlayerScoringIndex(
    BrnGameState::GameStateModuleIO::EPlayerScoringIndex lePlayerScoringIndex,
    EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_AT(lePlayerScoringIndex >= BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_0 &&
                   lePlayerScoringIndex < BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT,
        "(lePlayerScoringIndex>=BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_0) && (lePlayerScoringIndex<BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT)",
            CGS_ARTIST_FILE, 1203 /* ARTIST 0x822A38C0 */);

    CGS_ASSERT_AT(leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID &&
                   leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex<E_ACTIVE_RACE_CAR_INDEX_COUNT)",
            CGS_ARTIST_FILE, 1205 /* ARTIST 0x822A38EC */);


    maActiveRaceCarForPlayerScoringIndex[lePlayerScoringIndex] = leActiveRaceCarIndex;
}

// X360 0x822A3918 (DWARF BrnRaceCarEntityModule.h:1221, local lePlayerScoringIndex at :1223). Copy the
// whole player-scoring mapping into the active-race-car output interface: one SetActiveRaceCarIndex per
// slot, its value read through GetActiveRaceCarFromPlayerScoringIndex. ARTIST inlines both accessors
// (the module's own :1215 assert, then the interface's :769 / :771 asserts) and the typed loop's postfix
// operator++ (BrnGameStateSharedEnums.h:155).
void RaceCarEntityModule::CopyActiveRaceCarToPlayerScoringMappingToOutput(
    BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpOutputInterface)
{
    for (BrnGameState::GameStateModuleIO::EPlayerScoringIndex lePlayerScoringIndex =
             BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         lePlayerScoringIndex < BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT;
         lePlayerScoringIndex++)
    {
        lpOutputInterface->SetActiveRaceCarIndex(
            lePlayerScoringIndex,
            GetActiveRaceCarFromPlayerScoringIndex(lePlayerScoringIndex));
    }
}

// X360 0x822A3A20. (mxGameModeFlags & lxFlagMask) != 0. The X360 loads the flags with a
// 64-bit `ldx` and ANDs with the (64-bit) mask argument; DWARF BrnRaceCarEntityModule.h:887
// declares it const taking uint64_t.
bool RaceCarEntityModule::GetGameModeFlag(u64 lxFlagMask) const
{
    return (mxGameModeFlags & lxFlagMask) != 0;
}

}   // namespace BrnWorld

#undef CGS_ARTIST_FILE
