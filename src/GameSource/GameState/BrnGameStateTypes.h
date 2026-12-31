#pragma once

#include "types.hpp"
#include "SharedClasses/BrnSharedConstants.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (operator++ range guard)

// Owning header for BrnGameState::LandmarkIndex.
//
// Reconstructed from the DecFIGS DWARF (references/DecFIGS/dwarfdump/GameSource/
// GameState/BrnGameStateTypes.h and the _compile/BrnGameStateScoringAndModesUnity.cpp
// body dump), which is authoritative for the shape. The DWARF shows LandmarkIndex is a
// real class -- a thin wrapper over a signed 16-bit trigger-region index -- NOT the
// `typedef u32 LandmarkIndex` stub that previously sat in
// GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h. That stub has been
// removed; this header is now the single owner of the type.
//
// SCOPE (MINIMAL): the canonical BrnGameStateTypes.h also declares several enums
// (EModulePreparedForInvite, StuntElementType, EShowtimeBehaviour, EStuntType, EOnlineAwardID,
// EActiveRoadRule), the `RoamingSections` CgsArray typedef, and the K_INVALID_LANDMARK /
// K_MULTIPLE_LANDMARKS sentinels. None of those are touched by
// BrnGameState::OfflineGameMode::SelectRandomDestinations, which only CONSTRUCTS a LandmarkIndex
// from a 32-bit region index (DWARF body: the int32 ctor is invoked from the value returned by
// BrnTrigger::TriggerRegion::GetRegionIndex()). So only the class itself is declared here. The
// integrator can grow this header with the enums/typedef when a TU that needs them is reconstructed
// -- this is the single owner, do not fork.

