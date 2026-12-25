#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstring>
#include "GameSource/Director/SharedIO/BrnDirectorControllerInfo.h"
#pragma once

#include "types.hpp"
#include "GameSource/Gui/Events/BrnGuiPFXEvents.h"

#include "GameShared/GameClasses/Module/CgsIOBuffer.h"            // CgsModule::IOBuffer base + read/write lock-state queries
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue<13312,16> (mGameActionQueue @0x3340)
#include "GameShared/GameClasses/Containers/CgsBitArray.h"        // CgsContainers::BitArray<N> (mUsedRaceCars)
#include "GameSource/GameState/BrnGameStateSharedIO.h" // CarScoreData
#include "GameSource/BurnoutConstants.h"                          // EActiveRaceCarIndex
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"    // BrnDirector::Camera::VehicleInfo (committed, 1264 bytes)
#include "GameSource/Director/Camera/Utils/BrnDebugController.h"
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h" // CgsSystem::TimerStatusInterface (mTimerInterface @0x6750, exactly 48B)
#include "GameSource/Director/SharedIO/BrnDirectorVehicleInputInterface.h" // BrnDirector::BrnDirectorVehicleInputInterface (mVehicleDriverInputInterface @0x6780)
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityGlobalRaceCarOutputInterface (mGlobalRaceCarInterface @0x0010)
#include "GameSource/World/EntityModules/WorldEntityModule/SharedIO/BrnWorldEntityStatusInterface.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficDirectorInterfaces.h" // TrafficDirectorOutputInterface (mTrafficOutputInterface @0x6AC0)

// BrnDirector::DirectorIO::InputBuffer -- the Director module's per-frame INPUT payload buffer.
// Like every CgsModule IO buffer it derives the shared CgsModule::IOBuffer (status-flag-guarded
// read/write locking; bit 4 = read lock, bit 3 = write lock) at offset +0, then embeds a large
// aggregate of producer-published state the world/game-state/controller bridges fill each frame
// and the director consumes.
//
// LAYOUT PROVENANCE. The member ORDER + member TYPES are the DecFIGS DWARF for
// GameSource/Director/DirectorModule/BrnDirectorModuleIO.h (struct InputBuffer, decl lines
// 86/324-372). The exact BYTE OFFSETS below are recovered directly from the X360 accessor
// bodies in BURNOUT_X360_ARTIST.XEX (the getters `return this + <off>`; the setters store at
// `this + <off>`):
//
//     mGlobalRaceCarInterface    @0x0010 (16)      BridgeWorldToDirector `XMemCpy(input + 0x10, src, 0x970)`;
//                                                  ProcessInputQueue 113 / 223 `addi r3, <input>, 0x10`
//     mUsedRaceCars              @0x0980 (2432)    GetUsedRaceCars / SetRaceCarInfo bit-set
//     mRaceCarInfo[8]            @0x0990 (2448)    SetRaceCarInfo:  VehicleInfo stride 0x4F0 (1264),
//                                                  SetCrashingCentreOfMass: 1264*idx + 0xDF0/0xE75
//     maVehicleInfoArray[8]      @0x3238 (12856)   GetVehicleInfoArray / SetVehicleTeam (4*idx) -- the per-car TEAMS
//     mControllerInfo            @0x3260 (12896)   SetControllerInfo memcpy 224 bytes
//     mTimerInterface            @0x6750 (26448)   GetTimerStatusInterface
//     mVehicleDriverInputIface   @0x6780 (26496)   GetVehicleInputInterface
//     mWorldStatusInterface      @0x6AB0 (27312)   five world-entity status bytes
//     mContacts                  @0x6AB8 (27320)   GetContacts / AppendContacts (stores word [6830])
//     mTrafficOutputInterface    @0x6AC0 (27328)   BridgeWorldToDirector `sth` +0x6AC0 / Array copy +0x6AD0;
//                                                  PreSceneQueryUpdate `addi +0x6AC0 ; addi +0x10`
//     mHookEnumeration           @0x7910 (30992)   GetHookEnumeration / SetHookEnumeration memcpy 404
//     mePlayerCarIndex           @0x7AA8 (31400)   GetPlayerCarIndex (lwz, s32)
//     mbHasGotHookEnumeration    @0x7AC1 (31425)   SetHookEnumeration sets =1; HasGotHookEnumeration
//     mbGotCrashNavShownEvent    @0x7AC3 (31427)
//     mbGotCrashNavHiddenEvent   @0x7AC4 (31428)
//     mbGotColourCalibrationShownEvent  @0x7AC5 (31429)
//     mbGotColourCalibrationHiddenEvent @0x7AC6 (31430)
//     mbGotShortcutMenuEvent     @0x7ACD (31437)   SetShortcutMenuEvent sets =1; HasGotShortcutMenuEvent
//     mbShortcutMenuState        @0x7ACE (31438)   SetShortcutMenuEvent stores arg; GetShortcutMenuState
//
// The rest of the scalar/flag tail is attested by the two functions that are the ONLY producer
// and the ONLY consumer of it -- BrnGameModule::BridgeGuiToDirector @0x823CBF70 (which stores
// the literal 1 at each flag as it walks the GUI out-queue) and MainDirector::PostGuiUpdate
// @0x82236F88 (which reads every one of them back). Anchors:
//
//     miDirectorProfileData      @0x7AA4 (31396)   bridge 475 stores the payload word
//     miRankUpNewRank            @0x7AB4 (31412)   bridge 303 `stw r11, 0x7AB4(r31)`
//     miCameraType               @0x7AB8 (31416)   bridge 591; DirectorModule::PostGuiUpdate reads it
//     mbRankUpThisFrame          @0x7ABC (31420)   bridge 303
//     mbStartNewProfileIntro     @0x7ABD (31421)   bridge 476  -> GameState::mbNewProfileIntroActive
//     mbStartGameIntroFlyby      @0x7ABE (31422)   bridge 477  -> GameState::mbGameIntroFlybyActive
//     mbStopGameIntroFlyby       @0x7ABF (31423)   bridge 478  -> clears BOTH of the above
//     mbEndOfCarSelect           @0x7AC2 (31426)   bridge 192
//     mbSimPaused                @0x7AC8 (31432)   MainDirector::UpdateArbitrator's lbPaused
//     mbHasNewDirectorProfileData@0x7AC9 (31433)   bridge 475
//     mbCarSelectionChanged...   @0x7ACB (31435)   bridge 415
//     mbCarSelectTickerClosed... @0x7ACC (31436)   bridge 77
//     mbLeftOnlinePostEvent      @0x7ACF (31439)   bridge 294
//     mbEnteredOnlinePostEvent   @0x7AD0 (31440)   bridge 290
//     mbFinishedOnlineEventLoad  @0x7AD1 (31441)   bridge 480
//     mbStartedOnlineEventLoad   @0x7AD2 (31442)   bridge 479
//     mbStarting100PercentSeq    @0x7AD3 (31443)   bridge 469/470 with flag != 0
//     mbFinished100PercentSeq    @0x7AD4 (31444)   bridge 469/470 with flag == 0
//
// The two bytes after that run, @0x7AD5 / @0x7AD6, are X360-only (no DWARF member) and come from
// a different producer, BrnGameModule::BridgeGameStateToDirector -- see mbPlayerEliminated /
// mbModeTimeExpired below.
//
// BridgeWorldToDirector publishes mbWorldWantsDebugControllerFocus at +0x7AC7.
// DWARF places mbPlayerCrashbreakerFired between its attested neighbours at +0x7ACA.
// mbPlayerTakenDown @0x7AC0 was the third; its store site is now reconstructed
// (SetPlayerKiller, BridgeGameStateToDirector `stb 1, 0x7AC0` @0x823CD3B8).
//
// VehicleInfo's own internal offsets are independently confirmed by SetCrashingCentreOfMass:
// element base this+1264*idx, mCrashingCentreOfMass at element+0x460 (BrnPlayerInfo.h), the
// mbHasCrashingCenterOfMass flag at element+0x4E5 -- exactly the committed VehicleInfo layout.
//
// HONEST PLACEHOLDERS. Several embedded members are large interface aggregates whose full byte
// layouts are not yet reconstructed (ControllerInfo,
// TimerStatusInterface, BrnDirectorVehicleInputInterface, the
// CarScoreData, DirectorProfileData, and the GameActionQueue). (PlayerCrashInfo left this list
// 2026-09-24: it is the typed Camera::PlayerCrashInfo member @0x78E0 now. So did
// RCEntityGlobalRaceCarOutputInterface, the same day: the typed mGlobalRaceCarInterface @0x0010.
// TrafficDirectorOutputInterface left it 2026-09-25: the typed mTrafficOutputInterface @0x6AC0.) Rather than fork those homes
// with guessed members, they are modelled here as correctly-SIZED, byte-addressable opaque
// storage members carrying their DWARF names and offsets. This preserves the exact object
// layout the accessors index into (every recovered offset is asserted below) while being honest
// that the interiors are not yet known. Grow each into its real type, additively, when its home
// is reconstructed. The members whose types ARE committed (the IOBuffer base, BitArray<8u>,
// VehicleInfo[8], EActiveRaceCarIndex, and the trailing bool flags) are modelled by their real
// types/names.

