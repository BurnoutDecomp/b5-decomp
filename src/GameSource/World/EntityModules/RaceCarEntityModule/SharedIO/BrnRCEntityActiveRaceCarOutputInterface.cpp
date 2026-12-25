// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/
//   BrnRCEntityActiveRaceCarOutputInterface.cpp
//
// Out-of-line bodies for the per-active-race-car OUTPUT interface
// (BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface).
// Member access is BY NAME at the asm-proven byte offsets; offsets are locked
// with static_assert(offsetof(...)) below. X360 asm is authoritative.
//
// All per-index getters/setters bounds-check the EActiveRaceCarIndex in [0,8)
// (the array dimension is E_ACTIVE_RACE_CAR_INDEX_COUNT == 8); the player-scoped
// getters assert the player index has been set (mePlayerActiveRaceCarIndex != -1,
// i.e. != E_ACTIVE_RACE_CAR_INDEX_INVALID). The enum indexes the arrays directly.
// ============================================================================
#define CGS_ARTIST_BRNRACECARENTITYMODULEOUTPUTINTERFACE_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#define CGS_ARTIST_FILE_BURNOUTCONSTANTS_H "..\\..\\..\\GameSource\\BurnoutConstants.h"
#define CGS_ARTIST_FILE_BRNGAMESTATESHAREDENUMS_H "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedEnums.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCar.h"
#include "GameSource/BurnoutConstants.h"            // EActiveRaceCarIndex / EGlobalRaceCarIndex enumerators
#include "GameSource/GameState/BrnGameStateSharedIO.h"      // BrnGameState::GameStateModuleIO::EPlayerScoringIndex (Clear's scoring-index loop)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"  // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed index assert (GetCarModelId)
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // gpDebugPrint (the demoted player-index tripwire)
#include <cstring>                                  // std::memcpy (RaceCarState payload copy)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

