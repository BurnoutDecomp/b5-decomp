#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "BrnCommonTypes.h" // CgsID (typedef u64)
#include "GameSource/GameState/BrnGameStateTypes.h" // BrnGameState::StuntElementType
#include "GameSource/GameState/Progression/BrnProgressionDebugComponent.h" // actual by-value Prepare2 debug component
#include "SharedClasses/Trigger/BrnGenericRegion.h"  // BrnTrigger::GenericRegion::Type (OnDriveThru param)
#include "BrnProfile.h"                              // BrnProgression::Profile (embedded sub-object, mProfile)
#include "SharedClasses/DataLists/VehicleListEntry.h"     // BrnResource::VehicleListEntry::ELiveryType (UnlockSpecialCars)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h" // CgsResource::ResourcePtr (mpProgressionData / mpAISectionData)
#include "GameShared/GameClasses/Containers/CgsArray.h"       // Array<T,N> (mQueueOfTrophyCarUnLocks)
#include "GameSource/GameState/BrnGameActions.h"                  // BrnGameState::GameStateModuleIO::TrophyUnlockAction (that array's element, by value)
// [progression wave: lifecycle] BrnProgression::Race is a BY-VALUE element of maPresetRaces
// (Array<Race,64>, X360 +121216), so the complete type is required here. BrnRace.h pulls only
// BrnBaseRace.h + BrnGameStateTypes.h (already included above) -- no new closure, no cycle.
#include "SharedClasses/Progression/BrnRaceEventData.h"          // RaceEventData::EModeType
#include "SharedClasses/Progression/BrnRace.h"                    // BrnProgression::Race (maPresetRaces element)

#include <cstddef> // offsetof (uncalled _AssertLayout)
#include "GameSource/GameState/BrnGameStateSharedIO.h" // BrnGameState::GameStateModuleIO::GameActionQueue (real typedef)
#include "SharedClasses/BrnSharedConstants.h"           // BrnUpdateSet (PreWorldUpdate's update-set argument)
#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h" // CompleteFreeburnChallengeBlock calls into it
#include "BrnDerivedCars.h"                                       // DerivedCarArray (GetDerivedPatternVehicleCollection's body)

namespace BrnAI { struct AISectionsData; }   // ResourcePtr<T> tag only (never dereferenced here)
namespace CgsModule { template <s32 BUFSIZE, s32 ALIGN> class VariableEventQueue; }   // SendGameCompletionResults param (pointer-only)
namespace CgsModule { template <s32 BUFSIZE, s32 ALIGN> class EventReceiverQueue; }   // Prepare2 / LoadProgressionData reply queue (pointer-only)
// The GameState module's output buffer -- LoadProgressionData reaches its RequestInterface<3072>
// through it. Pointer-only here; the .cpp includes the owning BrnGameStateModuleIO.h.
namespace BrnGameState { namespace GameStateModuleIO { struct OutputBuffer; } }
namespace BrnWorld { namespace RaceCarEntityModuleIO { struct RCEntityActiveRaceCarOutputInterface; } }   // PreWorldUpdate (pointer-only)

// Foreign types the additive DriveThruManager-facing accessors route by pointer (declare-only).
// Tags match the committed homes (CarData/ProgressionData = struct, AchievementManagerBase = class)
// to avoid a struct/class mismatch (C4099).
namespace BrnTrigger { struct TriggerData; }

namespace BrnProgression  { class CarData; struct ProgressionData; }
namespace BrnGameState    { class AchievementManagerBase; }
// [stuntrace waveB / agent 10] the event-finish progression writer's two foreign types.
// Both are POINTER-ONLY here (BrnTrainingManager.h itself includes THIS header, so pulling it
// in from here would be a cycle); BrnProgressionManager_EventFinish.cpp includes the real homes.
namespace BrnGameState    { class TrainingManager; class GameStateModule; }
// [drive-thru wave 2026-08-27] Construct's other two sibling managers, POINTER-ONLY here for the
// same reason as TrainingManager: BrnStuntManager.h forward-declares THIS class, and
// BrnGameStateStreetManager.h is a large closure. Tags match the committed homes -- both are
// `struct` (BrnGameStateStreetManager.h:234 / BrnStuntManager.h:67) -- to avoid C4099.
namespace BrnGameState    { struct StreetManager; struct StuntManager; class ModeManager; }
// [progression wave: lifecycle] Construct's first argument. POINTER-ONLY here for the same reason
// as its three siblings above: BrnCarSelectManager.h is a large closure and forward-declares back
// into this one. Tag matches the committed home (BrnCarSelectManager.h:96 `class`).
namespace BrnGameState    { class CarSelectManager; }
// [stuntrace waveB CLOSURE round] pointer-only parameters of GetStuntRunScoreTarget (declared
// below). Their real home is GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h,
// which this header must NOT pull in (it would drag the whole GameModeParams closure into every
// progression TU); the console body never dereferences the GameModeParams* at all.
namespace BrnGameState    { class GameModeParams; class StartGameModeParams; }
namespace BrnGameState    { namespace GameStateModuleIO { class ShowModeResultsAction; } }
// [pause-stats wave 2026-08-29] GetGameStats' out-record. POINTER-ONLY here; its owning header
// (GameSource/GameState/SharedIO/BrnGameActionData.h) is included by
// BrnProgressionManager_GameStats.cpp, which is the only TU that fills one.
namespace BrnGameState    { namespace GameStateModuleIO { struct GameStats; } }
// mpVehicleList is a pointer member only (the bodies that walk it include the owning header).
namespace BrnResource     { struct VehicleList; struct VehicleListEntry; }
// BrnStreetData::ChallengeHighScoreEntry / ChallengePlayerScoreEntry come in via BrnProfile.h.

namespace BrnProgression
{
// [D1 profile-event-list wave, 2026-08-27] same treatment for the junction record
// AddEventTypeToEventTotals / UnlockToProgressionRank take by pointer. Same owner header.
struct EventJunction;

// MINIMAL OWNING HEADER for BrnProgression::ProgressionManager.
//
// SCOPE: this is a deliberately *thin* slice. The full ProgressionManager is a large,
// 45-function TU (GameSource/GameState/Progression/BrnProgressionManager.cpp in the
// DecFIGS DWARF: nested enums LoadStage/AILoadStage, the LandmarkAISectionIndexPair
// struct, ~40 methods, and a wide member layout dominated by manager back-pointers and
// the trophy/unlock-queue state). Reconstructing all of that is separate future work and
// belongs to the ProgressionManager TU itself; do NOT grow this header into that shape --
// extend it method-by-method only as concrete callers need each piece.
//
// This header exists solely so that BrnGameState::OfflineGameMode::SelectRandomDestinations
// (X360 0x82321E38) can complete the call it makes through
// ModeManager::GetProgressionManager() -> ProgressionManager::FindLandmarkAISectionIndex().
// Before this header existed, BrnModeManager.h only forward-declared
//   class ProgressionManager;
// which is enough to hand the pointer back, but the OfflineGameMode .cpp must #include this
// header to actually dereference that pointer and call the method below.
//
// The forward declaration in BrnModeManager.h uses `class ProgressionManager;`. The DecFIGS
// DWARF spells the type `struct ProgressionManager` (BrnProgressionManager.h:118). Under
// C++ the two are interchangeable for a non-template type and only differ in default member
// access; to stay consistent with the existing forward declaration (and avoid MSVC C4099
// "type seen using both class and struct") this owning definition is written with `class`
// and an explicit `public:` section. When the full TU is reconstructed the keyword/layout
// can be reconciled then -- it does not affect callers that only use the pointer + this method.
// DWARF BrnProgressionManager.h:46. The unlock-sequence flavour DefeatRivalAndUnlockCar takes:
// DEFAULT (0) seeds the new car's unlock deformation (0.85f) so the junkyard shows it wrecked;
// NONE (1) marks the unlock sequence as already shown and, if the rival is not yet in the
// Profile, adds it (the debug "defeat all rivals" path). OnPursuitWon passes DEFAULT (`li r5, 0`
// @0x8238A0F8). [takedown P1 wave 2026-09-03, additive.]
enum EUnlockSequenceType : s32
{
    E_UNLOCK_SEQUENCE_TYPE_DEFAULT = 0,
    E_UNLOCK_SEQUENCE_TYPE_NONE    = 1,
    E_UNLOCK_SEQUENCE_TYPE_COUNT   = 2,
};

class ProgressionManager
{
    friend class BrnGameState::GameStateModule;
public:
    friend struct ProgressionDebugComponent;   // the progression debug HUD reads the manager directly
    // DWARF BrnProgressionManager.h:125 `extern const float32_t KF_PROGRESSION_UNLOCK_RIVAL_DEFORM_AMOUNT;` (public).
    // The deformation a newly unlocked car starts with; ARTIST's word is 0x82029BB8 (0.85f).
    static const f32 KF_PROGRESSION_UNLOCK_RIVAL_DEFORM_AMOUNT;
    // X360 0x82359AE0 (identity.json-attested; has_pseudocode). DecFIGS DWARF
    // BrnProgressionManager.h:385 / mangled _ZNK14BrnProgression18ProgressionManager26
    // FindLandmarkAISectionIndexEy -> const member, single param `y` (u64 == CgsID),
    // returns uint16_t.
    //
    // Maps a landmark's CgsID to the AI-section index the progression layer has cached for
    // it (the body walks the LandmarkAISectionIndexPair table declared below). The
    // ONLY member OfflineGameMode::SelectRandomDestinations uses: for each accepted landmark
    // it stores the returned u16 into the lpaAISectionIndicesOut parallel output array.
    //
    // [stuntrace waveB MOUNT-CLOSURE round, 2026-08-26] BODIED (BrnProgressionManager.cpp). It
    // was one of the wave-B mount's 63 unresolved externals and had FIVE console callers
    // (OfflineGameMode::SelectRandomDestinations, ModeManager::SetOnlineLandmarks,
    // ModeManager::SetUpCheckPointsForGameMode, HACK_SetupRaceWithLandMarks,
    // GameStateModule::SendRouteRequestAction). The banner on the body states the one
    // bring-up caveat: its PRODUCER (ComputeLandmarkAISectionIndices) is not mounted yet.
    u16 FindLandmarkAISectionIndex(CgsID lLandmarkId) const;
    // DWARF h:408, body BrnProgressionManager.cpp:3177 (ARTIST keeps no copy: SendRouteRequestAction 0x82381F6C..98
    // expands it, the position copied first, then ResourcePtr::operator-> and AISectionsData::FindNearestAISection).
    u16 FindAISectionIndexForPosition(const Vector3 lPosition) const;

    // [FX-BRIDGES CC-11, 2026-09-24] The AI-sections resource (mpAISectionData, X360 +133380), for
    // GameStateModule::SendRouteRequestAction @0x82381DC8, which reaches it INLINE: gsm + 181300
    // (== mProgressionManager + 133380) handed to the const ResourcePtr::operator-> @0x82367718
    // (its "Can not instance resource pointer" assert, CgsResourcePtr.h line 0x233). This is that
    // operator-> by name -- the member stays private.
    const BrnAI::AISectionsData* GetAISectionsData() const { return mpAISectionData.operator->(); }

    // ------------------------------------------------------------------------
    // ADDITIVE GROW (declare-only) for the AchievementManagerBase TU.
    //
    // FLAG: these accessors name the deep reads AchievementManagerBase::OnTakedown,
    // OnEventWin and OnCollectStunt make THROUGH the mpProgressionManager back-pointer.
    // The X360 reads them as raw offsets off the ProgressionManager (and its embedded
    // Profile / collected-stunt CgsSet array) whose full layout is owned by the
    // ProgressionManager TU and is NOT modelled here. Signatures + semantics are
    // X360-asm-attested; member offsets / the Profile sub-object are out of scope.
    // Bodies land with the ProgressionManager TU; declare-only suffices for `cl /c`.
    // ------------------------------------------------------------------------

    // OnTakedown (X360 0x8235AAE0): the embedded Profile (this+0x170) lifetime takedown
    // tally read at Profile+0x198 and compared >= 500 (E_ACHIEVEMENT_GET_500_TAKEDOWNS).
    s32 GetProfileTotalTakedowns() const;

    // OnEventWin (X360 0x82372978) case E_MODE_MARKED_MAN: a win-count tally read at
    // this+0x358 and compared >= 25 (win-10-XS / 0x15) then >= 35 (win-25-XS / 0x18).
    s32 GetCarChallengeWinCount() const;

    // OnCollectStunt (X360 0x82366EB8): per-stunt-type collected-element count. The X360
    // indexes an embedded CgsSet array at this+0x7768 (stride 0x1008 / 4104 bytes per
    // element) and returns the set's element-count field (set base +0x1000). The leading
    // set-sentinel check (set base +0x1000 == -1 -> "Set used before Construct/Clear")
    // is reproduced inside this accessor in the full TU.
    //
    // ⭐ [gateui] BODIED 2026-08-20 (owner `deps`). It was a measured UNDEF external in
    // StuntManager_gUI_00.obj -- the `miCurrentCount` of the action-58 HUD popup ("Billboards
    // 12/45") is literally this read. The console's `*(pm + 4104*type + 30568 + 4096)` IS
    // `mProfile.maStuntElements[type].GetLength()`: the embedded Profile sits at pm+368
    // (Profile::RecordPropHit is called as `(mpProgressionManager + 368, ...)` from
    // ProcessStuntElement) and Profile's own set array is at Profile+30200 -- 368 + 30200 ==
    // 30568, and Profile::GetStuntElementCount @0x82361950 reads `4104*type + this + 30200`
    // then `+4096`. Identical address, so this is a straight delegation, and the
    // set-sentinel assert the banner above promises lives in Set<>::GetLength (CgsSet.h:227,
    // "Set used before Construct/Clear was called") which that path already goes through.
    // FLAG (NAME, not shape): the DWARF spells this method `GetStuntElementCount`
    // (BrnProgressionManager.h:438, same `int32_t (StuntElementType) const` shape). The
    // committed repo name is kept because two live consumers spell it -- rename it and its two
    // call sites (AchievementManagerBase::OnCollectStunt, StuntManager::ProcessStuntElement)
    // in one pass when the full ProgressionManager TU lands.
    // (Body in BrnProgressionManager.cpp, next to its bodied accessor siblings.)
    s32 GetCollectedStuntElementCount(BrnGameState::StuntElementType leStuntType) const;

    // ------------------------------------------------------------------------
    // [takedown P1 wave 2026-09-03] The rival-shutdown leg. Bodies in
    // BrnProgressionManager_Rivals.cpp (together with GetProfileTotalTakedowns and
    // GetCarChallengeWinCount above, which are BODIED there now -- their "declare-only" notes
    // above are historical).
    // ------------------------------------------------------------------------

    // DWARF :360 (`void OnPursuitWon(CgsID, InputBuffer::GameActionQueue*)`; the Input/Output
    // split names the same VariableEventQueue<13312,16> typedef). X360 0x82389F40; sole caller
    // TakedownManager::ProcessTakedownEvent @0x823940F8 (`lwz r3, 0x290(r30)` == the takedown
    // manager's mpProgressionManager, r4 = the victim's rival id, r5 = lpOutput->
    // GetGameActionQueue()). Finds the rival in the ProgressionData, defeats it (below), and
    // posts E_ACTION_RIVAL_STATE_CHANGED (197, 120 B) + the forced E_ACTION_REQUEST_AUTOSAVE.
    void OnPursuitWon(CgsID lRivalId, BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue);

