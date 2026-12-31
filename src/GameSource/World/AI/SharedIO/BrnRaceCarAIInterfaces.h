#pragma once

// ============================================================================
// BrnRaceCarAIInterfaces.h -- GROWN from the prior 256-byte NOMINAL stubs to the
// real, X360-verified layouts of BrnAI::AIModuleIO::RaceCarAIInterface and
// BrnAI::AIModuleIO::AIRaceCarInterface (each grown by its own 17-/7-function TU).
//
// RaceCarAIInterface (DWARF BrnRaceCarAIInterfaces.h:56, members :193-213): the
// per-active-car AI snapshot -- matrices/velocities/speeds/section indices, nine
// BitArray<8> state flags, a management VariableEventQueue<16384,16> @0x2F8, and
// the player-car data block @0x4310. Embedded by value in OutputBuffer_PreScene.
// Byte offsets are pinned by the asm bit-array index math (each BitArray<8> = 8
// bytes; word index N in the Is* accessors == byte 8*N):
//   maMatrices[8]        Matrix44Affine (64B)  0x000..0x200
//   maVelocities[8]      Vector3 (16B)         0x200..0x280
//   mafSpeeds[8]         float                 0x280..0x2A0
//   mauSectionIndices[8] u16                   0x2A0..0x2B0
//   mInAirBits           BitArray<8>  idx 86   0x2B0
//   mCrashingBits        BitArray<8>  idx 87   0x2B8
//   mShowtimeBits        BitArray<8>  idx 88   0x2C0
//   mOnStartLineBits     BitArray<8>  idx 89   0x2C8
//   mDriftingBits        BitArray<8>  idx 90   0x2D0
//   mRaceCarContactBits  BitArray<8>  idx 91   0x2D8
//   mPlayerContactBits   BitArray<8>  idx 92   0x2E0
//   mSetActiveRaceCars   BitArray<8>  idx 93   0x2E8
//   mFrontRayOccluded    BitArray<8>  idx 94   0x2F0
//   mManagementQueue     VariableEventQueue<16384,16>   0x2F8 (a1+760)
//   mPlayerCarPosition   Vector3               0x4310 (17168)
//   mPlayerCarDirection  Vector3               0x4320 (17184)
//   mePlayerActiveRaceCarIndex EActiveRaceCarIndex 0x4330 (17200)
//   mbPlayerDataSet      bool                  0x4334 (17204)
//   maeActiveRaceCarIndices[35] EActiveRaceCarIndex   0x4338
// Queue-size cross-check: VariableEventQueue<16384,16> = 1(mbIsConstructed)+16384
// (macData)+12(3*s32) = 16397 bytes @0x2F8(=760) => ends 0x4305; mPlayerCarPosition
// @0x4310 is the next 16-aligned slot. Consistent.
//
// AIRaceCarInterface (DWARF BrnRaceCarAIInterfaces.h:229, members :269-277): the
// inactive/out-of-range race-car snapshot the AI module publishes each frame.
// Embedded by value in InputBuffer_PostPhysics.
//   maPositions[35]          @ +0     (35*16 = 560)  Vector3
//   maAts[35]                @ +560   (35*16 = 560)  Vector3
//   mSetRaceCars     <35>    @ +1120  (8)
//   mCanPassThroughTraffic<35>@+1128  (8)
//   mCurrentNodePosition Vec2@ +1136  (16)
//   mNextNodePosition    Vec2@ +1152  (16)
//   total size = 1168 (16-aligned).
// ============================================================================

#include "rw/math/vpu/vector3_operation.h"
#include "types.hpp"
#include "BrnCommonTypes.h"                                        // Vector2/Vector3/Matrix44Affine (16B SIMD)
#include "GameSource/BurnoutConstants.h"                           // EActiveRaceCarIndex / EGlobalRaceCarIndex
#include "SharedClasses/World/BrnWorldRegion.h"                    // BrnWorld::EDistrict (SetUpOutOfRangeRaceCarEvent)
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
// The path ARTIST bakes into this header's inline asserts (RaceCarAIInterface::SetActiveRaceCarIndex, 0x822BD54C).
#ifndef CGS_ARTIST_FILE_RACECARAIINTERFACES_H
#define CGS_ARTIST_FILE_RACECARAIINTERFACES_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\SharedIO/BrnRaceCarAIInterfaces.h"
#endif
#include "GameShared/GameClasses/Containers/CgsBitArray.h"         // CgsContainers::BitArray<N>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"   // CgsModule::VariableEventQueue, CgsModule::Event
#include "GameSource/World/AI/SharedIO/BrnAICarOutputInterface.h"  // BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h" // Attribute::Key (AttachAIControlEvent::mCarAssetAttribKey)

namespace BrnAI
{
    struct AICar;   // SetPlayerRouteNodePositions arg (full type BrnAICar.h; used only in the .cpp)

