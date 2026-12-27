#pragma once

// The two shared-constant headers are included here and the rest are reached through BrnAICar.h. The order is ARTIST's:
// BrnGameStateScoringAndModesUnity's start-up table runs these headers' constants in this sequence (0x82CD04CC..0x82CD0584).
#include "SharedClasses/BrnSharedConstants.h"
#include "GameSource/World/BrnWorldSharedConstants.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "BrnCommonTypes.h"                                   // Vector3, CgsID
#include "GameShared/GameClasses/Containers/CgsArray.h"       // Array<T, N>
#include "GameSource/GameState/BrnGameStateSharedIO.h"        // GameStateModuleIO::EGameModeType
#include "GameSource/GameState/BrnCheckpointData.h"           // BrnGameState::CheckpointData (real, single owner)
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"   // BrnNetwork::NetworkPlayerID
#include "SharedClasses/Progression/BrnRaceEventData.h"       // BrnProgression::RaceEventData (real, single owner)
#include "SharedClasses/Progression/BrnProgressionRankData.h" // BrnProgression::ProgressionRankData (real, single owner)
#include "GameSource/GameState/BrnOpponentData.h"             // BrnGameState::OpponentData (real, single owner; 112 B)
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"       // BrnTraffic::LightTriggerId (the traffic-light trigger handle)
#include "GameSource/Math/BrnMathUtils.h"                     // BrnMath::IsNormal (AddStartLocation's own guard)

// The file string the header's inline members bake into their asserts (ARTIST 0x82025... aDP4B5MainBurno_37, the one
// StartGameModeParams::Construct's assert also reads).
#define CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\ModeManager/GameModes/BrnGameModeParams.h"

// =============================================================================
// BrnGameModeParams.h  (MERGED OWNING HEADER)
//
// Consolidated from the GameModeParams worker (full DWARF-faithful layout of
// BrnGameState::GameModeParams + StartLocation + EGameModeStartMechanism) and the
// RaceMode worker (StartGameModeParams facade + the GameModeParams setters/accessors
// RaceMode::Start uses + BrnProgression::ProgressionRankData / RaceEventData + the
// ScoringSystem forward decl). Where the two overlapped (EGameModeStartMechanism,
// LightTriggerId, the EGameModeType enum, the KU_FLAG_* table) the single authoritative
// copy from the full-layout version is kept and the facade's duplicate dropped.
//
// The layouts and member names/types are taken from the DecFIGS DWARF for this exact
// source path (references/DecFIGS/dwarfdump/.../BrnGameModeParams.h).
//
// METHOD DECLARATIONS ARE GATED ON THE X360 LEDGER. The X360 2007-02 ARTIST build attests
// only six GameModeParams methods as standalone functions (Construct, GetCheckpointCount,
// GetFlag, GetStartDirection, GetStartLocationCount, GetStartPosition). The Set* mutators /
// GetNumRivals that RaceMode::Start drives were INLINED in the X360 build (they have no own
// address in the ledger), so they are modelled here as inline accessors over the named
// members -- not as further attested functions. The remaining ~30 DWARF methods are PS3-only
// drift and are deliberately left out (see "DWARF supplies names; the X360 ledger decides what
// exists" in AGENTS.md).
//
// LAYOUT NOTE: the data members follow the DWARF member list in source order (DWARF
// authoritative for names/types). Exact byte offsets are NOT X360-faithful on the x64 PC gate
// (Vector3 is a 16-byte SIMD type and the array element strides differ from the console) --
// semantic parity is by named members, not by byte offset (AGENTS.md).
// =============================================================================

// ScoringSystem is the third (unused) RaceMode::Start parameter (DWARF: ScoringSystem*).
// RaceMode::Start never dereferences it, so an incomplete type is sufficient. Real home: the
// scoring-system TU. Declared at BrnGameState scope below.

// ---------------------------------------------------------------------------------------------
// BrnProgression::ProgressionRankData -- THE STAND-IN IS RETIRED (stuntrace waveB MOUNT-CLOSURE
// round, 2026-08-26). What stood here was a member-less, body-less class with eleven declared
// accessors and no layout; eleven of the 63 unresolved externals the wave-B event-core mount
// measured were exactly those accessors, and nothing in the tree could ever have defined them
// because no TU knew where a single one of its fields lived.
//
// The record now has ONE real owner: SharedClasses/Progression/BrnProgressionRankData.h
// (#included above). It carries the full DWARF-faithful 112-byte layout with a sizeof pin, and
// every one of the eleven accessors is an INLINE body over its named member -- which is the
// faithful shape, because the X360 ledger attests no standalone symbol for any of them (they
// were header-inline on the console; RaceMode::Start reads rank+0x00 / +0x24 / +0x5C with bare
// `lfs` / `lbz` and no call). The owning header states all four layout witnesses.
//
// Per-event progression record. RaceMode::Start reads the start/add rival counts out of it.
// The former 2-method RaceEventData stub here is RETIRED for the same reason: BrnProgression::
// RaceEventData has a single complete owner (SharedClasses/Progression/BrnRaceEventData.h,
// included above), which declares GetStartRivalCount/GetAddRivalCount among its attested API.
// (ODR -- one owner; same pattern as the retired CheckpointData stub above.)
// ---------------------------------------------------------------------------------------------

// Forward decl for StartGameModeParams::mpPlayerCarVehicleListEntry / SetPlayerVehicleGamePlayData.
// Real home: BrnResource vehicle-list TU. Used only by-pointer here.
namespace BrnResource { struct VehicleListEntry; }