namespace BrnDirector
{
namespace DirectorIO
{
    struct InputBuffer : public CgsModule::IOBuffer
    {
        // X360 @0x822393D0 -- the buffer's OWN Construct, which the console's
        // CreateIOBuffer<InputBuffer> runs after the stack allocation -- and so does the PC
        // template: CreateIOBuffer<T> runs T::Construct (2026-08-15). Raises the IOBuffer base
        // status and seeds the published scalars.
        // ⚠️ IT IS NOT A ZERO-FILL: it seeds mePlayerCarIndex @0x7AA8 AND miCameraType @0x7AB8
        // to -1 (`*(a1 + 31400) = -1; *(a1 + 31416) = -1;`). Both are "none" sentinels that
        // consumers test with `> -1`, so a plain memset publishes a live request every frame.
        void Construct();

        // DWARF BrnDirectorModuleIO.h:95 (body BrnDirectorModuleIO.cpp:109), ARTIST 0x8221B298:
        // the base teardown, then the per-car team words and the end-of-event pair cleared.
        void Destruct();

        // --- queries (getters): all const, all read-lock-asserted ---
        // (GetHookEnumeration/GetControllerInfo return the addresses of
        //  opaque-but-correctly-sized members, typed as void* until those interface homes are
        //  reconstructed. GetVehicleInputInterface is TYPED as of 2026-08-02 -- see the member.)
        typedef BrnPhysics::ContactSpy::ContactSpyInterface ContactSpyInterface;
        const ContactSpyInterface*                         GetContacts() const;
        const CgsContainers::BitArray<8u>*                 GetUsedRaceCars() const;
        // @0x82206EF0: the eight per-car team words @0x3238 (see maVehicleInfoArray) --
        // AllVehicleData::Update's lpaVehicleTeams.
        const u32*                                         GetVehicleInfoArray() const;
        const BrnDirector::DirectorIO::ControllerInfo*     GetControllerInfo() const;
        const CgsSystem::TimerStatusInterface*             GetTimerStatusInterface() const;
        // X360 @0x823B27E8 -- the WRITE-side overload BrnGameModule::BridgeTimers uses to
        // copy the game module's 48-byte snapshot in under the buffer's write lock.
        CgsSystem::TimerStatusInterface*                   GetTimerStatusInterface();
        const BrnDirector::BrnDirectorVehicleInputInterface* GetVehicleInputInterface() const;
        BrnDirector::BrnDirectorVehicleInputInterface*       GetVehicleInputInterface();
        const BrnGui::GuiPFXHookEnumeration*                 GetHookEnumeration() const;
        EActiveRaceCarIndex                                GetPlayerCarIndex() const;
        bool                                               GetShortcutMenuState() const;

        // ---- ADDITIVE (MainDirector::UpdateArbitrator @0x82271120) ------------------------
        // The base of the published per-active-car VehicleInfo array (@0x0990). The X360
        // reaches it through the de-inlined accessor sub_82207040 and then indexes it as
        // `1264 * playerCarIndex + base` to fill ArbStateSharedInfo::mpRaceCars /
        // ::mpPlayerCar. Named here so no caller re-derives the stride.
        const BrnDirector::Camera::VehicleInfo*            GetRaceCarInfo() const;

        // The player's crash-analysis record (ArbStateSharedInfo::mpPlayerCrashInfo; the X360
        // fills that slot with `lpInputBuffer + 30944` == @0x78E0). DWARF :233 / :234. TYPED
        // 2026-09-24 (crash parity FX-BRIDGES CC-6): Camera::PlayerCrashInfo is homed
        // (SharedIO/BrnPlayerInfo.h) and its producer, BridgeWorldToDirector step 13, is live.
        // Header-inline: ARTIST holds no function of this name and VehicleTracker::Update reads the record straight off the
        // buffer, without a lock assert (0x8223B3C8 lbz 0x7904, 0x8223B3DC lfs 0x7900).
        const BrnDirector::Camera::PlayerCrashInfo*        GetPlayerCrashInfo() const { return &mPlayerCrashInfo; }
        // DWARF :234 `void SetPlayerCrashInfo(const PlayerCrashInfo* lpObject)`. INLINED by the
        // console at its one caller, BridgeWorldToDirector @0x823E4FC4..0x823E4FE4, as a bare
        // 48-byte copy (6 x ld/std) into this + 0x78E0 -- with NO lock-bit test, unlike this
        // class's out-of-line mutators, so none is added here.
        void SetPlayerCrashInfo(const BrnDirector::Camera::PlayerCrashInfo* lpObject);

        const BrnWorld::WorldEntityIO::StatusInterface* GetWorldStatusInterface() const
        {
            return &mWorldStatusInterface;
        }
        void SetWorldStatusInterface(const BrnWorld::WorldEntityIO::StatusInterface& lrStatus)
        {
            mWorldStatusInterface = lrStatus;
        }
        bool GetWorldWantsDebugControllerFocus() const { return mbWorldWantsDebugControllerFocus; }
        void SetWorldWantsDebugControllerFocus(bool lbWantsFocus) { mbWorldWantsDebugControllerFocus = lbWantsFocus; }