    namespace AIModuleIO
    {
        // DWARF BrnRaceCarAIInterfaces.h:284. Event type ids stored as the AddEvent liType.
        enum EEvent
        {
            E_EVENT_ATTACH_AI_CONTROL            = 0,
            E_EVENT_ACTIVATE_RACE_CAR            = 1,
            E_EVENT_DEACTIVATE_RACE_CAR          = 2,
            E_EVENT_DETACH_AI_CONTROL            = 3,
            E_EVENT_PLAYER_TAKEN_OVER            = 4,
            E_EVENT_SET_UP_OUT_OF_RANGE_RACE_CAR = 5,
            E_EVENT_ADD_CAR_TO_MODE              = 6,
            E_EVENT_REMOVE_CAR_FROM_MODE         = 7,
            E_EVENT_COUNT                        = 8
        };

        // ---- Management-queue event records (DWARF BrnRaceCarAIInterfaces.h:311/319/327/334).
        // Each derives from CgsModule::Event; packed by byte image into the queue by
        // VariableEventQueue<16384,16>::AddEvent<EventT>(&event, liType) (liSize == sizeof(EventT)).
        // Only the four this TU constructs are declared here.

        // BrnRaceCarAIInterfaces.h:311
        struct ActivateRaceCarEvent : public CgsModule::Event
        {
            EGlobalRaceCarIndex meGlobalRaceCarIndex;   // :313
            EActiveRaceCarIndex meActiveRaceCarIndex;   // :314
        };

        // BrnRaceCarAIInterfaces.h:319
        struct DeactivateRaceCarEvent : public CgsModule::Event
        {
            EGlobalRaceCarIndex meGlobalRaceCarIndex;   // :321
            bool                mbIsInAMode;            // :322
        };

        // BrnRaceCarAIInterfaces.h:327
        struct DetachAIControlEvent : public CgsModule::Event
        {
            EGlobalRaceCarIndex meGlobalRaceCarIndex;   // :329
        };

        // BrnRaceCarAIInterfaces.h:334
        struct SetUpOutOfRangeRaceCarEvent : public CgsModule::Event
        {
            EGlobalRaceCarIndex meGlobalRaceCarIndex;       // :336
            Vector3             mPosition;                  // :337 (16B SIMD)
            Vector3             mAt;                        // :338 (16B SIMD)
            u16                 muSection;                  // :339
            BrnWorld::EDistrict meDistrict;                 // :340
            u8                  muNumberOfMedalsToUnlock;   // :341
        };

        // ADDITIVE GROW (VEQ typed-AddEvent family): three more management-queue event records
        // this module publishes via VariableEventQueue<16384,16>::AddEvent<EventT>. Layout/order
        // /types verbatim from the DWARF (BrnRaceCarAIInterfaces.h:353/347/366); the X360 typed
        // AddEvent liSize confirms each byte size (AddCarToCurrentModeEvent==20 @0x822FD028,
        // PlayerControlChangedEvent==1 @0x822FCF70, RemoveCarFromCurrentModeEvent==4 @0x822FD0E0).
        // ⭐ GROWN 2026-08-01 (reset-player-car wave): the opaque 24-byte payload is RETIRED.
        // The DecFIGS DWARF names all four members (BrnRaceCarAIInterfaces.h:303..306) and the
        // X360 asm of the event's ONLY producer -- RaceCarEntityModule::SpawnRaceCar
        // @0x822FE5D8, stores at 0x822FEBC0..0x822FEBDC -- places each one exactly where the
        // DWARF order puts it:
        //   +0x00 stw  the free global race-car slot        -> meGlobalRaceCarIndex
        //   +0x08 std  AttribSysCollectionKey::GetHashKey(vehicleEntry + 0xA0)
        //                                                   -> mCarAssetAttribKey
        //   +0x10 stw  (vehicleEntry+0xE8 == 1) ? 1 : 0     -> mePersonalityType
        //   +0x14 stb  SpawnRaceCar's 5th argument          -> mbKeepResetSection
        // 0x15 rounded to the 8-byte alignment of the CgsID is the attested 24.
        // FLAG: BrnAI::EPersonalityType has no committed home, so its 4-byte storage is spelled
        // s32 here (the StartNetworkGameEvent::meBoostType precedent). Adopt the enum when the
        // AI personality header lands.
        struct AttachAIControlEvent : public CgsModule::Event
        {
            EGlobalRaceCarIndex meGlobalRaceCarIndex;   // +0x00 (DWARF :303)
            // FLAG (Attribute::Key WIDTH SPLIT, already documented at
            // CgsAttribSysCollectionKey.cpp:GetHashKey): this tree typedefs Attribute::Key to
            // u32 because it is ALSO the type of several 4-byte serialised event fields, while
            // the real key is 64-bit. The console stores this member with `std` at +0x08 and
            // that 8-byte slot is what makes the record's attested sizeof 24 -- so the storage
            // is spelled u64 here. Adopt Attribute::Key when the typedef split is done.
            u64                 mCarAssetAttribKey;     // +0x08 (DWARF :304, Attribute::Key)
            s32                 mePersonalityType;      // +0x10 (DWARF :305, BrnAI::EPersonalityType)
            bool                mbKeepResetSection;     // +0x14 (DWARF :306)
        };
        CGS_STATIC_ASSERT((sizeof(AttachAIControlEvent) == 24), "AttachAIControlEvent byte image must match X360 AddEvent liSize (0x18)");