namespace BrnWorld
{
namespace RaceCarEntityModuleIO
{

// ---- asm-proven member offsets (X360 ARTIST build) -------------------------
// offsetof on the private members must be evaluated where the members are accessible,
// so the lock lives inside a member function (compiled, never called). These are the
// X360 byte offsets the callers/asm prove; the caller-critical one is
// mePlayerActiveRaceCarIndex @+0x2858 (== 10328), which the ScoringSystem /
// StuntModeScoring bodies index. ResourceHandle/WorldMap2D/trailing-bool offsets are
// NOT locked here: the X360 packed them at +0x2864/+0x28E1 with no host padding, but
// MSVC's default alignment for CgsResource::ResourceHandle differs; locking them would
// force a repack of the committed (frozen) layout, so they stay documented-only.
// The offsetof locks live inside the copy constructor below (member scope grants the
// private access offsetof needs under MSVC).

// SetActiveRaceCarIndex (DWARF :420) and GetActiveRaceCarIndex(EPlayerScoringIndex) (DWARF :424) are
// header-inline: their bodies and the asserts ARTIST bakes at h:769 / :771 / :781 live in
// BrnRaceCarEntityModuleOutputInterface.h, and Clear below inlines Set exactly as ARTIST does.

// GetPlayerActiveRaceCarIndex (X360 0x82277BF8, truncated export "GetPlay") is header-inline.

// GetPlayerEngineState (DWARF :323) is header-inline (the -1 guard sits in its body; see the header).

// X360 0x82310140 -- IsRaceCarNetwork is header-inline now (BrnRaceCarEntityModuleOutputInterface.h:898 / 899).

// ---------------------------------------------------------------------------------------------
// IsCarInShowtime (DWARF BrnRaceCarEntityModuleOutputInterface.h:276)  [2026-08-25, crash exit]
//
// Declared here since the interface landed, never defined -- and CrashModule::TickCrashes is its
// first consumer: a wreck that is in showtime must NOT have its cleanup countdown ticked.
//
// The console has no out-of-line symbol for it; TickCrashes folds it to
//   0x827C6690  addi r11, owner, 0x13C0 ; slwi r11, r11, 1 ; lbzx r11, r11, iface ; clrlwi r11,31
// i.e. a BYTE load of the EVEN (big-endian HIGH) half of maxRaceCarFlags[owner] -- 2*(idx+0x13C0)
// is exactly this member's seat, the same displacement SetRaceCarState's `sthx` writes -- masked
// with 1. Bit 0 of the high byte of a big-endian u16 is BIT 8 of the word, and bit 8 is
// E_RACE_CAR_OUTPUT_FLAG_IN_SHOWTIME, whose producer arm in
// RaceCarEntityModule::UpdateOutputInterfaces is `mbIsInShowtime`.
// ⚠️ Written against the FLAG WORD by name; the console's high-byte trick is a big-endian
// micro-optimisation that does not survive a byte-order change and must not be transcribed
// literally.
// IsCarInShowtime itself is header-inline now (DWARF h:276).

// IsRaceCarRival (X360 0x82705690, bit 2 of the per-car flags word) is header-inline now (the output
// interface's header, DWARF h:252; its asserts name the header at lines 876 / 877).

// DWARF :420 -- SetActiveRaceCarIndex is defined ahead of Clear (above): the XDK inlines it there.

// ⛔⛔ ADDRESS ATTRIBUTION CORRECTED 2026-08-10 (create-path wave). The banner that stood here
// said "X360 0x8259BB58 -- GetPlayerSpeedMPH ... (mfSpeedMPH @968)". BOTH halves were wrong, and
// the ABI settles it without any judgement call:
//   * 0x8259BB58's prototype is `_DWORD* __fastcall(_DWORD* sret, int this)` and its last act is
//     `stw r11, 0(r30)` into that sret buffer. A PPC function returning f32 returns in f1 and
//     takes NO sret pointer. So 0x8259BB58 returns a 4-byte CLASS type by value -- it cannot be
//     GetPlayerSpeedMPH.
//   * the field it loads is `mulli r11, idx, 0x460 ; add r11,r11,this ; lwz r11, 0x6F8(r11)`
//     == maRaceCarStates[player] + (1784 - 816) == RaceCarState + 968, and BrnVehicleEvents.h:112
//     names offset 968 mEntityId. mfSpeedMPH is the NEXT slot, @972.
// The function at 0x8259BB58 is GetPlayerRaceCarEntityId (DWARF :293), bodied immediately below;
// its one console caller is PhysicsModule::PostSceneUpdate @0x825ABC10.
// GetPlayerSpeedMPH keeps its body -- it always read the right member BY NAME, which is why the
// wrong address and the off-by-one-slot comment never produced a wrong byte -- but its X360
// address is now honestly UNKNOWN rather than borrowed from its neighbour.
//
// GetPlayerSpeedMPH: the player car's current speed (mfSpeedMPH @972 in the player's
// RaceCarState). Asserts the player index has been set. X360 address not identified.
f32 RCEntityActiveRaceCarOutputInterface::GetPlayerSpeedMPH() const
{
    CGS_ASSERT(mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID, "Player car index hasn't been set");
    return maRaceCarStates[mePlayerActiveRaceCarIndex].mfSpeedMPH;
}

// ============================================================================
// X360 0x82277B90 -- IsPlayerCarActive. Asserts the player index is in range,
// then reports false while no player index has been assigned (-1) and the
// mbIsPlayerCarActive flag otherwise. Reached every frame by
// WorldEntityModule::PreSceneUpdate @0x82302A08 (the PVS query picks the player
// car's position when true, the simulated camera position when false), which is
// why the world loading drive hits it before any car exists.
// ============================================================================
// (RCEntityActiveRaceCarOutputInterface::IsPlayerCarActive is header-inline: BrnRaceCarEntityModuleOutputInterface.h.)

// ============================================================================
// X360 0x82277B10 -- IsRaceCarActive. Bounds-asserts the index then returns bit 0
// of the per-car flag halfword (asm: `addi r11,idx,0x13C0; slwi 1; lhzx` == the
// maxRaceCarFlags[idx] element at +0x2780, `clrlwi r3,r11,31` == & 1).
// ============================================================================
// (RCEntityActiveRaceCarOutputInterface::IsRaceCarActive is header-inline: BrnRaceCarEntityModuleOutputInterface.h.)

// ============================================================================
// DecFIGS BrnRaceCarEntityModuleOutputInterface.h:220 declares the const getter.
// ARTIST 0x8227D690 checks the two index bounds and the existing active-state query.
// It is header-inline now.

// ============================================================================
// ---- ADDITIVE 2026-08-12 (prop-spawn wave, agent B6) -----------------------
// The last two declaration-only members of this interface that a MOUNTED caller needs.
// Both were declared at BrnRaceCarEntityModuleOutputInterface.h:396 / :431 with no body
// anywhere in the tree, so every TU that called them (this wave's
// BridgeRaceCarModuleToPropModule_PreScene, plus the already-written
// BrnTriggerQueryManager / BrnDriveThruManager / BrnStuntModeScoring_StuntTypes /
// BrnGameStateStreetManager_wB_09/_10 / BrnScoringSystem_UpdateB bodies) carried an
// unresolved external.
// ============================================================================

// ----------------------------------------------------------------------------
// IsPlayerWrecked, DWARF BrnRaceCarEntityModuleOutputInterface.h:431. HEADER-INLINED by
// the X360 compiler at every site, so there is no out-of-line symbol to point at -- the
// same disposition as its committed setter twin SetPlayerWrecked (also inlined, also a
// bare store). Its shape is pinned by the two ends that DO appear in the asm:
//   * the producer, RaceCarEntityModule::UpdateOutputInterfaces @0x822F5CF8 --
//     `stb r11, 0x28E0(iface)`;
//   * the consumer, WorldModule::BridgeRaceCarModuleToPropModule_PreScene @0x827A5510 --
//     `lbz r11, 0x28E0(r29) ; stb r11, 0x794(dest)`.
// +0x28E0 is mbPlayerWrecked. No assert: the console load is unguarded. Now bodied in the
// header with GetCanDriveAwayFromCrash (h:405), as the original had both.
// ----------------------------------------------------------------------------

// ============================================================================
// ---- ADDITIVE 2026-08-20 ([gateui] round 3, owner fix3bridge) --------------
// The THREE remaining player-scoped getters that MOUNTED callers reference with no
// definition anywhere in the tree. They gate the gsm lane's mount set: every one of
//   Offences/BrnStuntManager.cpp :: UpdateJumps
//   ModeManager/Scoring/BrnStuntModeScoring_StuntTypes.cpp   (three sites)
//   ModeManager/Scoring/BrnStuntModeScoringOnline.cpp        (three sites)
//   ModeManager/GameModes/BrnBurnoutSkillzManager.cpp        (two sites)
//   ModeManager/ChallengeManager/BrnChallengeManager_wB_05 / _wB_15 / _wC_04
// calls one of them and would otherwise LNK2019.
//
// ⭐ THEY ARE NOT "CONSOLE-INLINED ACCESSORS THIS TREE DE-INLINED" (the round-2 fixgsm
// request's premise, corrected here). All three ARE real out-of-line X360 functions --
// IDA simply leaves them unnamed, so they are absent from the ledger and from any
// name-keyed grep:
//     sub_82310240 (43 insns) -> GetPlayerRaceCarState
//     sub_82310398 (41 insns) -> GetPlayerDirection
//     sub_82310440 (41 insns) -> GetPlayerLinearVelocity
// They were identified the same way the committed GetPlayerPosition (sub_823102F0)
// above was: by their two baked assert strings, which name THIS header and carry an
// exact line. The four sit in one contiguous address run and their `IsPlayerCarActive()`
// assert lines are 7 apart -- 1266 / 1273 / 1280 / 1287 -- while the DWARF declares the
// four in exactly that order and spacing (references/DecFIGS/dwarfdump/.../
// BrnRaceCarEntityModuleOutputInterface.h:435 GetPlayerRaceCarState, :438
// GetPlayerPosition, :441 GetPlayerDirection, :444 GetPlayerLinearVelocity). The ALREADY
// COMMITTED middle member of that run -- GetPlayerPosition at assert line 1273 -- is the
// fixed point that pins which sub_ is which, so these are transcriptions, not inferences.
// (Independently corroborated: ModeManager/Scoring/BrnStuntModeScoring_StuntTypes.cpp's
// own banner already attributes sub_82310440 -> GetPlayerLinearVelocity and sub_82310398
// -> GetPlayerDirection from its call sites. The ":393/:399/:402" numbers in this
// interface's declaration column come from an earlier dwarfdump revision; the order is
// identical, so nothing depends on which numbering is quoted.)
//
// ⚠️ EVERY OFFSET BELOW IS TAKEN BY NAME, NEVER AT THE CONSOLE'S LITERAL BYTE COUNT.
// The console's element loads are `mulli r11, idx, 0x460 ; add r11, r11, this` then a
// displacement off maRaceCarStates' base (this + 816); the displacements resolve as:
//     0x330 = 816  -> &maRaceCarStates[idx]                    (a pointer return, r3)
//     0x540 = 1344 -> element + 528 == mTransform(496) + 32 == Matrix44Affine::At()
//                     (zAxis -- the forward row; the sibling GetPlayerPosition takes
//                      +48 == wAxis == Pos(), which is the committed body above)
//     0x660 = 1632 -> element + 816 == mLinearVelocity
// (BrnVehicleEvents.h's RaceCarState is byte-identical to the console's for these three
// members -- the historic "+4 drift" was settled at mCarAssetAttribKey @960 and lands
// entirely AFTER them, so no drift correction applies here.)
//
// ⚠️ BOTH ASSERTS ARE NON-GATING TRIPWIRES, as in GetPlayerPosition: the console fires
// them and then reads the element anyway. Reproduced with that behaviour, not turned
// into early-outs -- an early-out would invent a return value the binary never has.
// The second guard is the INLINED IsPlayerCarActive() (the -1 sentinel short-circuiting
// mbIsPlayerCarActive @+0x2860), written as the call to the out-of-line twin.
// ============================================================================

// ============================================================================
// ---- ACCESSOR CLOSURE 2026-08-26 (stunt-races pre-wave) --------------------
// The last three declared-only accessors on this interface that MOUNTED callers name with
// no definition anywhere in the tree (they are in the measured link residue,
// scratch/stuntrace_scout/datafeed/objs/undef_demangled.txt). All three are read by the
// offline stunt-run scoring slice: BrnStuntModeScoring_StuntTypes.cpp calls IsPlayerInAir
// and GetCurrentInAirRotations from UpdateAirStunts and IsPlayerInReverseGear from
// UpdateDrivingStunts.
//
// GetCurrentInAirRotations IS a real out-of-line X360 function (IDA leaves it unnamed, so
// it is invisible to any name-keyed search): sub_823104E8, identified by its two baked
// assert strings, which name THIS header at lines 1314/1315.
//
// The two predicates are genuinely console-INLINED -- no symbol exists for either -- so each
// is transcribed from the call site that inlines it. Both sites are in this wave's scope and
// both emit the identical two-part shape (`-1 sentinel first, then one element read`), the
// same shape as the committed IsPlayerCarCrashing() header inline:
//   IsPlayerInAir        <- StuntModeScoring::UpdateAirStunts     0x8232C674..0x8232C6A0
//   IsPlayerInReverseGear<- StuntModeScoring::UpdateDrivingStunts 0x8232CD8C..0x8232CDB8
// NEITHER bounds-asserts: only the -1 sentinel is tested, and the -1 arm yields false. That
// is why they are written without the CGS_ASSERT pair the player-scoped GETTERS above carry.
// ============================================================================

// ----------------------------------------------------------------------------
// IsPlayerInAir (DWARF :308). X360 (inlined in UpdateAirStunts):
//     lwz   r11, 0x2858(itf)          ; mePlayerActiveRaceCarIndex
//     cmpwi r11, -1 ; beq -> r11 = 0  ; no player car -> false
//     mulli r11, r11, 0x460           ; * sizeof(RaceCarState) == 1120
//     add   r11, r11, itf
//     lfs   f0,  0x734(r11)           ; 1844 == maRaceCarStates(816) + element 1028
//     fcmpu cr6, f0, f28(flt_82001CC0 == 0.0f)   ; > 0 -> true
// Element +1028 is RaceCarState::mfTimeInAir (BrnVehicleEvents.h @1028) -- the SAME field the
// caller then re-reads through GetPlayerRaceCarState() for its air-time gate, which is why
// UpdateAirStunts' `IsPlayerInAir() && lpPlayerRC->mfTimeInAir > 0.0f` reads as a double test:
// the source really does call the predicate and then look at the timer again.
// ----------------------------------------------------------------------------
// (Header-inline since state r48: BrnRaceCarEntityModuleOutputInterface.h holds the body; ARTIST has no out-of-line copy.)

// (IsPlayerInReverseGear, DWARF :314: header-inline since state r56; BrnRaceCarEntityModuleOutputInterface.h holds the body.)

// (TimePlayerInAir, DWARF :311: header-inline since state r56; BrnRaceCarEntityModuleOutputInterface.h holds the body.)

}
}

#undef CGS_ARTIST_FILE_BURNOUTCONSTANTS_H
#undef CGS_ARTIST_FILE_BRNGAMESTATESHAREDENUMS_H