    // DWARF :363. X360 0x8237B1D0; callers OnPursuitWon @0x8238A104 and
    // ProgressionDebugComponent::DefeatAllRivals @0x8237EB58. Moves the Profile's RivalData for
    // ProgressionData rival liRivalIndex to E_STATE_BEATEN (logging "Moving rival to beaten
    // state: "), and if the rival's car is not owned yet AddCar()s it as
    // E_UNLOCK_TYPE_SHUTDOWN_RIVAL, seeds the unlock deformation / already-shown flag per
    // leUnlockSequenceType, then CheckForAllRivalsUnlocked().
    void DefeatRivalAndUnlockCar(s32 liRivalIndex, EUnlockSequenceType leUnlockSequenceType);

    // X360 0x8236FD90 (sole caller DefeatRivalAndUnlockCar). When GetNumberOfBeatenRivals() >=
    // GetTrueNumberOfRivals() raises mbNeedToShowAllRivalsBeatenMessage and clears
    // mbShowShutDownAllIfNeeded (`stbx 1, this+0x20980 ; stbx 0, this+0x20981`).
    void CheckForAllRivalsUnlocked();

    // ADDITIVE GROW (declare-only) for the BrnTrainingManager TU.
    // X360 BrnProgression::ProgressionManager::GetProfile -- returns the embedded player Profile
    // (the X360 reaches it as the by-value sub-object at this+0x170). TrainingManager::
    // DEBUG_ClearTrainingFlags (0x82366050) / RequestTraining / SendTrainingTickerMessage call it,
    // assert the result is non-null, then poke training flags through it. Body + the real embedded
    // Profile member land with the ProgressionManager TU.
    //
    // ⓘ [gateui] 2026-08-20: this one is NOT a hole -- it is already bodied in this TU's .cpp
    // (BrnProgressionManager.cpp :: GetProfile). It shows up as an UNDEF external in
    // StuntManager_gUI_00.obj only because that is a different, and legitimately separate,
    // translation unit. Recorded here so the next reader does not re-chase it.
    // DWARF h:364 / h:367, header-inline: ARTIST has no symbol for either; every caller
    // forms `this + 0x170`.
    const Profile* GetProfile() const { return &mProfile; }
    void ResetProfile() { mProfile.Construct(); }   // DWARF BrnProgressionManager.h:1081, header-inline
    f32 GetPlayerBaseDeformAmount(CgsID lCarId) const { return mProfile.GetPlayerBaseDeformAmount(lCarId); }   // DWARF BrnProgressionManager.h:1267, header-inline
    Profile* GetProfile() { return &mProfile; }

    // (The StreetManager keystone's GetProgressionData() grow collided with the identical
    //  pre-existing DriveThruManager-batch declaration further down -- X360 attestation for it:
    //  DWARF BrnProgressionManager.h:426; the X360 inlines ResourcePtr<ProgressionData>::
    //  operator-> at each call site, e.g. StreetManager::FindRivalsByDistrict @ 0x82336360,
    //  null-checking mpResourceMemory first. ONE declaration kept below.)

    // ADDITIVE GROW (declare-only) for the StreetManager keystone (wave B). X360
    // StreetManager::UpdateUserScoresFromServerRecords @ 0x82348FC0 tail-calls
    // SendGameCompletionResults(pm, lpOutput->GetGameActionQueue()) after the trophy
    // fan-out -- posts the game-completion results onto the output game-action queue
    // (VariableEventQueue<13312,16>). Body lands with the ProgressionManager TU.
    //
    // ⛔ [gateui] PARKED 2026-08-20, NOT bodied. 0x82395C28 is short in shape --
    //     record = { s32 meGameMode = mpModeManager->meCurrentGameModeType (+3476);
    //                bool mbGameComplete; bool <profile flag @Profile+118032> }
    //     ... ComputeCompletionPercentage() >= 100.0 -> set both, and stamp the completion
    //         date via CgsSystem::DateAndTime::Update(&Profile+118008) once
    //     AddEvent(queue, &record, /*action*/208, /*size*/8)
    // -- but it is gated on the SAME missing 320-instruction
    // ProgressionManager::ComputeCompletionPercentage @0x8238A198, and it additionally needs
    // an mpModeManager back-pointer member (X360 +133436) that this header does not model and
    // nothing in the tree installs, plus three unmodelled Profile fields in the +118000
    // region. Posting the action with a fabricated percentage would put a wrong
    // "game complete" onto the game-action queue. See report_r2_deps.md.
    void SendGameCompletionResults( CgsModule::VariableEventQueue<13312, 16>* lpGameActionQueue );

    // ------------------------------------------------------------------------
    // ADDITIVE GROW (declare-only) for the BrnStuntManager TU.
    // The StuntManager spine (UpdateJumps / CheckForTrophyUnlocks) routes the stunt-element
    // done-check and the trophy/special-car unlocks through mpProgressionManager. Signatures +
    // semantics are X360-asm-attested; bodies land with the ProgressionManager TU. Declare-only.
    // ------------------------------------------------------------------------

    // ⛔ [gateui] TYPE DISCRIMINANT RESTORED 2026-08-20 (was `IsStuntElementDone(CgsID)`).
    // The completed-stunt-element sets are PER StuntElementType: the X360 Finds in
    // `mpProgressionManager + 4104*type + 30568` (StuntManager::ProcessStuntElement @0x8239CDB0,
    // `v29 = 4104 * HIDWORD(v8)`), and the 4104 stride is one Set<s64,512> per type. The old
    // type-less form had no way to choose a set (and no body anywhere in the tree): keying every
    // query off set 0 would make every billboard/smash read "not done" for ever, re-posting game
    // action 58 and re-popping the HUD on every re-smash.
    // Shape is the DWARF declaration verbatim:
    //   references/DecFIGS/dwarfdump/GameSource/GameState/Progression/BrnProgressionManager.h:447
    //   `bool IsStuntElementDone(BrnGameState::StuntElementType, CgsID) const;`
    // (its byte-exact sibling Profile::IsStuntElementDone(type, id) is already bodied at
    //  BrnProfile.cpp :: IsStuntElementDone). Body lands with owner `deps` this round.
    // ⓘ UpdateJumps' console call carries no type only because its type is JUMP == index 0, so
    // the `4104 * type` term folds away -- not because the query is type-less.
    // ⭐ [gateui] BODIED 2026-08-20 (owner `deps`), as the delegation the console inlines.
    // `Set<s64,512>::Find(mpProgressionManager + 4104*type + 30568, &key) != -1` and
    // `mProfile.maStuntElements[type].Find(id) != KU_INVALID` are the SAME address and the
    // SAME comparison: Profile::IsStuntElementDone @0x823619B0 is literally
    // `_int64_512_::Find(4104 * type + this + 30200, &id) != -1`, and the Profile sits at
    // ProgressionManager+368 (30200 + 368 == 30568). Neither side asserts, so nothing is
    // dropped by delegating. No standalone X360 symbol exists for the manager form -- it is
    // header-inlined on the console. (Body in BrnProgressionManager.cpp, next to its bodied
    // accessor siblings -- the same placement GetProfile / GetProgressionData already use.)
    bool IsStuntElementDone(BrnGameState::StuntElementType leStuntElementType,
                            CgsID                          lStuntElementKey) const;

    // X360 0x82389740. CheckForTrophyUnlocks fires this when an element-complete count tops out.
    // FLAG: the exact arg type/count is not recovered; modelled as a single trophy-id s32 (the
    // X360 li-immediate the call site passes). DWARF :345 types the parameter
    // `BrnProgression::TrophyUnlockData::UnlockType` (an enum with no owning header in this
    // tree yet), which is consistent with the s32 model.
    //
    // ⭐⭐ BODIED 2026-08-27 (drive-thru link-closure wave), in BrnProgressionManager_Unlocks.cpp.
    // The 2026-08-20 park below is DISCHARGED, and two of its three blockers had already gone
    // stale by the time it was written:
    //   * "an owning header for ProgressionData's trophy table -- MISSING" -- the table's ROOT
    //     was already modelled (BrnProgressionData.h muaTrophyUnlocks/muTrophyUnlockCount @0x40,
    //     with GetTrophyUnlock @0x823569F0 bodied). What was genuinely missing was the ELEMENT:
    //     TrophyUnlockData existed only as a members-less placeholder in BrnGameActions.h, so
    //     the bodied accessor was indexing a 16-byte serialised table with a stride of ONE. It
    //     now has its DWARF home, SharedClasses/Progression/BrnTrophyUnlockData.h.
    //   * "four unmodelled manager/Profile fields (+776, +780, +482 ...)" -- all three ARE
    //     modelled: manager+776/+780/+482 are Profile+408/+412/+114, i.e.
    //     miTotalTakedownCount / miTotalOnlineVerticleTakedownCount /
    //     mi8PowerParkingBetweenOtherPlayersBestRating. Only their accessors were missing.
    //   * UnlockCarFromTrophy @0x8237B0E8 was real, and is bodied in the same TU.
    // ⚠️ Parameter stays s32, not the DWARF's TrophyUnlockData::UnlockType: the console passes
    // it in r4 as a plain word and compares it with `cmpw` against the record's zero-extended
    // u16, Profile::AddDriveThru already returns the awarded type as s32, and the committed call
    // sites pass integer literals. The enum's values are the ones in BrnTrophyUnlockData.h.
    void OnTrophyUnlock(s32 liTrophyType);

    // X360 0x8237B0E8. Award the car a trophy unlocks. Returns false (and does nothing) when the
    // profile already owns it -- which is what stops OnTrophyUnlock's table walk from re-awarding
    // the same car on every re-evaluation, and is why OnTrophyUnlock breaks out of its loop on a
    // true. On success it adds the car as E_UNLOCK_TYPE_TROPHY, seeds its unlock-sequence deform
    // to 0.85f, and appends a TrophyUnlockAction to mQueueOfTrophyCarUnLocks below.
    // ⚠️ ARG SHAPE FROM ASM: r3=this, r4=the 64-bit CgsID, r5=the unlock type. Hex-Rays renders
    // this `(__int64 a1, int a2)` because it fused r3:r4 into one 64-bit `a1` -- the classic PPC
    // register-pair confusion. There is no doubleword first argument.
    bool UnlockCarFromTrophy(CgsID lCarId, s32 liTrophyType);

    // X360 0x8237AF38. Award every vehicle-list entry whose LIVERY TYPE (VehicleListEntry+0xE9,
    // GetLiveryType) equals lu8LiveryType and whose PARENT car the profile already owns.
    // CheckForSpecialCarUnlocks calls it with 4 (the rank-gated set) and 3 (the 100%-gated set).
    void UnlockSpecialCars(BrnResource::VehicleListEntry::ELiveryType leLiveryType);   // DWARF cpp:2027

    // ⭐⭐ X360 0x8238A198 (321 instructions) -- THE GAME-COMPLETION PERCENTAGE. The weighted sum
    // both special-car unlocks and the game-completion results record test against 100.0f.
    // The six .rdata weights close EXACTLY on 100, which is the cross-check that they were read
    // correctly: 9 (time road rules) + 9 (crash road rules) + 11 (rivals beaten) + 11 (the three
    // stunt-element fractions MULTIPLIED) + 2.5 (drive-thrus) + 2.5 (events found) == 45, and
    // GetPercentageOfEventsCompleted contributes the other 55.
    f32 ComputeCompletionPercentage() const;   // DWARF BrnProgressionManager.h:694

    // X360 0x8237B390. The progression-rank half of the completion sum: the sum of the authored
    // per-rank contributions for every rank already earned, plus the next rank's contribution
    // scaled by progress toward its medal threshold, normalised to a 0..55 range.
    f32 GetPercentageOfEventsCompleted() const;   // DWARF BrnProgressionManager.h:707; ARTIST calls the const ResourcePtr::operator-> (0x82369020)

    // X360 0x8236FBC8 / 0x8236FB10. The rivals term's numerator and denominator. "True" rivals
    // are the ones NOT flagged Rival::mbIsUsedForRankUpGiftCar (+0x17) -- the gift-car entries
    // are not opponents you can beat.
    s32 GetNumberOfBeatenRivals() const;   // DWARF BrnProgressionManager.h:681
    s32 GetTrueNumberOfRivals() const;     // DWARF BrnProgressionManager.h:644

    // ⭐⭐ [pause-stats wave 2026-08-29] X360 0x8238A6A0 (566 instructions) -- THE PAUSE
    // SCREEN'S STAT PANEL. Fills a GameStats record from this manager, its embedded Profile,
    // the StreetManager, the StuntManager and the AchievementManager. Its ONE caller is
    // GameStateModule::ProcessGameEvents case 79 @0x823A2D18, which posts the filled record as
    // game action 180 (352 bytes); TranslateGameActionsToGuiEvents case 180 turns that into GUI
    // event 436, which BrnGui::CrashNavDriverDetails::HandleStatData and BrnGui::CrashNavStats
    // both read. Body: BrnProgressionManager_GameStats.cpp.
    //
    // ⚠️ THE THIRD PARAMETER IS X360-ONLY AND IT IS THE POINT. The PS3 DWARF declares
    // `void GetGameStats(GameStats*, BrnGameState::StuntManager*) const` -- two parameters. The
    // X360 call site loads THREE (`addi r3,r31,0x7E20 / bl CountCompletedChallenges / mr r6,r3`
    // @0x823A2D18..0x823A2D38), and the body stores that r6 straight into the record's
    // maIntValues[32] (`stw r10, 0x98(r28)` @0x8238AF68) -- the extra int enumerator the X360
    // GameStats has and the PS3 one does not. Same merge-window delta, seen from both ends.
    //
    // CONSTNESS: `const`, as DWARF BrnProgressionManager.h:454 (the console body only reads).
    // ComputeCompletionPercentage(), which it calls, is const too (DWARF :694).
    void GetGameStats(BrnGameState::GameStateModuleIO::GameStats* lpGameStats,
                      const BrnGameState::StuntManager*           lpStuntManager,
                      s32                                         liNumChallengesCompleted) const;

    // X360 0x82370510 (50 instructions). The medal threshold of the player's CURRENT rank --
    // i.e. how many wins the next rank costs in total. Asserts the cached rank byte is
    // non-negative and in range, then returns the rank record's mu16MedalThresholdToNextRank
    // (`lhz r3, 0x4C(r31)` -- UNSIGNED, no extsh). DWARF BrnProgressionManager.h return type is
    // uint32_t. Body: BrnProgressionManager_GameStats.cpp (its only caller lives there).
    u32 GetTotalWinsForNextRank() const;   // DWARF BrnProgressionManager.h:589; ARTIST 0x82370510 calls the const ResourcePtr::operator-> (0x82369020)

    // X360 0x82396058. Re-evaluates whether any special car should unlock after a stunt-element
    // milestone; CheckForTrophyUnlocks calls it unconditionally after the trophy path.
    // BODIED (BrnProgressionManager_Completion.cpp): gates the silver-car unlock on
    // `mProfile.GetCurrentProgressionRank() >= ProgressionData[+20]` and the gold-car unlock on
    // `ComputeCompletionPercentage() >= 100.0`, through ComputeCompletionPercentage and
    // UnlockSpecialCars (both bodied). Its two callers, StuntManager::CheckForTrophyUnlocks and
    // StuntManager::ProcessStuntElement, went live 2026-09-07 (they had been parked on the
    // "not bodied" claim that used to stand here).
    void CheckForSpecialCarUnlocks();