        // BrnRaceCarAIInterfaces.h:353 -- sizeof 20.
        struct AddCarToCurrentModeEvent : public CgsModule::Event
        {
            EGlobalRaceCarIndex meGlobalRaceCarIndex;       // :355
            s32                 miOpponentIndex;            // :356
            u16                 muDestinationAISection;     // :357
            bool                mbDeviateFromRoute;         // :358
            f32                 mfProgressionRankAsRatio;   // :359
            f32                 mfOvertakingDifficulty;     // :360
        };

        // BrnRaceCarAIInterfaces.h:347 -- sizeof 1.
        struct PlayerControlChangedEvent : public CgsModule::Event
        {
            bool mbPlayerIsInControl;                       // :348
        };

        // BrnRaceCarAIInterfaces.h:366 -- sizeof 4.
        struct RemoveCarFromCurrentModeEvent : public CgsModule::Event
        {
            EGlobalRaceCarIndex meGlobalRaceCarIndex;       // :368
        };

        // ====================================================================
        // BrnAI::AIModuleIO::RaceCarAIInterface  (DWARF BrnRaceCarAIInterfaces.h:56)
        // ====================================================================
        struct CGS_ALIGN(16) RaceCarAIInterface
        {
            // BitArray<8> == CgsContainers::BitArray<8> (single 64-bit field, 8 bytes).
            typedef CgsContainers::BitArray<8u> ActiveRaceCarBitArray;   // DWARF :44

            // DWARF :64, header-inline (ARTIST has no out-of-line copy). Inlined by the two
            // IO buffers that own the interface: RaceCarEntityModuleIO::OutputBuffer_PreScene::
            // Construct @0x822EA4E0 (the nine `std 0` at interface +0x2B0..+0x2F0, then the
            // management queue's Construct, then `stb 0, 0x4334`) and AIModuleIO::InputBuffer::
            // Construct @0x8278AB80. PS3 lineinfo orders the statements: the nine BitArray<8>
            // Constructs in member order, the management queue, then mbPlayerDataSet.
            void Construct()                                                              // :64
            {
                mInAirBits.Construct();
                mCrashingBits.Construct();
                mShowtimeBits.Construct();
                mOnStartLineBits.Construct();
                mDriftingBits.Construct();
                mRaceCarContactBits.Construct();
                mPlayerContactBits.Construct();
                mSetActiveRaceCars.Construct();
                mFrontRayOccluded.Construct();
                mManagementQueue.Construct();
                mbPlayerDataSet = false;
            }

            // ---- interface (this batch's 17 methods; remaining DWARF methods live in sibling TUs) ----
            void ActivateRaceCar(EGlobalRaceCarIndex leGlobalRaceCarIndex, EActiveRaceCarIndex leActiveRaceCarIndex);   // :79
            void DeactivateRaceCar(EGlobalRaceCarIndex leGlobalRaceCarIndex, bool lbIsInAMode);                          // :85
            // DWARF :84, header-inline: ARTIST has no copy, RaceCarEntityModule::SpawnRaceCar expands it
            // (0x822FEB60..0x822FEBE0; its asserts bake this header's lines 0x19C / 0x19D).
            void AttachAIControl(EGlobalRaceCarIndex leGlobalRaceCarIndex, u64 lCarAssetAttribKey,
                                 s32 lePersonalityType, bool lbKeepResetSection)
            {
                CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0, "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0",
                              CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 412);
                CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT",
                              CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 413);

                AttachAIControlEvent lEvent;
                lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
                lEvent.mCarAssetAttribKey   = lCarAssetAttribKey;
                lEvent.mePersonalityType    = lePersonalityType;
                lEvent.mbKeepResetSection   = lbKeepResetSection;
                mManagementQueue.AddEvent<AttachAIControlEvent>(lEvent, E_EVENT_ATTACH_AI_CONTROL);
            }
            void DetachAIControl(EGlobalRaceCarIndex leGlobalRaceCarIndex);                                              // :90
            void SetPlayerActiveRaceCarData(Vector3 lPosition, Vector3 lDirection, EActiveRaceCarIndex leActiveRaceCarIndex); // :101