        // The simulation-paused flag (@0x7AC8, the second byte of the mid-flag block).
        // MainDirector::UpdateArbitrator passes it to Arbitrator::Update as lbPaused, and
        // MainDirector::Update's gameplay middle tests it too.
        // Header-inline with no lock test: ARTIST holds no out-of-line copy and every reader is a bare `lbz 0x7AC8(input)`
// (ReplayDirector::FillInSharedInfo 0x82250970, MainDirector::UpdateArbitrator's callers).
bool                                               IsSimPaused() const { return mbSimPaused; }
        // Inlined by ARTIST DoUpdate_Director @0x823E8F2C; DWARF :284.
        void SetSimPaused(bool lbSimPaused) { mbSimPaused = lbSimPaused; }

        // ⭐ X360 @0x82206C50 (`addi r3, r28, 0x3340`, guarded by the "Not locked for reading"
        // assert at BrnDirectorModuleIO.h:583). THE GAME-ACTION QUEUE -- the per-frame stream
        // of BrnGameState game actions the director drains in
        // MainDirector::ProcessInputQueue @0x822372F8. Its producer is
        // BrnGameModule::BridgeGameStateToDirector @0x823CD170, which bulk-Appends the
        // GameStateModule's own <13312,16> queue into this one once per frame.
        const CgsModule::VariableEventQueue<13312, 16>*    GetGameActionQueue() const;
        CgsModule::VariableEventQueue<13312, 16>*          GetGameActionQueue();

        // @0x7AC0 / @0x7AAC -- the takedown pair BridgeGameStateToDirector @0x823CD170
        // publishes together (`*(input + 31424) = 1; *(input + 31404) = killerIndex;`) and
        // MainDirector::ProcessInputQueue's prologue reads back in the same order (it asserts
        // "mbPlayerTakenDown" at BrnMainDirector.cpp:232 before taking the killer index).
        // DWARF :217 / :221, header-inline without a lock test (ARTIST 0x822373B0..0x822373FC, assert line 232).
        bool HasPlayerBeenTakenDown() const { return mbPlayerTakenDown; }
        EActiveRaceCarIndex GetPlayerKiller() const
        {
            CGS_ASSERT_AT(mbPlayerTakenDown, "mbPlayerTakenDown",
                          "..\\..\\..\\GameSource\\Director/DirectorModule/BrnDirectorModuleIO.h", 232);
            return mePlayerKillerCarIndex;
        }
        // DWARF :226 `void SetPlayerKiller(EActiveRaceCarIndex)` -- the only writer of the pair
        // (2026-09-24, crash parity FX-BRIDGES CC-8). INLINED by the console at
        // BridgeGameStateToDirector's live arm @0x823CD3B8 / 0x823CD3BC (and its replay arm
        // @0x823CD2C8 / 0x823CD2CC) as two bare stores, `stb 1, 0x7AC0` then `stw killer, 0x7AAC`,
        // with no lock-bit test. The DWARF has no separate taken-down setter: this one raises the
        // flag as it records the killer.
        void SetPlayerKiller(EActiveRaceCarIndex lePlayerKillerCarIndex)
        {
            mbPlayerTakenDown      = true;
            mePlayerKillerCarIndex = lePlayerKillerCarIndex;
        }

        const BrnGameState::GameStateModuleIO::CarScoreData* GetPlayerScoreData() const
        {
            return &mPlayerScoreData;
        }
        void SetPlayerScoreData(const BrnGameState::GameStateModuleIO::CarScoreData* lpScoreData)
        {
            mPlayerScoreData = *lpScoreData;
        }
        void SetPlayerScoreFromNativeRecord(const u8* lpRecord)
        {
            mPlayerScoreData.CopyFromNativeRecord(lpRecord);
        }

        bool GetPlayerComboWarningActive() const { return mbPlayerComboWarningActive; }
        void SetPlayerComboWarningActive(bool lbActive) { mbPlayerComboWarningActive = lbActive; }

        // @0x7AD5 / @0x7AD6 -- the player's end-of-event pair (see the members). Both ends are bare
        // byte moves on the console with no lock-bit test: the setters are the stores
        // BridgeGameStateToDirector inlines (0x823CD4DC `stb 0x7AD5` / 0x823CD510 `stb 0x7AD6`),
        // the getters the loads MainDirector::ProcessInputQueue's prologue inlines
        // (0x8223743C `lbz 0x7AD5` / 0x82237430 `lbz 0x7AD6`). The entry points are ours.
        void SetPlayerEliminated(u8 luPlayerEliminated) { mbPlayerEliminated = luPlayerEliminated; }
        void SetModeTimeExpired(bool lbModeTimeExpired)   { mbModeTimeExpired  = lbModeTimeExpired; }
        u8 GetPlayerEliminated() const                  { return mbPlayerEliminated; }
        bool GetModeTimeExpired() const                   { return mbModeTimeExpired; }

        // DWARF :230 / :231 -- the world's global race-car table (see mGlobalRaceCarInterface).
        // The console INLINES both, with no lock-bit test: the getter is the `addi r3, <input>, 0x10`
        // ProcessInputQueue's cases 113 / 223 hand to RCEntityGlobalRaceCarOutputInterface::
        // GetActiveRaceCarIndex (0x822385DC / 0x82238298); the setter is BridgeWorldToDirector
        // step 8's `XMemCpy(input + 0x10, src, 0x970)` (0x823E3FD8..0x823E3FEC). The copy goes
        // through the interface's member-wise operator= (a byte copy of the console's 2416 bytes is
        // not portable to the x64 layout -- see that operator's body).
        const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* GetGlobalRaceCarInterface() const
        {
            return &mGlobalRaceCarInterface;
        }
        void SetGlobalRaceCarInterface(
                const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCarInterface)
        {
            mGlobalRaceCarInterface = *lpGlobalRaceCarInterface;
        }

        // DWARF :290 / :291 -- the traffic module's per-frame director records (see
        // mTrafficOutputInterface). The console INLINES both, with no lock-bit test:
        //   * the setter is BridgeWorldToDirector step 4 (0x823E3F5C..0x823E3F78): the world
        //     output's GetTrafficDirectorOutputInterface() const (0x823B6158), then `lhz 0 ; sth
        //     0x6AC0` (mu16EntityCount) and the Array<TrafficDirectorEntity,32> copy helper
        //     sub_823B2368 from +0x10 to +0x6AD0 -- the struct's member-wise copy-assignment, which
        //     is what `=` below compiles to (32 x 0x70-byte records, then the count word +0xE00);
        //   * the getter is MainDirector::PreSceneQueryUpdate's `addi r30, r31, 0x6AC0`
        //     (0x8225BC30), whose `addi r30, r30, 0x10` (0x8225BC4C) then takes the array for
        //     AllVehicleData::Update's lpTrafficVehicleArray.
        const BrnTraffic::BrnTrafficIO::TrafficDirectorOutputInterface* GetTrafficOutputInterface() const
        {
            return &mTrafficOutputInterface;
        }
        void SetTrafficOutputInterface(
                const BrnTraffic::BrnTrafficIO::TrafficDirectorOutputInterface* lpTrafficOutputInterface)
        {
            mTrafficOutputInterface = *lpTrafficOutputInterface;
        }