    // ------------------------------------------------------------------------
    // ADDITIVE GROW (declare-only) for the BrnDriveThruManager TU.
    // The drive-thru discovery / body-shop-repair / paint-shop flow routes discovery, repair,
    // colour and achievement work through ProgressionManager. Signatures + semantics are
    // X360-asm-attested; bodies land with the ProgressionManager TU. Declare-only.
    // ------------------------------------------------------------------------

    // X360 0x82399DD0. Record discovery of drive-thru lId of kind leType and post the resulting
    // game actions onto lpQueue.
    void OnDriveThru(CgsID lId, BrnTrigger::GenericRegion::Type leType, BrnGameState::GameStateModuleIO::GameActionQueue* lpQueue);

    // The player's currently-selected car record (NULL when none). DriveThruManager body/paint
    // shops read its id and write its colour/palette.
    // DWARF h:373, header-inline (no ARTIST copy).
    CarData* GetCurrentCarData() { return mpCurrentCarData; }

    // The chosen-livery record for that car (NULL when none). ADDITIVE GROW (A9 scoring-feed
    // wave 2026-08-27): the console has no out-of-line accessor -- every reader inlines the
    // `manager + 133332` adjust -- and this is the second such reader to need it.
    //   AddDistanceDriven @0x823668F0 ACCUMULATES into `*(*(this + 133332) + 16)`;
    //   GameStateModule::CopyScoringDataToOutput @0x8236CDC0 PUBLISHES the same float
    //   (`lwzx r11, gsm+47920, 0x208D4 ; lfs f0, 0x10(r11) ; stfs f0, 0xAA4(out)`) as
    //   ScoringOutputInterface::mfDistanceDrivenInCurrentCar, or 0.0f when the pointer is null.
    // LiveryData::mfDistanceDriven is at +0x10 (BrnProgressionLiveryData.h, pinned by
    // Profile::SetChosenLiveryIdForBaseCar's `stfs 0.0, 0x10(r11)`), which is what makes the
    // +133332 seat -- and this accessor -- the right one rather than mpCurrentCarData@+133328.
    LiveryData* GetCurrentLiveryData();

    // DWARF h:536 (body h:1358), header-inline: forwards to the profile (ChallengeManager::OnProfileLoaded 0x82334BCC).
    bool HasPlayerCompletedFreeburnChallenge(CgsID lFreeburnChallengeID) { return mProfile.HasPlayerCompletedFreeburnChallenge(lFreeburnChallengeID); }

    // The loaded ProgressionData resource (the event-junction table UnlockCarChallengeForCar walks).
    // DWARF h:415, header-inline: no ARTIST copy; StreetManager::FindRivalsByDistrict 0x82336378
    // inlines the IsNull test and the operator-> call.
    const ProgressionData* GetProgressionData() const
    {
        if (mpProgressionData.IsNull())
        {
            return 0;
        }
        return mpProgressionData.GetMemoryResource();
    }

    // X360 0x8237C0D8. Read car lCarId's current colour + palette indices into the two out-params.
    // DWARF h:573: `void GetCarColourAndPalette(CgsID, uint32_t &, uint32_t &) const`.
    void GetCarColourAndPalette(CgsID lCarID, u32& luOutCarColourIndex, u32& luOutCarPaletteIndex) const;

    // X360 0x82363630. Clear the deform/damage on the just-repaired car lCarId.
    void RepairUnlockedVehicle(CgsID lCarId);

    // The embedded achievement manager (X360 *(progmgr+133432)); DriveThruManager routes
    // OnFindAllCarParks / OnBodyShop through it.
    //
    // ⭐ [gateui] BODIED 2026-08-20 (owner `deps`). Measured UNDEF external in
    // StuntManager_gUI_00.obj. It is a plain read of the pointer Prepare2 installs: the
    // member below is documented as X360 +0x20938 == 133432, which is the very word
    // CheckForSpecialCarUnlocks @0x82396058 dereferences (`OnGameCompletion(*(a1 + 133432))`)
    // and that StreetManager / ChallengeManager / ImageManager all reach the same way. Not a
    // by-value sub-object despite the older "embedded" wording -- the X360 loads a pointer.
    // DWARF :588 types the return `StuntModeScoring::AchievementManager *`; the committed
    // `BrnGameState::AchievementManagerBase *` is what every in-tree consumer is written
    // against and what the X360 ledger attests, so it is kept.
    // ⚠️ FLAG (PC bring-up, NOT introduced here): nothing in the mounted set calls Prepare2,
    // so this returns NULL today. Every console caller asserts it non-null first and
    // StuntManager_gUI_00.cpp reproduces that assert -- so a null shows up as the console's
    // own diagnostic, not a silent deref.
    // (Body in BrnProgressionManager.cpp, next to its bodied accessor siblings.)
    // DWARF h:647, header-inline: no ARTIST copy; DriveThruManager::HandleDriveThru loads
    // +0x20938 directly (0x8239B174).
    BrnGameState::AchievementManagerBase* GetAchievementManager() { return mpAchievementManager; }

    // DWARF h:546, header-inline: ARTIST has no symbol. CheckForOnlineChallengeUnlocks 0x82333100 inlines it
    // (0x823331FC..0x82333214): the trophy (type 10), then the achievement manager at +0x20938 told how
    // many players the cleared block was for.
    void CompleteFreeburnChallengeBlock(s32 liNumPlayers)
    {
        OnTrophyUnlock(10);
        mpAchievementManager->OnFreeburnChallengeBlockComplete(liNumPlayers);
    }

    // DWARF h:541, header-inline: ARTIST has no symbol. EndChallenge 0x8234DE30 inlines it (the profile at
    // +0x170 records the challenge, then the achievement manager at +0x20938 gets the new count).
    void CompleteFreeburnChallenge(CgsID lChallengeID)
    {
        const u32 luCompletedChallengeCount = mProfile.CompleteFreeburnChallenge(lChallengeID);
        mpAchievementManager->OnFreeburnChallengeComplete(luCompletedChallengeCount);
    }

    // ------------------------------------------------------------------------
    // ADDITIVE GROW (declare-only) for the BrnGameState::CarSelectManager (junkyard car-select) TUs.
    // Signatures + semantics are X360-asm-attested; bodies land with the ProgressionManager TU.
    // ------------------------------------------------------------------------

    // X360 0x823701D8. The player's current progression rank, CLAMPED to the loaded
    // ProgressionData's rank table: a negative cached rank answers 0, and a rank at or past the
    // table's end answers count-1. Compared against a car's required rank in
    // IsThisCarInCurrentUnlockSequence, and sign-extended from a byte by
    // GameStateModule::OnPlayerCarChange.
    s8 GetProgressionRank() const;   // DWARF BrnProgressionManager.h:270 int8_t; ARTIST ends `extsb r3` (0x8237023C)

    // DWARF BrnProgressionManager.h:580..586; inlined in ARTIST ShowModeResults
    // (0x82343CE4, 0x82343D08, 0x82343D90..94).
    CgsID GetNewlyUnlockedCarID() { return mNewlyUnlockedCarID; }
    bool HasJustRankedUp() { return mbHasJustRankedUp; }
    void ClearRankUpCache()
    {
        mbHasJustRankedUp = false;
        mNewlyUnlockedCarID = 0;
    }

    // ADDITIVE GROW [pause-stats wave 2026-08-29] -- miMaxCarCount (+133468), read BY NAME so
    // the GUI bridge stays off the raw offset. TranslateGameActionsToGuiEvents case 180
    // @0x823EC8D4 reads it (`lwzx r7, r29, 0x69598C` == manager+133468) as the DENOMINATOR of the
    // panel's "Cars N of M" line, and again halved (`srawi r7,r7,1 / addze`) as the "drivers"
    // total. X360-inlined, no standalone symbol.
    // ⚠️ FLAG, AND IT CUTS AGAINST THE MEMBER'S OWN NAME: this member is documented below as
    // "AddCar increments it for every E_UNLOCK_TYPE_SPONSOR car and once more for CARBEAGT",
    // with the name FLAGGED as inferred from those two increments alone. This consumer uses it
    // as the total number of collectable cars. Both readings cannot be right; the offset is
    // certain, the NAME is not. Left as-is rather than renamed on one more witness.
    s32 GetMaxCarCount() const { return miMaxCarCount; }   // DWARF :429; X360 +0x2095C (was GetSponsorCarCount -- renamed 2026-09-06, see the member)

    // ------------------------------------------------------------------------
    // [stuntrace waveB fix round, 2026-08-26] ADDITIVE GROW -- the two per-mode rank queries the
    // road-rage takedown target hangs on (verify batch 5 MF5). Shapes are DWARF-attested
    // (dwarfdump .../BrnProgressionManager.h:282 and :285) and the argument registers were re-read
    // from the asm, not taken from the implementer report.
    // [x] NO LONGER DECLARE-ONLY -- BOTH ARE BODIED as of the 2026-08-26 CLOSURE round, in
    // BrnProgressionManager.cpp, together with GetStuntRunScoreTarget below. The one type they
    // needed, BrnProgression::ProgressionRankData, grew the four DWARF-named rank-up threshold
    // bytes (BrnGameModeParams.h) to make it possible.
    // ------------------------------------------------------------------------

    // X360 0x8237B4E8. The player's progression rank scoped to ONE offline game mode. DWARF
    // returns int8_t, which is why every X360 caller `extsb`s r3 -- e.g.
    // ModeManager::GetRoadRageTakedownTarget @0x82327518 calls it three times, always as
    // `li r4,3 / lwz r3,0x6D5C(this) / bl ... / extsb`, and ModeManager::SetupGameMode
    // @0x8234B158 does the same at 0x8234B544..0x8234B558.
    s8  GetProgressionRankForGameMode(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType) const;

    // DWARF BrnProgressionManager.h:561, header-inline (no .cpp definition, no ARTIST copy). The four
    // modes with their own rank ladder: ModeManager::SetupOpponentData tests it as the compare chain
    // `cmpwi 0 / 3 / 7 / 8` that builds a bool (ARTIST 0x82329610..0x8232963C); the same four modes
    // are the ones GetProgressionRankForGameMode's assert admits.
    bool DoesGameModeRankUpIndividually(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType) const
    {
        return leGameModeType == BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_RACE ||
               leGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE    ||
               leGameModeType == BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK ||
               leGameModeType == BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN;
    }

    // ------------------------------------------------------------------------
    // ⭐⭐ [stuntrace wave D, D3] THE THREE RANK-AS-RATIO QUERIES StartGameModeParams::
    // SetProgressionRankAsRatio is fed from. GameStateModule::StartModeAtLights @0x82396CF8 forks
    // between the first two on the mode (@0x823970E0..0x82397134: modes 0, 3, 7 and 8 take the
    // per-mode pair, everything else takes the global one), and the value it publishes scales the
    // event's difficulty -- StuntAttackMode::Start and RaceMode::Start both read it back.
    // All three are BODIED in BrnProgressionManager.cpp; each is walked instruction for
    // instruction from its own export (the Hex-Rays pseudocode of all three is float/int-union
    // garbage -- the returns live in f1 and IDA drops them -- so the asm is the only source).
    // ------------------------------------------------------------------------

    // X360 0x82370340. `clamp(lfRank / (rankCount - 1), 0, 1)`, with the console's own
    // "Max Rank set to <n>" assert (BrnProgressionManager.cpp:3995) when the denominator is not
    // positive and its "Normalised rank is ..." debug line. The two clamps are the asm's fsel
    // pair @0x8237044C/0x82370458 against 0.0f (flt_82001CC0) and 1.0f (flt_82001C98).
    f32 GetProgressionRankNormalised(f32 lfRank) const;

    // X360 0x8237B610 (exported unnamed; called by StartModeAtLights @0x82397134 as the
    // GLOBAL arm of the rank fork). DWARF BrnProgressionManager.cpp:3759: the no-argument
    // overload, one local lfCurrentRank. Feeds GetProgressionRankNormalised(f32) the player's rank --
    // the last authored rank when the cached rank byte has reached the rank COUNT, otherwise
    // GetProgressionRank(). The ledger names 0x8237B610 only after the conductor files the
    // identified_functions entry (state r61 request).
    f32 GetProgressionRankNormalised() const;

    // X360 0x8237BE10. The PER-MODE rank ratio: the mode's own rank, plus the player's fractional
    // progress between that rank's win threshold and the next one, expressed as a PERCENTAGE and
    // then scaled by 0.01 -- the console literally computes `100.0f / maxRank` (flt_820049E0 ==
    // 100.0f @0x8237BF10) and multiplies the sum by flt_82029F24 == 0.01f @0x8237BF6C.
    // Returns flt_82001C98 == 1.0f when the mode is already at (or past) the last rank.
    f32 GetProgressionRankForGameModeNormalised(
            BrnGameState::GameStateModuleIO::EGameModeType leGameModeType) const;

    // ------------------------------------------------------------------------
    // [stuntrace waveB CLOSURE round, 2026-08-26] ADDITIVE GROW (declare-only). X360 0x8237B6B0.
    // The stunt-race target score when the profile carries no per-event target: interpolate the
    // event's per-rank stunt scores across the player's position BETWEEN two progression ranks,
    // then round to 2 significant figures. Its ONE caller is StuntAttackMode::Start @0x82332150
    // (`lwz r3, 0x6D5C(modeMgr) / mr r4, r31 (lpGameModeParams) / mr r5, r29
    // (lpStartGameModeParams) / bl`), so the argument shape below is register-attested, not
    // inferred; the body reads the event record off the START params (`lwz r19, 0x32C(r5)` ==
    // StartGameModeParams::mpEventData) and never dereferences the GameModeParams* at all -- the
    // second parameter is carried for the console's signature, exactly as it is passed.
    // Return type is the s32 the caller `extsw`s at 0x82332154 before converting it to f32.
    //
    // [x] BODIED 2026-08-26 (CLOSURE round), BrnProgressionManager.cpp. The banner that stood here
    // listed FOUR blockers; three were already false when it was written and the fourth closed in
    // the same round, so the frontier is gone rather than deferred:
    //   (a) "a real ProgressionRankData LAYOUT" -- it needs exactly ONE byte, rank+0x61, which is
    //       now ProgressionRankData::GetNumWinsToRankUpStunt (DWARF BrnProgressionRankData.h:311)
    //       and is reached through GetRankThresholdForEvent, so no offset arithmetic enters the
    //       body. [2026-08-26 MOUNT-CLOSURE round: the real layout now exists in full --
    //       SharedClasses/Progression/BrnProgressionRankData.h, 112 bytes with a sizeof pin -- and
    //       the BrnGameModeParams.h stand-in this line used to name is retired.]
    //   (b) RaceEventData::GetRankScore @0x823543D0 -- was already bodied (BrnRaceEventData.cpp:42);
    //   (c) BrnMath::RoundWithNumSignificantFigures -- was already bodied (BrnMathUtils.cpp:123);
    //   (d) GetRankThresholdForEvent -- bodied this round, just below.
    // The de-inlined shape the old banner recorded proved correct against the asm, with two
    // corrections worth keeping: the top-rank test is against `(s8)(rankCount - 1)` (the console's
    // own liLastRankForGameMode, `extsb` of count-1), and the console's tail carries TWO
    // RoundWithNumSignificantFigures calls -- one inside the dropped debug-print block whose result
    // is discarded, and the real one at 0x8237BDFC. Rounding twice would be the naive transcription.
    // Assert: "lpStuntRunEventData != NULL" (line 3891).
    s32 GetStuntRunScoreTarget(const BrnGameState::GameModeParams* lpGameModeParams,
                               const BrnGameState::StartGameModeParams* lpStartGameModeParams) const;