            // DWARF :147, X360 @0x822B23E8. The per-frame snapshot of ONE active race car:
            // its transform/velocity/speed/AI-section plus the eight state bits.
            //
            // ⚠️ THE EIGHT BOOLS ARE **NOT** IN MEMBER ORDER, and nothing but the asm says so.
            // Each of the callee's eight arms carries its own `addi rN, r15, 0x2XX` bit-array
            // seat, and read in ARGUMENT order (r8, r9, r10, then the five stack slots at
            // +0x6F/+0x77/+0x7F/+0x87/+0x8F) they are:
            //     0x2B0 mInAirBits · 0x2B8 mCrashingBits · 0x2C0 mShowtimeBits ·
            //     0x2C8 mOnStartLineBits · 0x2D0 mDriftingBits · 0x2F0 mFrontRayOccluded ·
            //     0x2D8 mRaceCarContactBits · 0x2E0 mPlayerContactBits
            // i.e. mFrontRayOccluded comes SIXTH, ahead of the two contact sets. The DWARF
            // spells eight anonymous `bool`s and cannot distinguish them; the parameter names
            // below are this tree's, pinned by that seat map AND cross-checked against what the
            // one caller (RCEM::WriteUpdatedAIData) feeds each slot -- mbIsTouchingPlayer lands
            // in the slot that seats 0x2E0, mbIsTouchingAnotherRaceCar in 0x2D8, and
            // meRaceStartState == 0 in 0x2C8. Read the caller's stack displacements backwards
            // and "touching player" silently becomes "on start line".
            void UpdateActiveRaceCarData(EActiveRaceCarIndex leActiveRaceCarIndex,
                                         Matrix44Affine::InParam lTransform,
                                         Vector3 lVelocity,
                                         f32 lfSpeed,
                                         u16 luSectionIndex,
                                         bool lbIsInAir,
                                         bool lbIsCrashing,
                                         bool lbIsInShowtime,
                                         bool lbIsOnStartLine,
                                         bool lbIsDrifting,
                                         bool lbIsFrontRayOccluded,
                                         bool lbIsTouchingAnotherRaceCar,
                                         bool lbIsTouchingPlayer);
            // DWARF :88, PS3 h:498..:502, header-inline: HandlePrepareForModeAction expands it (0x823095C8..0x823095D8).
            void SetPlayerControlChange(bool lbPlayerIsInControl)
            {
                PlayerControlChangedEvent lEvent;
                lEvent.mbPlayerIsInControl = lbPlayerIsInControl;
                mManagementQueue.AddEvent<PlayerControlChangedEvent>(lEvent, E_EVENT_PLAYER_TAKEN_OVER);
            }
            // DWARF names it in HandleGameActions' call list; ARTIST expands it there (0x8230D694..0x8230D6A8).
            void RemoveAICarFromCurrentMode(EGlobalRaceCarIndex leGlobalRaceCarIndex)
            {
                RemoveCarFromCurrentModeEvent lEvent;
                lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
                mManagementQueue.AddEvent<RemoveCarFromCurrentModeEvent>(lEvent, E_EVENT_REMOVE_CAR_FROM_MODE);
            }
            // DWARF :91, PS3 h:520..:529, header-inline: SetUpPlayerCarForMode (0x82305D80..0x82305DB8), SetUpAIForMode and
            // AddRaceCarToStartingGridOrFreeburnLobby expand it.
            void AddAICarToCurrentMode(EGlobalRaceCarIndex leGlobalRaceCarIndex, s32 liOpponentIndex, u16 luDestinationAISection,
                                       f32 lfProgressionRankAsRatio, f32 lfOvertakingDifficulty, bool lbDeviateFromRoute)
            {
                AddCarToCurrentModeEvent lEvent;
                lEvent.meGlobalRaceCarIndex     = leGlobalRaceCarIndex;
                lEvent.miOpponentIndex          = liOpponentIndex;
                lEvent.muDestinationAISection   = luDestinationAISection;
                lEvent.mfProgressionRankAsRatio = lfProgressionRankAsRatio;
                lEvent.mbDeviateFromRoute       = lbDeviateFromRoute;
                lEvent.mfOvertakingDifficulty   = lfOvertakingDifficulty;
                mManagementQueue.AddEvent<AddCarToCurrentModeEvent>(lEvent, E_EVENT_ADD_CAR_TO_MODE);
            }
            void SetUpOutOfRangeRaceCar(EGlobalRaceCarIndex leGlobalRaceCarIndex, Vector3 lPosition, Vector3 lAt,
                                        u16 luSection, BrnWorld::EDistrict leDistrict, u8 luNumberOfMedalsToUnlock);     // :130

            // :157 -- header-inline (no out-of-line copy in ARTIST; RaceCarEntityModule::
            // UpdateActiveToAICarLookup 0x822BD480 inlines it, its two asserts baking this header's path with
            // lines 1015 / 1016 == 0x3F7 / 0x3F8 and the message text `leIndex>=...` / `leIndex<...`).
            void SetActiveRaceCarIndex(EGlobalRaceCarIndex leIndex, EActiveRaceCarIndex leActiveRaceCarIndex)
            {
                CGS_ASSERT_AT(leIndex >= E_GLOBAL_RACE_CAR_INDEX_0, "leIndex>=E_GLOBAL_RACE_CAR_INDEX_0",
                              CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 1015);
                CGS_ASSERT_AT(leIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT, "leIndex<E_GLOBAL_RACE_CAR_INDEX_COUNT",
                              CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 1016);
                maeActiveRaceCarIndices[leIndex] = leActiveRaceCarIndex;
            }