        // @0x7AB0 -- THE PLAYER'S TEAM (RENAMED 2026-09-25, FX-DIRECTOR2, from miRankUpRivalInfo /
        // GetRankUpRivalInfo, a name read off a wrong guess at its role). Its producer is
        // BridgeGameStateToDirector's team leg: `lwzx gameStateOut + 0x2AFC8 + 4*player ; stw
        // 0x7AB0(input)` (0x823CD428..0x823CD454) -- OnlineScoringOutputInterface (+0x2AF68)
        // ::maePlayerTeam (+0x60) [the scoring snapshot's mePlayerRaceCarIndex]. Its one consumer,
        // ProcessInputQueue's prologue, copies it into GameState +0x1CC (`lwz r11, 0x7AB0(r30);
        // stwx r11, r31, 0x339AC`), which is miPlayerTeam there. InputBuffer::Construct seeds it
        // to 0 (`stw r30, 0x7AB0`), E_PLAYER_TEAM_NONE.
        // Header-inline, no lock test (ARTIST 0x8223740C).
        s32                                                GetPlayerTeam() const { return miPlayerTeam; }
        // Header-inline, no lock test: ARTIST holds no copy; the bridge stores it plainly at 0x823CD454.
        void                                               SetPlayerTeam(s32 liPlayerTeam) { miPlayerTeam = liPlayerTeam; }

        bool HasGotHookEnumeration() const;
        bool HasGotShortcutMenuEvent() const;
        bool HasGotCrashNavShownEvent() const;
        bool HasGotCrashNavHiddenEvent() const;
        bool HasGotColourCalibrationShownEvent() const;
        bool HasGotColourCalibrationHiddenEvent() const;

        // ---- the GUI->director command flags BrnGameModule::BridgeGuiToDirector @0x823CBF70
        //      raises and MainDirector::PostGuiUpdate @0x82236F88 consumes -------------------
        // Every one of these is a 1-byte published flag at an X360-attested offset (pinned in
        // _AssertLayout()); the NAMES are the DecFIGS DWARF's for this header (decl lines
        // 346-372), matched to the offsets by walking the DWARF member order back from
        // mbHasGotHookEnumeration @0x7AC1 -- which lands mbRankUpThisFrame on @0x7ABC, the
        // exact byte PostGuiUpdate pairs with the @0x7AB4 rank word, so the run is anchored at
        // both ends.
        bool GetStartNewProfileIntro() const { return mbStartNewProfileIntro; }   // @0x7ABD  (GUI command 476)
        bool GetStartGameIntroFlyby() const { return mbStartGameIntroFlyby; }   // @0x7ABE  (GUI command 477)
        bool GetStopGameIntroFlyby() const { return mbStopGameIntroFlyby; }   // @0x7ABF  (GUI command 478)
        bool GetRankUpThisFrame() const { return mbRankUpThisFrame; }   // @0x7ABC  (GUI command 303)
        s32  GetRankUpNewRank() const            // @0x7AB4  (GUI command 303 payload)
        {
            CGS_ASSERT_AT(mbRankUpThisFrame, "mbRankUpThisFrame",
                          "..\\..\\..\\GameSource\\Director/DirectorModule/BrnDirectorModuleIO.h", 299);   // ARTIST 0x82237110
            return miRankUpNewRank;
        }
        // X360-only (no DWARF member): no ARTIST copy and no lock assert -- DirectorModule::
        // PostGuiUpdate reads the word in line (lwz 0x7AB8, 0x82250E6C).
        s32  GetCameraType() const { return miCameraType; }   // @0x7AB8  (GUI command 591; -1 == none)
        bool GetEndOfCarSelect() const { return mbEndOfCarSelect; }   // @0x7AC2  (GUI command 192)
        bool HasNewDirectorProfileData() const { return mbHasNewDirectorProfileData; }   // @0x7AC9  (GUI command 475)
        s32  GetDirectorProfileData() const { return miDirectorProfileData; }   // @0x7AA4  (GUI command 475 payload)
        bool GetCarSelectionChangedThisFrame() const { return mbCarSelectionChangedThisFrame; }   // @0x7ACB  (GUI command 415)
        bool GetCarSelectTickerClosedThisFrame() const { return mbCarSelectTickerClosedThisFrame; }   // @0x7ACC  (GUI command 77)
        bool GetLeftOnlinePostEvent() const { return mbLeftOnlinePostEvent; }   // @0x7ACF  (GUI command 294)
        bool GetEnteredOnlinePostEvent() const { return mbEnteredOnlinePostEvent; }   // @0x7AD0  (GUI command 290)
        bool GetFinishedOnlineEventLoading() const { return mbFinishedOnlineEventLoading; }   // @0x7AD1  (GUI command 480)
        bool GetStartedOnlineEventLoading() const { return mbStartedOnlineEventLoading; }   // @0x7AD2  (GUI command 479)
        bool GetStarting100PercentSequence() const { return mbStarting100PercentSequence; }   // @0x7AD3  (GUI command 469/470, flag != 0)
        bool GetFinished100PercentSequence() const { return mbFinished100PercentSequence; }   // @0x7AD4  (GUI command 469/470, flag == 0)

        // --- mutators: all write-lock-asserted ---
        void AppendContacts(const ContactSpyInterface* lpContacts);
        void SetControllerInfo(const void* lpControllerInfo);
        // Original count/100-pointer payload. The actual type supplies host
        // width; the existing tail-layout checks use its resulting widening.
        static const u32 KU_HOOK_ENUMERATION_BYTES = sizeof(BrnGui::GuiPFXHookEnumeration);
        static const u32 KU_HOOK_ENUMERATION_WIDENING = KU_HOOK_ENUMERATION_BYTES - 404;
        void SetHookEnumeration(const BrnGui::GuiPFXHookEnumeration* lpHookEnumeration);
        void SetRaceCarInfo(u32 luIndex, const BrnDirector::Camera::VehicleInfo& lrInfo);
        void SetCrashingCentreOfMass(u32 luIndex, const Matrix44Affine& lrCentreOfMass);
        void SetVehicleTeam(EActiveRaceCarIndex leIndex, s32 liTeam);

        // ADDITIVE (write-lock-asserted): the two published fields that decide whether the
        // director sees a LIVE PLAYER CAR. The X360 fills them from the race-car entity
        // module's global output interface during the per-frame input staging (which is not
        // threaded on the PC yet); MainDirector::GetLivePlayerCarIndex reads exactly this pair,
        // and its answer is what gates the ENTIRE gameplay/arbitrator middle of
        // MainDirector::Update. Named setters so no caller pokes mUsedRaceCars / mePlayerCarIndex
        // by offset. FLAG: additive accessors -- the fields and their roles are the console's;
        // only the entry points are ours.
        void SetPlayerCarIndex(EActiveRaceCarIndex leIndex);
        void SetRaceCarInUse(u32 luIndex, bool lbInUse);