namespace BrnGameState
{

// Per-player end-of-event online award id (DWARF BrnGameStateTypes.h:86). The award table on
// BaseOnlineModeScoring (maOnlineAwards[8]) stores one of these per slot; the online-mode scorers
// reset every slot to E_ONLINE_AWARD_INVALID in ClearData. Values are X360-authoritative (the
// award priority/rating tables in BrnBaseOnlineModeScoring.cpp index by these). This is the single
// owner (DWARF home BrnGameStateTypes.h); grow here, do not fork.
enum EOnlineAwardID : s32
{
    E_ONLINE_AWARD_INVALID                     = -1,
    E_ONLINE_AWARD_START                       = 0,
    E_ONLINE_AWARD_RACE_WINNER                 = 0,
    E_ONLINE_AWARD_TAKEDOWNS_FOR               = 1,
    E_ONLINE_AWARD_TAKEDOWNS_AGAINST           = 2,
    E_ONLINE_AWARD_MOST_CRASHES                = 3,
    E_ONLINE_AWARD_FASTEST_LAP                 = 4,
    E_ONLINE_AWARD_SHORTEST_DISTANCE           = 5,
    E_ONLINE_AWARD_LONGEST_DISTANCE            = 6,
    E_ONLINE_AWARD_LONGEST_TIME_IN_FIRST_PLACE = 7,
    E_ONLINE_AWARD_LONGEST_TIME_IN_LAST_PLACE  = 8,
    E_ONLINE_AWARD_TIME_SPENT_BOOSTING         = 9,
    E_ONLINE_AWARD_LONGEST_DRIFT               = 10,
    E_ONLINE_AWARD_COUNT                       = 11,
};

// Which road-rule contest is currently active (DWARF BrnGameStateTypes.h:104). The GUI
// burnout-skills manager reads it (BrnGui::BurnoutSkillsManager::SetRoadRuleMode, X360
// @0x824F9F30) to switch its showing-type into the dedicated road-rule slot and lock the
// displayed skill to the road-rule TIME (12) or CRASH (13) record. The X360 switch maps
// NONE -> back to auto-rotate, OFFLINE/ONLINE_TIME -> skill 12, OFFLINE/ONLINE_CRASH ->
// skill 13, which pins these values. This is the single owner (DWARF home); grow here, do
// not fork.
enum EActiveRoadRule : s32
{
    E_ACTIVE_ROAD_RULE_NONE          = 0,
    E_ACTIVE_ROAD_RULE_OFFLINE_TIME  = 1,
    E_ACTIVE_ROAD_RULE_ONLINE_TIME   = 2,
    E_ACTIVE_ROAD_RULE_OFFLINE_CRASH = 3,
    E_ACTIVE_ROAD_RULE_ONLINE_CRASH  = 4,
    E_ACTIVE_ROAD_RULE_COUNT         = 5,
};

// Stunt classification id (DWARF BrnGameStateTypes.h:58). Identifies the kind of stunt the
// stunt-mode scorer is rating/scoring. The first 15 values (E_STUNT_TYPE_SPIN .. _COUNT) are the
// real per-stunt categories that index StuntModeScoring::mStuntTypeInfo[E_STUNT_TYPE_COUNT]; the
// values past _COUNT are rating/error sentinels and packed bit-mask aliases the scorer ORs into
// its muStuntTypesInProgress field. Values are X360-authoritative. This is the single owner
// (DWARF home BrnGameStateTypes.h); grow here, do not fork.
enum EStuntType : s32
{
    E_STUNT_TYPE_INVALID          = -1,
    E_STUNT_TYPE_SPIN             = 0,
    E_STUNT_TYPE_BARREL_ROLL      = 1,
    E_STUNT_TYPE_AIR              = 2,
    E_STUNT_TYPE_DRIFT            = 3,
    E_STUNT_TYPE_SUPER_JUMP       = 4,
    E_STUNT_TYPE_SUPER_SMASH      = 5,
    E_STUNT_TYPE_BILLBOARD        = 6,
    E_STUNT_TYPE_BURNOUT          = 7,
    E_STUNT_TYPE_BOOST            = 8,
    E_STUNT_TYPE_REVERSE_DRIVING  = 9,
    E_STUNT_TYPE_HANDBRAKE_TURN   = 10,
    E_STUNT_TYPE_POWER_PARK       = 11,
    E_STUNT_TYPE_CRASH_FINISH     = 12,
    E_STUNT_TYPE_PROP             = 13,
    E_STUNT_TYPE_REVERSE_TAKEOFF  = 14,
    // ARTIST counts 18 (0x8232D410..0x8232D42C: the assert that prints "leEnumIndex <= E_STUNT_TYPE_COUNT" compares
    // with 0x12); the PS3 build has 15.
    E_STUNT_TYPE_COUNT            = 18,
    E_STUNT_TYPE_ERROR_REPETITION = 15,
    E_STUNT_TYPE_ERROR_CRASHED    = 16,
    E_STUNT_TYPE_RATING_GOOD      = 17,
    E_STUNT_TYPE_RATING_AWESOME   = 18,
    E_STUNT_TYPE_NON_REPEATABLE   = 776,
    E_STUNT_TYPE_MAJOR            = 7927,
    E_STUNT_TYPE_ERRORS           = 98304,
};

// Range-guarded postfix increment (BrnGameStateTypes.h:174, "leEnumIndex <= E_STUNT_TYPE_COUNT"), inlined by
// the stunt scorers' per-type loops (e.g. StuntModeScoringOnline::CalculateChainedMultipliers 0x8232D410..0x8232D42C:
// `addi r31,r31,1 ; cmpwi r31,0x12 ; ble`, then the assert on line 0xAE). ARTIST's enum counts 18 stunt types here
// (the loops compare 0x12).
inline EStuntType operator++(EStuntType& leEnumIndex, int)
{
    const EStuntType leOldEnumIndex = leEnumIndex;
    leEnumIndex = static_cast<EStuntType>(static_cast<s32>(leEnumIndex) + 1);
    CGS_ASSERT_AT(leEnumIndex <= E_STUNT_TYPE_COUNT, "leEnumIndex <= E_STUNT_TYPE_COUNT",
                  "..\\..\\..\\GameSource\\GameState/BrnGameStateTypes.h", 174);
    return leOldEnumIndex;
}

// How the showtime (crash-mode) bounce is driven (DWARF BrnGameStateTypes.h:139). Held by
// GameStateModule::meShowtimeBehaviour (X360 +284480) and forwarded to the physics side as the
// 4-byte payload of game action 138 (E_ACTION_TOGGLE_SHOWTIME_BEHAVIOUR), whose consumer is
// VehicleManager::SetShowtimeBehaviour -- and THAT function asserts the value is < 3, which is the
// X360 attestation of E_SHOWTIME_MODE_COUNT. GameStateModule::Construct @0x82380388 seeds the
// member to 2 (`*(a1 + 284480) = 2`) and UpdateShowtimeMode @0x82380EF8 cycles it
// `(x + 1) % 3` each time the debug toggle byte at +284512 is set.
// ⭐ ShouldStartShowtimeMode @0x82356B18 REFUSES while this is E_SHOWTIME_MODE_OFF -- that is the
// "showtime is switched off" gate, and the console's own seed of 2 is what keeps it open.
// This is the single owner (DWARF home BrnGameStateTypes.h); grow here, do not fork.
enum EShowtimeBehaviour : s32
{
    E_SHOWTIME_MODE_OFF        = 0,
    E_SHOWTIME_MODE_ON         = 1,
    E_SHOWTIME_MODE_ON_SIXAXIS = 2,
    E_SHOWTIME_MODE_COUNT      = 3,
};

// The modules that report ready for an invite (DWARF BrnGameStateTypes.h:80).
enum EModulePreparedForInvite
{
    E_MODULE_PREPARED_FOR_INVITE_GAME_STATE = 0,
    E_MODULE_PREPARED_FOR_INVITE_NETWORK    = 1,
    E_MODULE_PREPARED_FOR_INVITE_COUNT      = 2,
};

// Stunt-element classification id (DWARF BrnGameStateTypes.h:58). Identifies the kind of
// world stunt element (a jump/smash/billboard trigger) that the stunt sub-systems
// complete and the action queue reports. DealWithStunt (X360 0x8232CEB0) uses this as the
// WorldStuntAction discriminant -- it branches on JUMP(0)/SMASH(1)/BILLBOARD(2) and asserts
// "Unknown world stunt type." for any value >= COUNT(3). Values are X360-attested by that
// branch. This is the single owner (DWARF home BrnGameStateTypes.h); grow here, do not fork.
// NB: declared WITHOUT a fixed underlying type to stay compatible with the existing opaque
// `enum StuntElementType;` forward declarations in BrnStuntManager.h /
// BrnStuntManagerDebugComponent.h (a fixed-underlying-type definition would clash with those).
enum StuntElementType
{
    E_STUNT_ELEMENT_TYPE_JUMP      = 0,
    E_STUNT_ELEMENT_TYPE_SMASH     = 1,
    E_STUNT_ELEMENT_TYPE_BILLBOARD = 2,
    E_STUNT_ELEMENT_TYPE_COUNT     = 3,
};

// DWARF BrnGameStateTypes.h:203 (declared with the enum). Header-inline with no ARTIST copy:
// GameStats::Construct 0x82355010 inlines its range assert ("leEnumIndex <=
// E_STUNT_ELEMENT_TYPE_COUNT", this header, line 98).
inline StuntElementType operator++(StuntElementType& leEnumIndex, int)
{
    const StuntElementType leOldEnumIndex = leEnumIndex;
    leEnumIndex = static_cast<StuntElementType>(static_cast<s32>(leEnumIndex) + 1);
    CGS_ASSERT_AT(leEnumIndex <= E_STUNT_ELEMENT_TYPE_COUNT, "leEnumIndex <= E_STUNT_ELEMENT_TYPE_COUNT",
                  "..\\..\\..\\GameSource\\GameState/BrnGameStateTypes.h", 98);
    return leOldEnumIndex;
}

// X360-attested handle type (DWARF BrnGameStateTypes.h:57). A 2-byte signed wrapper over
// a trigger-region index. SelectRandomDestinations builds one of these from the s32 it
// gets out of TriggerRegion::GetRegionIndex() and stores it through its output array.
class LandmarkIndex
{
public:

    inline
    LandmarkIndex() {}

    // DWARF BrnGameStateTypes.h:67 -- explicit, takes the region index as a 32-bit int and
    // narrows it to the 16-bit store. This is the ctor OfflineGameMode invokes.
    explicit inline
    LandmarkIndex(s32 lTriggerRegionIndex);

    // DWARF BrnGameStateTypes.h:70 -- implicit conversion back to the 32-bit region index.
    inline operator s32() const;

private:

    // DWARF BrnGameStateTypes.h:74 -- the sole data member; sizeof(LandmarkIndex) == 2.
    s16 mTriggerRegionIndex;

};

// DWARF BrnGameStateTypes.h:78/79 (`static const LandmarkIndex X = LandmarkIndex(n)`). One
// internal-linkage object per unity TU: ARTIST reads the 0xFFFF / 0xFFFE half-words from .data
// 0x82CDB7D4 / 0x82CDB7D8 in BrnModeManager.cpp's ClearLandmarkAndFinishLineData (0x823285C0),
// PlayerTriggersLandmark (0x82311A8C) and StartModeIntro, and from 0x82F25440 in the GUI unity.
static const LandmarkIndex K_INVALID_LANDMARK = LandmarkIndex(-1);
static const LandmarkIndex K_MULTIPLE_LANDMARKS = LandmarkIndex(-2);


inline
LandmarkIndex::LandmarkIndex(s32 lTriggerRegionIndex)
{
    mTriggerRegionIndex = static_cast<s16>(lTriggerRegionIndex);
}


inline
LandmarkIndex::operator s32() const
{
    return static_cast<s32>(mTriggerRegionIndex);
}

}