            bool IsPlayerCarActive() const { return mbPlayerDataSet; }   // DWARF :169, the reader AIModule::Update 0x8279B478 uses
            Vector3               GetPlayerCarPosition() const;                                    // :170
            Vector3               GetPlayerCarDirection() const;                                   // :171
            EActiveRaceCarIndex   GetPlayerActiveRaceCarIndex() const;                             // :172
            const Matrix44Affine& GetActiveRaceCarMatrix(EActiveRaceCarIndex leActiveRaceCarIndex) const;   // :173
            Vector3               GetActiveRaceCarVelocity(EActiveRaceCarIndex leActiveRaceCarIndex) const; // :174
            f32                   GetActiveRaceCarSpeed(EActiveRaceCarIndex leActiveRaceCarIndex) const;    // :175
            u16                   GetActiveRaceCarSection(EActiveRaceCarIndex leActiveRaceCarIndex) const;   // :176
            bool                  IsActiveRaceCarInAir(EActiveRaceCarIndex leActiveRaceCarIndex) const;      // :177
            bool                  IsActiveRaceCarCrashing(EActiveRaceCarIndex leActiveRaceCarIndex) const;   // :178
            bool                  IsActiveRaceCarInShowtime(EActiveRaceCarIndex leActiveRaceCarIndex) const; // :179
            bool                  IsActiveRaceCarOnStartLine(EActiveRaceCarIndex leActiveRaceCarIndex) const;// :180
            bool                  IsActiveRaceCarDrifting(EActiveRaceCarIndex leActiveRaceCarIndex) const;   // :181
            bool                  IsActiveRaceCarTouchingAnother(EActiveRaceCarIndex leActiveRaceCarIndex) const; // :182
            bool                  IsActiveRaceCarTouchingPlayer(EActiveRaceCarIndex leActiveRaceCarIndex) const;  // :184
            bool                  IsActiveRaceCarDataValid(EActiveRaceCarIndex leActiveRaceCarIndex) const;       // :189, ARTIST 0x8276CFF0

            // ---- data members; byte offsets in the header comment above ----
            Matrix44Affine        maMatrices[8];              // :193  0x000
            Vector3               maVelocities[8];            // :194  0x200
            f32                   mafSpeeds[8];               // :195  0x280
            u16                   mauSectionIndices[8];       // :196  0x2A0

            ActiveRaceCarBitArray mInAirBits;                 // :197  0x2B0
            ActiveRaceCarBitArray mCrashingBits;              // :198  0x2B8
            ActiveRaceCarBitArray mShowtimeBits;              // :199  0x2C0
            ActiveRaceCarBitArray mOnStartLineBits;           // :200  0x2C8
            ActiveRaceCarBitArray mDriftingBits;              // :201  0x2D0
            ActiveRaceCarBitArray mRaceCarContactBits;        // :202  0x2D8
            ActiveRaceCarBitArray mPlayerContactBits;         // :203  0x2E0
            ActiveRaceCarBitArray mSetActiveRaceCars;         // :204  0x2E8
            ActiveRaceCarBitArray mFrontRayOccluded;          // :205  0x2F0

            CgsModule::VariableEventQueue<16384, 16> mManagementQueue;   // :207  0x2F8 (a1+760)

            Vector3               mPlayerCarPosition;         // :209  0x4310
            Vector3               mPlayerCarDirection;        // :210  0x4320
            EActiveRaceCarIndex   mePlayerActiveRaceCarIndex; // :211  0x4330
            bool                  mbPlayerDataSet;            // :212  0x4334
            EActiveRaceCarIndex   maeActiveRaceCarIndices[35];// :213  0x4338
        };

        // ====================================================================
        // BrnAI::AIModuleIO::AIRaceCarInterface  (DWARF BrnRaceCarAIInterfaces.h:229)
        // ====================================================================
        // Inactive/out-of-range race-car data the AI module publishes each frame:
        // per-car world position + facing ("at"), a "was this car updated" bitset,
        // a "may pass through traffic" bitset, and the two player-route node
        // positions used for extrapolation. Embedded by value in InputBuffer_PostPhysics.
        struct CGS_ALIGN(16) AIRaceCarInterface
        {
            // DWARF :234, header-inline (ARTIST has no out-of-line copy): InputBuffer_PostPhysics::
            // Construct @0x822EA838 inlines it as the two `std 0` stores at mAIRaceCarInterface
            // +0x460 / +0x468 (== mSetRaceCars, mCanPassThroughTraffic), 0x822EA8E4 / 0x822EA8E8.
            void Construct()                                                              // :234
            {
                mSetRaceCars.Construct();
                mCanPassThroughTraffic.Construct();
            }

            // @0x8276D120  Record one inactive car: set its updated bit (asserting it
            // was not already set) and store its position + facing.
            void UpdateInactiveRaceCarData(EGlobalRaceCarIndex leGlobalRaceCarIndex,
                                           Vector3 lPosition, Vector3 lAt);

            // @0x8276D360  Record the "can pass through traffic" flag for a car.
            void UpdateAllRaceCarData(EGlobalRaceCarIndex leGlobalRaceCarIndex,
                                      bool lbCanPassThroughTraffic);

            // @0x827650B8  Cache the player's current + next route-node positions
            // (planar x,y only) from the player AI car's embedded route.
            void SetPlayerRouteNodePositions(const AICar* lpAICar);

            // @0x822B2DC0  True iff UpdateInactiveRaceCarData has recorded this car.
            bool WasInactiveRaceCarUpdated(s8 liRaceCar) const;

            // @0x822B3010  The recorded world position of an updated inactive car.
            Vector3 GetInactiveRaceCarPosition(s8 liRaceCar) const;

            // @0x822B3178  The recorded facing ("at") of an updated inactive car.
            Vector3 GetInactiveRaceCarAt(s8 liRaceCar) const;

            // @0x822B2EE8  True iff the car is permitted to pass through traffic.
            bool CanPassThroughTraffic(s8 liRaceCar) const;

            // --- data members; byte offsets are X360-verified store-for-store ----
            Vector3                     maPositions[BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS]; // +0     (35*16)
            Vector3                     maAts[BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS];       // +560   (35*16)
            CgsContainers::BitArray<35> mSetRaceCars;                                         // +1120  (8)
            CgsContainers::BitArray<35> mCanPassThroughTraffic;                               // +1128  (8)
            Vector2                     mCurrentNodePosition;                                 // +1136  (16)
            Vector2                     mNextNodePosition;                                    // +1152  (16)
        };
    }
}