        // @0x325C -- the player's boost fill fraction, published by
        // BrnGameModule::BridgeWorldToDirector (the console stores it inline; there is no
        // console setter symbol, so this entry point is ours and the field is the console's).
        void SetPlayerBoostPercentage(f32 lfPercentage);
        f32 GetPlayerBoostPercentage() const { return mfPlayerBoostPercentage; }

        void SetShortcutMenuEvent(bool lbState);
        void SetGotCrashNavShownEvent();
        void SetGotCrashNavHiddenEvent();
        void SetGotColourCalibrationShownEvent();
        void SetGotColourCalibrationHiddenEvent();

        // The BridgeGuiToDirector setters (one per GUI command arm; the X360 stores the
        // literal 1 / the payload word inline, so these carry no extra behaviour).
        void SetStartNewProfileIntro();          // 476
        void SetStartGameIntroFlyby();           // 477
        void SetStopGameIntroFlyby();            // 478
        void SetRankUp(s32 liNewRank);           // 303
        void SetCameraType(s32 liCameraType);    // 591
        void SetEndOfCarSelect();                // 192
        void SetDirectorProfileData(s32 liData); // 475
        void SetCarSelectionChangedThisFrame();  // 415
        void SetCarSelectTickerClosedThisFrame();// 77
        void SetLeftOnlinePostEvent();           // 294
        void SetEnteredOnlinePostEvent();        // 290
        void SetFinishedOnlineEventLoading();    // 480
        void SetStartedOnlineEventLoading();     // 479
        void SetStarting100PercentSequence();    // 469/470 (flag != 0)
        void SetFinished100PercentSequence();    // 469/470 (flag == 0)

    private:
        // Recovered byte offsets are pinned by _AssertLayout() below.

        // @0x0001: the IOBuffer base is 1 byte (FlagSet8); the console's first member starts at the
        // next 16-byte boundary. Explicit, so the member lands at +0x10 whatever its host alignment.
        u8  maIOBufferBasePad[0x0010 - 0x0001];
        // @0x0010 (16): the world's global race-car table (DWARF :324 mGlobalRaceCarInterface) --
        // 35 parallel slots giving every global race car its position, speed, flags and ACTIVE
        // race-car index. RETYPED 2026-09-24 (crash parity FX-DIRECTOR) from the opaque
        // `u8 mGlobalRaceCarInterface[0x0980 - 0x0001]`: BridgeWorldToDirector copies it in with
        // `XMemCpy(input + 0x10, src, 0x970)` (0x823E3FE4 `li r5, 0x970` / 0x823E3FE8 `addi r3,
        // r26, 0x10`), and 0x10 + 0x970 == 0x980 == mUsedRaceCars, so it fills the span exactly.
        // The x64 sizeof is the console's 2416 too (the interface's own offset pins run to +0x968;
        // both are asserted in _AssertLayout()).
        BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface mGlobalRaceCarInterface;   // @0x0010

        // @0x0980 (2432): the active-race-car bitmask. BitArray<8u> is one u64 field (8 bytes);
        // VehicleInfo is alignas(16) so the array slot is 16-byte aligned -> 8 bytes trailing pad.
        CgsContainers::BitArray<8u> mUsedRaceCars;       // @0x0980
        u8  mUsedRaceCarsPad[0x0990 - 0x0980 - sizeof(CgsContainers::BitArray<8u>)];

        // @0x0990 (2448): per-active-car published vehicle state. Stride 0x4F0 (1264) confirmed.
        BrnDirector::Camera::VehicleInfo mRaceCarInfo[8]; // @0x0990 .. 0x3110

        BrnGameState::GameStateModuleIO::CarScoreData mPlayerScoreData; // @0x3110 .. 0x3238

        // @0x3238 (12856): the per-car TEAMS. The PS3 DWARF's accessor GetVehicleInfoArray (:146)
        // types it as eight VehicleInfo pointers, but on the X360 the eight words are team ids:
        //   * the ONE writer is SetVehicleTeam @0x823B2938 (`stw team, 0x3238 + 4 * index`), called
        //     8 times by BridgeGameStateToDirector 0x823CD514..0x823CD56C with
        //     OnlineScoringOutputInterface::maePlayerTeam[i] (gameStateOut + 0x2AFC8 + 4i);
        //   * InputBuffer::Construct zeroes all eight (0x82239530..0x82239560, `stw 0` per slot
        //     behind the leEnumIndex tripwire) -- E_PLAYER_TEAM_NONE;
        //   * the getter 0x82206EF0 (read-locked, `addi r3, r28, 0x3238`) feeds AllVehicleData::Update
        //     its fifth argument, which the body asserts under the name "lpaVehicleTeams" (:134) and
        //     reads per nearest-car row (`lwzx r10, 4 * car, lpaVehicleTeams` @0x8221DEE4).
        // Stored as eight 4-byte words either way; the name is kept for the DWARF accessor.
        u32 maVehicleInfoArray[8];                       // @0x3238 (32 bytes -> 0x3258)
        bool mbPlayerComboWarningActive;                // @0x3258
        u8 maVehicleInfoArrayPad[3];
        // BridgeWorldToDirector publishes the player's boost fill fraction.
        f32 mfPlayerBoostPercentage;                     // @0x325C

        // @0x3260 (12896): controller snapshot, 224 (0xE0) bytes (SetControllerInfo memcpy). HONEST.
        BrnDirector::DirectorIO::ControllerInfo mControllerInfo; // @0x3260 .. 0x3340 (DWARF h:23)

        // ⭐ @0x3340 (13120): THE GAME-ACTION QUEUE. RETYPED (2026-08-01) from an opaque
        // `u8 mMidInterfaceBlock[0x6750 - 0x3340]` labelled "StatusInterface / driver-input /
        // score / etc." -- that prose was wrong and the span is ONE object:
        //   * GetGameActionQueue @0x82206C50 returns `this + 0x3340`;
        //   * InputBuffer::Construct @0x82239440-0x82239448 runs
        //     `VariableEventQueue<13312,16>::Construct(this + 0x3340)`;
        //   * the span is 0x6750 - 0x3340 == 0x3410 == 13328 bytes, and
        //     sizeof(VariableEventQueue<13312,16>) is EXACTLY 13328 on the host
        //     (1 + 13312 + 3 pad + 3*4). The fit is exact at both ends, so nothing else
        //     can live in there.
        // The offsets did not move; only the type and the prose did (_AssertLayout still
        // pins both 0x3340 and the following 0x6750).
        CgsModule::VariableEventQueue<13312, 16> mGameActionQueue;   // @0x3340