    // X360 0x82370260. The event-count threshold at which a given rank is reached for a given
    // mode. DWARF :285 `int32_t GetRankThresholdForEvent(int32_t, EGameModeType)`; the argument
    // order is fixed by the two out-of-line calls in ModeManager::GetRoadRageTakedownTarget --
    // 0x82327774..0x82327780 (`li r5,3` == the mode, `mr r4,r28` == the rank) and
    // 0x82327788..0x823277A8 (`addi r4,r28,1`, same `li r5,3`).
    s32 GetRankThresholdForEvent(s32 liProgressionRank,
                                 BrnGameState::GameStateModuleIO::EGameModeType leGameModeType) const;

    // X360 0x8237A970. Add lCarId to the player's owned-car list with unlock-type leUnlockType and
    // return the new CarData record (asserts the result non-null internally). ⚠️ ARG SHAPE: the X360
    // call from ProgressionManager::OnPlayerCarChange @0x8237AC38 passes (this, carId, 0) -- the
    // Hex-Rays 11-argument prototype is register-pair noise. Modelled as the 2-arg form both real
    // call sites use.
    CarData* AddCar(CgsID lCarId, s32 leUnlockType);

    // X360 0x8237AC38. The progression layer's half of a player-car swap: persist the chosen car +
    // wheel onto the profile, make sure the car is owned, and cache the car's chosen-livery record.
    // When lbUpdateProfile is false it only clears the cached current-car record.
    // ARG SHAPE FROM ASM: r3=this, r4=carId, r5=wheelId, r6=the bool.
    void OnPlayerCarChange(CgsID lCarId, CgsID lWheelId, bool lbSetAsSpawnCar);   // DWARF cpp:1215

    // ⭐⭐ [L4 boot order 2026-09-28] X360 0x823893A8 -- OnLoadProfile. DWARF BrnProgressionManager.h
    // `void OnLoadProfile();` (PS3 0x27D63C). The progression layer's half of a profile load; its sole
    // caller is GameStateModule::OnProfileLoaded @0x82397310. Restores the rank cache from the loaded
    // profile, raises the medal / rival / drive-thru refresh requests, and re-derives miMaxCarCount
    // (the list's selectable-minus-sponsor count, plus one per sponsor car and one for "CARBEAGT" that
    // the profile owns). Body: BrnProgressionManager.cpp.
    void OnLoadProfile();

    // ---- [issue #10 "miles driven not recorded", 2026-09-06] the per-frame tick ---------------
    // X360 0x823A4F68 (DWARF BrnProgressionManager.cpp:304). Called by GameStateModule::
    // PreWorldUpdate @0x823A5328 inside its `(lUpdateSet & 8)` leg, after TriggerQueryManager::
    // PreWorldUpdate and before CheckIfPlayerIsAtJunctionWithAnEvent. ARG SHAPE FROM THE ASM
    // (0x823A5B84..0x823A5B9C): f1 = the SIM timestep (gsm+292284), f2 = the GAME timestep (f31),
    // r6 = lpOutput, r7 = gsm+235488 (the module's active-race-car snapshot), r8 = the caller's
    // update-set halfword, r9 = lbIsInJunkyard -- the two floats ride f1/f2 and skip r4/r5,
    // which is why the Hex-Rays prototype shows nine parameters for six.
    // Body: real-time tally; when the player car is active and this is not a network catch-up
    // step (bit 0), the in-car time tally, then EITHER the spawn-pose save (junkyard) OR the
    // distance integral (AddDistanceDriven, mfSpeedMPH * 0.44704 * simStep); then the deferred
    // medal / all-win-types / all-rivals-beaten / forced-autosave / rivals / trophy legs.
    void PreWorldUpdate(f32 lfSimTimeStep, f32 lfGameTimeStep,
                        BrnGameState::GameStateModuleIO::OutputBuffer* lpOutputBuffer,
                        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                        BrnUpdateSet lUpdateSet, bool lbIsInJunkyard);

    // X360 0x823668F0 (DWARF BrnProgressionManager.cpp:3523). `fabs` the metres, add them to the
    // profile's online OR offline tally (the offline arm also feeds the per-car-type tally), then
    // to the current livery's own mfDistanceDriven when a livery is cached (+133332 non-null) --
    // the float CopyScoringDataToOutput publishes as mfDistanceDrivenInCurrentCar, i.e. the
    // HUD odometer. Sole console caller: PreWorldUpdate above.
    void AddDistanceDriven(f32 lfDistance, bool lbOnline);

    // X360 UpdateExitState de-inlined byte poke at ProgressionManager+133489 (`stbx 1`) -- a
    // rivals-update request flag. FLAG: de-inlined byte poke, not a named member in the exports.
    void RequestUpdateRivals() { mbUpdateRivalsRequested = true; }   // DWARF h:407, no ARTIST copy

    // Debug info BrnProgressionManager.h, all three inlined into ProcessGameEvents
    // (cases 26, 149 and 147): one byte store of 1 at +0x20975 / +0x20981, and the mugshot count
    // bump + achievement hook (body in BrnProgressionManager_wBT_05.cpp).
    void SetCheckForAllEventTypeComplete() { mbCheckAllWinTypesPending = true; }
    void ShowShutDownAllIfNeeded()         { mbShowShutDownAllIfNeeded = true; }
    void OnMugshotSent();
    // DWARF :424 and :403 (body h:1234), header-inline: the stunt manager's way to the profile's stunt element records.
    void AddStuntElement(BrnGameState::StuntElementType leStuntElementType, CgsID lId, BrnWorld::ECounty leCounty)
    {
        mProfile.AddStuntElement(leStuntElementType, lId, leCounty);
    }
    void OnPropHit(u16 luZoneId, u16 luPropId) { mProfile.RecordPropHit(luZoneId, luPropId); }
    // DWARF h:480 / h:483: the image manager's way to the profile's mugshots.
    s32 AddMugshot(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, MugshotInfo::UniquePlayerID lUniquePlayerID,
                   CgsSystem::DateAndTime lCaptureDate, BrnWorld::WorldRegion lWorldRegion);
    s32 DeleteMugshot(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, s32 liMugshotIndex);
    bool LockOrUnlockMugshot(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, s32 liMugshotIndex);
    s32 GetNumMugshots(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType);
    MugshotInfo* GetMugshotInfo(BrnGameState::GameStateModuleIO::EImageGalleryType leMugshotType, s32 liMugshotIndex);

    // X360 UpdateExitState de-inlined byte poke at ProgressionManager+133512 (`stbx 1`) -- a
    // drive-thrus/rivals dirty flag. FLAG: de-inlined byte poke, not a named member in the exports.
    void SetDriveThrusDirtyFlag() { mbDriveThrusDirty = true; }      // DWARF h:469, no ARTIST copy

    // [minimap blips, issue #9, 2026-09-07] the CONSUMER side of that byte. The console's
    // GameStateModule::PreWorldUpdate reads it (ProgressionManager +0x20988), clears it in the
    // same breath, and only then decides whether to run SendSetUpAllDriveThrusMessage. The pair
    // below is that read + clear, by name -- the same de-inlined-byte-poke idiom as the setter.
    bool IsDriveThruDataDirty() const     { return mbDriveThrusDirty; }
    void ClearDriveThruDataDirtyFlag()    { mbDriveThrusDirty = false; }

    // X360 this+133448 (0x20948). The loaded vehicle list the progression layer resolves car
    // records through (ProgressionManager::OnPlayerCarChange / GetCarColourAndPalette / AddCar all
    // read it). ✅ [progression wave: lifecycle, 2026-09-06] the "nothing installs it yet" FLAG
    // that stood here is paid: the console's own installer is ApplyVehicleList @0x82359A20
    // (declared in this lane's block at the end of the class), which GameStateModule::Prepare
    // calls at stage 8. This setter is the PC stand-in that pre-dated it and is kept only because
    // the same call site still needs one line; see the ApplyVehicleList banner.
    void SetVehicleList(const BrnResource::VehicleList* lpVehicleList);

    // ========================================================================
    // [stuntrace waveB / agent 10 -- THE EVENT-FINISH PROGRESSION WRITERS]
    // Bodies in BrnProgressionManager_EventFinish.cpp (a per-function partfile of this TU,
    // the house Scoring/BrnScoringSystem_*.cpp precedent). Shapes are the DecFIGS DWARF's
    // (references/DecFIGS/dwarfdump/GameSource/GameState/Progression/BrnProgressionManager.h
    // :330 / :564 / :270) with the X360 asm as the tiebreaker on argument roles.
    // ========================================================================

    // X360 0x823A0040. THE offline progression payoff: called from ModeManager::ShowModeResults
    // @0x823436D0 for offline modes {0,3,5,7,8} once a mode has finished. Marks the profile's
    // ProfileEvent finished/won, tallies the game-mode completion + win, arms the "all win types"
    // deferred check, unlocks the event's car, and posts the autosave / traffic-scale actions.
    // DWARF :330 `void OnEventFinishUpdateProfile(InputBuffer::GameActionQueue*, uint32_t,
    // ShowModeResultsAction*, BrnGameState::GameStateModuleIO::EGameModeType);`
    void OnEventFinishUpdateProfile(BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue,
                                    u32 luEventId,
                                    BrnGameState::GameStateModuleIO::ShowModeResultsAction* lpAction,
                                    BrnGameState::GameStateModuleIO::EGameModeType leGameModeType);

    // X360 0x82366B30. True when the profile's ProfileEvent for luEventId already carries
    // E_FLAG_RANK_WIN (the asm's `(flags >> 2) & 1`). ModeManager::ShowModeResults negates it to
    // fill the results action's "first win" byte. DWARF :564 `bool HasEventBeenWonPreviously(uint32_t);`
    bool HasEventBeenWonPreviously(u32 luEventId);

    // X360 0x82370180. True when the cached progression-rank byte has reached the loaded
    // ProgressionData's rank COUNT (i.e. the player is past the last authored rank). Note this
    // reads the RAW sign-extended byte, not the clamped GetProgressionRank(). DWARF :270
    // `bool PlayerHasFinishedLastRank() const;`
    bool PlayerHasFinishedLastRank() const;

    // DWARF BrnProgressionManager.h:196: the index of the last authored rank. PS3 0x24D4E4; ARTIST inlines it
    // (UpdatePlayerMedals 0x8239FE70..0x8239FE94).
    s8 GetLastProgressionRank() const;

    // DWARF BrnProgressionManager.h:319: add the car as an unlock unless the profile already owns it. PS3 0x25ECC0; ARTIST
    // inlines it (UnlockDefaultPlayerCars 0x8237C010..0x8237C070).
    void UnlockCar(CgsID lCarToUnlock);

    // Installer for the mpTrainingManager back-pointer below (X360 +133440). Same shape/precedent
    // as SetVehicleList. ⚠️ FLAG (PC bring-up): nothing calls it yet -- see the member's banner.
    void SetTrainingManager(BrnGameState::TrainingManager* lpTrainingManager);

    // ========================================================================
    // ⭐⭐ [D1 profile-event-list wave, 2026-08-27] THE PROFILE EVENT-LIST PRODUCER.
    // Bodies in BrnProgressionManager.cpp. These two are the ONLY console writers of the
    // profile's ProfileEvent table anywhere in the image: Profile::AddEvent @0x82359EB8 has
    // EXACTLY ONE xref in BURNOUT_X360_ARTIST.XEX and it is UnlockToProgressionRank.
    //
    // Before this landed, mProfile.GetEventCount() was 0 for the whole run and every consumer
    // that looks a record up got NULL -- which is the root of the "winning an offline event
    // asserts `lpEvent` (BrnProgressionManager.cpp:1669) then crashes" class, and of the five
    // [PC GUARD]s the 2026-08-27 flyby wave had to add in BrnPreRaceFlyBy_wJ_06/07.cpp.
    // ========================================================================

    // X360 0x8239DDE8. DWARF :674 `void UnlockToProgressionRank(int8_t, InputBuffer::
    // GameActionQueue*);`. Two disjoint bodies selected by the rank argument:
    //   li8Rank == 0 -> the NEW-PROFILE unlock: walk every authored EventJunction and give the
    //                   profile a ProfileEvent for each junction that has an OFFLINE event,
    //                   tallying its game-mode type; then the default-car / starting-drive-thru
    //                   arms and the rank tail.
    //   li8Rank != 0 -> the RANK-UP path: AchievementManagerBase::OnLicenseUpgrade + the
    //                   licence-upgrade telemetry event, then the same rank tail.
    // Console callers: UpdatePlayerMedals @0x8239FE50 (via PreWorldUpdate's medals-dirty gate)
    // and four ProgressionDebugComponent skip-to-rank entries. See the body banner for exactly
    // which arms are landed and which are parked on unmounted siblings.
    void UnlockToProgressionRank(s8 li8Rank,
                                 BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue);

    // X360 0x82366628. DWARF :678 `void AddEventTypeToEventTotals(const EventJunction*);`.
    // Maps the junction's OFFLINE event's data mode (RaceEventData +0xEC) through GetEvent()
    // to a runtime EGameModeType and bumps mProfile.maGameModeTypeAmount for it -- the
    // denominator of every "Races 3/12"-style progression readout.
    void AddEventTypeToEventTotals(const EventJunction* lpEventJunction);

    // ========================================================================
    // BODIED in this TU (BrnProgressionManager.cpp). All nine X360-asm-attested. Each reaches
    // its members BY NAME through the layout modelled below; no raw-offset pointer arithmetic.
    // ========================================================================

    // X360 0x827DEA50. Constructor: resets the 18 manager-handle head slots to the -1 sentinel,
    // marks the embedded Profile's index->element containers unconstructed, installs the debug
    // component's vtable, and empties the two intrusive event lists. EXECUTED in the boot trace.
    ProgressionManager();

    // X360 0x8239DC98. Two-phase load entry: validates the output/queue/trigger/achievement
    // pointers, loads the progression resource, wires the trigger-data + achievement back-pointers,
    // computes landmark AI-section indices, processes the loaded preset races, registers the debug
    // component and sets up the roaming sections. Returns true on a successful load.
    // ⭐⭐ NAME + TYPE CORRECTION (drive-thru wave, 2026-08-27): a3 is the MODE MANAGER, not the
    // GameState module. It was committed as `void* lpGameStateModule` -> `mpGameStateModule`, but
    // (a) the sole caller already passes `&mModeManager` (BrnGameStateModule.cpp:887), and (b) the
    // console proves the type: SendGameCompletionResults @0x82395C28 does `lwzx r11, r31, 0x2093C`
    // then `lwz r11, 0xD94(r11)` -- +0xD94 == 3476 == ModeManager::meCurrentGameModeType, whose
    // getter this header can now call. A void* back-pointer that is silently the wrong class is how
    // a +3476 read lands in the wrong object.
    // FLAG: the SetupRoamingSections argument list is still modelled as the void* the X360 forwards.
    //
    // ⚠️ SIGNATURE CORRECTION (2026-08-11): the fourth argument is the GameState module's
    // EventReceiverQueue<3072,16> (X360 `a1 + 232384`, the same queue GameStateModule::Prepare
    // hands TriggerQueryManager::Prepare), NOT the VariableEventQueue<13312,16> game-action queue
    // the earlier declaration named. LoadProgressionData below drains replies out of it, so the
    // wrong type was not merely cosmetic.
    bool Prepare2(BrnGameState::GameStateModuleIO::OutputBuffer* lpOutput,
                  BrnGameState::ModeManager* lpModeManager,
                  CgsModule::EventReceiverQueue<3072, 16>* lpReceiverQueue,
                  const BrnTrigger::TriggerData* lpTriggerData, BrnGameState::AchievementManagerBase* lpAchievementManager);