namespace BrnAI { namespace AIModuleIO {
    // @0x8276D120  ProcessOutOfRangeVehicles publishes one inactive car's snapshot.
    inline void AIRaceCarInterface::UpdateInactiveRaceCarData(EGlobalRaceCarIndex leGlobalRaceCarIndex,
                                                       Vector3 lPosition, Vector3 lAt)
    {
        CGS_ASSERT_AT((leGlobalRaceCarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS) &&
                       (leGlobalRaceCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID),
                   "( leGlobalRaceCarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS ) && ( leGlobalRaceCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 904);
        CGS_ASSERT_AT(!mSetRaceCars.IsBitSet(static_cast<u32>(leGlobalRaceCarIndex)),
                   "Inactive race car AI data being set twice", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 905);

        mSetRaceCars.SetBit(static_cast<u32>(leGlobalRaceCarIndex));

        maPositions[leGlobalRaceCarIndex] = lPosition;
        maAts[leGlobalRaceCarIndex]       = lAt;
    }

    // @0x8276D360  ProcessInRangeVehicles records the can-pass-through-traffic flag.
    inline void AIRaceCarInterface::UpdateAllRaceCarData(EGlobalRaceCarIndex leGlobalRaceCarIndex,
                                                  bool lbCanPassThroughTraffic)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS,
                   "leGlobalRaceCarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 924);

        if (lbCanPassThroughTraffic)
        {
            mCanPassThroughTraffic.SetBit(static_cast<u32>(leGlobalRaceCarIndex));
        }
    }

    // @0x822B2DC0  True iff UpdateInactiveRaceCarData has recorded this car.
    inline bool AIRaceCarInterface::WasInactiveRaceCarUpdated(s8 liRaceCar) const
    {
        CGS_ASSERT_AT(liRaceCar < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS,
                   "liRaceCar < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 978);

        return mSetRaceCars.IsBitSet(static_cast<u32>(liRaceCar));
    }

    // @0x822B3010  The recorded world position of an updated inactive car.
    inline Vector3 AIRaceCarInterface::GetInactiveRaceCarPosition(s8 liRaceCar) const
    {
        CGS_ASSERT_AT(liRaceCar < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS,
                   "liRaceCar < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 995);
        CGS_ASSERT_AT(mSetRaceCars.IsBitSet(static_cast<u32>(liRaceCar)),
                   "mSetRaceCars.IsBitSet( liRaceCar )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 996);

        return maPositions[liRaceCar];
    }

    // @0x822B3178  The recorded facing ("at") of an updated inactive car.
    inline Vector3 AIRaceCarInterface::GetInactiveRaceCarAt(s8 liRaceCar) const
    {
        CGS_ASSERT_AT(liRaceCar < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS,
                   "liRaceCar < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 1004);
        CGS_ASSERT_AT(mSetRaceCars.IsBitSet(static_cast<u32>(liRaceCar)),
                   "mSetRaceCars.IsBitSet( liRaceCar )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 1005);

        return maAts[liRaceCar];
    }

    // @0x822B2EE8  True iff the car is permitted to pass through traffic.
    inline bool AIRaceCarInterface::CanPassThroughTraffic(s8 liRaceCar) const
    {
        CGS_ASSERT_AT(liRaceCar < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS,
                   "liRaceCar < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 987);

        return mCanPassThroughTraffic.IsBitSet(static_cast<u32>(liRaceCar));
    }
}}


namespace BrnAI { namespace AIModuleIO {
    // @0x822FD610  Queue an "activate this car under AI control" management event.
    inline void RaceCarAIInterface::ActivateRaceCar(EGlobalRaceCarIndex leGlobalRaceCarIndex,
                                             EActiveRaceCarIndex leActiveRaceCarIndex)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 436 /* ARTIST 0x822FD640 */);
        CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 437 /* ARTIST 0x822FD664 */);
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 438 /* ARTIST 0x822FD688 */);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 439 /* ARTIST 0x822FD6AC */);

        ActivateRaceCarEvent lEvent;
        lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
        lEvent.meActiveRaceCarIndex = leActiveRaceCarIndex;
        mManagementQueue.AddEvent<ActivateRaceCarEvent>(lEvent, E_EVENT_ACTIVATE_RACE_CAR);
    }

    // @0x822FD6E0  Queue a "deactivate this car" management event.
    inline void RaceCarAIInterface::DeactivateRaceCar(EGlobalRaceCarIndex leGlobalRaceCarIndex, bool lbIsInAMode)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 459 /* ARTIST 0x822FD710 */);
        CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 460 /* ARTIST 0x822FD734 */);