        // @0x6750 (26448): the published game/sim timer snapshot. RETYPED from an opaque
        // u8[0x30] to the real CgsSystem::TimerStatusInterface -- the span was already exactly
        // sizeof(TimerStatusInterface) (48 == two 24-byte TimerStatus blocks), the type is
        // 4-aligned like the offset, and _AssertLayout() still pins 0x6750. The producer is
        // BrnGameModule::BridgeTimers @0x823BD150, which copies all 48 bytes of the game
        // module's own interface (gm+10095372) in here; the consumer is
        // MainDirector::UpdateCameraBehavioursPostScene, which reads the frame timesteps out
        // of it. Naming it is what lets both sides stop casting.
        CgsSystem::TimerStatusInterface mTimerInterface;  // @0x6750

        // @0x6780 (26496): the vehicle input interface (Get/SetVehicleInputInterface).
        // ⭐ RETYPED 2026-08-02 (camera parameter-chain wave) from an opaque u8[0x338] to the
        // real BrnDirector::BrnDirectorVehicleInputInterface. The type was ALREADY homed
        // (SharedIO/BrnDirectorVehicleInputInterface.h -- an EventQueue<NewVehicleEvent,50>);
        // it was only the DESTINATION that stayed opaque, so MainDirector::
        // ProcessNewVehicleEvents had nothing typed to read. X360-attested:
        // InputBuffer::GetVehicleInputInterface @0x82206DA0 returns `this + 0x6780` and
        // ProcessNewVehicleEvents @0x8221A6B0 immediately does `lwz r11, 8(r3)` on the result
        // -- BaseEventQueue::miLength -- then GetEvent(i) at a 16-byte stride, i.e. the
        // interface's FIRST member is the queue, which is exactly this type's only member.
        //
        BrnDirector::BrnDirectorVehicleInputInterface mVehicleDriverInputInterface;   // @0x6780
        // DWARF h:336, ARTIST 0x823E3F80..0x823E3FA4 copies all five bytes.
        BrnWorld::WorldEntityIO::StatusInterface mWorldStatusInterface;                 // @0x6AB0
        u8 maWorldStatusInterfacePad[0x6AB8 - 0x6AB0 - sizeof(BrnWorld::WorldEntityIO::StatusInterface)];

        // ARTIST 0x82207618 and 0x823B3238 address the contact-spy handle at +0x6AB8.
        ContactSpyInterface mContacts;
        // @0x6AC0 (27328): the traffic module's director records (DWARF :338). ⭐ TYPED 2026-09-25
        // (crash parity FX-DIRECTOR2) from opaque bytes: BridgeWorldToDirector step 4 copies the
        // world output's interface in (mu16EntityCount @+0 == 0x6AC0, the 32-slot entity array
        // @+0x10 == 0x6AD0, its count word @+0xE10 == 0x78D0), InputBuffer::Construct empties the
        // array (`stw 0, 0x78D0` @0x82239444), and PreSceneQueryUpdate hands the array to
        // AllVehicleData::Update. The x64 sizeof is the console's 0xE20 (a 112-byte 16-aligned
        // record, CgsID is a u64), pinned in _AssertLayout() with mPlayerCrashInfo @0x78E0.
        BrnTraffic::BrnTrafficIO::TrafficDirectorOutputInterface mTrafficOutputInterface;   // @0x6AC0 (DWARF :338)
        BrnDirector::Camera::PlayerCrashInfo mPlayerCrashInfo;   // @0x78E0 (DWARF :339)

        // Native@0x7910: actual contained count/100-pointer owner. The
        // existing scalar/flag tail follows its native host-pointer widening.
        BrnGui::GuiPFXHookEnumeration mHookEnumeration;

        // @0x7AA4 (31396): the DWARF's mDirectorProfileData, which on this build is exactly the
        // four bytes between the hook enumeration and the car index. BridgeGuiToDirector's
        // command-475 arm stores the event's payload word here, and MainDirector::PostGuiUpdate
        // reads the same word back as a 32-bit value (and compares it against 1). Modelled as
        // the single s32 both sides address; the aggregate's interior is not otherwise known.
        s32 miDirectorProfileData;                       // @0x7AA4

        // @0x7AA8 (31400): the active player car index (GetPlayerCarIndex, read as a 32-bit word).
        EActiveRaceCarIndex mePlayerCarIndex;            // @0x7AA8
        // @0x7AAC (31404): the DWARF's mePlayerKillerCarIndex -- next in member order, same
        // 4-byte enum width. Written by SetPlayerKiller (BridgeGameStateToDirector
        // `stw killer, 0x7AAC` @0x823CD3BC), read back by MainDirector::ProcessInputQueue.
        EActiveRaceCarIndex mePlayerKillerCarIndex;      // @0x7AAC
        // @0x7AB0 (31408): THE PLAYER'S TEAM. RENAMED 2026-09-25 (crash parity FX-DIRECTOR2) from
        // miRankUpRivalInfo, whose role had been inferred from its destination ("the 4-byte head of
        // GameState::mRankUpInfo") -- the GameState side already names that word miPlayerTeam.
        // The PRODUCER settles it: BridgeGameStateToDirector 0x823CD428..0x823CD454 loads
        // gameStateOut + 0x2AFC8 + 4 * player (OnlineScoringOutputInterface @+0x2AF68 ::maePlayerTeam
        // @+0x60, indexed by the scoring snapshot's mePlayerRaceCarIndex) and `stw r11, 0x7AB0(r23)`.
        // MainDirector::ProcessInputQueue's prologue copies it into GameState +0x1CC
        // (`0x8223740C lwz r11, 0x7AB0(r30)` -> `0x82237428 stwx r11, r31, 0x339AC`), and
        // InputBuffer::Construct seeds it to 0 (`stw r30, 0x7AB0` @0x82239520).
        s32 miPlayerTeam;                                // @0x7AB0

        // @0x7AB4 (31412): the new rank BridgeGuiToDirector's command-303 arm publishes
        // alongside mbRankUpThisFrame (X360 `stw r11, 0x7AB4(r31)`), read straight back by
        // MainDirector::PostGuiUpdate.
        s32 miRankUpNewRank;                             // @0x7AB4
        // @0x7AB8 (31416): the requested camera type (command 591: 0 or 1, anything else fires
        // "Unhandled camera type"). A 32-bit word -- DirectorModule::PostGuiUpdate @0x82250DD0
        // reads it as `lwz r11, 0x7AB8(r30)` and forwards it when it is > -1, so the buffer's
        // cleared state (0) is a REQUEST and -1 would be "none". No DWARF name for this build;
        // named for the role its own assert text states.
        s32 miCameraType;                                // @0x7AB8