namespace BrnGameState
{
// ---------------------------------------------------------------------------
// Minimal stubs for dependency types that are not yet reconstructed in b5-decomp/src.
// These stand in for the real owning headers so the value types have a complete layout
// under the compile gate; the consolidation step swaps in the reconstructed types. Each is
// listed in deps_stubbed. (EGameModeType is NOT stubbed -- the real GameStateModuleIO enum
// from BrnGameStateSharedIO.h is wired in below.)
// ---------------------------------------------------------------------------
// NOTE: LandmarkIndex is NOT defined here. It used to be a `typedef u32 LandmarkIndex`
// stub at this spot, but it is a real wrapper class now owned by
// GameSource/GameState/BrnGameStateTypes.h (the GameStateTypes reconstruction). This
// header never uses LandmarkIndex in any member, so the stub is simply removed rather
// than re-pointed; consumers that need the handle (e.g. BrnOfflineGameMode) include the
// owning header directly. Do not re-add a stub here — there is one owner.
using BrnTraffic::LightTriggerId;           // DWARF BrnTraffic::LightTriggerId (BrnTrafficLightTrigger.h:55)

enum EDistrict_Stub          { E_DISTRICT_STUB = 0 };           // stub: BrnWorld::EDistrict
enum ERouteFindingStyle_Stub { E_ROUTEFINDINGSTYLE_STUB = 0 };  // stub: BrnAI::ERouteFindingStyle
enum EAISpeedSelMethod_Stub  { E_AISPEEDSEL_STUB = 0 };         // stub: BrnAI::EAISpeedSelectionMethod
enum EAStarDistFunc_Stub     { E_ASTARDIST_STUB = 0 };          // stub: BrnAI::AStarDistanceFunction
enum EGlobalRaceCarIndex_Stub { E_GLOBALRACECARINDEX_STUB = 0 };// stub: EGlobalRaceCarIndex
enum EBoostType_Stub         { E_BOOSTTYPE_STUB = 0 };          // stub: BrnNetwork::EBoostType
enum EPlayerTeam_Stub        { E_PLAYERTEAM_STUB = 0 };         // stub: GameStateModuleIO::EPlayerTeam


// CheckpointData / OpponentData are reconstructed by their own TUs; only their sizes matter
// for the array members embedded by value here. Modelled as opaque fixed-size blobs so
// GameModeParams keeps a complete layout. Replaced at consolidation with the real types.
// CheckpointData stub retired: the real BrnGameState::CheckpointData is now its single owner
// (BrnCheckpointData.h, included above; 44-byte stride preserved, so GameModeParams' layout is unchanged).
// OpponentData stub RETIRED 2026-09-02 (rival-spawn wave R): the real 112-byte
// BrnGameState::OpponentData (BrnOpponentData.h, included above) is the single owner. The
// 48-byte blob that stood here was never the console's record -- Array<OpponentData,7>::Append
// @0x82317D90 strides by 112 -- so every element after the first landed in the wrong place.

// Forward-only handle for the third RaceMode::Start parameter (DWARF: ScoringSystem*).
class ScoringSystem;

// ---------------------------------------------------------------------------
// EGameModeStartMechanism - owned by this header (DWARF BrnGameModeParams.h:41). How a mode
// hands control to the player at the start line.
// ---------------------------------------------------------------------------
enum EGameModeStartMechanism
{
    E_GAMEMODESTARTMECHANISM_DEFAULT               = 0,
    E_GAMEMODESTARTMECHANISM_SPIN_WHEELS_ANYWHERE  = 1,
    E_GAMEMODESTARTMECHANISM_SPIN_WHEELS_AT_LIGHTS = 2,
    E_GAMEMODESTARTMECHANISM_OVERTAKE_RIVAL        = 3,
    E_GAMEMODESTARTMECHANISM_COUNT                 = 4
};

// ---------------------------------------------------------------------------
// StartLocation - owned by this header (DWARF BrnGameModeParams.h:55). A single grid slot:
// where a car spawns and which way it faces. 32 bytes on the console (two 16-byte SIMD
// vectors), confirmed by Array<StartLocation,8>::Ge returning (32 * index + base).
// ---------------------------------------------------------------------------
struct StartLocation
{
    Vector3 mPosition;
    Vector3 mDirection;
};

// ===========================================================================
// GameModeParams - the per-event parameter block the mode manager fills in and hands to the
// world/AI/traffic modules. A plain value type (no vtable).
// ===========================================================================
class GameModeParams
{
public:
    // -- Flag bits (DWARF BrnGameModeParams.h:344-379). 64-bit flag word. --
    static const u64 KU_FLAG_SET_CARS_TO_START_GRID            = 0x1ull;
    static const u64 KU_FLAG_REMOVE_RIVALS_FROM_WORLD          = 0x2ull;
    static const u64 KU_FLAG_DISABLE_CRASH_CLEAN_UP            = 0x4ull;
    static const u64 KU_FLAG_ENABLE_EASY_CRASHING              = 0x8ull;
    static const u64 KU_FLAG_PLAYER_MUST_BE_CRASHING           = 0x10ull;
    static const u64 KU_FLAG_WRAP_AI_CARS_WHEN_OUT_OF_RANGE    = 0x20ull;
    static const u64 KU_FLAG_DISABLE_TRAFFIC_SWERVING          = 0x40ull;
    static const u64 KU_FLAG_SET_DIRECTOR_TO_CRASH_MODE_AFTER_INTRO = 0x80ull;
    static const u64 KU_FLAG_ALLOW_CRASH_PLAY_CONTROLS         = 0x100ull;
    static const u64 KU_FLAG_USE_SHOWTIME_VEHICLE_BEHAVIOUR    = 0x200ull;
    static const u64 KU_FLAG_CAR_SELECT_ALLOWED                = 0x400ull;
    static const u64 KU_FLAG_CLEAR_NEARBY_TRAFFIC              = 0x800ull;
    static const u64 KU_FLAG_HARDCORE_TRAFFIC_SWERVING         = 0x1000ull;
    static const u64 KU_FLAG_HAS_ROUTE                         = 0x2000ull;
    static const u64 KU_FLAG_AI_DRIVE_BY_START                 = 0x4000ull;
    static const u64 KU_FLAG_USE_RACE_BALANCING                = 0x8000ull;
    static const u64 KU_FLAG_SET_ALL_CARS_TO_STARTING_AI_CONTROL = 0x10000ull;
    static const u64 KU_FLAG_DISABLE_TRAFFIC_RESET             = 0x20000ull;
    static const u64 KU_FLAG_RAPID_CRASHES                     = 0x40000ull;
    static const u64 KU_FLAG_TRAFFIC_CHECKING_NOT_ALLOWED      = 0x80000ull;
    static const u64 KU_FLAG_DISABLE_UPCOMING_ROAD_SIGNS       = 0x100000ull;
    static const u64 KU_FLAG_DISABLE_AFTERTOUCH_TDS            = 0x200000ull;
    static const u64 KU_FLAG_DISABLE_ALL_TDS                   = 0x400000ull;
    static const u64 KU_FLAG_DISABLE_CRASH_EXTENSIONS          = 0x800000ull;
    static const u64 KU_FLAG_LIMITED_CRASH_EXTENSIONS          = 0x1000000ull;
    static const u64 KU_FLAG_SHORT_CRASH_TIME                  = 0x2000000ull;
    static const u64 KU_FLAG_ROLLING_START                     = 0x4000000ull;
    static const u64 KU_FLAG_DONUT_START                       = 0x8000000ull;
    static const u64 KU_FLAG_EASY_SMASH_PROPS                  = 0x10000000ull;
    static const u64 KU_FLAG_USES_NAVIGATION                   = 0x20000000ull;
    static const u64 KU_FLAG_AI_PERSISTENT_DAMAGE              = 0x40000000ull;
    static const u64 KU_FLAG_AI_RESET_ON_TRACK_BEHIND          = 0x80000000ull;
    static const u64 KU_FLAG_DISABLE_PROP_PROGRESSION          = 0x100000000ull;
    static const u64 KU_FLAG_ENFORCE_SOFT_TAKEDOWNS            = 0x200000000ull;
    static const u64 KU_FLAG_SET_OPPONENTS_TO_COPS             = 0x400000000ull;
    static const u64 KU_FLAG_ALLOW_REVENGE_TAKEDOWNS           = 0x800000000ull;

    // The DWARF spells the embedded fixed arrays as Array<T, N>.
    typedef CgsContainers::Array<StartLocation, 8u>        StartLocationArray;
    typedef CgsContainers::Array<CheckpointData, 16u>      CheckpointDataArray;
    typedef CgsContainers::Array<OpponentData, 7u>         OpponentDataArray;   // DWARF :140 (7 == BrnWorld::KI_MAX_RIVALS_IN_MODE)

    // ---- X360-attested standalone methods (the only six in the ledger) -----------------
    // Construct: reset every field to its "no event" default. Takes the real
    // GameStateModuleIO::EGameModeType (wired in from BrnGameStateSharedIO.h; RaceMode::Start
    // threads StartGameModeParams::GetGameModeType() straight into it).
    void    Construct(GameStateModuleIO::EGameModeType leGameModeType);

    // DWARF h:391, header-inline (AIModule::OnModeStart 0x82791E90 inlines it; 0x822B1F00 is the shared copy).
    s32     GetCheckpointCount() const { return maCheckpointDataArray.GetLength(); }