        DeactivateRaceCarEvent lEvent;
        lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
        lEvent.mbIsInAMode = lbIsInAMode;
        mManagementQueue.AddEvent<DeactivateRaceCarEvent>(lEvent, E_EVENT_DEACTIVATE_RACE_CAR);
    }

    // @0x822FD768  Queue a "detach AI control" management event.
    inline void RaceCarAIInterface::DetachAIControl(EGlobalRaceCarIndex leGlobalRaceCarIndex)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 479 /* ARTIST 0x822FD794 */);
        CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 480 /* ARTIST 0x822FD7B8 */);

        DetachAIControlEvent lEvent;
        lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
        mManagementQueue.AddEvent<DetachAIControlEvent>(lEvent, E_EVENT_DETACH_AI_CONTROL);
    }

    // @0x822B22D0  Latch the player active-car snapshot (once per frame).
    // DWARF h:590, ARTIST 0x822B23E8.
    inline void RaceCarAIInterface::UpdateActiveRaceCarData(EActiveRaceCarIndex leActiveRaceCarIndex,
                                                     Matrix44Affine::InParam lTransform,
                                                     Vector3 lVelocity,
                                                     f32 lfSpeed,
                                                     u16 luSectionIndex,
                                                     bool lbIsInAir,
                                                     bool lbIsCrashing,
                                                     bool lbIsInShowtime,
                                                     bool lbIsOnStartLine,
                                                     bool lbIsDrifting,
                                                     bool lbIsFrontRayOccluded,
                                                     bool lbIsTouchingAnotherRaceCar,
                                                     bool lbIsTouchingPlayer)
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 592);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 593);
        CGS_ASSERT_AT(!mSetActiveRaceCars.IsBitSet(static_cast<u32>(leActiveRaceCarIndex)),
                   "Active Race Car AI data getting set twice", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 594);

        mSetActiveRaceCars.SetBit(leActiveRaceCarIndex);
        maMatrices[leActiveRaceCarIndex]        = lTransform;       // PS3 :598
        maVelocities[leActiveRaceCarIndex]      = lVelocity;
        mafSpeeds[leActiveRaceCarIndex]         = lfSpeed;
        mauSectionIndices[leActiveRaceCarIndex] = luSectionIndex;   // PS3 :601

        if (lbIsInAir)   // PS3 :603
        {
            mInAirBits.SetBit(leActiveRaceCarIndex);
        }
        else
        {
            mInAirBits.UnSetBit(leActiveRaceCarIndex);
        }

        if (lbIsCrashing)   // PS3 :612
        {
            mCrashingBits.SetBit(leActiveRaceCarIndex);
        }
        else
        {
            mCrashingBits.UnSetBit(leActiveRaceCarIndex);
        }

        if (lbIsInShowtime)   // PS3 :621
        {
            mShowtimeBits.SetBit(leActiveRaceCarIndex);
        }
        else
        {
            mShowtimeBits.UnSetBit(leActiveRaceCarIndex);
        }

        if (lbIsOnStartLine)   // PS3 :630
        {
            mOnStartLineBits.SetBit(leActiveRaceCarIndex);
        }
        else
        {
            mOnStartLineBits.UnSetBit(leActiveRaceCarIndex);
        }

        if (lbIsDrifting)   // PS3 :639
        {
            mDriftingBits.SetBit(leActiveRaceCarIndex);
        }
        else
        {
            mDriftingBits.UnSetBit(leActiveRaceCarIndex);
        }

        if (lbIsTouchingAnotherRaceCar)   // PS3 :648
        {
            mRaceCarContactBits.SetBit(leActiveRaceCarIndex);
        }
        else
        {
            mRaceCarContactBits.UnSetBit(leActiveRaceCarIndex);
        }

        if (lbIsTouchingPlayer)   // PS3 :657
        {
            mPlayerContactBits.SetBit(leActiveRaceCarIndex);
        }
        else
        {
            mPlayerContactBits.UnSetBit(leActiveRaceCarIndex);
        }

        if (lbIsFrontRayOccluded)   // PS3 :666
        {
            mFrontRayOccluded.SetBit(leActiveRaceCarIndex);
        }
        else
        {
            mFrontRayOccluded.UnSetBit(leActiveRaceCarIndex);
        }
    }

    inline void RaceCarAIInterface::SetPlayerActiveRaceCarData(Vector3 lPosition,
                                                        Vector3 lDirection,
                                                        EActiveRaceCarIndex leActiveRaceCarIndex)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosition), "RwMath::IsValid( lPosition )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 561);
        CGS_ASSERT_AT(!mbPlayerDataSet, "!mbPlayerDataSet", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 562);

        mbPlayerDataSet = true;
        mPlayerCarPosition = lPosition;
        mPlayerCarDirection = lDirection;
        mePlayerActiveRaceCarIndex = leActiveRaceCarIndex;
    }

    // @0x822FD7E8  Queue a "set up this out-of-range car" management event.
    inline void RaceCarAIInterface::SetUpOutOfRangeRaceCar(EGlobalRaceCarIndex leGlobalRaceCarIndex,
                                                    Vector3 lPosition,
                                                    Vector3 lAt,
                                                    u16 luSection,
                                                    BrnWorld::EDistrict leDistrict,
                                                    u8 luNumberOfMedalsToUnlock)
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0 &&
                       leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT,
            "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0 && leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT",
                CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 851 /* ARTIST 0x822FD838 */);


        SetUpOutOfRangeRaceCarEvent lEvent;
        lEvent.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
        lEvent.mPosition = lPosition;
        lEvent.mAt = lAt;
        lEvent.muSection = luSection;
        lEvent.meDistrict = leDistrict;
        lEvent.muNumberOfMedalsToUnlock = luNumberOfMedalsToUnlock;
        mManagementQueue.AddEvent<SetUpOutOfRangeRaceCarEvent>(lEvent, E_EVENT_SET_UP_OUT_OF_RANGE_RACE_CAR);
    }

    // @0x82764F80  The latched player-car world position.
    inline Vector3 RaceCarAIInterface::GetPlayerCarPosition() const
    {
        CGS_ASSERT_AT(mbPlayerDataSet,
            "mbPlayerDataSet", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 693 /* ARTIST 0x82764FB0 */);
        return mPlayerCarPosition;
    }

    // @0x82764FF0  The latched player-car facing.
    inline Vector3 RaceCarAIInterface::GetPlayerCarDirection() const
    {
        CGS_ASSERT_AT(mbPlayerDataSet,
            "mbPlayerDataSet", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 701 /* ARTIST 0x82765020 */);
        return mPlayerCarDirection;
    }

    // @0x82765060  The latched player active-race-car index.
    inline EActiveRaceCarIndex RaceCarAIInterface::GetPlayerActiveRaceCarIndex() const
    {
        CGS_ASSERT_AT(mbPlayerDataSet,
            "mbPlayerDataSet", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 709 /* ARTIST 0x82765088 */);
        return mePlayerActiveRaceCarIndex;
    }

    // @0x8276BA80  The active car's world matrix (DWARF :173; the header's asserts :717 / :718 / :719,
    // ARTIST 0x8276BAB8 / 0x8276BADC / 0x8276BBE8).
    inline const Matrix44Affine& RaceCarAIInterface::GetActiveRaceCarMatrix(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 717);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 718);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 719);

        return maMatrices[leActiveRaceCarIndex];
    }

    // @0x8276BC00  The active car's world velocity (DWARF :174; asserts :727 / :728 / :729,
    // ARTIST 0x8276BC3C / 0x8276BC60 / 0x8276BD6C; the Vector3 comes back through the hidden result
    // pointer, one lvx128 / stvx128 of maVelocities[i] at +0x200).
    inline Vector3 RaceCarAIInterface::GetActiveRaceCarVelocity(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 727);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 728);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 729);

        return maVelocities[leActiveRaceCarIndex];
    }

    // @0x8276BD90  The active car's speed (DWARF :175; asserts :737 / :738 / :739,
    // ARTIST 0x8276BDC8 / 0x8276BDEC / 0x8276BEF8; mafSpeeds[i] at +0x280).
    inline f32 RaceCarAIInterface::GetActiveRaceCarSpeed(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 737);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 738);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 739);

        return mafSpeeds[leActiveRaceCarIndex];
    }

    // @0x8276BF18  The active car's AI section index.
    inline u16 RaceCarAIInterface::GetActiveRaceCarSection(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 747);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 748);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 749);

        return mauSectionIndices[leActiveRaceCarIndex];
    }

    // @0x8276C0A0  Is the active car airborne?
    inline bool RaceCarAIInterface::IsActiveRaceCarInAir(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 757);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 758);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 759);

        return mInAirBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276C2D0  Is the active car crashing?
    inline bool RaceCarAIInterface::IsActiveRaceCarCrashing(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 767);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 768);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 769);

        return mCrashingBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276C500  Is the active car in showtime?
    inline bool RaceCarAIInterface::IsActiveRaceCarInShowtime(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 777);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 778);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 779);

        return mShowtimeBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276C730  Is the active car on the start line?
    inline bool RaceCarAIInterface::IsActiveRaceCarOnStartLine(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 787);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 788);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 789);

        return mOnStartLineBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276C960  Is the active car drifting?
    inline bool RaceCarAIInterface::IsActiveRaceCarDrifting(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 798);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 799);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 800);

        return mDriftingBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276CB90  Is the active car touching another car?
    inline bool RaceCarAIInterface::IsActiveRaceCarTouchingAnother(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 808);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 809);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 810);

        return mRaceCarContactBits.IsBitSet(leActiveRaceCarIndex);
    }

    // @0x8276CDC0  Is the active car touching the player?
    inline bool RaceCarAIInterface::IsActiveRaceCarTouchingPlayer(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 818);
        CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 819);
        CGS_ASSERT_AT(mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex),
                   "mSetActiveRaceCars.IsBitSet( leActiveRaceCarIndex )", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 820);

        return mPlayerContactBits.IsBitSet(leActiveRaceCarIndex);
    }

    // IsActiveRaceCarDataValid @0x8276CFF0, DWARF BrnRaceCarAIInterfaces.h:189.
    inline bool RaceCarAIInterface::IsActiveRaceCarDataValid(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 && leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 && leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARAIINTERFACES_H, 874);

        return mSetActiveRaceCars.IsBitSet(leActiveRaceCarIndex);
    }
}}