    // X360 0x82399ED0. The console's PROGRESSION.DAT loader -- the resumable five-stage machine
    // Prepare2 gates on. Returns true once the "ProgressionData" resource has been acquired and
    // bound into mpProgressionData; false while a reply is still outstanding.
    bool LoadProgressionData(BrnGameState::GameStateModuleIO::OutputBuffer* lpOutput,
                             CgsModule::EventReceiverQueue<3072, 16>* lpReceiverQueue);

    // X360 0x82311520. True when road rules are available: the player has reached medal-progress >= 4
    // OR either road-rules-availability flag is set. (Read off the embedded Profile + two tail flags.)
    // DWARF BrnProgressionManager.h:597 `bool AreRoadRulesAvailable() const;`; no BrnProgressionManager.cpp entry, only the
    // _compile entries of BrnGameStateUnity and BrnGameStateScoringAndModesUnity (header-inline, emitted per unit: ARTIST's
    // out-of-line copy 0x82311520 opens the ScoringAndModes unity). The body, with its callee's calls (DWARF _compile
    // BrnGameStateUnity.cpp:3322..3336): GetMedalCountFromTheStart, then the two u32 header-inline getters; ARTIST tests each
    // with an unsigned `> 0` (cmplwi / bgt).
    bool AreRoadRulesAvailable() const
    {
        return mProfile.GetMedalCountFromTheStart() >= 4u ||
               GetNumberOfParCrashRoadRulesRuledByPlayer() > 0 ||
               GetNumberOfParTimeRoadRulesRuledByPlayer() > 0;
    }

    // X360 0x82359850. Map an offline game-mode index (0..5) to its E_RACE_EVENT_TYPE event id. Asserts
    // (and returns -1) for an unknown mode. Pure index->constant map, no member access.
    static s32 GetEvent(s32 liGameType);

    // X360 0x82359960 (static, no `this` in r3: DWARF GetOnlineEventModeTypeFromRaceEventData, BrnProgressionManager.h:603). Map an online game-mode index (0..2) to its event id. Asserts (returns -1) for an
    // unknown mode. Pure index->constant map, no member access.
    static s32 GetOnlineEventModeTypeFromRaceEventData(u32 luGameType);

    // X360 0x823635C0. True when the player already owns lCarId (linear scan of the embedded Profile's
    // owned-car list). Routes through the named Profile car accessors.
    // DWARF h:381, header-inline (no .cpp dump defines it; PS3 expands it everywhere): the car scan is Profile::FindCar,
    // expanded at 0x823635C0..0x82363628 (count at Profile+0x26C, records from +0x280, stride 0x18, no assert).
    bool IsCarUnlocked(CgsID lCarId) const { return mProfile.FindCar(lCarId) != 0; }

    // RepairUnlockedVehicle(CgsID) (X360 0x82363630) is declared once above (the DriveThruManager
    // additive grow); its body is reconstructed in this TU's .cpp.

    // X360 0x823114A8. Replace the whole 64-entry road-rules challenge-score table from lpaChallengeScores
    // (2560-byte copy). Asserts the source non-null then delegates to the embedded Profile.
    void SetRoadRuleChallengeData(const BrnStreetData::ChallengePlayerScoreEntry* lpaChallengeScores);

    // X360 0x82311430. Replace the whole 64-entry road-rules network high-score table from
    // lpaChallengeHighScores (3584-byte copy). Asserts the source non-null then delegates to the Profile.
    void SetRoadRuleNetworkHighScores(const BrnStreetData::ChallengeHighScoreEntry* lpaChallengeHighScores);

    // ------------------------------------------------------------------------
    // ADDITIVE GROW (StreetManager wave-C keystone) -- the roads-ruled counter accessors the
    // DWARF declares at BrnProgressionManager.h:516-531. Header-inline in the original: the
    // X360 folds them into StreetManager::GetNumberOfParShowTimeRoadsRuledByLocalPlayer
    // @0x8233F230 (+133456), GetNumberOfParTimeTrialRoadsRuledByLocalPlayer @0x8233F2C0
    // (+133460), GetNumberOfCompleteRoadsRuledByLocalPlayer @0x8233F350 (+133464) and
    // FillInRoadRulesQuery @0x823365A8 (the >= 64 owns-all-roads read).
    // DWARF constness kept verbatim (the Complete getter is non-const).
    // ------------------------------------------------------------------------
    u32  GetNumberOfParCrashRoadRulesRuledByPlayer() const
    {
        return static_cast<u32>(miNumberOfParCrashRoadRulesRuledByPlayer);
    }
    // The tally only ever grows: the test is the setter's own (ARTIST 0x8233F2A4, inlined in StreetManager).
    void SetNumberOfParCrashRoadRulesRuledByPlayer(u32 luNumber)
    {
        if (static_cast<s32>(luNumber) > miNumberOfParCrashRoadRulesRuledByPlayer)
        {
            miNumberOfParCrashRoadRulesRuledByPlayer = static_cast<s32>(luNumber);
        }
    }
    u32  GetNumberOfParTimeRoadRulesRuledByPlayer() const
    {
        return static_cast<u32>(miNumberOfParTimeRoadRulesRuledByPlayer);
    }
    void SetNumberOfParTimeRoadRulesRuledByPlayer(u32 luNumber)
    {
        if (static_cast<s32>(luNumber) > miNumberOfParTimeRoadRulesRuledByPlayer)
        {
            miNumberOfParTimeRoadRulesRuledByPlayer = static_cast<s32>(luNumber);
        }
    }
    u32  GetNumberOfCompleteRoadRulesRuledByPlayer()
    {
        return static_cast<u32>(miNumberOfNumberOfCompleteRoadRulesRuledByPlayer);
    }
    void SetNumberOfCompleteRoadRulesRuledByPlayer(u32 luNumber)
    {
        miNumberOfNumberOfCompleteRoadRulesRuledByPlayer = static_cast<s32>(luNumber);
    }

    // ---- [progression wave: completion] ----
    // The four "all events of a type won" / trophy-queue / derived-car legs whose console CALLER
    // was already live on PC while the body was missing. All seven bodies land in
    // BrnProgressionManager_Completion.cpp (already mounted); every one is read off the X360 asm.
    //
    // X360 0x82389698. PreWorldUpdate's 2 s hold fires this: if the profile has not yet seen the
    // "all <mode> events won" message and the unique-win count has caught up with the authored
    // event count for that mode, post AllEventTypeWonAction (game action 206, size 4) and latch
    // the profile bit. DWARF :1486.
    void CheckForAllModeTypeCompletion(
             BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue, RaceEventData::EModeType leModeType);

    // X360 0x8236F9D8. How many of the profile's events are authored with mode leModeType
    // (walks maEvents, resolves each id through ProgressionData's junction table). DWARF :1530.
    u32 GetEventCountForType(RaceEventData::EModeType leModeType) const;

    // X360 0x82370758. The same walk, additionally requiring (ProfileEvent::GetFlags() &
    // lu16WinTypeMask) != 0 -- i.e. how many DISTINCT events of that mode carry that win flag.
    // DWARF :4283.
    u32 GetEventTypeUniqueWinCount(RaceEventData::EModeType leModeType, ProfileEvent::Flags leWinType) const;

    // X360 0x82395FE8. OnEventFinishUpdateProfile's "every event of this game mode is now
    // completed" seat: a 9-case jump table from EGameModeType onto the matching
    // TrophyUnlockData::UnlockType. DWARF :1881.
    void UnlockTrophyForEventTypeAllCompleted(
             BrnGameState::GameStateModuleIO::EGameModeType leGameModeType);

    // X360 0x823892B8. PreWorldUpdate's trophy arm: post the TAIL element of
    // mQueueOfTrophyCarUnLocks as game action 204 (E_ACTION_TROPHY_UNLOCK, 16 B) and Erase it.
    // DWARF :609.
    void SendTrophyUnlockUpdate(
             BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue);

    // X360 0x8237AD70. Walk a car's derived-livery family (element 0 is the parent) and award
    // every entry the profile does not already own, gated per livery kind on the profile's
    // gold/silver flags. DWARF :1828 `void UnlockDerivedCarCollection(const DerivedCarArray&)`.
    // ⓘ `struct DerivedCarArray` here is an elaborated-type-specifier: it declares
    //   BrnProgression::DerivedCarArray (BrnDerivedCars.h) in the enclosing NAMESPACE, so this
    //   shared header keeps its include set unchanged. The parameter is reference-only, so the
    //   incomplete type is sufficient; the class-key matches BrnDerivedCars.h's `struct`
    //   (a `class` here would mangle differently and lose the definition at link time).
    void UnlockDerivedCarCollection(const struct DerivedCarArray& lrDerivedCarArray);

    // DWARF BrnProgressionManager.h:264 `void GetDerivedPatternVehicleCollection(CgsID, DerivedCarArray &);`, header-inline
    // (PS3 line table: body at BrnProgressionManager.h:1327; parameter names lParentOrSiblingCarId / laDerivedCarArray;
    // no .cpp entry). Defined after the class. OnEventFinishUpdateProfile is its caller (DWARF call list).
    void GetDerivedPatternVehicleCollection(CgsID lParentOrSiblingCarId, struct DerivedCarArray& laDerivedCarArray);

    // X360 0x8238AF78. GameStateModule::ProcessGameEvents' power-park arm: record the rating on
    // the profile, award the online parallel-park trophy, and request the POWER_PARK training
    // tip. DWARF :3502.
    void OnPowerParkResult(s32 liResult, bool lbBetweenOtherPlayers);

    // ---- [progression wave: medals] ---------------------------------------------------------
    // THE LICENCE / RANK-UP CHAIN. Bodies in BrnProgressionManager_Medals.cpp; the console homes
    // all six in BrnProgressionManager.cpp, which is why that partfile fires its asserts with
    // that file's baked path and the binary's own line numbers.
    //
    // UpdatePlayerMedals is the ONLY producer of game action 200 (E_ACTION_UPDATE_PLAYER_MEDALS
    // -> GuiEventMedalUpdate 307) and the ONLY console caller of UnlockToProgressionRank in the
    // whole XEX. Its three seats: OnEventFinishUpdateProfile (P6), PreWorldUpdate's
    // mbPlayerMedalsUpdateRequired arm, and -- transitively -- ProgressionManager::Construct
    // @0x8237A5F8, which seeds that flag at boot (`stbx 1 -> +0x20973` @0x8237A7B0).
    void UpdatePlayerMedals(BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue); // X360 0x8239FE50, DWARF :658
    s8   CalculateRankFromMedalTotal(u32 luMedalTotal) const;   // X360 0x8237AB38, DWARF :604 (const)
    void ClearMedalsOnRankUp();                                 // X360 0x823705D8, DWARF :619
    void UnlockDefaultPlayerCars();                             // X360 0x8237BF98, DWARF :679
    void FixGameModeRanks();                                    // X360 0x82395CD8, DWARF :579
    void DEBUG_ClearMedals();                                   // X360 0x82366BF8, DWARF :685

    // DWARF :477 `void RequestMedalUpdate();` -- the setter DEBUG_ClearMedals' dwarfdump hint
    // list names alongside RequestUpdateRivals (already declared above, body elsewhere). Every
    // console writer of the flag is a `stbx 1` at +0x20973: Construct @0x8237A5F8, OnLoadProfile
    // @0x823893A8, DEBUG_ClearMedals @0x82366BF8 and the four debug-component win adders.
    // Header-inline, like the GetIsNewProfile / SetMedalCountFromTheStart pairs in BrnProfile.h.
    // ⓘ RequestUpdateRivals is NOT re-declared here: it is already on this class at line ~584
    // (added by another lane of this wave under the descriptive "de-inlined byte poke" note --
    // the DWARF name at :420 is the same one, so that declaration IS this function).
    void RequestMedalUpdate()  { mbPlayerMedalsUpdateRequired = true; }

    // ⓘ NOT CONSOLE FUNCTIONS. UnlockToProgressionRank @0x8239DDE8 carries its RANK-N arm
    // (@0x8239E034, park Q3) and its shared rank tail (@0x8239E094, park Q4) inline. Both are
    // landed as named helpers in the medals partfile rather than pasted into
    // BrnProgressionManager.cpp, so the un-park at each call site is a single line and the
    // ClearMedalsOnRankUp / Profile-accessor cluster they need stays in one TU. Their banners
    // carry the instruction ranges.
    void UnlockToProgressionRankTail(s8 li8Rank);
    void UnlockToProgressionRankLicenceUpgrade(
            s8 li8Rank, BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue);

private:
    // ========================================================================
    // MINIMAL MEMBER LAYOUT (field ORDER X360-attested; exact byte offsets are X360-only -- the
    // PC build is 64-bit so the embedded Profile / pointer members are naturally wider, and every
    // function reaches its members BY NAME, identical behaviour regardless of byte offset).
    //
    // SCOPE: only the members the nine bodied functions touch are named. The X360 ProgressionManager
    // is far larger (the head region holds 18 manager-handle records whose internal field shape is
    // NOT recovered, and the tail holds further state); those are reserved honestly rather than
    // fabricated. This is NOT the full ProgressionManager layout.
    // ========================================================================

    // *** [progression wave: lifecycle, 2026-09-06] COMMITTED-SHAPE CORRECTION ***
    // This head region was committed as `HandleSlot maHandleSlots[18]` -- "18 manager-handle
    // records whose per-record field shape is unrecovered", with an `s32 mi32Id` at record +0x00
    // that the ctor filled with -1. That reading came from the ctor loop alone (18 stores of -1 at
    // +0x10, stride 0x14) and it is WRONG BY 16 BYTES: the word the ctor writes is not the FIRST
    // field of a record starting at +0x10, it is the LAST field of a record starting at +0x00.
    //
    // The producer settles it. ProgressionManager::SetupRoamingSections @0x8236FE60 -- the fifth
    // and last call the console's Prepare2 makes -- walks this exact region:
    //   0x8236FEF8  mr   r28, r31              -- the cursor starts at THIS, i.e. +0x00
    //   0x8236FF00  stw  r17, 0x10(r28)        -- `array.Clear()`: the count word is at record +0x10
    //   0x8236FF78  lwz  r11, 0x10(r28) ; cmplwi 8 ; "Too many roaming locations in district"
    //                                          -- the capacity is 8, asserted against that count
    //   0x8236FFC0  bl   short_8___Append      -- Array<int16,8>::Append(&record, &sectionIndex)
    //   0x8236FFE0  addi r28, r28, 0x14        -- 20-byte stride
    //   0x8236FFE4  cmpwi r27, 0x12            -- eighteen of them, one per district
    // So the record is `Array<s16,8>`: eight halfwords (16 bytes) followed by the count word at
    // +0x10, total 20 -- and the ctor's -1 is CgsArray's own KI_UNCONSTRUCTED sentinel, the value
    // whose whole purpose is to make the "Array used before Construct/Clear was called" assert
    // (CgsArray.h:336, which SetupRoamingSections carries verbatim) fire. Modelling it as a leading
    // id word put the sentinel in maElements[0..1] and left the real count word as stack garbage.
    //
    // NAME AND ELEMENT TYPE ARE THE DWARF'S, VERBATIM -- this is not an inference from the asm
    // alone. references/DecFIGS/dwarfdump/.../BrnProgressionManager.h carries
    //     typedef Array<std::uint16_t,8u> RoamingSections;              // BrnGameStateTypes.h:202
    //     ProgressionManager::RoamingSections[18] maRoamingSections;    // BrnProgressionManager.h:822
    // as the FIRST data member of the class, immediately before mProfile -- which is exactly the
    // +0x00 the producer's cursor starts at, and exactly the +0x170 mProfile already sits at
    // (18 * 20 == 360 == 0x168, padded to the Profile's alignment). Element type u16, matching
    // `sth r3` storing FindNearestAISection's u16 return. The rivals lane's AddRivalToWorld banner
    // reached the same member independently in this wave.
    static const s32 KI_DISTRICT_COUNT                    = 18;   // the ctor / SetupRoamingSections loop bound
    static const s32 KI_MAX_ROAMING_SECTIONS_PER_DISTRICT = 8;    // "Too many roaming locations in district"
    typedef CgsContainers::Array<u16, KI_MAX_ROAMING_SECTIONS_PER_DISTRICT> RoamingSections;   // DWARF BrnGameStateTypes.h:202