    // ===========================================================================================
    // [stuntrace waveB fix round, 2026-08-26] THE CHECKPOINT PAIR. This class published only
    // GetCheckpointCount() while its SIBLING StartGameModeParams published AddCheckpoint (:369) and
    // GetCheckpointData (:392) over the identical Array<CheckpointData,16>. That asymmetry is what
    // parked SetUpCheckPointsForGameMode's publish leg AND SetupPathfinding's block-section copy AND
    // all of SetupCheckpointDistricts -- so a RACE / MARKED_MAN / BURNING_ROUTE event starts with an
    // EMPTY checkpoint array today. Both are DWARF-attested for GameModeParams itself (dwarfdump
    // .../BrnGameModeParams.h:388 and :395/:399) and X360-INLINED at every call site, hence
    // declare-only here like the rest of this class:
    //   * AddCheckpoint -- ModeManager::SetUpCheckPointsForGameMode @0x82328BC8 emits it as
    //     CheckpointData::Construct + Array<CheckpointData,16>::Append @0x82317B30 on params+0x260.
    //   * GetCheckpointData -- Array<CheckpointData,16>::GetIt @0x8231A7D8 on params+0x260; that
    //     Array helper OWNS the CgsArray.h:336/:338 constructed/bounds asserts, so call sites must
    //     NOT restate them. Also asm-pinned from ModeManager::Construct's
    //     `Array<CheckpointData,16>::GetItem(this+34272, 0)` @0x82340858 (mCurrentGameModeParams+608
    //     == +0x260, bounds-checked against the count word at base+704 == 16*44).
    // [!] GetCheckpoints() (the whole-array form, StartGameModeParams' :393 twin) is deliberately
    // NOT added: CheckpointDataArray is a PRIVATE typedef on this class, so a public accessor
    // returning it would be unusable by name at any call site. Promote the typedef first if a
    // consumer really needs the array rather than an element.
    // Header-inline (DWARF :388/:395/:399; ARTIST holds no standalone copy of any of the three:
    // ModeManager::CheckForOutOfRangeCarsReachingFinish 0x82340858 calls Array::GetItem on
    // params+0x260 itself).
    void AddCheckpoint(LandmarkIndex luLandmarkIndex, u16 luAISectionIndex)
    {
        CheckpointData lCheckpointData;
        lCheckpointData.Construct(luLandmarkIndex, luAISectionIndex);
        maCheckpointDataArray.Append(lCheckpointData);
    }
    const CheckpointData* GetCheckpointData(s32 liIndex) const { return &maCheckpointDataArray.Ge(static_cast<u32>(liIndex)); }
    CheckpointData*       GetCheckpointData(s32 liIndex)       { return &maCheckpointDataArray.Ge(static_cast<u32>(liIndex)); }
    // ===========================================================================================
    // [gateui r8 link fix] GetFlag @0x821F2C88 is `ld r11,0x860(r3); and; cntlzw-normalise` --
    // a pure muFlags bit test. Its out-of-line body lives only in an UNMOUNTED (and currently
    // non-compiling) TU, and the round-8 PREPARE_FOR_MODE re-route in the MOUNTED
    // WorldBridgeInputToEntityModules.cpp now calls it -> LNK2019 without this inline
    // (measured by the r8 verifier). Inline body per the console semantics; fold back into the
    // full TU when it mounts.
    bool    GetFlag(u64 luFlag) const                   { return (muFlags & luFlag) != 0; }
    // DWARF h:1169 / :1177 / :1184, header-inline: RaceCarEntityModule::SetUpAIForMode (0x8230175C..0x82301868) and
    // SetUpPlayerCarForMode (0x823059CC..0x82305AEC) expand all three; 0x822CB9B0 and 0x822B1F48 are the shared copies.
    // ARTIST tests the index signed: cmpwi 0 ; blt ; cmpwi 8.
    Vector3 GetStartPosition(s32 liOpponentIndex) const
    {
        CGS_ASSERT_AT(liOpponentIndex >= 0 && liOpponentIndex < static_cast<s32>(8),
                   "liOpponentIndex >= 0 && liOpponentIndex < BrnWorld::KI_MAX_ACTIVE_RACE_CARS", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\ModeManager/GameModes/BrnGameModeParams.h", 1177);
        return maStartLocations.Ge(static_cast<u32>(liOpponentIndex)).mPosition;
    }
    Vector3 GetStartDirection(s32 liOpponentIndex) const
    {
        CGS_ASSERT_AT(liOpponentIndex >= 0 && liOpponentIndex < static_cast<s32>(8),
                   "liOpponentIndex >= 0 && liOpponentIndex < BrnWorld::KI_MAX_ACTIVE_RACE_CARS", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\ModeManager/GameModes/BrnGameModeParams.h", 1185);
        return maStartLocations.Ge(static_cast<u32>(liOpponentIndex)).mDirection;
    }
    s32     GetStartLocationCount() const { return maStartLocations.GetLength(); }

    // DWARF BrnGameModeParams.h:422, header-inline: ARTIST holds no standalone copy and every caller
    // expands it (ModeManager::SetStartingGrid @0x82328608, SetupOnlineStartingGrid @0x82337600). The
    // inlined assert loads THIS header's path at line 1168 (`li r5,0x490` @0x823379DC): it builds
    // the 32-byte StartLocation {position, direction} (two stvx128 at 0x823379BC / 0x823379C4), then
    // guards on BrnMath::IsNormal( lDirection ), then Array<StartLocation,8>::Append @0x82317C58 onto
    // maStartLocations (this+0x150).
    void    AddStartLocation(Vector3 lPosition, Vector3 lDirection)
    {
        StartLocation lStartLocation;
        lStartLocation.mPosition  = lPosition;
        lStartLocation.mDirection = lDirection;

        CGS_ASSERT_AT(BrnMath::IsNormal(lDirection), "BrnMath::IsNormal( lDirection )",
                   CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE, 1168);

        maStartLocations.Append(lStartLocation);
    }

    // ===========================================================================================
    // [rival-spawn wave R, 2026-09-02] THE OPPONENT TRIO (DWARF :403 AddOpponentData / :406
    // GetOpponentCount / :410 GetOpponentData). All three are X360-INLINED at every call site
    // (no standalone export), hence inline bodies here, each pinned by its consumer's asm:
    //   * AddOpponentData -- ModeManager::SetupOpponentData @0x82329348 emits it as
    //     Array<OpponentData,7>::Append @0x82317D90 on params+0x528 (`addi r15, r25, 0x528`).
    //   * GetOpponentCount -- RaceCarEntityModule::SetUpAIForMode @0x82301620 reads it as
    //     `lbz r11, 0(r25); extsb r11, r11` == miNumRivals SIGN-EXTENDED, both as the loop bound
    //     (stashed once at sp+0x70) and inside GetOpponentData's own assert. It is the RIVAL
    //     COUNT the mode set, NOT maOpponentData's live length -- the console never reads
    //     params+0x838 (the array's count word) here; the two agree only because
    //     SetupOpponentData appends exactly the event's start-grid count and the mode's Start
    //     sets miNumRivals from the same event (RaceMode::Start @0x82330018). Reproduced as
    //     written, so a mode that sets fewer rivals than the event authored spawns fewer.
    //   * GetOpponentData -- the same function's `li r5, 0x482` assert ("liOpponentIndex>=0 &&
    //     liOpponentIndex<GetOpponentCount()", BrnGameModeParams.h:1154) followed by
    //     Array<OpponentData,7>::GetItem @0x822AE310 on params+0x528. The assert is THIS body's
    //     (baked header line), so the caller must not restate it; the Array helper carries
    //     the CgsArray.h:336/:338 constructed/bounds pair itself.
    // ===========================================================================================
    void AddOpponentData(const OpponentData* lpOpponentData) { maOpponentData.Append(*lpOpponentData); }
    s32  GetOpponentCount() const                            { return miNumRivals; }
    const OpponentData* GetOpponentData(s32 liOpponentIndex) const
    {
        CGS_ASSERT_AT(liOpponentIndex >= 0 && liOpponentIndex < GetOpponentCount(),
                   "liOpponentIndex>=0 && liOpponentIndex<GetOpponentCount()", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\ModeManager/GameModes/BrnGameModeParams.h", 1154);   // BrnGameModeParams.h:1154
        return &maOpponentData.GetItem(static_cast<u32>(liOpponentIndex));
    }

    // ---- Inlined-in-X360 mutators/accessors used by RaceMode::Start --------------------
    // These had no standalone address in the X360 ledger (the compiler inlined them at the
    // call site); modelled here as trivial inline methods over the named members. (de_inlined)
    void SetLargeVehicleProbability(f32 lfProbability)  { mfLargeVehicleProbability = lfProbability; }
    void SetNumRivals(s32 liNumRivals)                  { miNumRivals = static_cast<s8>(liNumRivals); }
    void SetProgressionRankAsRatio(f32 lfRatio)         { mfProgressionRankAsRatio = lfRatio; }
    void SetTrafficLightTriggerId(LightTriggerId luId)  { mTrafficLightTriggerId = luId; }
    // The READ twin of the setter above, same (de_inlined) treatment. The member is private and
    // Construct seeds it to the all-ones invalid handle, so a reader with no accessor cannot ask
    // the question at all; MainDirector's prepare-for-mode handler is the consumer that needs it
    // (it resolves the id to the event's junction logic box) and the console inlines the load.
    LightTriggerId GetTrafficLightTriggerId() const     { return mTrafficLightTriggerId; }
    void SetFlag(u64 luFlags)                           { muFlags |= luFlags; }

    // [stuntrace start-grid wave, 2026-08-27] The WHOLE 64-bit word, not a bit test. The
    // console copies it wholesale in RaceCarEntityModule::HandlePrepareForModeAction
    // @0x82309480 -- `ld r11, 0x860(r25)` / `stdx r11, r31, 0x18358` -- into the world module's
    // own mxGameModeFlags mirror, which SetUpPlayerCarForMode @0x823058F8 and SetupOpponents
    // @0x82307DF0 then read back through RaceCarEntityModule::GetGameModeFlag @0x822A3A20.
    // Same (de_inlined) treatment as SetFlag/GetFlag above; muFlags is private and there is no
    // other way to express that one instruction by name.
    u64  GetFlags() const                               { return muFlags; }

    // [road-rage wave 2026-09-02] setters RoadRageMode::Start @0x82330678 inlines (DWARF :438-450/:483;
    // `li r8,5 / li r11,2` -> stw 0x840/0x844/0x848/0x84C @0x823309AC-BC, `stw r3,0x858` @0x823309D0):
    void SetDefaultPlayerRouteFindingStyle(ERouteFindingStyle_Stub leStyle) { meDefaultPlayerRouteFindingStyle = leStyle; }
    void SetDefaultAIRouteFindingStyle(ERouteFindingStyle_Stub leStyle)     { meDefaultAIRouteFindingStyle = leStyle; }
    void SetAISpeedSelectionMethod(EAISpeedSelMethod_Stub leMethod)         { meAISpeedSelectionMethod = leMethod; }
    s32                     GetAIAggressiveCarCount() const           { return miAIAggressiveCarCount; }   // no DWARF declaration; AIModule reads the private word
    void SetAIAggresiveCarCount(s32 liCount)                                { miAIAggressiveCarCount = liCount; }   // sic, DWARF spelling
    void SetPlayerWreckCount(s32 liWreckCount)                              { miPlayerWreckCount = liWreckCount; }

    // ---- ADDITIVE (aiwave lane A7, 2026-09-03): the READ side of the four setters above, plus
    //      the A* one. BrnAI::AIModule::OnModeStart @0x82791DB8 is the consumer and the X360
    //      INLINES every read (there is no `bl` to any getter): asm 0x82791F38 `lbzx <- 0x84C`,
    //      0x82791F44 `lwzx <- 0x840`, 0x82791F4C `lwzx <- 0x844`, 0x82791F54 `lwzx <- 0x848`,
    //      0x82791E4C/0x82791E64 `lwz 0x854`. Same (de-inlined) treatment, and the same reason,
    //      as SetFlag/GetFlag above: the four members are private and this class published only
    //      mutators, so no consumer outside the ModeManager could read a mode's AI configuration.
    //      Note miAIAggressiveCarCount is a WORD member the console reads with `lbz` at its
    //      big-endian LOW byte (+0x84F); the getter returns the whole s32 and the one caller
    //      narrows it, which is the same value for any count that fits in a byte.
    ERouteFindingStyle_Stub GetDefaultPlayerRouteFindingStyle() const { return meDefaultPlayerRouteFindingStyle; }
    ERouteFindingStyle_Stub GetDefaultAIRouteFindingStyle() const     { return meDefaultAIRouteFindingStyle; }
    EAISpeedSelMethod_Stub  GetAISpeedSelectionMethod() const         { return meAISpeedSelectionMethod; }
    EAStarDistFunc_Stub     GetAStarDistanceFunction() const          { return meAStarDistanceFunction; }

    // ===========================================================================================
    // [!!] OFFSET RUN CORRECTED 2026-08-26 (wave-B fix round) -- THIS WAS A LIVE DEFECT, not a
    // comment tidy. The committed block here read the run as
    //     mfOnlineModeTimeLimit(+0x854), meAStarDistanceFunction(+0x858), miPlayerWreckCount(+0x85C)
    // and bodied `GetAStarDistanceFunctionRaw()` over the +0x858 member so that
    // ScoringSystem::OnModeStart's road-rage crash target was fed the A* DISTANCE FUNCTION. The run
    // is ONE SLOT LOW. Four asm facts, all re-dumped this pass, and they cannot all be satisfied by
    // the old reading:
    //   (a) ModeManager::SetupPathfinding @0x823291B0 STORES the A*-type identity {0,1,2} as an
    //       INTEGER to +0x854 (`li r11,1 / li r11,0 ... stw r11, 0x854(r29)` @0x82329250). A float
    //       time limit cannot be the destination of that store.
    //   (b) ModeManager::UpdateCurrentMode @0x82350EC8 LOADS +0x850 as a FLOAT (`lfs f0, 0x850(r30)`
    //       @0x823512FC) immediately before firing the assert whose literal is
    //       "lpGameModeParams->GetOnlineTimeLimit() > 0.0f", and re-loads it at 0x82351324 as the
    //       value it passes on. So mfOnlineModeTimeLimit IS +0x850.
    //   (c) GameModeParams::Construct @0x8231C370 writes 0 to 0x840/0x844/0x848/0x84C/0x854/0x858
    //       and NEVER to 0x850 -- exactly right if 0x850 is the online-only time limit (set by the
    //       online mode's Start, not by the generic reset) and 0x854/0x858 are the two resettable
    //       integers.
    //   (d) ScoringSystem::OnModeStart @0x82338220 does `lwz r11, 0x858(r29)` @0x823382E4 ->
    //       `stw r11, 0x4B58(r31)` == miMaximumPlayerCrashedNumber. Under the corrected run that
    //       word is miPlayerWreckCount -- "how many wrecks the player is allowed" feeding "the max
    //       number of player crashes", which is the reading that actually makes sense.
    // CORRECTED RUN: mfOnlineModeTimeLimit(+0x850), meAStarDistanceFunction(+0x854),
    //                miPlayerWreckCount(+0x858), muFlags(+0x860, fixed by GetFlag's `ld 0x860`).
    // `GetAStarDistanceFunctionRaw()` is therefore RETIRED (it named the wrong member for its one
    // consumer) and replaced by the two honest accessors below. All three are X360-INLINED (no
    // standalone export), so inline bodies are the faithful form.
    // ===========================================================================================

    // DWARF BrnGameModeParams.h:479. The console's road-rage / marked-man crash allowance; the ONE
    // consumer is ScoringSystem::OnModeStart's `lwz r11, 0x858` -> miMaximumPlayerCrashedNumber.
    s32  GetPlayerWreckCount() const                    { return miPlayerWreckCount; }

    // The console assert string names this accessor verbatim: "lpGameModeParams->GetOnlineTimeLimit()
    // > 0.0f" (BrnModeManager.cpp:2010), fired by UpdateCurrentMode's mode-13 timer-start leg
    // immediately after `lfs f0, 0x850(r30)`.
    f32  GetOnlineTimeLimit() const                     { return mfOnlineModeTimeLimit; }

    // DWARF BrnGameModeParams.h:601. X360-INLINED: OnlineBurningHomeRunMode::Start @0x82339968 emits
    // it as `lfs f0, 0xF0(event) / stfs f0, 0x850(params)` @0x823399F0.
    void SetOnlineTimeLimit(f32 lfOnlineTimeLimit)      { mfOnlineModeTimeLimit = lfOnlineTimeLimit; }

    // DWARF BrnGameModeParams.h:458 `void SetAStarDistanceFunction(BrnAI::AStarDistanceFunction)`.
    // Typed s32 here ONLY because the member is still the EAStarDistFunc_Stub placeholder -- re-type
    // both together when BrnAI::AStarDistanceFunction (BrnAStar.h:47) is wired in. X360-INLINED:
    // ModeManager::SetupPathfinding @0x823291B0 emits it as `stw r11, 0x854(lpGameModeParams)`.
    void SetAStarDistanceFunction(s32 leAStarDistanceFunction)
    { meAStarDistanceFunction = static_cast<EAStarDistFunc_Stub>(leAStarDistanceFunction); }

    // ⭐ [gateui] ADDED 2026-08-20 (round 8). DWARF-attested method (BrnGameModeParams.h:417,
    // `EGameModeType GetGameModeType() const`), inlined by the X360 compiler at every call site,
    // so it has no standalone export -- same shape as the accessors above.
    //
    // THE MEMBER IS PINNED BY THE ASM, not by DWARF source order:
    //   GameModeParams::Construct @0x8231C370, first instruction that touches `this`:
    //       0x8231C374  stw  r4, 0x148(r3)      <- the EGameModeType argument -> +0x148
    //   (the neighbouring word is a different field: 0x8231C414 `stw r11, 0x144(r3)` zeroes it.)
    // and the ONE consumer this wave cares about reads it through the embedded copy inside
    // PrepareForModeAction (mGameModeParams @ action+0x30, so member+0x30 == 0x178):
    //   WorldModule::BridgeInputToEntityModules @0x827ADF88, prepare-for-mode case:
    //       0x827AE8E8  lwz   r11, 0x178(r31)   ; r31 = the action record
    //       0x827AE8EC  cmpwi cr6, r11, 0xA     ; SIGNED -- E_MODE_NONE is -1
    //       0x827AE8F4  bge   -> "this is an online mode"
    // 0x178 - 0x30 == 0x148 == the offset Construct stores to, which is what identifies the two
    // as the same member. NOTHING below indexes by offset; the host layout is by named member
    // (the x64 divergence is deliberate -- see the header banner and BrnGameActions.h).
    GameStateModuleIO::EGameModeType GetGameModeType() const { return meGameModeType; }

public:
    // ---- Data members (DWARF source order, BrnGameModeParams.h:503-573) -----
    s8                      miNumRivals;
    s8                      miNumNetworkPlayers;
    f32                     mfProgressionRankAsRatio;
    BrnNetwork::NetworkPlayerID maNetworkPlayerID[8];
    CgsID                   mSpecialEventCarId;
    f32                     mfTrafficDensityScale;
    f32                     mfLargeVehicleProbability;
    f32                     mfTrafficSpeedScale;
    EGameModeStartMechanism meStartMechanism;
    LightTriggerId          mTrafficLightTriggerId;
    u32                     muEventJunctionID;
    u32                     muJunctionID;
    s32                     miRoadRageThreshold;
    s32                     miPursuitRivalTotalDamage;
    EGlobalRaceCarIndex_Stub mePursuedCarGlobalIndex;
    CgsID                   mPursuedCarID;
    // (The reference list's single f32 mfOnlineFreeburnDeformationAmount is not in this build's
    // record: mPursuedCarID ends at +0x60 and the medal run starts there -- bronze +0x60 .. time
    // limit +0x6C, StuntAttackMode::Start's store -- and the per-car run
    // mafOnlineDeformationAmount[8] below replaces it.)
    f32                     mfNeedForBronze;
    f32                     mfNeedForSilver;
    f32                     mfNeedForGold;
    f32                     mfModeTimeLimit;
    u8                      muDifficultyLevel;
    f32                     mfOvertakingDifficulty[8];
    bool                    mbIsOnline;
    CgsID                   maModelIds[8];
    // Console +0xD8 (between maModelIds +0x98 and mau16CarColourIndex +0xF8): each online car's
    // freeburn base deformation. Named by the console's own assert on its inlined reader
    // ("mafOnlineDeformationAmount[ liOpponentIndex ] >= 0.0f"). Construct seeds it -1.0f,
    // ModeManager::SetOnlineRaceCars copies the start event's per-player value into it, and
    // RaceCarEntityModule::AddRaceCarToStartingGridOrFreeburnLobby reads it for every grid car.
    f32                     mafOnlineDeformationAmount[8];
    u16                     mau16CarColourIndex[8];
    u16                     mau16CarPaintFinishIndex[8];
    EPlayerTeam_Stub        maePlayerTeam[8];
    BrnNetwork::NetworkPlayerID mLocalNetworkPlayerID;
    bool                    mbInfiniteBoost;
    EBoostType_Stub         meOnlineBoostStrategy;
    u32                     muNumberOfCheckpointsInEvent;

private:
    GameStateModuleIO::EGameModeType meGameModeType;
    StartLocationArray      maStartLocations;
    CheckpointDataArray     maCheckpointDataArray;
    OpponentDataArray       maOpponentData;
    ERouteFindingStyle_Stub meDefaultPlayerRouteFindingStyle;
    ERouteFindingStyle_Stub meDefaultAIRouteFindingStyle;
    EAISpeedSelMethod_Stub  meAISpeedSelectionMethod;
    s32                     miAIAggressiveCarCount;
    f32                     mfOnlineModeTimeLimit;
    EAStarDistFunc_Stub     meAStarDistanceFunction;
    s32                     miPlayerWreckCount;
    u64                     muFlags;
};

// The immutable event/start description handed to a game mode. DWARF :153 (:303-327). X360 word in
// [], byte offset in (); offsets NOT x64-faithful -- parity by member. The seven X360-attested
// standalone methods (Construct/AddCheckpoint/Set+GetTrafficLightTriggerId/SetProgressionRankData/
// SetProgressionRankAsRatio/SetPlayerVehicleGamePlayData) have bodies in BrnGameModeParams.cpp.
// [x] 2026-08-26 MOUNT-CLOSURE round: the fifteen READ accessors the mounted event core actually
// calls are now bodied in that same TU as well. They have no out-of-line X360 symbol (all inlined),
// so each is derived from consumer asm -- see the evidence banner above their block. The remaining
// declarations here (the Set* twins, GetPlayerPosition, GetCheckpoint*, GetPlayerVehicleGamePlayData,
// Get/SetPlayerBaseDeformation) are still declared-only: nothing mounted references them, and a
// body with no live consumer is a body with no way to check its member mapping.
class StartGameModeParams
{
public:
    typedef CgsContainers::Array<CheckpointData, 16u> CheckpointDataArray;   // DWARF :99

    // ---- X360-attested standalone methods (this TU) ----
    void Construct(GameStateModuleIO::EGameModeType leGameModeType,
                   Vector3 lPlayerPosition, EGameModeStartMechanism leStartMechanism);   // 0x8231C1F8
    void AddCheckpoint(LandmarkIndex luLandmarkIndex, u16 luAISectionIndex);             // 0x8236AAC0
    void           SetTrafficLightTriggerId(LightTriggerId lTriggerId);                  // 0x823616E8
    LightTriggerId GetTrafficLightTriggerId() const;                                     // 0x8231C2D8
    void SetProgressionRankData(const BrnProgression::ProgressionRankData* lpProgressionRankData); // 0x82354490
    void SetProgressionRankAsRatio(f32 lfProgressionRankAsRatio);                        // 0x823544F0
    void SetPlayerVehicleGamePlayData(const BrnResource::VehicleListEntry* lpPlayerCarVehicleListEntry); // 0x82354590

    // ---- Header-inline accessors (DWARF BrnGameModeParams.h:162..:300) ----
    // ARTIST holds no function of any of these names: every consumer reads or writes the member in place (the
    // witnesses are listed per accessor in BrnGameModeParams.cpp's banner). The three that assert fire from this
    // header's own lines (:945 / :960 / :992, the file string below).
    GameStateModuleIO::EGameModeType GetGameModeType() const { return meGameModeType; }
    void  SetRaceId(CgsID lId)                               { miRaceId = lId; }
    CgsID GetRaceId() const                                  { return miRaceId; }
    void  SetPlayerPosition(Vector3 lPlayerPosition)         { mPlayerPosition = lPlayerPosition; }
    void  SetStartDirection(Vector3 lStartDirection)         { mStartDirection = lStartDirection; }
    Vector3 GetPlayerPosition() const                        { return mPlayerPosition; }
    Vector3 GetStartDirection() const                        { return mStartDirection; }
    EGameModeStartMechanism GetStartMechanism() const        { return meStartMechanism; }
    void  SetTrafficDensity(f32 lfTrafficDensity)            { mfTrafficDensity = lfTrafficDensity; }
    f32   GetTrafficDensity() const                          { return mfTrafficDensity; }
    void  SetBoostEarning(f32 lfBoostEarning)                { mfBoostEarning = lfBoostEarning; }
    f32   GetBoostEarning() const                            { return mfBoostEarning; }
    void  SetShotGroup(s32 liShotGroup)                      { miShotGroup = liShotGroup; }
    s32   GetShotGroup() const                               { return miShotGroup; }
    s32                                               GetCheckpointCount() const;
    const CheckpointData*                             GetCheckpointData(s32 liIndex) const;
    const CheckpointDataArray*                        GetCheckpoints() const;
    s32   GetTakedownTarget() const                          { return miTakedownTarget; }
    void  SetTakedownTarget(s32 liTakedownTarget)            { miTakedownTarget = liTakedownTarget; }
    void  SetPursuedCarGlobalIndex(EGlobalRaceCarIndex_Stub lePursuedCarIndex) { mePursuedCarGlobalIndex = lePursuedCarIndex; }
    EGlobalRaceCarIndex_Stub GetPursuedCarGlobalIndex() const { return mePursuedCarGlobalIndex; }
    void  SetPursuedCarID(CgsID lId)                         { mPursuedCarID = lId; }
    CgsID GetPursuedCarID() const                            { return mPursuedCarID; }
    void  SetEventJunctionId(u32 luEventJunctionId)          { muEventJunctionId = luEventJunctionId; }
    u32   GetEventJunctionId() const                         { return muEventJunctionId; }
    void  SetEventData(const BrnProgression::RaceEventData* lpEventData) { mpEventData = lpEventData; }
    // DWARF :254, header-inline (no ARTIST copy; SurvivorMode::Start 0x823322D4 loads +0x32C).
    const BrnProgression::RaceEventData*              GetEventData() const { return mpEventData; }
    // :945, assert read from PursuitMode::Start 0x823220B4 (`li r5,0x3B1`).
    const BrnProgression::ProgressionRankData*        GetProgressionRankData() const
    {
        CGS_ASSERT_AT(mpProgressionRankData != NULL, "mpProgressionRankData != NULL", CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE, 945);
        return mpProgressionRankData;
    }
    void  SetJunctionID(u32 luJunctionID)                    { muJunctionID = luJunctionID; }
    u32   GetJunctionID() const                              { return muJunctionID; }
    // :992, `li r5,0x3E0` (GameMode::CalculateMaxPlayerWrecks 0x82315BD8 inlines it).
    const BrnResource::VehicleListEntry*              GetPlayerVehicleGamePlayData() const
    {
        CGS_ASSERT_AT(mpPlayerCarVehicleListEntry != NULL, "mpPlayerCarVehicleListEntry != NULL", CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE, 992);
        return mpPlayerCarVehicleListEntry;
    }
    // :960, `li r5,0x3C0` (PursuitMode::Start 0x82322160, SurvivorMode::Start 0x8233236C / 0x82332550): the
    // getter asserts the rank data pointer, not the ratio's own member.
    f32   GetProgressionRankAsRatio() const
    {
        CGS_ASSERT_AT(mpProgressionRankData != NULL, "mpProgressionRankData != NULL", CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE, 960);
        return mfProgressionRankAsRatio;
    }
    f32   GetPlayerBaseDeformation() const                   { return mfPlayerBaseDeformation; }
    void  SetPlayerBaseDeformation(f32 lfPlayerBaseDeformation) { mfPlayerBaseDeformation = lfPlayerBaseDeformation; }

private:
    // ---- Data members (DWARF source order :303-327) ----
    CheckpointDataArray                         maCheckpointDataArray;        // :303  [..176]  count @+704
    // [x] CORRECTED 2026-08-26: +712, not +708, and Construct DOES clear it. 708 is the word
    // index times four; a CgsID is 8-aligned so the member sits at 712, which is what
    // ModeManager::Start's `ld r11, 0x2C8(r30)` @0x8234FEB0 reads. Construct's clear is the
    // easily-missed `std r11(0), 0x2C8(r31)` @0x8231C274 (an 8-byte store, apart from the
    // scalar cluster). The old SUSPECT flag on this member is discharged.
    CgsID                                       miRaceId;                     // :304  [177] +712  (cleared by Construct)
    GameStateModuleIO::EGameModeType            meGameModeType;               // :305  [180] +720
    Vector3                                     mPlayerPosition;              // :306  [184] +736
    Vector3                                     mStartDirection;              // :307  [188] +752
    s32                                         miTakedownTarget;             // :308  [192] +768
    EGlobalRaceCarIndex_Stub                    mePursuedCarGlobalIndex;      // :309  [193] +772  (real EGlobalRaceCarIndex)
    // [x] CORRECTED 2026-08-26: Construct DOES clear it -- `std r11(0), 0x308(r31)` @0x8231C280,
    // the second of the two 8-byte stores the earlier pass read past. See BrnGameModeParams.cpp.
    CgsID                                       mPursuedCarID;                // :310  [194] +776  (cleared by Construct)
    EGameModeStartMechanism                     meStartMechanism;             // :311  [196] +784
    LightTriggerId                              mTrafficLightTriggerId;       // :312  [197] +788
    f32                                         mfTrafficDensity;             // :314  [198] +792
    f32                                         mfBoostEarning;               // :315  [199] +796
    s32                                         miShotGroup;                  // :317  [200] +800
    f32                                         mfPlayerBaseDeformation;      // :319  [201] +804
    u32                                         muEventJunctionId;            // :321  [202] +808  (NOT reset by Construct)
    const BrnProgression::RaceEventData*        mpEventData;                  // :322  [203] +812
    u32                                         muJunctionID;                 // :323  [204] +816
    const BrnProgression::ProgressionRankData*  mpProgressionRankData;        // :324  [205] +820
    f32                                         mfProgressionRankAsRatio;     // :325  [206] +824
    const BrnResource::VehicleListEntry*        mpPlayerCarVehicleListEntry;  // :327  [207] +828  (NOT reset by Construct)
};

// -----------------------------------------------------------------------------
// GameModeParams::Construct (X360 0x8231C370): reset every field to its "no event" default.
// DWARF homes the definition here, after both classes (BrnGameModeParams.h:1018..1073, local
// `int32_t liIndex`); PS3 inlines it into every mode Start. ARTIST keeps one out-of-line copy and
// every caller holds lpGameModeParams in a non-volatile register across the call (0x8232222C
// CrashMode::Start, 0x823222A4 OnlineShowtimeMode::Start, 0x82322364 OnlineFreeBurnLobbyMode::Start:
// `mr r31, r5 ... ld r10, 0x860(r31)`), i.e. the callers were compiled against an inline body.
//
// The X360 body is a single flat initialiser (the compiler interleaved the writes and hoisted the
// array-count loop). The loop bound 8 is BrnWorld::KI_MAX_ACTIVE_RACE_CARS (0x8231C418..0x8231C444
// runs 8 iterations); the BrnWorld header is not pulled in for a single bound.
// -----------------------------------------------------------------------------
inline void GameModeParams::Construct(GameStateModuleIO::EGameModeType leGameModeType)
{
    // DWARF homes the member in the header (BrnGameModeParams.h:1018, local `int32_t liIndex`). The statements follow the
    // PS3 line table (:1020..:1073, inlined in FaceOffMode::Start 0x1E706C); ARTIST's store streams agree with it.
    s32 liIndex;

    meGameModeType                    = leGameModeType;                     // 0x148
    meStartMechanism                  = E_GAMEMODESTARTMECHANISM_DEFAULT;   // 0x3C
    // 0x8231C3A4: modes without start lights must carry the invalid sentinel.
    // PrepareForModeAction copies this word and MainDirector tests it before lookup.
    mTrafficLightTriggerId.SetInvalid();                                    // 0x40 (-1)

    muFlags                           = 0;                                  // 0x860 (u64, `std`)
    mbIsOnline                        = false;                              // 0x94
    mbInfiniteBoost                   = false;                              // 0x13C

    mSpecialEventCarId                = 0;                                  // 0x28 (`std`)

    mfTrafficDensityScale             = 1.0f;                               // 0x30
    mfLargeVehicleProbability         = 1.0f;                               // 0x34
    mfTrafficSpeedScale               = 1.0f;                               // 0x38
    miNumRivals                       = 0;                                  // 0x00
    miNumNetworkPlayers               = 0;                                  // 0x01

    // 0x8231C3E8..0x8231C3F0: all three words are -1, not zero.
    miRoadRageThreshold               = -1;                                 // 0x4C
    miPursuitRivalTotalDamage         = -1;                                 // 0x50
    mePursuedCarGlobalIndex           = static_cast<EGlobalRaceCarIndex_Stub>(-1);  // 0x54

    // The route-finding and AI words; ARTIST never writes 0x850 (mfOnlineModeTimeLimit), so it stays unset here.
    meAISpeedSelectionMethod          = E_AISPEEDSEL_STUB;                  // 0x848 == 0
    meDefaultPlayerRouteFindingStyle  = E_ROUTEFINDINGSTYLE_STUB;           // 0x840 == 0 (FREE_ROAM)
    meDefaultAIRouteFindingStyle      = E_ROUTEFINDINGSTYLE_STUB;           // 0x844 == 0 (FREE_ROAM)
    miAIAggressiveCarCount            = 0;                                  // 0x84C

    // Each Construct stores 0 over the array's KI_UNCONSTRUCTED (-1) count word.
    maCheckpointDataArray.Construct();                                      // count @ +0x520

    // The medal / time run: UpdateCurrentMode 0x823512AC..0x823512B8 passes the three medals to SetMedalModeTimer,
    // StuntAttackMode::Start 0x82332288 writes the time limit.
    mfNeedForBronze                   = 0.0f;                               // 0x60
    mfNeedForSilver                   = 0.0f;                               // 0x64
    mfNeedForGold                     = 0.0f;                               // 0x68
    meAStarDistanceFunction           = E_ASTARDIST_STUB;                   // 0x854 == 0

    mfModeTimeLimit                   = 0.0f;                               // 0x6C
    mfProgressionRankAsRatio          = 0.0f;                               // 0x04

    maStartLocations.Construct();                                           // count @ +0x250
    maOpponentData.Construct();                                             // count @ +0x838

    // ARTIST does not write the junction IDs here.
    muNumberOfCheckpointsInEvent      = 0;                                  // 0x144

    for (liIndex = 0; liIndex < 8; ++liIndex)
    {
        maModelIds[liIndex]                 = 0;
        mau16CarColourIndex[liIndex]        = 0;
        mau16CarPaintFinishIndex[liIndex]   = 0;
        mafOnlineDeformationAmount[liIndex] = -1.0f;                        // 0x820037C8
        maePlayerTeam[liIndex]              = E_PLAYERTEAM_STUB;            // 0
        maNetworkPlayerID[liIndex]          = -1;
    }

    miPlayerWreckCount                = 0;                                  // 0x858
}
}


namespace BrnGameState {
// -----------------------------------------------------------------------------
// StartGameModeParams::Construct (X360 @ 0x8231C1F8) - reset to "no event configured".
//
// Validates the start mechanism, stashes game-mode type / mechanism / player position, zeroes the
// start direction, writes the traffic-light trigger / takedown target / pursued-car index / shot
// group to their all-FF/-1 invalid sentinels, the boost earning to 1.0 and the traffic density to
// 0.0 (the binary has exactly ONE 1.0 store, [199]=mfBoostEarning), the rank ratio / base
// deformation / event+rank pointers / junction id to 0, and Construct()s the checkpoint array.
// The player position arrives in a vector register (Hex-Rays vmr128 v127,v1). Offsets not x64-
// faithful (AGENTS.md); X360 word index per member is in the class declaration. miRaceId /
// muEventJunctionId / mpPlayerCarVehicleListEntry are NOT written here (absent from the X360
// store cluster -- set by their own setters before use); miRaceId and mPursuedCarID ARE written,
// see the corrected block below.
// -----------------------------------------------------------------------------
inline void StartGameModeParams::Construct(GameStateModuleIO::EGameModeType leGameModeType,
                                    Vector3                          lPlayerPosition,
                                    EGameModeStartMechanism          leStartMechanism)
{
    CGS_ASSERT_AT(static_cast<u32>(leStartMechanism) < E_GAMEMODESTARTMECHANISM_COUNT, "(uint32_t)leStartMechanism < E_GAMEMODESTARTMECHANISM_COUNT", CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE, 700);

    // The statements follow the PS3 line table (BrnGameModeParams.h:693..:715, inlined in GameStateModule::StartModeAtLights).
    // The PS3 lines name the array and the trigger id only through their helpers (CgsArray.h:188, BrnTriggerId.h:129); ARTIST stores
    // the first before the race id (0x8231C270) and the second after the pursued car's index (0x8231C29C).
    // muEventJunctionId (+0x328) and mpPlayerCarVehicleListEntry (+0x33C) are not written here.
    meGameModeType           = leGameModeType;   // +720  :693
    meStartMechanism         = leStartMechanism; // +784  :694
    maCheckpointDataArray.Construct();           // count @ +704
    miRaceId                 = 0;                // +712 (`std r11, 0x2C8`)  :698
    miTakedownTarget         = -1;               // +768  :699
    miShotGroup              = -1;               // +800  :700
    mfTrafficDensity         = 0.0f;             // +792  :701
    mfBoostEarning           = 1.0f;             // +796 (the binary's one 1.0 store)  :702
    mPlayerPosition          = lPlayerPosition;  // +736 (vmr128 v127,v1)  :704
    mStartDirection.SetZero();                   // +752 (vspltisw v0,0)
    mePursuedCarGlobalIndex  = static_cast<EGlobalRaceCarIndex_Stub>(-1);   // +772  :706
    mPursuedCarID            = 0;                // +776 (`std r11, 0x308`)  :707
    mTrafficLightTriggerId.SetInvalid();         // +788
    mpEventData              = NULL;             // +812  :710
    muJunctionID             = 0;                // +816  :711
    mpProgressionRankData    = NULL;             // +820  :712
    mfProgressionRankAsRatio = 0.0f;             // +824  :713
    mfPlayerBaseDeformation  = 0.0f;             // +804  :715
}

// -----------------------------------------------------------------------------
// StartGameModeParams::GetTrafficLightTriggerId (X360 @ 0x8231C2D8). Return the stored trigger
// handle, asserting it is valid first (IsValid() inlined).
// -----------------------------------------------------------------------------
inline LightTriggerId StartGameModeParams::GetTrafficLightTriggerId() const
{
    CGS_ASSERT_AT(mTrafficLightTriggerId.IsValid(), "mTrafficLightTriggerId.IsValid()", CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE, 854);
    return mTrafficLightTriggerId;
}

// -----------------------------------------------------------------------------
// StartGameModeParams::SetTrafficLightTriggerId (X360 @ 0x823616E8). Store the trigger handle
// after asserting it is valid (same IsValid() test as the getter).
// -----------------------------------------------------------------------------
inline void StartGameModeParams::SetTrafficLightTriggerId(LightTriggerId lTriggerId)
{
    // The inlined BrnTraffic::LightTriggerId::IsValid (DWARF BrnTrafficLightTrigger.h:70).
    CGS_ASSERT_AT(lTriggerId.IsValid(), "lTriggerId.IsValid()", CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE, 847);
    mTrafficLightTriggerId = lTriggerId;
}

// -----------------------------------------------------------------------------
// StartGameModeParams::SetProgressionRankData (X360 @ 0x82354490). Store the rank-data pointer
// (asserts non-null). X360 word [205] (+820) -> mpProgressionRankData.
// -----------------------------------------------------------------------------
inline void StartGameModeParams::SetProgressionRankData(const BrnProgression::ProgressionRankData* lpProgressionRankData)
{
    CGS_ASSERT_AT(lpProgressionRankData != NULL,
        "lpProgressionRankData != NULL", CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE, 953 /* ARTIST 0x823544BC */);

    mpProgressionRankData = lpProgressionRankData;
}

// -----------------------------------------------------------------------------
// StartGameModeParams::SetPlayerVehicleGamePlayData (X360 @ 0x82354590). Store the player car's
// vehicle-list entry pointer (asserts non-null). X360 word [207] (+828) -> mpPlayerCarVehicleListEntry.
// -----------------------------------------------------------------------------
inline void StartGameModeParams::SetPlayerVehicleGamePlayData(const BrnResource::VehicleListEntry* lpPlayerCarVehicleListEntry)
{
    CGS_ASSERT_AT(lpPlayerCarVehicleListEntry != NULL,
        "lpPlayerCarVehicleListEntry != NULL", CGS_ARTIST_BRNGAMEMODEPARAMS_H_FILE, 985 /* ARTIST 0x823545BC */);

    mpPlayerCarVehicleListEntry = lpPlayerCarVehicleListEntry;
}
}


namespace BrnGameState {
// -----------------------------------------------------------------------------
// StartGameModeParams::SetProgressionRankAsRatio (X360 @ 0x823544F0). Store the 0..1 rank ratio
// (X360 byte +824 -> mfProgressionRankAsRatio). When the AI message-filter bit is set the X360
// logs "<AI> Setting progression rank to <value>\n" through the debug-print stream.
// -----------------------------------------------------------------------------
inline void StartGameModeParams::SetProgressionRankAsRatio(f32 lfProgressionRankAsRatio)
{
    // X360: `gpDebugPrint << "<AI> Setting progression rank to " << lfProgressionRankAsRatio
    // << "\n"` -- the label goes through vtable slot 1 (StrStreamBase::operator<<(const char*)),
    // then sub_821F0F40 (the f32 overload) formats the value, then a second slot-1 call emits the
    // newline. Restored as the stream chain now that CgsLog.h supplies the real DebugPrint.
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "<AI> Setting progression rank to "
                                   << lfProgressionRankAsRatio << "\n";
    }
    mfProgressionRankAsRatio = lfProgressionRankAsRatio;
}

// -----------------------------------------------------------------------------
// StartGameModeParams::AddCheckpoint (X360 @ 0x8236AAC0). Append one checkpoint (landmark +
// AI-section) to the event's checkpoint list. Element setup is CheckpointData::Construct inlined
// (district = E_DISTRICT_INVALID (18), empty block-section list).
// -----------------------------------------------------------------------------
inline void StartGameModeParams::AddCheckpoint(LandmarkIndex luLandmarkIndex, u16 luAISectionIndex)
{
    CheckpointData lCheckpointData;
    lCheckpointData.Construct(luLandmarkIndex, luAISectionIndex);
    maCheckpointDataArray.Append(lCheckpointData);
}
}