        // @0x7ABC (31420): the trailing 1-byte flag run. The order is the DecFIGS DWARF's;
        // the offsets are the X360 store/load sites, pinned in _AssertLayout().
        bool mbRankUpThisFrame;                          // @0x7ABC
        bool mbStartNewProfileIntro;                     // @0x7ABD
        bool mbStartGameIntroFlyby;                      // @0x7ABE
        bool mbStopGameIntroFlyby;                       // @0x7ABF
        bool mbPlayerTakenDown;                          // @0x7AC0 (SetPlayerKiller, `stb 1, 0x7AC0` @0x823CD3B8)
        bool mbHasGotHookEnumeration;                    // @0x7AC1
        bool mbEndOfCarSelect;                           // @0x7AC2
        bool mbGotCrashNavShownEvent;                    // @0x7AC3
        bool mbGotCrashNavHiddenEvent;                   // @0x7AC4
        bool mbGotColourCalibrationShownEvent;           // @0x7AC5
        bool mbGotColourCalibrationHiddenEvent;          // @0x7AC6
        bool mbWorldWantsDebugControllerFocus;           // @0x7AC7
        bool mbSimPaused;                                // @0x7AC8
        bool mbHasNewDirectorProfileData;                // @0x7AC9
        bool mbPlayerCrashbreakerFired;                  // @0x7ACA (DWARF order; not addressed here)
        bool mbCarSelectionChangedThisFrame;             // @0x7ACB
        bool mbCarSelectTickerClosedThisFrame;           // @0x7ACC
        bool mbGotShortcutMenuEvent;                     // @0x7ACD
        bool mbShortcutMenuState;                        // @0x7ACE
        bool mbLeftOnlinePostEvent;                      // @0x7ACF
        bool mbEnteredOnlinePostEvent;                   // @0x7AD0
        bool mbFinishedOnlineEventLoading;               // @0x7AD1
        bool mbStartedOnlineEventLoading;                // @0x7AD2
        bool mbStarting100PercentSequence;               // @0x7AD3
        bool mbFinished100PercentSequence;               // @0x7AD4
        // @0x7AD5 / @0x7AD6: the player's end-of-event pair. X360-only -- the DWARF member list
        // for this header ends at mbFinished100PercentSequence -- so the NAMES are ours, read
        // off the one producer. NAMED 2026-09-24 (crash parity FX-DIRECTOR; it was the opaque
        // `u8 maFlagTail[2]`). BrnGameModule::BridgeGameStateToDirector stores both every frame
        // out of the game-state module's ScoringOutputInterface (gameStateOut + 0x2A4B8):
        //   @0x7AD5 = mabPlayerEliminated[mePlayerRaceCarIndex]           (0x823CD4D8..0x823CD4DC)
        //   @0x7AD6 = mfModeTimeRemaining > 0.0f ? 0 : mbTimerActive      (0x823CD4E0..0x823CD510)
        // InputBuffer::Construct seeds both to 0 (0x82239514 / 0x82239518), and
        // MainDirector::ProcessInputQueue's prologue copies them into GameState +0x1D0 / +0x1D1
        // (0x82237430..0x82237440).
        u8 mbPlayerEliminated;                           // @0x7AD5, raw source byte
        bool mbModeTimeExpired;                          // @0x7AD6

        // Compile-time pin of every recovered offset (private members -> assert from a member fn).
        static void _AssertLayout();
    };
}
}


namespace BrnDirector { namespace DirectorIO {
    inline void InputBuffer::SetPlayerCrashInfo(const BrnDirector::Camera::PlayerCrashInfo* lpObject)
    {
        // ARTIST 0x823E3E68 and 0x823E4FC4 copy the full six-word record.
        std::memcpy(&mPlayerCrashInfo, lpObject, sizeof(mPlayerCrashInfo));
    }

    // @0x325C -- the player's boost fill fraction. BridgeWorldToDirector @0x823E3AB0 stores
    // it inline (`stfsx` at input+0x325C) under the same write lock as its neighbours; the
    // named entry point is ours, the field and the value are the console's.
    inline void InputBuffer::SetPlayerBoostPercentage(f32 lfPercentage)
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mfPlayerBoostPercentage = lfPercentage;
    }

    inline void InputBuffer::SetStartNewProfileIntro()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbStartNewProfileIntro = true;
    }

    inline void InputBuffer::SetStartGameIntroFlyby()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbStartGameIntroFlyby = true;
    }

    inline void InputBuffer::SetStopGameIntroFlyby()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbStopGameIntroFlyby = true;
    }

    // X360 case 303 sets the flag, reads the payload word, sets the flag AGAIN and then stores
    // the rank -- the duplicated store is the compiler's, not a second observable.
    inline void InputBuffer::SetRankUp(s32 liNewRank)
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbRankUpThisFrame = true;
        miRankUpNewRank   = liNewRank;
    }

    inline void InputBuffer::SetCameraType(s32 liCameraType)
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        miCameraType = liCameraType;
    }

    inline void InputBuffer::SetEndOfCarSelect()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbEndOfCarSelect = true;
    }

    inline void InputBuffer::SetDirectorProfileData(s32 liData)
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbHasNewDirectorProfileData = true;
        miDirectorProfileData       = liData;
    }

    inline void InputBuffer::SetCarSelectionChangedThisFrame()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbCarSelectionChangedThisFrame = true;
    }

    inline void InputBuffer::SetCarSelectTickerClosedThisFrame()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbCarSelectTickerClosedThisFrame = true;
    }

    inline void InputBuffer::SetLeftOnlinePostEvent()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbLeftOnlinePostEvent = true;
    }

    inline void InputBuffer::SetEnteredOnlinePostEvent()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbEnteredOnlinePostEvent = true;
    }

    inline void InputBuffer::SetFinishedOnlineEventLoading()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbFinishedOnlineEventLoading = true;
    }

    inline void InputBuffer::SetStartedOnlineEventLoading()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbStartedOnlineEventLoading = true;
    }

    inline void InputBuffer::SetStarting100PercentSequence()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbStarting100PercentSequence = true;
    }

    inline void InputBuffer::SetFinished100PercentSequence()
    {
        CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing");
        mbFinished100PercentSequence = true;
    }
}}