    // The player's persisted profile (the X360 reaches it as the by-value sub-object at this+0x170).
    // Every Profile-facing bodied function (IsCarUnlocked / RepairUnlockedVehicle / SetRoadRule* /
    // AreRoadRulesAvailable's medal read) goes through this named member.

    // ⭐ X360 +133128 (0x20808) -- THE TROPHY-CAR UNLOCK QUEUE, named by the console's own assert
    // strings: SendTrophyUnlockUpdate @0x823892B8 fires
    // "mQueueOfTrophyCarUnLocks[lTrophyUnlockToSend].meUnlockType != TrophyUnlockData::
    //  E_UNLOCKTYPE_NONE" and "...mCarToUnlock != kCGSID_NULL" against its elements.
    // UnlockCarFromTrophy appends; SendTrophyUnlockUpdate posts the tail element as game action
    // 204 (size 16) and Erases it. The 12-entry bound is the X360 template instantiation
    // Array<TrophyUnlockAction,12> (Append @0x8235E1F0 / Erase @0x8235E318), and the arithmetic
    // closes: 12 * 16 == 192 == 0xC0, and Construct @0x8237A5F8 zeroes exactly +133320 ==
    // 133128 + 192, which is the count word SendTrophyUnlockUpdate's "Array used before
    // Construct/Clear was called" assert reads.

    // The player's road-rules-ruled tallies (X360 +133456 / +133460 / +133464).
    // *** FLAG -- COMMITTED-NAME CORRECTION (StreetManager keystone, wave B) ***
    // Previously committed as mi32RoadRulesAvailableFlagA/B ("availability flags");
    // the DecFIGS DWARF (BrnProgressionManager.h:152/:155/:158) names them, and the
    // StreetManager tally functions prove the semantics:
    //   GetNumberOfParShowTimeRoadsRuledByLocalPlayer @ 0x8233F230 maxes +133456
    //     with the CRASH-score tally,
    //   GetNumberOfParTimeTrialRoadsRuledByLocalPlayer @ 0x8233F2C0 maxes +133460
    //     with the TIME-score tally,
    //   GetNumberOfCompleteRoadsRuledByLocalPlayer @ 0x8233F350 stores the
    //     both-scores tally at +133464.
    // AreRoadRulesAvailable's nonzero-OR reads stay correct under the rename.

    // Prepare2 back-pointers (X360 +0x20924 / +0x2093C / +0x20938). Typed as the X360 forwards them.

    // ---- [drive-thru wave 2026-08-27] the two CONSTRUCT back-pointers ComputeCompletionPercentage
    // reads. NAMED BY THE CONSOLE'S OWN ASSERT STRINGS: ProgressionManager::Construct @0x8237A5F8
    // asserts "lpStreetManager != NULL" / "lpStuntManager != NULL" on its 3rd and 5th arguments and
    // then stores them at +133424 and +133444 respectively (`*(a1 + 133424) = a3;
    // *(a1 + 133444) = a5;`). These are Construct's, not Prepare2's.
    // ✅ [progression wave: lifecycle, 2026-09-06] THE FLAG THAT STOOD HERE IS PAID. It said
    // "nothing in the mounted set calls ProgressionManager::Construct, so both read NULL today".
    // Construct @0x8237A5F8 is reconstructed (BrnProgressionManager_Lifecycle.cpp) and
    // GameStateModule::Construct calls it at the console's own position, so both pointers are
    // installed before anything can read them. ComputeCompletionPercentage's own null guards stay
    // (they are the console's contract, not a PC crutch) but they no longer fire.

    // ---- [stuntrace waveB MOUNT-CLOSURE round, 2026-08-26] the landmark -> AI-section cache ----
    // DWARF BrnProgressionManager.h:809/:810 give the record verbatim:
    //     struct LandmarkAISectionIndexPair { uint32_t mId; uint16_t muAISectionIndex; };
    // and BrnProgressionManager.h:826 gives the member:
    //     LandmarkAISectionIndexPair[512] maLandmarkAISectionIndices;
    //
    // THE X360 CONFIRMS BOTH INDEPENDENTLY, and the confirmation is exact rather than
    // circumstantial:
    //   * FindLandmarkAISectionIndex @0x82359AE0 walks the table from `this + 128904` (0x1F788)
    //     with `addi r11, r11, 8` -- an 8-byte stride, i.e. {u32, u16} padded to 8 -- reading
    //     `lwz r8, 0(r11)` for the id and returning `lhz r3, 4(r11)` for the section index.
    //   * ComputeLandmarkAISectionIndices @0x82370008, the table's PRODUCER, writes the same
    //     two slots at the same stride (`*v12 = landmark[+36]`, the section index into +4,
    //     `v12 += 2` over an int*), and its assert names the record's first field: the message
    //     is literally "lpEntry->mId != BrnWorld::KI_INVALID_SECTION_INDEX".
    //   * THE ARITHMETIC CLOSES. 512 * 8 == 4096 == 0x1000, so the table spans +0x1F788..+0x20788
    //     -- and +0x20788 is 133000, which is exactly the offset this header's own
    //     mDebugComponent comment (immediately below, and the very next DWARF member at :827)
    //     already records for the debug component. The array size, the stride and the two
    //     neighbours all agree; nothing here is inferred from a single witness.
    //
    // The LIVE length is NOT stored here -- both the reader and the producer take it from the
    // trigger data (`*(*(this + 0x20924) + 0x34)` == TriggerData::miLandmarkCount, reached
    // through mpTriggerData below). 512 is the authored capacity only.
    struct LandmarkAISectionIndexPair
    {
        u32 mId;                 // +0x00 (DWARF :809) the landmark's own id (Landmark +0x24)
        u16 muAISectionIndex;    // +0x04 (DWARF :810) the nearest AI section to that landmark
    };
    static const s32 KI_LANDMARK_AI_SECTION_INDEX_COUNT = 512;   // DWARF :826 array bound

    // X360 +133000 (0x208A8). The manager owns the full ProgressionDebugComponent by value; its
    // constructor and DebugComponent::Register run in Prepare2's original tail order.

    // *** FLAG -- COMMITTED-TYPE CORRECTION (StreetManager keystone, wave B) ***
    // Previously committed as two "IntrusiveListHead mEventListA/mEventListB" whose
    // Reset() modelled the ctor stores (count=0; three &self links; zeros). That
    // 0,0,0,self,self,self,0 pattern IS BaseResourcePtr's default-construct state
    // (mpResourceMemory/mHandle zeroed @+0x00..+0x08, mpNext/mpPrev/mpThis self-linked
    // @+0x0C/+0x10/+0x14, muThreadId 0 @+0x18), and the DecFIGS DWARF
    // (BrnProgressionManager.h:837/:838) names the two members as the resource
    // pointers below. StreetManager::FindRivalsByDistrict @ 0x82336360 proves the
    // first: it reads +133348's mpResourceMemory and calls
    // ResourcePtr<ProgressionData>::operator-> on it. No committed code used the
    // old names except the ctor's Reset() calls (now the members' own default ctors).
    // X360 +133340 (0x2085C) -- the word LoadProgressionData @0x82399ED0 switches on (`v6 = a1 +
    // 133340`), i.e. the DWARF's ProgressionManager::LoadStage. It sits immediately before the
    // resource pointer below, exactly as the console lays it out. The five states are the
    // console's own switch cases 0..4.
    enum ELoadStage
    {
        E_LOADSTAGE_NOT_STARTED      = 0,   // nothing requested yet
        E_LOADSTAGE_BUNDLE_REQUESTED = 1,   // LoadBundle("Progression.dat") issued
        E_LOADSTAGE_BUNDLE_LOADED    = 2,   // reply in; about to acquire
        E_LOADSTAGE_ACQUIRE_REQUESTED= 3,   // AcquireResource("ProgressionData") issued
        E_LOADSTAGE_DONE             = 4    // mpProgressionData bound
    };


    // ---- the player-car / unlock block (X360 +0x208D0 .. +0x20988) ----------------------------
    // X360 +133328 (0x208D0). The CarData record for the car the player is currently in.
    // OnPlayerCarChange writes it (and clears it on the lbUpdateProfile == false path);
    // GetCurrentCarData() hands it back.
    // Initialization follows the native constructor/lifecycle, without host defaults.
    // X360 +133332 (0x208D4). The chosen-livery record for that car
    // (Profile::GetChosenLiveryDataForBaseCar's answer, cached by OnPlayerCarChange).
    // The element type (BrnProgression::LiveryData) is owned by BrnProfile.h, included above.
    // X360 +133448 (0x20948). The loaded vehicle list (see SetVehicleList).
    // X360 +133468 (0x2095C). AddCar increments it for every E_UNLOCK_TYPE_SPONSOR car and once
    // more for "CARBEAGT" specifically. FLAG: name inferred from those two increments only.
    // [progression wave 2026-09-06, conductor] RENAMED from miSponsorCarCount: the DWARF names
    // +0x2095C `int32_t miMaxCarCount` (BrnProgressionManager.h:859, getter GetMaxCarCount :429)
    // and ApplyVehicleList @0x82359A20 seeds it from the vehicle list's selectable-minus-sponsor
    // pair; AddCar's two increments (sponsor cars, CARBEAGT) grow that maximum. The GUI reads it
    // as `miCarsTotal` (GameBridgeGameStateToX_StuntGuiEvents.cpp).
    // X360 +133484 (0x2096C), read as an UNSIGNED byte by GetProgressionRank (`>= 0x80` == the
    // signed-negative "rank not set yet" case, which answers 0). Distinct from the Profile's own
    // mi8CurrentProgressionRank at Profile+112 -- this is the manager's live cache.
    // X360 +133489 (0x20971) / +133512 (0x20988) -- the two one-byte request flags
    // CarSelectManager::UpdateExitState sets to 1 on junkyard exit.
    // ⭐ X360 +133487 (0x2096F). The FORCED-autosave request latch. CheckForSpecialCarUnlocks
    // raises it on the 100%-completion arm (`stbx r22, r31, 0x2096F` @0x82396288) and
    // PreWorldUpdate @0x823A4F68 drains it: `if (*(this + 133487)) { payload = 1;
    // AddEvent(queue, &payload, 55, 1); *(this + 133487) = 0; }`.
    // ⭐ The payload byte is what makes this the FORCED half of the autosave pair -- GuiModule's
    // id-356 arm ORs it into mbForceProfileAutosave, which bypasses the 60 s throttle. The
    // drive-thru arm posts the same action 55 with a payload of ZERO (unforced). Same action,
    // different urgency, and the byte is the whole difference.

    // X360 +133491 (0x20973). DWARF BrnProgressionManager.h:191 `mbPlayerMedalsUpdateRequired`.
    // PreWorldUpdate @0x823A4F68 polls it (`lbzx r11, r31, 0x20973`) and, when set, runs
    // UpdatePlayerMedals + UnlockRivals -- neither of which is reconstructed, so on PC the poll
    // parks with a one-shot log and the byte stays set (the console clears it in the callee).
    // Construct @0x8237A5F8 seeds 0; false is the host's zero-initialised value.
    // [L4 boot order 2026-09-28] X360 +133492 (0x20974). DWARF BrnProgressionManager.h:876
    // `bool mbPlayerJustWonATrophyUpdateRequired` -- the byte after mbPlayerMedalsUpdateRequired (:875).
    // OnLoadProfile @0x823893E0 clears it (`stbx r15(0), r29, 0x20974`). ⚠️ NO READER ON PC yet (the
    // console's PreWorldUpdate trophy leg is not reconstructed); the store is the console's.

    // ---- [stuntrace waveB / agent 10] the deferred "all win types for this mode" check -------
    // X360 +133440 (0x20940). The training manager the progression layer queues its
    // E_TRAINING_TYPE_WON_EVENT tip through. OnEventFinishUpdateProfile @0x823A0040 reads it as
    // `lwzx r31, r30, 0x20940` and then open-codes TrainingManager::RequestTraining's gauntlet.
    // ✅ [progression wave: lifecycle, 2026-09-06] THE FLAG THAT STOOD HERE IS PAID. It said
    // "nothing in the mounted set calls SetTrainingManager, so this reads NULL today". The console
    // installer is Construct's FOURTH argument ("lpTrainingManager != NULL",
    // BrnProgressionManager.cpp:126 -> `*(a1 + 133440) = a4`), and Construct is now reconstructed
    // and called from GameStateModule::Construct. SetTrainingManager (the PC-only stand-in setter
    // declared above) therefore still has no caller -- and no longer needs one.

    // X360 +133493 (0x20975) / +133494 (0x20976). The gate pair ProgressionManager::PreWorldUpdate
    // @0x823A4F68 polls (`if (+133493) if (+133494)`) before running a 2 s timer at +133500 and
    // then calling CheckForAllModeTypeCompletion(queue, meModeToCheckForAllWinTypes); it clears
    // both afterwards. Construct @0x8237A5F8 seeds both 0. OnEventFinishUpdateProfile stores
    // 0 into the first and 1 into the second on the "player is at the last authored rank" arm.
    // ⚠️ FLAG (NAMES PROVISIONAL): the assert string only names the MODE member below, so which
    // of the two bytes is the "pending" one and which the "armed" one is an inference from the
    // writer/reader pair. Do not rename without a third witness.

    // X360 +133496 (0x20978). PINNED BY THE ASSERT STRING: PreWorldUpdate @0x823A4F68 fires
    // "meModeToCheckForAllWinTypes != RaceEventData::E_MODE_INVALID"
    // (BrnProgressionManager.cpp:382) against this very word before handing it to
    // CheckForAllModeTypeCompletion. The X360 widens the event record's mode byte to the
    // stored enum. Construct seeds E_MODE_INVALID.

    // X360 +133500 (0x2097C). DWARF :206 `mfTimeTillAllEventTypeCompleteHudMessage` -- the 2 s
    // (flt_82001D9C) hold PreWorldUpdate runs on the sim step before CheckForAllModeTypeCompletion.

