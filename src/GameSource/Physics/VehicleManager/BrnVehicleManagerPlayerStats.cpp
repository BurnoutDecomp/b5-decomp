// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. VehicleManager::SetNetworkRaceCarHidden 0x825C3040): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"  // RaceCarPhysics::SetPlayerVehicleInShowtime (declare-only callee)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                            // CGS_ASSERT
#include "GameShared/GameClasses/Containers/CgsBitArray.h"                    // CgsContainers::BitArray<N>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                     // gpDebugPrint / gxMessageFilterFlags (HIDE_ONLINE lines)
#include "GameSource/GameState/BrnGameActions.h"                               // Prepare/StartPlaying/DriveThruJunkYard action payloads
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h" // UpdateNetworkCatchup's driver queue
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\VehicleManager/BrnVehicleManager.h"
#include <cstddef>  // offsetof (layout asserts)
#define CGS_ARTIST_BRNVEHICLEMANAGERPLAYERSTATS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManager.cpp"
// BrnPhysics::Vehicle::VehicleManager -- the player-stats / showtime / network / id-lookup surface.
// This second TU bodies nine X360 functions that are independent of the takedown classifier chain in
// BrnVehicleManager.cpp:
//   ApplyPlayerStats                              (@0x8259BF00)
//   GetTrafficPhysicsEntityIDFromGlobalEntityID_Safe (@0x825B4DE0)
//   GetVehiclePhysi                               (@0x825B4F50, racecar branch bodied; see FLAG)
//   HasRaceCarHadRecentImpact                     (@0x825B4EB8)
//   SetNetworkRaceCarHidden                       (@0x825C3040)
//   SetPlayerActiveRaceCarIndex                   (@0x8259C028)
//   SetShowtimeBehaviour                          (@0x8259C098)
//   SetPlayerCarToShowtimeMode                    (@0x8259C108)
//   VehicleManager (constructor)                  (@0x827E4D58)  -- DEFERRED, see FLAG at the bottom.
//
// All member access is BY NAME against the §7 layout in BrnVehicleManager.h (offsets there are
// asm-proven). Every literal/constant below is taken from the X360 asm (a stored immediate / cmp
// operand) -- no fabricated constants.
static const char KAC_ARTIST_BRNVEHICLEMANAGERPLAYERSTATS_FILE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManager.cpp";
static const char KAC_ARTIST_ASSERT_HEADER[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\BrnVehicleManager.h";
#define CGS_ARTIST_BRNVEHICLEMANAGER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\BrnVehicleManager.h"
namespace BrnPhysics
{
namespace Vehicle
{

    // EntityId packing: the entity index occupies bits 10..23, the owner/type occupies bits 24..31.
    // Matches the owner-byte tests (HIBYTE == 1 racecar, == 2 traffic) used by GetVehiclePhysi.
    static const u32 KU_ENTITY_INDEX_SHIFT             = 10;
    static const u32 KU_ENTITY_INDEX_MASK               = 0x3FFFu;     // 14 bits
    static const u32 KU_ENTITY_OWNER_RACECAR            = 1;           // HIBYTE == 1
    static const u32 KU_ENTITY_OWNER_TRAFFIC_VEHICLE    = 2;           // HIBYTE == 2

    // -------------------------------------------------------------------------------------------
    // ApplyPlayerStats  @0x8259BF00 (DWARF BrnVehicleManager.h:538, `ApplyPlayerStats(const SendCarStatsAction*)`;
    // its asserts name BrnVehicleManager.h :1632 / :1634): copy the player-car stats action into the manager's
    // stats block and the player car's record. ARTIST reads mePlayerActiveRaceCarIndex for the range assert and
    // again for the record index (0x8259BF48 / 0x8259BF84), reads the action's meCarType twice (0x8259BFDC /
    // 0x8259BFE4), and scales the strength by the .rdata word 0.1f (0x82004014).
    // -------------------------------------------------------------------------------------------
    void VehicleManager::ApplyPlayerStats(const BrnGameState::GameStateModuleIO::SendCarStatsAction* lpSendCarStatsAction)
    {
        CGS_ASSERT_AT(lpSendCarStatsAction != 0, "lpSendCarStatsAction", CGS_ARTIST_FILE, 1632);
        CGS_ASSERT_AT(( mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT ) && ( mePlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ),
                   "( mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT ) && ( mePlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID )", CGS_ARTIST_FILE, 1634);

        miCarSpeed = lpSendCarStatsAction->miCarSpeed;
        miCarStrength = lpSendCarStatsAction->miCarStrength;
        miCarControl = lpSendCarStatsAction->miCarControl;
        miCarBoost = lpSendCarStatsAction->miCarBoost;
        meCarType = lpSendCarStatsAction->meCarType;
        maRaceCarVehicles[mePlayerActiveRaceCarIndex].meCarType = lpSendCarStatsAction->meCarType;
        mfPlayerStatStrength = static_cast<f32>(lpSendCarStatsAction->miCarStrength) * 0.1f;
        mfPlayerStatDamageLimit = lpSendCarStatsAction->mfDamageLimit;
    }

    // -------------------------------------------------------------------------------------------
    // GetTrafficPhysicsEntityIDFromGlobalEntityID_Safe  @0x825B4DE0
    //
    // Resolve a GLOBAL entity id to a PHYSICS traffic entity id via the global->physical index map.
    // Returns true and writes the packed physics id when the map slot is occupied; false when the
    // slot holds the 0x7F "no vehicle" sentinel.
    // -------------------------------------------------------------------------------------------
    bool VehicleManager::GetTrafficPhysicsEntityIDFromGlobalEntityID_Safe(CgsSceneManager::EntityId lGlobalEntityId,
                                                                          CgsSceneManager::EntityId* lpOutPhysicsEntityId)
    {
        // DWARF BrnVehicleManager.h:554: a forward to the traffic manager's header-inline lookup (DWARF
        // BrnPhysicalTrafficManager.h:303; its asserts name that header at :943 / :944). ARTIST inlines the
        // body here (0x825B4DE0..0x825B4EB4); the call below is the DWARF member.
        return mPhysicalTrafficManager.GetPhysicsEntityIDFromGlobalEntityID_Safe(lGlobalEntityId, lpOutPhysicsEntityId);
    }

    // -------------------------------------------------------------------------------------------
    // GetVehiclePhysi  @0x825B4F50
    //
    // Resolve a packed physics-vehicle id to its physics body. The owner byte selects the source:
    //   RACECAR (1)        -> &maRaceCarVehicles[index]  (the RaceCarPhysics : VehiclePhysics record)
    //   TRAFFIC_VEHICLE(2) -> PhysicalTrafficManager::GetVehiclePhysics on the contained subobject.
    // The X360 returns a raw pointer.
    //
    // THE TWO BRANCH TYPES DO SHARE A BASE. `struct
    // VehiclePhysics : public SimpleVehiclePhysics` (VehiclePhysics.h), so RaceCarPhysics IS-A
    // SimpleVehiclePhysics and both branches return one. The DWARF types the console accessor
    // `SimpleVehiclePhysics* GetVehiclePhysics(EntityId)` (BrnVehicleManager.h:1299), and
    // DoCarCarContactGeneration relies on exactly that shared prefix -- it reads mbFrozen (+0x70)
    // and mLinearVelocity (+0x50) off either branch with no per-branch test.
    // The void* return is KEPT for now only because narrowing it changes this definition and its
    // declaration together. FIX-WHEN someone owns both files in one pass: narrow the return to
    // SimpleVehiclePhysics* and drop the two static_casts at the call site in
    // DoCarCarContactGeneration (BrnVehicleManagerContactGeneration.cpp).
    //
    // THE TRAFFIC BRANCH IS REAL AS OF 2026-08-03. The old note here read: "the contained
    // PhysicalTrafficManager subobject @ +44768 is modelled as opaque padding in this layout (it
    // cannot be embedded by its real type because the takedown TU already names
    // maRaceCarEntityIdRemap as a direct sibling at +148128, which falls inside the subobject's byte
    // range -- the two models are mutually exclusive)". The diagnosis was exactly right and the
    // resolution is the opposite of what it assumed: the sibling was the MISTAKE. +148128 IS a
    // member of the subobject (its maTrafficEntityIDs, 44768 + 103360), so the two models were never
    // in tension -- one of them was simply wrong. The manager is embedded by name now and this
    // branch delegates, as the X360 does.
    // -------------------------------------------------------------------------------------------
    void* VehicleManager::GetVehiclePhysi(CgsSceneManager::EntityId lPhysicsVehicleId)
    {
        const u32 luOwner = (static_cast<u32>(lPhysicsVehicleId) >> 24) & 0xFFu;   // asm srwi r30, r31, 24
        if (luOwner != KU_ENTITY_OWNER_RACECAR)
        {
            CGS_ASSERT_AT(luOwner == KU_ENTITY_OWNER_TRAFFIC_VEHICLE,
                       "lPhysicsVehicleId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR || lPhysicsVehicleId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNVEHICLEMANAGER_H_FILE, 1888);
        }

        // NON-RACECAR branch. Re-pulled from the asm this wave (@0x825B4F50, 32 instructions):
        //   0x825B4FB8  addis r3, r29, 1
        //   0x825B4FC0  addi  r3, r3, -0x5120        ; this + 44768 == &mPhysicalTrafficManager
        //   0x825B4FBC  mr    r4, r31                ; the packed id, verbatim (NOT the index)
        //   0x825B4FC4  bl    PhysicalTrafficManager::GetVehiclePhysics
        // Note the branch order: the assert above does not return, so an id whose owner is neither
        // 1 nor 2 falls through to HERE, not to the racecar branch. Reproduced exactly.
        if (luOwner != KU_ENTITY_OWNER_RACECAR)
        {
            return mPhysicalTrafficManager.GetVehiclePhysics(lPhysicsVehicleId);
        }

        // RACECAR branch (asm: extrwi index ; mulli 0x1460 ; add this ; addi 0x740
        //                     == 5216*index + this + 1856 == &maRaceCarVehicles[index]).
        const u32 luIndex = (static_cast<u32>(lPhysicsVehicleId) >> KU_ENTITY_INDEX_SHIFT) & KU_ENTITY_INDEX_MASK;
        return &maRaceCarVehicles[luIndex];
    }

    // -------------------------------------------------------------------------------------------
    // HasRaceCarHadRecentImpact  @0x825B4EB8
    //
    // Recency throttle: true while this car's post-impact cooldown is still running, i.e. while
    // mafNoImpactTimeSeconds[idx] > 0.0f (asm: load *(4*(idx+42921)+this) as a float, fcmpu > 0.0;
    // 4*(idx+42921) == 4*idx + 171684).
    // SIMPLIFIED 2026-08-03. This body used to read the slot as an s32 and memcpy it to a float,
    // because the member was modelled as `s32 maRaceCarLastAttacker[8]`. That workaround was the
    // symptom, not the fix: DWARF :925 names the array `mafNoImpactTimeSeconds` and types it
    // float32_t[8], and HandleRaceCarRaceCarContact seeds it with `lfsx`/`stfsx` from the f32
    // tuning constant mfMinSecondsBetweenImpacts. The slot was always a float; only the model was
    // wrong. Same bytes, one fewer reinterpretation.
    // -------------------------------------------------------------------------------------------
    bool VehicleManager::HasRaceCarHadRecentImpact(s32 liActiveRaceCarIndex)
    {
        CGS_ASSERT_AT(liActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_ARTIST_ASSERT_HEADER, 1840 /* ARTIST 0x825B4EE4 */);

        CGS_ASSERT_AT(liActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_ARTIST_ASSERT_HEADER, 1841 /* ARTIST 0x825B4F08 */);


        return mafNoImpactTimeSeconds[liActiveRaceCarIndex] > 0.0f;
    }

    // -------------------------------------------------------------------------------------------
    // SetNetworkRaceCarHidden  @0x825C3040
    //
    // Mark a NETWORK race car hidden for at least liFrames frames: set its bit in the
    // mHiddenRaceCars bitset and store the frame count into mauNetworkCarHiddenFramesRemaining[index].
    // (asm: stdx the per-index bit into the 64-bit word @ this+44704; stwx liFrames @ 4*idx+44736.)
    // -------------------------------------------------------------------------------------------
    void VehicleManager::SetNetworkRaceCarHidden(EActiveRaceCarIndex leActiveRaceCarIndex, s32 liMinNumHiddenFrames)
    {
        // (asm: assert maeRaceCarTypes[idx] == 2 -- the "this slot is a NETWORK race car" check;
        // the same per-car word the takedown TU names maeRaceCarTypes, value 2 == network/fatal.)
        CGS_ASSERT_AT(maeRaceCarTypes[leActiveRaceCarIndex] == 2,
                   "maeRaceCarTypes[leActiveRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK", CGS_ARTIST_BRNVEHICLEMANAGER_H_FILE, 2063);

        // DWARF BrnVehicleManager.h:2064 names the local `liRaceCar`; :2066 `using namespace CgsDev::Message`
        // opens the HIDE_ONLINE log gated on gxMessageFilterFlags & 1 (ARTIST 0x825C3090..0x825C3128: the
        // debug stream's `HIDE_ONLINE: ` prefix, the text, the car index and frame count as ints).
        const s32 liRaceCar = static_cast<s32>(leActiveRaceCarIndex);
        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "HIDE_ONLINE: " << "Making network race car "
                << liRaceCar << " hidden for at least "
                << liMinNumHiddenFrames << " frames\n";
        }

        mHiddenRaceCars.SetBit(static_cast<u32>(leActiveRaceCarIndex));   // asm: 64-bit word @ +44704, set bit idx
        mauNetworkCarHiddenFramesRemaining[leActiveRaceCarIndex] = liMinNumHiddenFrames;   // asm: stwx @ 4*idx + 44736
    }

    // -------------------------------------------------------------------------------------------
    // SetPlayerActiveRaceCarIndex  @0x8259C028
    //
    // Store the local player's active-race-car slot (gated 0..7).
    // -------------------------------------------------------------------------------------------
    void VehicleManager::SetPlayerActiveRaceCarIndex(EActiveRaceCarIndex lePlayerActiveRaceCarIndex)
    {
        const s32 liIndex = static_cast<s32>(lePlayerActiveRaceCarIndex);
        CGS_ASSERT_AT(liIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT && liIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID,
            "( lePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT ) && ( lePlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID )",
                CGS_ARTIST_FILE, 1667 /* ARTIST 0x8259C05C */);


        mePlayerActiveRaceCarIndex = lePlayerActiveRaceCarIndex;   // asm: stwx @ +172204
    }

    // -------------------------------------------------------------------------------------------
    // SetShowtimeBehaviour  @0x8259C098
    //
    // Store the current showtime behaviour mode (gated 0..2 against E_SHOWTIME_MODE_COUNT == 3).
    // -------------------------------------------------------------------------------------------
    // The original body is a header inline (its assert names BrnVehicleManager.h:1691); the enum
    // range test is signed (cmpwi 0 / cmpwi 3 at 0x8259C0B4..0x8259C0BC).
    void VehicleManager::SetShowtimeBehaviour(BrnGameState::EShowtimeBehaviour leShowtimeBehaviour)
    {
        CGS_ASSERT_AT(leShowtimeBehaviour >= 0 && leShowtimeBehaviour < BrnGameState::E_SHOWTIME_MODE_COUNT,
                   "leShowtimeBehaviour >= 0 && leShowtimeBehaviour < BrnGameState::E_SHOWTIME_MODE_COUNT",
                       CGS_ARTIST_FILE, 1691);


        meShowtimeBehaviour = leShowtimeBehaviour;   // asm: stwx @ +172456
    }

    // -------------------------------------------------------------------------------------------
    // SetPlayerCarToShowtimeMode  @0x8259C108
    //
    // Drive the player car into (or out of) showtime: forward the cached showtime strength
    // (+172320) and damage limit (+172324) to RaceCarPhysics::SetPlayerVehicleInShowtime on the player
    // car's record, then latch the global player-in-showtime byte.
    //
    // ASM ARG MAPPING: the call is __thiscall RaceCarPhysics::SetPlayerVehicleInShowtime(
    //   this = 5216*playerIdx + this + 1856 == &maRaceCarVehicles[playerIdx],
    //   r4   = lbInShowtime (the char arg a2),
    //   f1   = *(this+172320) == mfPlayerStatStrength,
    //   f2   = *(this+172324) == mfPlayerStatDamageLimit ).
    // The Hex-Rays `a5` parameter is a SIMD-spill artefact and is not a real argument.
    // -------------------------------------------------------------------------------------------
    void VehicleManager::SetPlayerCarToShowtimeMode(bool lbInShowtime)
    {
        // DWARF declares it at BrnVehicleManager.h:473 and ARTIST's asserts sit on h:1708/1709 (the
        // header's inline definitions): the member is read afresh for each test and for the index.
        CGS_ASSERT_AT(mePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                      "mePlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1708);
        CGS_ASSERT_AT(mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                      "mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1709);

        maRaceCarVehicles[mePlayerActiveRaceCarIndex].SetPlayerVehicleInShowtime(lbInShowtime,
                                                                                mfPlayerStatStrength,
                                                                                mfPlayerStatDamageLimit);

        VehiclePhysics::msbInShowtime = lbInShowtime;   // asm: stb r29, byte_82FB7DF2
    }

    // -------------------------------------------------------------------------------------------
    // _AssertLayoutPlayerStats -- pin the wave-10 member offsets (never called).
    // -------------------------------------------------------------------------------------------
    void VehicleManager::_AssertLayoutPlayerStats()
    {
        // `offsetof(RaceCarVehicleRecord, meCarType) == 5084`
        // stood here. The record is gone -- `maRaceCarVehicles` is the real RaceCarPhysics -- and a
        // host class does not reproduce a console in-record seat, so the assert cannot be kept and
        // must not be re-based to whatever the host produces. The 0x13DC seat is asserted as console
        // arithmetic in the mounted VehiclePhysics_layout_check.cpp (KU_B_CARTYPE), which also names
        // the member in an existence check. What is still checkable HERE is that ApplyPlayerStats is
        // writing a member of the real class at all:
        CGS_STATIC_ASSERT((sizeof(((RaceCarPhysics*)0)->meCarType) == 4),
                      "VehiclePhysics::meCarType is the 4-byte `stw` seat ApplyPlayerStats writes "
                      "(asm 0x8259BFE8), not the f32 the retired record modelled");
        // RE-SEATED 2026-08-03: the map is the embedded traffic manager's own member, not a
        // sibling of this class. The old assert claimed `offsetof(VehicleManager,
        // mau8GlobalToPhysicalEntityIndexMap) == 149456`; the X360 address is indeed 149456 ==
        // 44768 + 104688, but that in-manager 104688 does NOT reproduce on the host -- ResourceHandle
        // (16 vs 8, x20) and four 4->8 pointers and EventQueue<s8,50> (72 vs 64) all sit ahead of it
        // inside the manager. What still reproduces exactly is the manager's OWN seat, so that is
        // what is pinned; the map is reached BY NAME through it and needs no offset at all.
        CGS_STATIC_ASSERT((sizeof(((PhysicalTrafficManager*)0)->mu8GlobalToPhysicalEntityIndexMap) == 600),
                      "and it is 600 bytes -- the sizeof the console's own assert text names "
                      "(asm cmplwi 0x258)");
    }

    // -------------------------------------------------------------------------------------------
    // VehicleManager::VehicleManager (constructor)  @0x827E4D58  -- DEFERRED.
    //
    // FLAG: NOT bodied here. The constructor sets the per-car-record + manager vtable pointers
    // (off_820974E4 / off_820D0C68 / off_820D1034 / off_820CEE90 / off_820CF988 / off_820CF1D4) and
    // runs `vector constructor iterator` over the embedded collision-generator sub-arrays inside each
    // RaceCarDriverRecord / RaceCarVehicleRecord, then chains PhysicalTrafficManager's constructor on
    // the contained subobject @ +44768. The current VehicleManager layout models those records and the
    // contained manager as OPAQUE PADDING (no vtables, no real sub-objects), so a faithful constructor
    // body cannot be written against it without fabricating vtable symbols and placement-construction
    // over padding. It belongs to the full RaceCarPhysics / PhysicalTrafficManager layout pass that
    // replaces the padding stand-ins with the real polymorphic types. Bodying it now would violate the
    // "no fabricated types/symbols" rule, so it is intentionally left to that pass. (Boot-trace
    // executed only this constructor of the nine; the observable scalar flag stores it makes -- the
    // eight per-record +132 == 1 bytes, +172036 == 1, and the four +172364..+172376 zero-inits -- are
    // documented here and will be reproduced when the records become real typed members.)
    // -------------------------------------------------------------------------------------------

    // ===============================================================================================
    // ⭐ ADDED 2026-08-27 (showtime S3 wave) -- the five game-action leaves.
    //
    // These are the five VehicleManager methods PhysicsModule::HandleGameActions @0x825A72F0 calls
    // and that had no declaration anywhere in the tree. Together they are 32 X360 instructions. They
    // are grouped here rather than in a TU of their own because every one of them touches only the
    // player-index / mode / impact-time block this TU already owns.
    // ===============================================================================================

    // -------------------------------------------------------------------------------------------
    // SwitchPlayerAIDonuttingAttribs  @0x8262AEC8  (7 insns)
    //
    //   0x8262AEC8  lis  r11, 2 ; ori r11, r11, 0xA0AC   ; 0x2A0AC == +172204
    //   0x8262AED0  lwzx r11, r3, r11                    ; mePlayerActiveRaceCarIndex
    //   0x8262AED4  mulli r11, r11, 0x1460               ; sizeof(RaceCarPhysics) == 5216
    //   0x8262AED8  add  r11, r11, r3
    //   0x8262AEDC  addi r3,  r11, 0x740                 ; maRaceCarVehicles == this + 1856
    //   0x8262AEE0  b    VehiclePhysics::SwitchAIDonuttingAttribs
    //
    // The (0x1460, 0x740) pair is the SAME stride/base SetPlayerCarToShowtimeMode resolves above, so
    // the whole address computation collapses to one named subscript. RaceCarPhysics derives from
    // VehiclePhysics, so the tail call is an ordinary inherited call.
    //
    // ⚠️ NO BOUNDS CHECK AND NO ASSERT -- unlike SetPlayerCarToShowtimeMode, whose asserts ARE in
    // the console body, this function has neither. It is seven instructions and there is nowhere
    // for one to hide. Do not add one: an index of -1 here is a real producer failure and must stay
    // visible as one. [[invented-arms-and-the-c4715-ratchet]]
    // -------------------------------------------------------------------------------------------
    void VehicleManager::SwitchPlayerAIDonuttingAttribs(bool lbDonutting)
    {
        maRaceCarVehicles[static_cast<s32>(mePlayerActiveRaceCarIndex)]
            .SwitchAIDonuttingAttribs(lbDonutting);
    }

    // -------------------------------------------------------------------------------------------
    // OnGameModePrepare  @0x825B5708  (4 insns)
    //   `lis r11,2 ; ori r11,r11,0xA15C ; stwx r4,r3,r11 ; blr`   -- 0x2A15C == +172380.
    //
    // ⭐⭐ +172380 IS meCurrentGameModeType, THE SHOWTIME GATE. ProcessDeformationStates tests it
    // against 2 (E_MODE_OFFLINE_SHOWTIME) / 16 (E_MODE_ONLINE_SHOWTIME). Before this wave the member
    // was seeded to -1 by Construct and NEVER WRITTEN AGAIN by anything in the tree, so every
    // showtime-gated arm downstream of it was unreachable by construction rather than by state.
    // -------------------------------------------------------------------------------------------
    void VehicleManager::OnGameModePrepare(s32 leGameModeType)
    {
        meCurrentGameModeType = leGameModeType;   // asm: stwx @ +172380
    }

    // -------------------------------------------------------------------------------------------
    // OnGameModeStop  @0x825B5718  (5 insns)
    //   `li r10,-1 ; stwx r10,r3,0x2A15C ; blr`  -- meCurrentGameModeType = -1 (E_MODE_NONE).
    //
    // ⚠️ The call site (HandleGameActions cases 37/39) does `lwz r4, 0(r29)` immediately before the
    // branch. That is a DEAD STORE into the argument register -- this body never reads r4, and the
    // console prototype takes no second parameter. Do not add one to "match the call site".
    // -------------------------------------------------------------------------------------------
    void VehicleManager::OnGameModeStop()
    {
        meCurrentGameModeType = -1;   // asm: li r10,-1 ; stwx @ +172380
    }

    // -------------------------------------------------------------------------------------------
    // StartImpactTime  @0x825B5730  (8 insns)
    //   `stbx 1  -> +0x2A110 (172304 mbImpactTime)`
    //   `stbx r5 -> +0x2A11A (172314 mbAftertouchIsForceAdditive)`
    //
    // ⚠️⚠️ THE FLOAT PARAMETER IS REAL AND THE BODY IGNORES IT. Call site @0x825A76A0:
    //     addi r3, r31, 0x4AA0      ; the manager
    //     lbz  r5, 4(r29)           ; the bool -- IN r5, NOT r4
    //     lfs  f1, 0(r29)           ; the float
    // The bool landing in r5 is the whole proof: on this ABI a float argument consumes its
    // positional GPR slot, so a `(this, bool)` signature would have put it in r4. Hex-Rays renders
    // the call as `StartImpactTime(a1 + 19104, *_R29)` -- one argument, and typed as the float's
    // memory. [[reconstruction-gotchas]] Hex-Rays drops arguments.
    // The console accepts the duration and drops it; that is reproduced, not repaired.
    // -------------------------------------------------------------------------------------------
    void VehicleManager::StartImpactTime(f32 lfImpactTimeDuration, bool lbForceAdditiveAftertouch)
    {
        (void)lfImpactTimeDuration;   // f1 is passed and never read by the console body

        mbImpactTime                 = true;                          // asm: stbx 1  @ +172304
        mbAftertouchIsForceAdditive  = lbForceAdditiveAftertouch;      // asm: stbx r5 @ +172314
    }

    // -------------------------------------------------------------------------------------------
    // EndImpactTime  @0x825B5750  (8 insns) -- both bytes back to zero.
    // -------------------------------------------------------------------------------------------
    void VehicleManager::EndImpactTime()
    {
        mbImpactTime                = false;   // asm: stbx 0 @ +172304
        mbAftertouchIsForceAdditive = false;   // asm: stbx 0 @ +172314
    }

    // ===============================================================================================
    // ADDED 2026-09-23 (crash-parity FX-VMNET, G40-D2 / G43-D2) -- the three post-scene game-action
    // leaves. PhysicsModule::HandleGameActionsPostScene @0x825A70C0 calls each with the action
    // payload in r4 (`mr r4, r31`); before this wave its arms 23/34/99 only logged a deferral and
    // the two HIDE_ONLINE latches below were never written after VehicleManager::Construct.
    //
    // WHAT THE LATCHES FEED (so the next reader need not rediscover it):
    //   mbInOnlineGameModeStartLine (+0x2A11E) -- read ONLY by ProcessCreateEvents @0x826175B0: a
    //       NETWORK race car created while it is set is NOT hidden on creation (image scan of every
    //       `ori rX,rY,0xA11E`: 0x825B5828 set here, 0x825B58D0 cleared here, 0x826175B0 the read,
    //       0x8263C63C the Construct seed -- nothing else).
    //   mbPlayerCarInJunkYard (+0x2A11F) -- read ONLY by EndVehicleContactGeneration @0x8261B3E4:
    //       holds a hidden NETWORK car hidden while the player is in a junkyard.
    // Both readers act on E_RACE_CAR_TYPE_NETWORK cars only, so single player observes nothing
    // but the HIDE_ONLINE log lines (gxMessageFilterFlags bit 0, which the PC build keeps set).
    // ===============================================================================================

    // -------------------------------------------------------------------------------------------
    // OnPrepareGameMode  @0x825B5770  (50 insns; an ARTIST export HOLE -- read with ppcdis)
    //
    //   0x825B5788  cmplwi r30, 0 -> assert "lpPrepareModeAction != NULL"        (li r5,0x2719 = :10009)
    //   0x825B57B0  addic. r11, r30, 0x30 -> assert
    //               "lpPrepareModeAction->GetGameModeParams() != NULL"            (li r5,0x271A = :10010)
    //   0x825B57D4  lwz r11, 0x178(r30)  -- GetGameModeParams()->GetGameModeType() (0x30 + 0x148)
    //   0x825B57D8  cmpwi 0xF / cmpwi 0x10 -> return   (E_MODE_ONLINE_FREE_BURN_LOBBY / _SHOWTIME)
    //   0x825B57E8  gxMessageFilterFlags (0x82F31908) & 1 gates the two-part log ONLY:
    //               0x82091358 "HIDE_ONLINE: " + 0x82091300 "Just prepared an online game mode
    //               (start forcing race cars to be visible when created)\n"
    //   0x825B5820  lis 2 ; li r10,1 ; ori 0xA11E ; stbx -> mbInOnlineGameModeStartLine = true
    // The test is only "not the lobby and not online Showtime" -- the console sets the latch for
    // every other mode, offline ones included. Reproduced as written.
    // -------------------------------------------------------------------------------------------
    void VehicleManager::OnPrepareGameMode(
            const BrnGameState::GameStateModuleIO::PrepareForModeAction* lpPrepareModeAction)
    {
        CGS_ASSERT_AT(lpPrepareModeAction != NULL,
            "lpPrepareModeAction != NULL", KAC_ARTIST_BRNVEHICLEMANAGERPLAYERSTATS_FILE, 10009 /* ARTIST 0x825B579C */);

        CGS_ASSERT_AT(lpPrepareModeAction->GetGameModeParams() != NULL,
            "lpPrepareModeAction->GetGameModeParams() != NULL", KAC_ARTIST_BRNVEHICLEMANAGERPLAYERSTATS_FILE,
                10010 /* ARTIST 0x825B57C0 */);


        const BrnGameState::GameStateModuleIO::EGameModeType leGameModeType =
            lpPrepareModeAction->GetGameModeParams()->GetGameModeType();                   // lwz 0x178
        if (leGameModeType != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY &&
            leGameModeType != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "HIDE_ONLINE: "
                    << "Just prepared an online game mode (start forcing race cars to be visible when created)\n";
            }
            mbInOnlineGameModeStartLine = true;                                            // stbx 1 @ +0x2A11E
        }
    }

    // -------------------------------------------------------------------------------------------
    // OnStartGameMode  @0x825B5838  (46 insns)
    //
    //   0x825B5854  cmplwi r31, 0 -> assert "lpStartModeAction != NULL"          (li r5,0x2736 = :10038)
    //   0x825B587C  lwz r11, 0(r31)      -- StartPlayingModeAction::meGameMode
    //   0x825B5880  cmpwi 0xF / cmpwi 0x10 -> return
    //   0x825B5890  gxMessageFilterFlags & 1 gates the log ONLY: 0x82091358 "HIDE_ONLINE: " +
    //               0x820913B8 "Just started an online game mode (stop forcing race cars to be
    //               visible when created)\n"
    //   0x825B58C8  lis 2 ; li r10,0 ; ori 0xA11E ; stbx -> mbInOnlineGameModeStartLine = false
    // -------------------------------------------------------------------------------------------
    void VehicleManager::OnStartGameMode(
            const BrnGameState::GameStateModuleIO::StartPlayingModeAction* lpStartModeAction)
    {
        CGS_ASSERT_AT(lpStartModeAction != NULL,
            "lpStartModeAction != NULL", KAC_ARTIST_BRNVEHICLEMANAGERPLAYERSTATS_FILE, 10038 /* ARTIST 0x825B5864 */);                // :10038


        const BrnGameState::GameStateModuleIO::EGameModeType leGameModeType =
            lpStartModeAction->meGameMode;                                                 // lwz 0(r31)
        if (leGameModeType != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY &&
            leGameModeType != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "HIDE_ONLINE: "
                    << "Just started an online game mode (stop forcing race cars to be visible when created)\n";
            }
            mbInOnlineGameModeStartLine = false;                                           // stbx 0 @ +0x2A11E
        }
    }

    // -------------------------------------------------------------------------------------------
    // OnJunkYardDriveThru  @0x825EB050  (60 insns)
    //
    //   0x825EB06C  cmplwi r31, 0 -> assert "lpJunkYardAction != NULL"           (li r5,0x2752 = :10066)
    //   0x825EB094  lbz r11, 0(r31)      -- the entry byte (DWARF JunkYardDriveThruAction::mbOnEntry;
    //               this tree's DriveThruJunkYardAction::mbIsInJunkYard)
    //   entering:   gxMessageFilterFlags & 1 -> "HIDE_ONLINE: " + 0x82097264 "Player entered a
    //               junkyard, so making all network cars hidden\n"; then 0x825EB0E0
    //               `li r4,1 ; bl SetAllNetworkRaceCarsHidden` and r10 = 1
    //   leaving:    gxMessageFilterFlags & 1 -> "HIDE_ONLINE: " + 0x82097218 "Player exitted a
    //               junkyard, so can start making network cars visible again\n"; r10 = 0
    //   0x825EB11C  stbx r10 -> +0x2A11F == mbPlayerCarInJunkYard -- AFTER the hide call.
    // -------------------------------------------------------------------------------------------
    void VehicleManager::OnJunkYardDriveThru(
            const BrnGameState::GameStateModuleIO::DriveThruJunkYardAction* lpJunkYardAction)
    {
        CGS_ASSERT_AT(lpJunkYardAction != NULL,
            "lpJunkYardAction != NULL", KAC_ARTIST_BRNVEHICLEMANAGERPLAYERSTATS_FILE, 10066 /* ARTIST 0x825EB07C */);                  // :10066


        if (lpJunkYardAction->mbIsInJunkYard)                                              // lbz 0(r31)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "HIDE_ONLINE: "
                    << "Player entered a junkyard, so making all network cars hidden\n";
            }
            SetAllNetworkRaceCarsHidden(1);                                                // 0x825EB0E0
            mbPlayerCarInJunkYard = true;                                                  // stbx 1 @ +0x2A11F
        }
        else
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "HIDE_ONLINE: "
                    << "Player exitted a junkyard, so can start making network cars visible again\n";
            }
            mbPlayerCarInJunkYard = false;                                                 // stbx 0 @ +0x2A11F
        }
    }

    // -------------------------------------------------------------------------------------------
    // ProcessNetworkCarDisconnect  @0x825C53F8  (73 insns)  -- ADDED 2026-09-23 (FX-VMNET, G41-D1)
    //
    // The pre-scene PhysicsModule::HandleGameActions @0x825A72F0 calls it for action 11
    // (E_ACTION_REMOTE_PLAYER_DISCONNECTED; jt case 4 @0x825A7834, r4 = the payload). DWARF
    // BrnVehicleManager.cpp:3817, local `int32_t liDisconnectedRaceCar` (:3821), callees
    // RemotePlayerDisconnectedAction::GetActiveRaceCarIndex, VehicleDriver::ClearControls,
    // BitArray<8>::UnSetBit -- all three inlined on the X360:
    //   0x825C540C  cmplwi r31, 0 -> assert "lpPlayerDisconnectedAction"          (li r5,0xEEF = :3823)
    //   0x825C5438  lwz r31, 0(r31)      -- meActiveRaceCarIndex (the getter, inlined; the tree's
    //               record declares no getter, so the member is read by name)
    //   0x825C545C  mulli r11, r31, 0xE0 ; add r11, r11, this -> maRaceCarDrivers[idx] (+0x40), then
    //               the inlined ClearControls store run 0x825C5464..0x825C54D0: stw -1 @+0x00, twelve
    //               flt_82001CC0 (0.0f) @+0x04..+0x30, flt_82001C98 (1.0f) @+0x34, stb -1 @+0x38,
    //               stb 0 @+0x39 / +0x3B..+0x42 / +0x4C..+0x4E, 0.0f @+0x48. +0x3A (mbToggle) and
    //               +0x44 (meDriverType) are skipped -- store-for-store VehicleDriver::ClearControls.
    //   0x825C5448  cmplwi r31, 8 -> assert "luIndex < NUMBITS" (CgsBitArray.h:241, li r5,0xF1),
    //               branched on only AFTER the store run
    //   0x825C54F8  li 1 ; sld ; ldx ; andc ; stdx on this+0xAEA0 (+44704) == mHiddenRaceCars.UnSetBit
    // No race-car-type test and no driver-index test: the console clears whatever slot the record
    // names. Online-only producers (ModeManager::StartModeIntro's online-event arm, GameStateModule::
    // ProcessGameEvents), so single player never reaches it.
    // -------------------------------------------------------------------------------------------
    void VehicleManager::ProcessNetworkCarDisconnect(
            const BrnGameState::GameStateModuleIO::RemotePlayerDisconnectedAction* lpPlayerDisconnectedAction)
    {
        CGS_ASSERT_AT(lpPlayerDisconnectedAction, "lpPlayerDisconnectedAction", CGS_ARTIST_BRNVEHICLEMANAGERPLAYERSTATS_FILE, 3823);                  // :3823

        const s32 liDisconnectedRaceCar =
            static_cast<s32>(lpPlayerDisconnectedAction->meActiveRaceCarIndex);                // lwz 0(r31)

        maRaceCarDrivers[liDisconnectedRaceCar].ClearControls();                                // 0x825C5464..0x825C54D0

        mHiddenRaceCars.UnSetBit(static_cast<u32>(liDisconnectedRaceCar));                      // stdx @ +44704
    }

    // -------------------------------------------------------------------------------------------
    // UpdateNetworkCatchup  @0x82618E30  (324 insns)  -- ADDED 2026-09-23 (FX-VMNET, G44-D2)
    //
    // The one callee of PhysicsModule::UpdateNetworkCatchup (@0x825A156C), which WorldModule::Update
    // reaches every frame. DWARF BrnVehicleManager.cpp:4064, locals lpDriverQueue / liId / liSize /
    // lpEvent (:4066-4068), lpControls / liRaceCarIndex (:4081-4082), lpRaceCarPhysics /
    // lpVehicleDriver (:4091-4092), lbSnap (:4108).
    //   0x82618E40  `mr r3, r4` -- the driver queue is the interface's first member; GetFirstEvent /
    //               GetNextEvent walk it (0x82618E50 / 0x8261932C)
    //   0x82618F1C  only E_DRIVER_TYPE_NETWORK (2) records are looked at
    //   0x82618F24  liRaceCarIndex = lpControls->miVehicleID (`lwz r30, 0(r25)`)
    //   0x82618F34  maeRaceCarTypes[idx] (this+44192) == INACTIVE (3) -> next record;
    //               != NETWORK (2) -> assert :4098 (0x1002) and CARRY ON -- there is no skip
    //   0x82619050  lbSnap = lpControls->mbSnap (lbz 0xB8) || !mNetworkCarsRecievedFirstUpdate
    //               .IsBitSet(idx) (this+0xAEB8; the CgsBitArray.h:203 bound assert sits on the
    //               IsBitSet leg only)
    //   0x82619160  maRaceCarDrivers[idx].StartCatchupInterpolation(&maRaceCarVehicles[idx],
    //               mTransform (+0x50), mLinearVelocity (+0x90 -> v1), mAngularVelocity (+0xA0 -> v2),
    //               lbSnap (r6))
    //   on a snap:  gxMessageFilterFlags&1 log "HIDE_ONLINE: " (0x82091358) "Network race car "
    //               (0x820941E8) idx ", type " (0x820941FC) type " was made hidden because it
    //               snapped to " (0x82099F80) + StrStreamBase::AppendFormat(off_82F31964 ==
    //               "(%f, %f, %f)", mTransform.wAxis) + "\n"; SetBit on this+0xAEB8 (CgsBitArray.h:222
    //               bound assert, 0x826192F0..0x82619314); SetNetworkRaceCarHidden(idx, 1) (0x82619318)
    // Latent offline: the only producer of NETWORK driver records is BrnNetworkPlayer (online).
    // -------------------------------------------------------------------------------------------
    void VehicleManager::UpdateNetworkCatchup(const VehicleDriverInputInterface* lpInputInterface)
    {
        const VehicleDriverInputInterface::UpdateDriverEventQueue* const lpDriverQueue =
            lpInputInterface->GetUpdateDriverQueue();

        const CgsModule::Event* lpEvent = 0;
        s32 liSize = 0;
        for (s32 liId = lpDriverQueue->GetFirstEvent(&lpEvent, &liSize);
             liId >= 0;
             liId = lpDriverQueue->GetNextEvent(lpEvent, &lpEvent, &liSize))
        {
            if (liId != E_DRIVER_TYPE_NETWORK)                                                 // cmpwi r3, 2
            {
                continue;
            }

            const BrnNetworkDriverControls* const lpControls =
                static_cast<const BrnNetworkDriverControls*>(lpEvent);
            const s32 liRaceCarIndex = lpControls->miVehicleID;                                 // lwz r30, 0(r25)

            if (maeRaceCarTypes[liRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_INACTIVE)          // cmpwi 3 ; beq next
            {
                continue;
            }
            CGS_ASSERT_AT(maeRaceCarTypes[liRaceCarIndex] == BrnWorld::E_RACE_CAR_TYPE_NETWORK,
                       "Recieved network driver controls for active race car liRaceCarIndex "
                       "which is of non-network type maeRaceCarTypes[liRaceCarIndex]", CGS_ARTIST_BRNVEHICLEMANAGERPLAYERSTATS_FILE, 4098);         // :4098

            RaceCarPhysics* const lpRaceCarPhysics = &maRaceCarVehicles[liRaceCarIndex];        // mulli 0x1460 ; +0x740
            VehicleDriver*  const lpVehicleDriver  = &maRaceCarDrivers[liRaceCarIndex];         // mulli 0xE0 ; +0x40

            bool lbSnap = lpControls->mbSnap;                                                   // lbz 0xB8
            if (!lbSnap)
            {
                lbSnap = !mNetworkCarsRecievedFirstUpdate.IsBitSet(static_cast<u32>(liRaceCarIndex));
            }

            lpVehicleDriver->StartCatchupInterpolation(lpRaceCarPhysics, lpControls->mTransform,
                                                       lpControls->mLinearVelocity,
                                                       lpControls->mAngularVelocity, lbSnap);  // 0x82619160

            if (lbSnap)
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    CgsDev::StrStreamBase& lrStream = *CgsDev::Log::gpDebugPrint
                        << "HIDE_ONLINE: " << "Network race car " << liRaceCarIndex
                        << ", type " << static_cast<s32>(maeRaceCarTypes[liRaceCarIndex])
                        << " was made hidden because it snapped to ";
                    const Vector3& lrSnapPosition = lpControls->mTransform.wAxis;               // lvx 0x80(r25)
                    lrStream.AppendFormat("(%f, %f, %f)", lrSnapPosition.mV.v[0], lrSnapPosition.mV.v[1],
                                          lrSnapPosition.mV.v[2]);                                     // off_82F31964
                    lrStream << "\n";
                }

                mNetworkCarsRecievedFirstUpdate.SetBit(static_cast<u32>(liRaceCarIndex));     // stdx @ +0xAEB8
                SetNetworkRaceCarHidden(static_cast<EActiveRaceCarIndex>(liRaceCarIndex), 1);  // 0x82619318
            }
        }
    }
}
}

#undef CGS_ARTIST_FILE