#ifndef CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE
#define CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE "..\\..\\..\\GameSource\\Director/DirectorModule/BrnDirectorModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnDirector { namespace DirectorIO {
    inline const InputBuffer::ContactSpyInterface* InputBuffer::GetContacts() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 848);
        return &mContacts;
    }

    inline const CgsContainers::BitArray<8u>* InputBuffer::GetUsedRaceCars() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 714);
        return &mUsedRaceCars;
    }

    inline const u32* InputBuffer::GetVehicleInfoArray() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 649);
        // @0x82206EF0 (`addi r3, this, 0x3238`): the eight per-car TEAM words SetVehicleTeam writes
        // (see the header) -- AllVehicleData::Update's fifth argument, lpaVehicleTeams.
        return maVehicleInfoArray;
    }

    // X360 0x822070E8: the 224-byte controller snapshot SetControllerInfo stores (this+0x3260).
    inline const ControllerInfo* InputBuffer::GetControllerInfo() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 742);   // ARTIST 0x82207178
        return &mControllerInfo;
    }

    // The X360 de-inlined accessor (sub_82207040) whose result UpdateArbitrator indexes as
    // `1264 * playerCarIndex + base` -- i.e. the published VehicleInfo array at @0x0990.
    inline const BrnDirector::Camera::VehicleInfo* InputBuffer::GetRaceCarInfo() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 723);   // ARTIST 0x822070D0
        return mRaceCarInfo;
    }

    // The console body is exactly: assert the read lock, then `return this + 0x3340`.
    inline const CgsModule::VariableEventQueue<13312, 16>* InputBuffer::GetGameActionQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 583);
        return &mGameActionQueue;
    }

    // The WRITE-side overload BrnGameModule::BridgeGameStateToDirector @0x823CD170 uses to
    // Append the GameStateModule's own queue in under the buffer's write lock. (The X360
    // emits one accessor and lets the caller write through it; splitting it into a const/
    // non-const pair is the same shape every other member of this class already uses.)
    inline CgsModule::VariableEventQueue<13312, 16>* InputBuffer::GetGameActionQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 574);   // ARTIST 0x823B2740 li r5,0x23e
        return &mGameActionQueue;
    }

    // @0x7AC0 / @0x7AAC -- the takedown pair (producer: BridgeGameStateToDirector @0x823CD170).
    // @0x7AB0 -- the player's team (see the header): copied verbatim into GameState +0x1CC by
    // ProcessInputQueue.
    inline const CgsSystem::TimerStatusInterface* InputBuffer::GetTimerStatusInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 601);
        return &mTimerInterface;
    }

    // X360 @0x823B27E8 -- the write-side overload (BrnGameModule::BridgeTimers takes the write
    // lock, calls this, and copies the game module's 48-byte snapshot over it).
    inline CgsSystem::TimerStatusInterface* InputBuffer::GetTimerStatusInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 592);
        return &mTimerInterface;
    }

    // X360 0x82206DA0 -- read-lock-asserted (:618, "Not locked for reading"), returns
    // `this + 0x6780`. Its only console caller is MainDirector::ProcessNewVehicleEvents.
    inline const BrnDirectorVehicleInputInterface* InputBuffer::GetVehicleInputInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 618);
        return &mVehicleDriverInputInterface;
    }

    inline BrnDirectorVehicleInputInterface* InputBuffer::GetVehicleInputInterface()
    {
        // X360 0x823B2890: the non-const (write-side) handle tests bit 3 (write-lock),
        // unlike the const read-lock overload above.
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 609);
        return &mVehicleDriverInputInterface;
    }

    inline const BrnGui::GuiPFXHookEnumeration* InputBuffer::GetHookEnumeration() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 887);
        CGS_ASSERT_AT(mbHasGotHookEnumeration, "mbHasGotHookEnumeration", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 888);
        return &mHookEnumeration;
    }

    inline EActiveRaceCarIndex InputBuffer::GetPlayerCarIndex() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 629);
        return mePlayerCarIndex;
    }

    inline bool InputBuffer::GetShortcutMenuState() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 830);
        return mbShortcutMenuState;
    }

    inline bool InputBuffer::HasGotHookEnumeration() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 878);
        return mbHasGotHookEnumeration;
    }

    inline bool InputBuffer::HasGotShortcutMenuEvent() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 814);
        return mbGotShortcutMenuEvent;
    }

    inline bool InputBuffer::HasGotCrashNavShownEvent() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 760);
        return mbGotCrashNavShownEvent;
    }

    inline bool InputBuffer::HasGotCrashNavHiddenEvent() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 778);
        return mbGotCrashNavHiddenEvent;
    }

    inline bool InputBuffer::HasGotColourCalibrationShownEvent() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 796);
        return mbGotColourCalibrationShownEvent;
    }

    inline bool InputBuffer::HasGotColourCalibrationHiddenEvent() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 839);
        return mbGotColourCalibrationHiddenEvent;
    }

    inline void InputBuffer::AppendContacts(const ContactSpyInterface* lpContacts)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 858);
        mContacts = *lpContacts;
    }

    inline void InputBuffer::SetControllerInfo(const void* lpControllerInfo)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 733);
        std::memcpy(&mControllerInfo, lpControllerInfo, sizeof(mControllerInfo)); // 224 bytes
    }

    inline void InputBuffer::SetHookEnumeration(const BrnGui::GuiPFXHookEnumeration* lpHookEnumeration)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 868);
        std::memcpy(&mHookEnumeration, lpHookEnumeration, sizeof(mHookEnumeration));
        mbHasGotHookEnumeration = true;
    }

    inline void InputBuffer::SetRaceCarInfo(u32 luIndex, const BrnDirector::Camera::VehicleInfo& lrInfo)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 674);
        mUsedRaceCars.SetBit(luIndex);
        mRaceCarInfo[luIndex] = lrInfo;
    }

    inline void InputBuffer::SetCrashingCentreOfMass(u32 luIndex, const Matrix44Affine& lrCentreOfMass)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 686);
        // X360 copies the 4-row affine (4 * 16-byte VMX stores) into the indexed VehicleInfo's
        // mCrashingCentreOfMass (element+0x460) then sets mbHasCrashingCenterOfMass (element+0x4E5).
        mRaceCarInfo[luIndex].mCrashingCentreOfMass     = lrCentreOfMass;
        mRaceCarInfo[luIndex].mbHasCrashingCenterOfMass = true;
    }

    inline void InputBuffer::SetVehicleTeam(EActiveRaceCarIndex leIndex, s32 liTeam)
    {
        CGS_ASSERT_AT(leIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 638);
        CGS_ASSERT_AT(leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,    "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 639);
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 641);
        // X360 @0x823B2938: `stw team, 0x3238 + 4 * index` -- the index'th per-car team word
        // (BridgeGameStateToDirector's last leg passes OnlineScoringOutputInterface::maePlayerTeam[i]).
        maVehicleInfoArray[leIndex] = static_cast<u32>(liTeam);
    }

    // ADDITIVE setters for the two published fields MainDirector::GetLivePlayerCarIndex reads
    // (see the header). Same write-lock assert as every other mutator in this TU.
    inline void InputBuffer::SetPlayerCarIndex(EActiveRaceCarIndex leIndex)
    {
        // ARTIST 0x823B2A38: the two range asserts (header lines 660 / 661, plain strings), then the
        // streamed write-lock assert on line 663.
        CGS_ASSERT_AT(leIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID, "lePlayerCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 660);
        CGS_ASSERT_AT(leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,    "lePlayerCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 661);
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 663);
        mePlayerCarIndex = leIndex;
    }

    inline void InputBuffer::SetShortcutMenuEvent(bool lbState)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 822);
        mbShortcutMenuState    = lbState;
        mbGotShortcutMenuEvent = true;
    }

    inline void InputBuffer::SetGotCrashNavShownEvent()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 751);
        mbGotCrashNavShownEvent = true;
    }

    inline void InputBuffer::SetGotCrashNavHiddenEvent()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 769);
        mbGotCrashNavHiddenEvent = true;
    }

    inline void InputBuffer::SetGotColourCalibrationShownEvent()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 787);
        mbGotColourCalibrationShownEvent = true;
    }

    inline void InputBuffer::SetGotColourCalibrationHiddenEvent()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNDIRECTORMODULEIO_H_FILE, 805);
        mbGotColourCalibrationHiddenEvent = true;
    }
}}