    // ---- [takedown P1 wave 2026-09-03] the "all rivals beaten" flag pair --------------------
    // X360 +133504 (0x20980) / +133505 (0x20981), two consecutive bools in the DWARF's order
    // (BrnProgressionManager.h:885 / :886). WRITER: CheckForAllRivalsUnlocked @0x8236FDD8/
    // 0x8236FDDC stores `stbx 0 -> +0x20981` then `stbx 1 -> +0x20980` once every true rival is
    // beaten. READER: ProgressionManager::PreWorldUpdate @0x823A4F68 polls both (`if (+133505)
    // ... if (+133504)`) and clears both -- that reader is not reconstructed yet, so on PC the
    // pair is written and never consumed (no HUD "all rivals beaten" message). Construct seeds
    // are not attested here; false is the zero-initialised host value.

    // X360 +133508 (0x20984). DWARF :215 `mfTimeTillShowAllRivalsBeatenMessage` -- the 2 s hold
    // PreWorldUpdate runs on the sim step before posting AllRivalsShutDownAction (210).

    // X360 +133516 (0x2098C). DWARF :221 `miPreWorldUpdate` -- the CgsDev::PerfMonCpu handle
    // PreWorldUpdate brackets itself with (`lwz r3, 0(r23)` where r23 == this + 0x2098C).
    // ✅ [progression wave: lifecycle, 2026-09-06] Construct HAS landed: it registers this handle
    // with CgsDev::PerfMonCpu::AddMonitor("Prog: Pre-World Up", page 5, min 0, budget 1.0, tag 1)
    // and asserts it >= 0 (BrnProgressionManager.cpp:197). The -1 in-class initialiser stays as
    // the pre-Construct value (the host has no BSS zero to lean on) and is exactly what
    // StartMonitor/StopMonitor reject through IsValidHandle if anything ticks before Construct.

    // ---- [progression wave: medals] ---------------------------------------------------------
    // The two members UnlockToProgressionRank's shared rank tail (@0x8239E094, park Q4) writes and
    // that nothing in the tree had modelled. Both are DWARF members of this class and the offset
    // arithmetic closes against the neighbours this header already records: the DWARF order runs
    // miMaxCarCount (+133468) -> mNewlyUnlockedCarID (CgsID, +133472) -> meLeastUsedCarType
    // (+133480) -> mi8CurrentProgressionRank (+133484, this tree's mi8ProgressionRank) ->
    // mi8HackEventRankNumber -> mbHackEventNumberActive -> mbForceAutoSaveForOneHundredPercent
    // (+133487, this tree's mbAutosaveRequested) -> mbHasJustRankedUp (+133488) -> mbUpdateRivals
    // (+133489) -> mbReturnRivals -> mbPlayerMedalsUpdateRequired (+133491). Four of those eleven
    // are already pinned at those offsets above, which is what fixes the other two.
    //
    // meLeastUsedCarType -- DWARF :167 `BrnResource::ECarType meLeastUsedCarType;`. The rank tail
    // stores Profile::GetCurrentCarTypeWithMinDistance() into it (`stwx r9, r29, 0x20968`
    // @0x8239E12C) right before zeroing the three per-car-type distances, so it is "which car type
    // has the player used least, as of this rank-up". Typed s32 for the same reason
    // BrnProfile.h types meCurrentCarType s32: BrnResource::ECarType is not homed in this tree yet.
    // ⚠️ NO READER ON PC. The console consumer is GetGiftCarId @0x8237AC80 (DWARF
    // BrnProgressionManager.cpp:559, `GetGiftCarId(ECarType leLeastUsedCarType)`), which is not
    // reconstructed. The store is real and is reproduced; nothing observes it yet.
    // mbHasJustRankedUp -- DWARF :182. `stbx 1 -> +0x20970` @0x8239E1D0, and ONLY when the rank
    // argument is non-zero, so the rank-0 starting unlock does not read as "you just ranked up".
    // Consumed and cleared by ShowModeResults after it records the rank-up.

    // Pointer-INVARIANT layout facts only (host is the LLP64 gate target). The X360 byte offsets are
    // NOT asserted: they do not survive the 32->64-bit pointer widening of the embedded Profile.
    static void _AssertLayout()
    {
#if defined(D_PLATFORM_X360)
        CGS_STATIC_ASSERT((sizeof(ProgressionManager) == 0x209A0), "ARTIST GameState containment requires209A0");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, maRoamingSections) == 0x0), "ARTIST maRoamingSections offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mProfile) == 0x170), "ARTIST mProfile offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, maPresetRaces) == 0x1D980), "ARTIST maPresetRaces offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, maLandmarkAISectionIndices) == 0x1F788), "ARTIST maLandmarkAISectionIndices offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mDebugComponent) == 0x20788), "ARTIST mDebugComponent offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbSendAchievementAwardedEvent_DEBUG) == 0x20800), "ARTIST mbSendAchievementAwardedEvent_DEBUG offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, miAchievementToAward_DEBUG) == 0x20804), "ARTIST miAchievementToAward_DEBUG offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mQueueOfTrophyCarUnLocks) == 0x20808), "ARTIST mQueueOfTrophyCarUnLocks offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpCurrentCarData) == 0x208D0), "ARTIST mpCurrentCarData offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpCurrentLiveryData) == 0x208D4), "ARTIST mpCurrentLiveryData offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, muNumPresetRaces) == 0x208D8), "ARTIST muNumPresetRaces offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, meLoadStage) == 0x208DC), "ARTIST meLoadStage offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, meAILoadStage) == 0x208E0), "ARTIST meAILoadStage offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpProgressionData) == 0x208E4), "ARTIST mpProgressionData offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpAISectionData) == 0x20904), "ARTIST mpAISectionData offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpTriggerData) == 0x20924), "ARTIST mpTriggerData offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, miLastUpdatedRival) == 0x20928), "ARTIST miLastUpdatedRival offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, miLastReturnedRival) == 0x2092C), "ARTIST miLastReturnedRival offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpStreetManager) == 0x20930), "ARTIST mpStreetManager offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpCarSelectManager) == 0x20934), "ARTIST mpCarSelectManager offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpAchievementManager) == 0x20938), "ARTIST mpAchievementManager offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpModeManager) == 0x2093C), "ARTIST mpModeManager offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpTrainingManager) == 0x20940), "ARTIST mpTrainingManager offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpStuntManager) == 0x20944), "ARTIST mpStuntManager offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mpVehicleList) == 0x20948), "ARTIST mpVehicleList offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, meLastPlayerDistrict) == 0x2094C), "ARTIST meLastPlayerDistrict offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, miNumberOfParCrashRoadRulesRuledByPlayer) == 0x20950), "ARTIST miNumberOfParCrashRoadRulesRuledByPlayer offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, miNumberOfParTimeRoadRulesRuledByPlayer) == 0x20954), "ARTIST miNumberOfParTimeRoadRulesRuledByPlayer offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, miNumberOfNumberOfCompleteRoadRulesRuledByPlayer) == 0x20958), "ARTIST miNumberOfNumberOfCompleteRoadRulesRuledByPlayer offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, miMaxCarCount) == 0x2095C), "ARTIST miMaxCarCount offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mNewlyUnlockedCarID) == 0x20960), "ARTIST mNewlyUnlockedCarID offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, meLeastUsedCarType) == 0x20968), "ARTIST meLeastUsedCarType offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mi8ProgressionRank) == 0x2096C), "ARTIST mi8ProgressionRank offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mi8HackEventRankNumber) == 0x2096D), "ARTIST mi8HackEventRankNumber offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbHackEventNumberActive) == 0x2096E), "ARTIST mbHackEventNumberActive offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbAutosaveRequested) == 0x2096F), "ARTIST mbAutosaveRequested offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbHasJustRankedUp) == 0x20970), "ARTIST mbHasJustRankedUp offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbUpdateRivalsRequested) == 0x20971), "ARTIST mbUpdateRivalsRequested offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbReturnRivals) == 0x20972), "ARTIST mbReturnRivals offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbPlayerMedalsUpdateRequired) == 0x20973), "ARTIST mbPlayerMedalsUpdateRequired offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbPlayerJustWonATrophyUpdateRequired) == 0x20974), "ARTIST mbPlayerJustWonATrophyUpdateRequired offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbCheckAllWinTypesPending) == 0x20975), "ARTIST mbCheckAllWinTypesPending offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbCheckAllWinTypesArmed) == 0x20976), "ARTIST mbCheckAllWinTypesArmed offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, meModeToCheckForAllWinTypes) == 0x20978), "ARTIST meModeToCheckForAllWinTypes offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mfTimeTillAllEventTypeCompleteHudMessage) == 0x2097C), "ARTIST mfTimeTillAllEventTypeCompleteHudMessage offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbNeedToShowAllRivalsBeatenMessage) == 0x20980), "ARTIST mbNeedToShowAllRivalsBeatenMessage offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbShowShutDownAllIfNeeded) == 0x20981), "ARTIST mbShowShutDownAllIfNeeded offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mfTimeTillShowAllRivalsBeatenMessage) == 0x20984), "ARTIST mfTimeTillShowAllRivalsBeatenMessage offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, mbDriveThrusDirty) == 0x20988), "ARTIST mbDriveThrusDirty offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, miPreWorldUpdate) == 0x2098C), "ARTIST miPreWorldUpdate offset");
        CGS_STATIC_ASSERT((offsetof(ProgressionManager, miPostWorldUpdate) == 0x20990), "ARTIST miPostWorldUpdate offset");
#endif

        // [progression wave: lifecycle] the head region is pointer-free too, so its console
        // shape survives to the host: 18 districts x Array<s16,8>, 20 bytes each, count word
        // at record +0x10 (SetupRoamingSections @0x8236FE60 -- see the member's banner).
        CGS_STATIC_ASSERT((KI_DISTRICT_COUNT == 18), "X360 ctor / SetupRoamingSections walk 18 districts");
        CGS_STATIC_ASSERT((sizeof(RoamingSections) == 20),
                      "X360 head record stride is 0x14 (20) bytes: u16[8] + the count word");
        // The landmark cache IS pointer-free, so its console shape does survive to the host and
        // is worth pinning: FindLandmarkAISectionIndex @0x82359AE0 strides it by 8
        // (`addi r11, r11, 8`) and returns the halfword at +4 (`lhz r3, 4(r11)`), and the 512 *
        // 8 == 0x1000 span is what puts mDebugComponent at the +133000 this header records.
        CGS_STATIC_ASSERT((sizeof(LandmarkAISectionIndexPair) == 8),
                      "X360 landmark->AI-section record stride is 8 bytes");
        CGS_STATIC_ASSERT((KI_LANDMARK_AI_SECTION_INDEX_COUNT == 512),
                      "DWARF BrnProgressionManager.h:826 sizes the table at 512 entries");
    }

    // ---- [progression wave: rivals] ----------------------------------------------------------
    // ONE additive block (the wave's rule for this shared header): the member first -- it belongs
    // at the end of the private section -- then a trailing `public:` for the five declarations.
    // Nothing above is reordered, renamed or removed.
    //
    // X360 +133416 (0x20928). DWARF BrnProgressionManager.h:841 `int32_t miLastUpdatedRival` (it
    // sits between mpTriggerData at +0x20924 -- the pointer this header's landmark note already
    // cites as `*(this + 0x20924)` -- and miLastReturnedRival at +0x2092C, whose own siblings
    // mpStreetManager/mpCarSelectManager/mpAchievementManager/mpModeManager land on the +0x20930..
    // +0x2093C offsets already recorded below). It is UpdateRivals' resume cursor: the console
    // hands the world at most ONE rival per call and only clears mbUpdateRivalsRequested when the
    // cursor reaches ProgressionData::GetRivalCount(). Construct @0x8237A5F8 is not reconstructed;
    // 0 is both the host's zero-initialised value and the "start of a fresh pass" value the
    // console's own reset (`stw r23, 0(r29)` with r23 == 0) writes.

public:
    // X360 0x8236F658. DWARF :661 `CgsID UnlockRivals(InputBuffer::GameActionQueue*)`. Walks the
    // authored rival table for the first rival whose GetNumMedalsToUnlock() <= the profile's
    // muMedalCountFromTheStart (compared as BYTES) that is not a rank-up gift-car carrier and is
    // still E_STATE_LOCKED in the profile, moves it to E_STATE_UNLOCKED and returns THAT RIVAL'S
    // CAR ID (`ld r3, 8(rival)`); 0 when nothing is eligible. Seats: OnEventFinishUpdateProfile
    // @0x823A0040 (its answer is ShowModeResultsAction +0xC8) and PreWorldUpdate's medals arm
    // @0x823A5160. The queue argument is DEAD in the console body; kept for the DWARF shape.
    CgsID UnlockRivals(BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue);

    // X360 0x82396298. DWARF :643. The drain of mbUpdateRivalsRequested, called from
    // PreWorldUpdate @0x823A52BC while the byte is set. Posts E_ACTION_REMOVE_ALL_RIVALS (195) once
    // at the start of a pass, then advances miLastUpdatedRival by one rival per call, handing the
    // first UNLOCKED/FLEEING one it finds to AddRivalToWorld; clears the request byte and the
    // cursor when the pass reaches the end of the authored rival table.
    void UpdateRivals(BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue);

    // X360 0x8238B0A8. DWARF :676. Builds the 176-byte AddRivalCar record (spawn position + spawn
    // heading + the authored Rival + its EventRacerPersonality + the saved RivalData + the AI
    // section id + the rival index) and posts it as E_ACTION_ADD_RIVAL (196). COMPLETE since the
    // rivals2 landing (2026-09-06): the spawn-section pick was parked while maRoamingSections had
    // no producer and mpAISectionData no binder; the lifecycle lane landed SetupRoamingSections
    // @0x8236FE60 and LoadAIData @0x8239A0D0 in the same wave, so the whole body is live -- see the
    // body banner, which also records the maHandleSlots/maRoamingSections modelling defect this
    // lane found in this header.
    void AddRivalToWorld(const Rival* lpRival, s32 liRivalIndex,
                         BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue);

    // X360 0x823666D0. DWARF :312 `void OnTakedownTo(InputBuffer::GameActionQueue*,
    // BrnGameState::ETakedownType, CgsID, bool);`. The progression side of a player takedown:
    // requests the AGGRESSION_TAKEDOWN (22) or TAKEDOWN (40) training tip when the player is in a
    // car, is not the marked man, and has not already seen the aggression pair, then always tallies
    // the takedown into the profile. Caller: GameStateModule::ProcessTakedownEvents @0x8238FD98
    // (the offline arm). The queue and the rival id are DEAD in the console body.
    void OnTakedownTo(BrnGameState::GameStateModuleIO::GameActionQueue* lpGameActionQueue,
                      BrnGameState::ETakedownType leType,
                      CgsID lRivalId, bool lbMarkedManTakeDown);

    // X360 0x82366B98. DWARF :462 `void OnOnlineRaceComplete(int32_t, bool);`. ONLINE: bumps the
    // profile's online-race played/won tallies (the inlined Profile::OnOnlineRaceComplete) and
    // forwards both, with the player count and the win flag, to AchievementManagerBase::
    // OnOnlineRaceComplete. Caller: ModeManager::SendModeStopMessages @0x8234BEC0, whose online
    // block is still deferred wholesale (BrnModeManager_Start.cpp) -- so this has no live seat yet.
    void OnOnlineRaceComplete(s32 liNumberOfPlayers, bool lbWonRace);

    // ---- [progression wave: lifecycle] -------------------------------------------------------
    // THE OUTER LIFECYCLE PAIR AND ITS CALLEES. Bodies in BrnProgressionManager_Lifecycle.cpp.
    // The members come first (end of the private section), then the declarations; nothing above
    // is reordered, renamed or removed. The only in-place change this lane made to this header is
    // the maHandleSlots -> maRoamingSections shape correction, which carries its own banner.
