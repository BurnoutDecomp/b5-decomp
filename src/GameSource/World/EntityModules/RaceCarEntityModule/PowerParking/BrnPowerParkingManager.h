#pragma once

#include "types.hpp"

// Ahead of the includes: in every ARTIST unit this word comes before those of the vehicle and GameState headers that the includes
// below bring in (0x820BA2A8, 0x820C3CAC, 0x8208F884).
namespace BrnWorld
{
    // DWARF BrnPowerParkingManager.h:46. The image carries only its square: CheckVehicleForPowerPark's
    // range test `lfDistanceSq > KF_POWER_PARK_NEARBY_RADIUS * KF_POWER_PARK_NEARBY_RADIUS` is folded
    // to the literal 225.0f (flt_82018E3C == 0x43610000, read at 0x822B2004/0x822B200C), and 15.0f is
    // the one positive binary32 value whose square rounds to it.
    const f32 KF_POWER_PARK_NEARBY_RADIUS = 15.0f;
}

#include "BrnCommonTypes.h"   // Vector3 (= rw::math::vpu::Vector3)
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingDebugComponent.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (CheckVehicleForPowerPark's :205/:209/:213 range asserts)
#include "GameSource/Math/BrnMathUtils.h"            // BrnMath::GetPointToInfiniteLineDistance
#include "rw/math/vpu/vector3_operation.h"           // rw::math::vpu::operator- / operator+
#include "SDKs/EATech/include/rw/math/vpu/detail/trig_operation_inline.h"   // rw::math::vpu::ATan2
#include "rw/math/fpu/scalar_operation.h"            // rw::math::fpu::Min (the console's fsel Min)
// These come before the vehicle physics constants the GameState header brings in: 0x820BA2AC, 0x820BA2B0, 0x820BA3D0, 0x820BA3D4,
// 0x820BA3DC, 0x820BA3E8, then 0x820BA3F0 (the physics unit has the same run from 0x8208F884).
#include "GameSource/Network/Utilities/BrnNetworkRounder.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"
#include "GameShared/GameClasses/Graphics/CgsCamera.h"
#include "rw/audio/core/plugins/LowPassFir64.h"
#include "rw/audio/core/util.h"
#ifndef BRN_UNIT_WITHOUT_REPLAY_STREAM_HEADER   // the sound unit: its block goes from 0x820AA268 straight to 0x820AA26C
#include "GameSource/Replays/Stream/BrnReplayStreamHeader.h"
#endif
#include "GameSource/GameState/BrnGameStateSharedIO.h"  // BrnGameState::GameStateModuleIO::EGameModeType (Update's by-value param)

#include <xtl.h>
#include <xboxmath.h>
#include <cmath>                                     // std::fabs
#define CGS_ARTIST_FILE_BRNPOWERPARKINGMANAGER_H "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h"

// ============================================================================
// GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h
//
// BrnWorld Power-Parking mini-game scorer. This header homes:
//   - KF_POWER_PARK_NEARBY_RADIUS      (DWARF BrnPowerParkingManager.h:46)
//   - EPowerParkOutcome                (DWARF BrnPowerParkingManager.h:48)
//   - struct PowerParkingManager       (DWARF BrnPowerParkingManager.h:71)
//   - CheckVehicleForPowerPark         (DWARF BrnPowerParkingManager.h:182, X360 0x822B1FA0)
//
// The PowerParkingManager LAYOUT is grounded in the X360 ARTIST asm (member offsets pinned
// by the store displacements in Prepare @0x822C24B8 / Update @0x822F8400 / DetermineOutcome
// @0x822A74A0 / UpdateScoring @0x822A7140) cross-checked against the DecFIGS DWARF member list.
// Offsets are the native X360 form.
//
// NOTE: the struct previously lived (forked, minimal, mis-ordered) inside
// BrnPowerParkingDebugComponent.h; it is homed here now and that header forward-declares it.
// ============================================================================
namespace BrnGameState { namespace GameStateModuleIO { class GameEventQueue; } }   // DWARF home BrnGameEvents.h:314
namespace BrnWorld
{
    // Update's pointer-only parameters -- forward declarations (the BoostStrategy.h precedent). The
    // queue is the game-state module's GameEventQueue (typedef, BrnRaceCarEntityModuleIO.h:520);
    // the DWARF spells the parameter
    // GameStateModuleIO::GameEventQueue* in the declaration and OutputBuffer_PrePhysics::GameEventQueue*
    // in the definition -- the same 1536/16 queue UpdatePowerParking takes off its output buffer.
    class ActiveRaceCar;
    struct PlayerVehicleControls;
    namespace RaceCarEntityModuleIO { typedef BrnGameState::GameStateModuleIO::GameEventQueue GameEventQueue; }   // DWARF BrnRaceCarEntityModuleIO.h:520

    // DWARF BrnPowerParkingManager.h:48 -- outcome of a completed power-park attempt.
    enum EPowerParkOutcome
    {
        E_PPO_TO_BE_DETERMINED = 0,
        E_PPO_SUCCESS          = 1,
        E_PPO_FAILURE          = 2,
        E_PPO_COUNT            = 3,
    };

    // DWARF BrnPowerParkingManager.h:71. Member order/offsets pinned by the ARTIST asm.
    // X360 byte offsets are noted for provenance only (PC/x64 widths differ once the embedded
    // debug component is accounted for).
    struct PowerParkingManager
    {
        bool              mbPowerParkInProgress;              // 0x00
        EPowerParkOutcome mePowerParkOutcome;                // 0x04
        f32               mfTimeUntilDisplayOutcome;         // 0x08
        s32               miOverallRating;                   // 0x0C

        f32               mfProximityScore;                  // 0x10
        f32               mfRotationScore;                   // 0x14
        f32               mfDistanceScore;                   // 0x18
        f32               mfSpeedScore;                      // 0x1C
        f32               mfPositionAlignmentScore;          // 0x20
        f32               mfAngleAlignmentScore;             // 0x24

        s32               miWeightedDistanceScore;           // 0x28
        s32               miWeightedProximityScore;          // 0x2C
        s32               miWeightedSpeedScore;              // 0x30
        s32               miWeightedRotationScore;           // 0x34
        s32               miWeightedPositionAlignmentScore;  // 0x38
        s32               miWeightedAngleAlignmentScore;     // 0x3C

        Vector3           mvPositionLastFrame;               // 0x40
        Vector3           mvFacingLastFrame;                 // 0x50
        f32               mfLowestSpeedThisPark;             // 0x60

        s32               miContactTrafficCount;             // 0x64
        s32               miNearTrafficCount;                // 0x68
        u32               muNearbyParkedCarCount;            // 0x6C
        u32               muNearbyParkedPlayerCount;         // 0x70

        f32               mfClosestDistanceSq;               // 0x74
        f32               mfSecondClosestDistanceSq;         // 0x78
        f32               mfClosestAngleDiff;                // 0x7C
        f32               mfClosestPerpendicularDist;        // 0x80

        PowerParkingDebugComponent mPowerParkingDebugComponent;  // 0x84 (X360)
        bool              mbDebugForcePowerPark;             // 0x94 (X360)

        // DWARF :75 / :78. Both inlined on the console -- into RaceCarEntityModule::Construct
        // (0x822FDB14 / 0x822FDB1C) and ::Destruct (0x822F3DC0); bodies in the .cpp.
        void Construct();
        void Destruct();
        bool Prepare();
        // DWARF :89. X360 0x822F8400 (crash parity FX-RCEM4 2026-09-24).
        void Update(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType, f32 lfSimTimerStep,
                    ActiveRaceCar* lpPlayerActiveRaceCar, PlayerVehicleControls* lpPlayerControls,
                    RaceCarEntityModuleIO::GameEventQueue* lpEventQueue);
        void ClearData();
        void DetermineOutcome();
        void AddNearTraffic(u32 luEntityId);
        void AddContactTraffic(u32 luEntityId);
        void SetNearbyParkedTrafficData(u32 luNearbyParkedCarCount,
                                        u32 luNearbyParkedPlayerCount,
                                        f32 lfClosestDistanceSq,
                                        f32 lfSecondClosestDistanceSq,
                                        f32 lfClosestAngleDiff,
                                        f32 lfClosestPerpendicularDist);
        // DWARF :115 -- a header inline (no out-of-line symbol; ProcessPowerParking reads +0 twice).
        bool IsPowerParking() const { return mbPowerParkInProgress; }
        void UpdateScoring(f32 lfAngleChange, f32 lfPositionChange, f32 lfCurrentLinearVelocity);
    };

    // ---- the candidacy test (crash parity FX-RCEM4 2026-09-24) -------------------------------------
    // Transcribed from the ARTIST dump of 0x822B1FA0. (A 2026-07 reconstruction had fabricated a body
    // with no dump behind it and was rightly removed; this one is read instruction by instruction.)
    // DWARF BrnPowerParkingManager.h:182 (locals lPlayerToVehicle :184, lfDistanceSq :186,
    // lfPlayerAngle :199, lfTrafficAngle :201). X360 0x822B1FA0 is the ONE out-of-line copy of this
    // header inline; both ends of the Power Parking chain call it with the player's position and
    // direction and one candidate vehicle's:
    //   TrafficEntityModule::GenerateNearbyParkedTrafficOutput  0x8271FB90 (each parked traffic car)
    //   RaceCarEntityModule::ProcessPowerParking                0x822CE0C0 (each other race car)
    // Returns whether the vehicle is within the nearby radius; the caller counts the trues. A vehicle
    // that is the new closest also refreshes the angle and perpendicular-distance measurements.
    inline bool CheckVehicleForPowerPark(Vector3 lPlayerPos, Vector3 lPlayerDir,
                                         Vector3 lVehiclePos, Vector3 lVehicleDir,
                                         f32& lfClosestDistanceSq, f32& lfSecondClosestDistanceSq,
                                         f32& lfClosestAngleDiff, f32& lfClosestPerpendicularDist)
    {
        // The ground-plane distance: height takes no part (0x822B1FE8..0x822B1FFC).
        const Vector3 lPlayerToVehicle = lVehiclePos - lPlayerPos;
        const f32     lfDistanceSq     = lPlayerToVehicle.X() * lPlayerToVehicle.X() + lPlayerToVehicle.Z() * lPlayerToVehicle.Z();

        if (lfDistanceSq <= KF_POWER_PARK_NEARBY_RADIUS * KF_POWER_PARK_NEARBY_RADIUS)   // 225, 0x82018E3C
        {
            if (lfDistanceSq < lfSecondClosestDistanceSq)
            {
                if (lfDistanceSq < lfClosestDistanceSq)
                {
                    lfSecondClosestDistanceSq = lfClosestDistanceSq;
                    lfClosestDistanceSq       = lfDistanceSq;

                    // Heading angles in the ground plane.
                    f32 lfPlayerAngle  = rw::math::vpu::ATan2(lPlayerDir.Z(), lPlayerDir.X());
                    f32 lfTrafficAngle = rw::math::vpu::ATan2(lVehicleDir.Z(), lVehicleDir.X());

                    lfClosestAngleDiff = rw::math::fpu::Abs(lfPlayerAngle - lfTrafficAngle);
                    CGS_ASSERT_AT(lfClosestAngleDiff >= 0.0f && lfClosestAngleDiff <= rw::math::fpu::TWO_PI,
                                  "lfClosestAngleDiff >= 0.0f && lfClosestAngleDiff <= RwMathFPU::TWO_PI", CGS_ARTIST_FILE_BRNPOWERPARKINGMANAGER_H, 205);

                    lfClosestAngleDiff = rw::math::fpu::Min(lfClosestAngleDiff, rw::math::fpu::TWO_PI - lfClosestAngleDiff);
                    CGS_ASSERT_AT(lfClosestAngleDiff >= 0.0f && lfClosestAngleDiff <= rw::math::fpu::PI,
                                  "lfClosestAngleDiff >= 0.0f && lfClosestAngleDiff <= RwMathFPU::PI", CGS_ARTIST_FILE_BRNPOWERPARKINGMANAGER_H, 209);

                    // An antiparallel car counts as aligned.
                    lfClosestAngleDiff = rw::math::fpu::Min(lfClosestAngleDiff, rw::math::fpu::PI - lfClosestAngleDiff);
                    CGS_ASSERT_AT(lfClosestAngleDiff >= 0.0f && lfClosestAngleDiff <= rw::math::fpu::HALF_PI,
                                  "lfClosestAngleDiff >= 0.0f && lfClosestAngleDiff <= RwMathFPU::HALF_PI", CGS_ARTIST_FILE_BRNPOWERPARKINGMANAGER_H, 213);

                    lfClosestPerpendicularDist = BrnMath::GetPointToInfiniteLineDistance(lPlayerPos, lVehiclePos, lVehiclePos + lVehicleDir);
                }
                else
                {
                    lfSecondClosestDistanceSq = lfDistanceSq;
                }
            }
            return true;
        }
        return false;
    }
}

#undef CGS_ARTIST_FILE_BRNPOWERPARKINGMANAGER_H