private:
    // X360 +133428 (0x20934). The junkyard/car-select manager. Construct @0x8237A5F8 asserts it
    // non-null ("lpCarSelectManager != NULL", BrnProgressionManager.cpp:124) and stores it; this
    // build has no reconstructed READER yet, so it is installed and documented, not consumed.

    // X360 +133344 (0x208E0). LoadAIData's stage word -- the exact twin of meLoadStage above,
    // switched on by ProgressionManager::LoadAIData @0x8239A0D0 (`v6 = a1 + 133344`). The five
    // states are the console's own switch cases 0..4; the default arm returns FALSE (unlike
    // LoadProgressionData's, which reports DONE).
    // Enumerator names are the DWARF's own (BrnProgressionManager.h:796 `enum AILoadStage`).
    enum AILoadStage
    {
        E_AI_DATA_LOAD_NOT_STARTED    = 0,   // nothing requested yet
        E_AI_DATA_LOAD_REQUESTED      = 1,   // LoadAILanes ("AI.dat", pool 5) issued
        E_AI_DATA_ACQUIRE_NOT_STARTED = 2,   // load reply in; about to GET
        E_AI_DATA_ACQUIRE_REQUESTED   = 3,   // GetAILanes ("WorldMapData") issued
        E_AI_DATA_LOAD_COMPLETE       = 4    // mpAISectionData bound
    };

    // X360 +121216 (0x1D980) / +133336 (0x208D8). The preset ("HACK_") race table and its live
    // count. ProcessLoadedPresetRaces @0x8236FDF8 fills both (`*(a1 + 133336) = HACK_SetupRaces(...)`
    // then one Array<Race,64>::Append per race, the instantiation committed in Array_Race_64.cpp);
    // GetRacesAtLandmark @0x8236F830 and LandmarkHasAvailableRaces @0x8236F928 are the readers and
    // both take the count from +133336, NOT from the array's own count word.

    // X360 +133520 (0x20990). DWARF :224 `miPostWorldUpdate` -- the second CgsDev::PerfMonCpu
    // handle Construct registers ("Prog: Post-World Up"), asserted >= 0 at
    // BrnProgressionManager.cpp:198. The PostWorldUpdate body that brackets itself with it is not
    // reconstructed; the handle is registered anyway because Construct's assert reads it.

public:
    // X360 0x8237A5F8. THE MANAGER'S CONSTRUCT. Sole caller: GameStateModule::Construct
    // @0x82380388 (its 14th call, immediately after ModeManager::Construct), with
    // (&mCarSelectManager, &mStreetManager, theTrainingManager, &mStuntManager). Asserts all four
    // non-null (BrnProgressionManager.cpp:124..127), stores them, seeds every scalar the manager
    // owns, calls Profile::Construct on the embedded profile, and registers the two PerfMonCpu
    // monitors (asserting both handles >= 0, :197/:198).
    void Construct(BrnGameState::CarSelectManager* lpCarSelectManager,
                   BrnGameState::StreetManager*    lpStreetManager,
                   BrnGameState::TrainingManager*  lpTrainingManager,
                   BrnGameState::StuntManager*     lpStuntManager);

    // X360 0x8239DC38. THE MANAGER'S PREPARE -- distinct from, and BEFORE, Prepare2. Sole caller:
    // GameStateModule::Prepare @0x8239E578 stage 20 (E_PREPARESTAGE_PROGRESSION), which passes its
    // own output buffer in r4 and its EventReceiverQueue<3072,16> (gsm+232384) in r5; this body
    // forwards both to LoadAIData untouched (the asm never writes r4/r5) and, only once that
    // reports DONE, calls Profile::Construct(this+0x170) and returns true. A false answer re-runs
    // the stage on the next Prepare pass, which is how the AI-lanes stream is polled.
    bool Prepare(BrnGameState::GameStateModuleIO::OutputBuffer* lpOutput,
                 CgsModule::EventReceiverQueue<3072, 16>* lpReceiverQueue);

    // DWARF :437, header-inline (body h:914): ARTIST expands it in GameStateDebugComponent::DrawStuntBreakdown.
    s32 GetStuntElementCountByCounty(BrnGameState::StuntElementType leType, BrnWorld::ECounty leCounty) const
    {
        return mProfile.GetStuntElementCountByCounty(leType, leCounty);
    }

    bool Release();     // DWARF :146
    void Destruct();    // DWARF :150

    // X360 0x82359A20. Called from GameStateModule::Prepare @0x8239E578 stage 8, immediately after
    // the vehicle-list reply is stamped into the module. Asserts the list non-null (:1553), stores
    // it into mpVehicleList (+133448) and seeds the max-car count from the list's own
    // (+0x3408 - +0x340C) pair. SetVehicleList above is the PC stand-in this replaces at that seat.
    void ApplyVehicleList(const BrnResource::VehicleList* lpVehicleList);

    // X360 0x8236F830. Copies every preset race whose START landmark is lLandmarkIndex into the
    // caller's buffer (120 bytes each) and returns how many. Asserts the caller's capacity
    // (:1173). Callers: GameStateModule::SendSetLandmarkRacesAction @0x82381CD8 and
    // GameStateModule::ProcessGameEvents @0x823A0A18.
    u32 GetRacesAtLandmark(Race* lpaRacesOut, u32 luMaxRaces,
                           BrnGameState::LandmarkIndex lLandmarkIndex, bool lbIncludeCustomRaces) const;

    // X360 0x8236F928. True as soon as ONE preset race starts at lLandmarkIndex. Caller:
    // ModeManager::PlayerTriggersLandmark @0x82311A68.
    bool LandmarkHasAvailableRaces(BrnGameState::LandmarkIndex lLandmarkIndex) const;

private:
    // X360 0x8239A0D0. Prepare's five-stage AI-lanes streaming machine: LoadAILanes("AI.dat",
    // pool 5) -> wait -> GetAILanes("WorldMapData", pool 5) -> wait -> bind mpAISectionData from
    // the reply's ResourceHandle. Asserts "lpEvent != NULL" (:2859) and
    // "lpAIDataResponse->GetEventId() == 1" (:2863). Returns true only at DONE.
    bool LoadAIData(BrnGameState::GameStateModuleIO::OutputBuffer* lpOutput,
                    CgsModule::EventReceiverQueue<3072, 16>* lpReceiverQueue);

    // X360 0x82370008. Prepare2's first call and the ONLY producer of maLandmarkAISectionIndices:
    // for every authored landmark, record its id and the AI section nearest its box-region
    // position (AISectionsData::BuildAISectionPointMap over a 256 KB LinearMalloc arena, then
    // FindNearestAISection). Asserts "lpEntry->mId != BrnWorld::KI_INVALID_SECTION_INDEX" (:3227).
    void ComputeLandmarkAISectionIndices();

    // X360 0x8236FDF8. Prepare2's second call: muNumPresetRaces = HACK_SetupRaces(scratch), then
    // Append each built race into maPresetRaces.
    void ProcessLoadedPresetRaces();

    // X360 0x8236FE60. Prepare2's fifth call: for each of the 18 districts, Clear that district's
    // maRoamingSections entry and Append the nearest AI section of every authored RoamingLocation
    // that belongs to it. Asserts "Too many roaming locations in district" (:2985).
    void SetupRoamingSections();

    // X360 0x82366968. Builds the five hard-coded "Hack 01".."Hack 05" preset races into the
    // caller's 64-entry scratch buffer and returns 5. A shipped debug leftover, not dead code:
    // it is what makes LandmarkHasAvailableRaces answer anything at all on retail data.
    u32 HACK_SetupRaces(Race* lpRaceArray);   // DWARF h:510

    // X360 0x82359B78. Adds luCount landmarks (by authored CgsID) to one race, translating each
    // through TriggerData::FindLandmark and FindLandmarkAISectionIndex.
    void HACK_SetupRaceWithLandMarks(Race& lRace, CgsID* laLandMarkCgsIDs, u32 luCount);   // DWARF h:513

    // NOT A CONSOLE FUNCTION -- this file's name for the five trailing calls Prepare2 @0x8239DC98
    // makes at 0x8239DD94.., kept together in BrnProgressionManager_Lifecycle.cpp so Prepare2
    // itself keeps one line for them and this lane stays file-disjoint from the other four.
private:
    // ARTIST827DEA50/8237A5F8/82370008: native containment and scalar stores.
    // Declaration names and order corroborated by DecFIGS BrnProgressionManager.h:822..894.
    // All positions follow from genuine member types and their natural alignment.
    RoamingSections maRoamingSections[KI_DISTRICT_COUNT];          //00000
    Profile mProfile;                                             //00170
    CgsContainers::Array<Race, 64> maPresetRaces;                                 //1D980
    LandmarkAISectionIndexPair maLandmarkAISectionIndices[KI_LANDMARK_AI_SECTION_INDEX_COUNT]; //1F788
    ProgressionDebugComponent mDebugComponent;                     //20788
    bool mbSendAchievementAwardedEvent_DEBUG;                      //20800
    s32 miAchievementToAward_DEBUG;                               //20804
    CgsContainers::Array<BrnGameState::GameStateModuleIO::TrophyUnlockAction, 12> mQueueOfTrophyCarUnLocks; //20808
    CarData* mpCurrentCarData;                                    //208D0
    LiveryData* mpCurrentLiveryData;                              //208D4
    u32 muNumPresetRaces;                                         //208D8
    ELoadStage meLoadStage;                                       //208DC
    AILoadStage meAILoadStage;                                    //208E0
    CgsResource::ResourcePtr<BrnProgression::ProgressionData> mpProgressionData; //208E4
    CgsResource::ResourcePtr<BrnAI::AISectionsData> mpAISectionData; //20904
    const BrnTrigger::TriggerData* mpTriggerData;                                          //20924
    s32 miLastUpdatedRival;                                       //20928
    s32 miLastReturnedRival;                                      //2092C
    BrnGameState::StreetManager* mpStreetManager;                 //20930
    BrnGameState::CarSelectManager* mpCarSelectManager;           //20934
    BrnGameState::AchievementManagerBase* mpAchievementManager;  //20938
    BrnGameState::ModeManager* mpModeManager;                     //2093C
    BrnGameState::TrainingManager* mpTrainingManager;             //20940
    BrnGameState::StuntManager* mpStuntManager;                   //20944
    const BrnResource::VehicleList* mpVehicleList;                 //20948
    BrnWorld::EDistrict meLastPlayerDistrict;                     //2094C
    s32 miNumberOfParCrashRoadRulesRuledByPlayer;                  //20950
    s32 miNumberOfParTimeRoadRulesRuledByPlayer;                   //20954
    s32 miNumberOfNumberOfCompleteRoadRulesRuledByPlayer;          //20958
    s32 miMaxCarCount;                                            //2095C
    CgsID mNewlyUnlockedCarID;                                    //20960
    s32 meLeastUsedCarType;                                       //20968
    s8 mi8ProgressionRank;                                        //2096C
    s8 mi8HackEventRankNumber;                                    //2096D
    bool mbHackEventNumberActive;                                //2096E
    bool mbAutosaveRequested;                                    //2096F
    bool mbHasJustRankedUp;                                       //20970
    bool mbUpdateRivalsRequested;                                //20971
    bool mbReturnRivals;                                         //20972
    bool mbPlayerMedalsUpdateRequired;                           //20973
    bool mbPlayerJustWonATrophyUpdateRequired;                   //20974
    bool mbCheckAllWinTypesPending;                              //20975
    bool mbCheckAllWinTypesArmed;                                //20976
    RaceEventData::EModeType meModeToCheckForAllWinTypes;          //20978
    f32 mfTimeTillAllEventTypeCompleteHudMessage;                  //2097C
    bool mbNeedToShowAllRivalsBeatenMessage;                       //20980
    bool mbShowShutDownAllIfNeeded;                               //20981
    f32 mfTimeTillShowAllRivalsBeatenMessage;                      //20984
    bool mbDriveThrusDirty;                                      //20988
    s32 miPreWorldUpdate;                                         //2098C
    s32 miPostWorldUpdate;                                        //20990

};

// DWARF BrnProgressionManager.h:264; PS3 line table BrnProgressionManager.h:1327 (header-inline): the ConstructPatternLiveryList
// call ARTIST makes with the manager's vehicle list (OnEventFinishUpdateProfile 0x823A0254, r4 = this+0x20948).
inline void ProgressionManager::GetDerivedPatternVehicleCollection(CgsID lParentOrSiblingCarId, DerivedCarArray& laDerivedCarArray)
{
    laDerivedCarArray.ConstructPatternLiveryList(mpVehicleList, lParentOrSiblingCarId);
}
}


namespace BrnProgression {
// ------------------------------------------------------------------------------------
// ProgressionManager::RepairUnlockedVehicle  @ 0x82363630
//
// Clear the just-repaired car's stored deform/damage. Asserts lCarId is non-null then delegates
// to the embedded Profile (X360: Profile::RepairUnlockedVehicle(this+0x170, lCarId)).
// ------------------------------------------------------------------------------------
inline void ProgressionManager::RepairUnlockedVehicle(CgsID lCarId)
{
    CGS_ASSERT_AT(lCarId != 0,
        "lCarId != kCGSID_NULL",
            "..\\..\\..\\GameSource\\GameState/Progression/BrnProgressionManager.h", 1415 /* ARTIST 0x8236365C */);

    mProfile.RepairUnlockedVehicle(lCarId);
}

// ------------------------------------------------------------------------------------
// ProgressionManager::SetRoadRuleChallengeData  @ 0x823114A8
//
// Replace the whole 64-entry road-rules challenge-score table (X360: XMemCpy into
// Profile +100056 = mProfile.maChallengeData, 2560 bytes). Asserts the source non-null
// (the X360 fires the assert twice -- once at the wrapper, once inside the inlined Profile
// body -- which is reproduced as the wrapper assert here + the Profile-body assert in the
// delegated Profile::SetRoadRuleChallengeData).
// ------------------------------------------------------------------------------------
inline void ProgressionManager::SetRoadRuleChallengeData(const BrnStreetData::ChallengePlayerScoreEntry* lpaChallengeScores)
{
    CGS_ASSERT_AT(lpaChallengeScores, "lpaChallengeScores",
        "..\\..\\..\\GameSource\\GameState/Progression/BrnProgressionManager.h", 1212);
    mProfile.SetRoadRuleChallengeData(lpaChallengeScores);
}

// ------------------------------------------------------------------------------------
// ProgressionManager::SetRoadRuleNetworkHighScores  @ 0x82311430
//
// Replace the whole 64-entry road-rules network high-score table (X360: XMemCpy into
// Profile +96472 = mProfile.maNetworkChallengeData, 3584 bytes). Asserts the source non-null.
// ------------------------------------------------------------------------------------
inline void ProgressionManager::SetRoadRuleNetworkHighScores(const BrnStreetData::ChallengeHighScoreEntry* lpaChallengeHighScores)
{
    CGS_ASSERT_AT(lpaChallengeHighScores, "lpaChallengeHighScores",
        "..\\..\\..\\GameSource\\GameState/Progression/BrnProgressionManager.h", 1195);
    mProfile.SetRoadRuleNetworkHighScores(lpaChallengeHighScores);
}
}
