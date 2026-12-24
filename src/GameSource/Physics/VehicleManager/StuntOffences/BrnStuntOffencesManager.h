#pragma once

// BrnPhysics::StuntOffencesManager -- the PHYSICS-side stunt/offence detector. One instance lives
// inside the vehicle physics module (owned by VehicleManager). Each frame, for the player's active
// race car it: tracks in-air status (takeoff/landing), integrates body angular velocity into an
// accumulated in-air rotation to score barrel rolls + flat/air spins, classifies clean vs crash and
// "successful" (big-air) landings, scores drifts (time + distance), handbrake turns, and
// tailgating/convoy relationships against the other live cars. It emits two event streams onto the
// GameState GameEventQueue -- in-progress stunts (every frame a stunt is live) and completed stunts
// (one-shot when a stunt finishes) -- consumed by the GameState StuntManager / scoring.
//
// OWNING HOME (this TU). The X360 indexes this class by RAW BYTE OFFSET, so the byte LAYOUT is
// asm-authoritative and is reproduced exactly here; member NAMES/TYPES are from the DecFIGS DWARF
// (BrnStuntOffencesManager.h). Because the compiler reordered the source members, the physical
// layout is expressed with explicit offsets (named members + alignment pads). Every recovered offset
// is pinned by offsetof asserts in the never-called _AssertLayout(); sizeof is pinned to 452.
//
// The class reads the foreign RaceCarPhysics and VehicleDriver records exclusively through the
// exact DecFIGS-declared accessors/members whose inlined Breaker loads attest them. In particular,
// +0x1010 lane 2 is GetTimeDrifting (a genuine VecFloat), +0x6C0 is the splatted scalar speed,
// +0x1340 is GetLinearVelocityDirection, and the driver word at +0xD0 is GetDriverType.

#include "types.hpp"
#include <cstddef>                                                  // offsetof (layout asserts)
#include "BrnCommonTypes.h"                                         // Vector2, Vector3, Matrix44Affine
#include "GameSource/BurnoutConstants.h"                            // EActiveRaceCarIndex
#include "GameSource/Physics/VehicleManager/StuntOffences/BrnStuntOffencesManagerShared.h" // the 3 enums
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnVehicleDriver.h" // Vehicle::VehicleDriver
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"    // CgsModule::VariableEventQueue<1536,16>
#include "GameShared/GameClasses/Containers/CgsBitArray.h"          // CgsContainers::BitArray<8> (live-car bitset)

namespace BrnPhysics { namespace Vehicle { class RaceCarPhysics; struct RaceCarState; } }
namespace BrnGameState { namespace GameStateModuleIO { class GameEventQueue; } } // == VariableEventQueue<1536,16>

namespace BrnPhysics
{
    // [stunt lane 2026-09-06] THE TYPE FORK IS GONE. This used to declare its own
    // `BrnPhysics::RaceCarState` -- a placeholder class in the WRONG namespace that matched
    // nothing in the tree -- so OutputStuntsInProgress could only reach the state through a
    // reinterpret_cast + word-offset memcpys, and its console call site
    // (VehicleManager::WriteOutVehicleStats @0x8263F460, which holds the real
    // BrnPhysics::Vehicle::RaceCarState) had to be parked rather than mint a second cast over
    // the fork. The argument is now the committed struct, forward-declared in its own namespace
    // exactly as nine other consumers already declare it, and the body stores BY NAME.

    class StuntOffencesManager
    {
    public:
        void Construct();                                                                          // @0x825E8C08

        void Update(Vehicle::RaceCarPhysics* lpaRaceCarPhysics,
                    Vehicle::VehicleDriver* lpaRaceCarDrivers,
                    EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                    const CgsContainers::BitArray<8>* lpUsedRaceCars,
                    BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                    f32 lfTimeStep);                                                               // @0x82642408

        // The console's second argument is the VehicleOutputInterface's OWN embedded game-event
        // queue (`addi r5, r19, 0x65F0` at the 0x8263F768 call site), i.e. the same
        // CgsModule::VariableEventQueue<1536,16> the DWARF calls GameEventQueue. Named as that
        // template here so no cast stands between the call site and the body.
        void OutputStuntsInProgress(Vehicle::RaceCarState* lpRaceCarState,
                                    BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue);  // @0x8263B278

        // DWARF-attested
        // (BrnStuntOffencesManager.h:232 `void SetCurrentRaceCarState(BrnPhysics::ECurrentCarState)`),
        // no out-of-line X360 symbol -- the console inlines it. Its one attested emission is inside
        // VehicleManager::ProcessCreateEvents @0x82616C38..0x82616C48, where the newly-created car
        // being the local player's raises E_CURRENT_CAR_STATE_CAR_HAS_BEEN_RESET:
        //     addis r11,r24,1 ; addi r11,r11,-0x5330   ; == &mStuntOffencesManager (this + 44240)
        //     lwz r10,0x28(r11) ; ori r10,r10,0x20 ; stw r10,0x28(r11)
        // +0x28 is muCurrentRaceCarState and 0x20 is that flag -- so the emission is the OR-set,
        // not an assignment. Header-inline here, matching. (The sibling ClearCurrentRaceCarState /
        // UnSetCurrentRaceCarState / GetCurrentRaceCarState the DWARF also lists are left out: no
        // X360 site in scope attests them, per the "gate each DWARF declaration on X360
        // attestation" rule.)
        void SetCurrentRaceCarState(ECurrentCarState leState)
        {
            muCurrentRaceCarState |= static_cast<u32>(leState);
        }

        // DWARF BrnStuntOffencesManager.h:241 `bool GetCurrentRaceCarState(ECurrentCarState)`.
        // Attested inline in CheckForTakenOffLanding @0x825BB0C0: the flag is materialised as a
        // bool (`rlwinm r10,r11,29,31,31`) and compared with true/false (cmplwi 1 / cmplwi 0).
        bool GetCurrentRaceCarState(ECurrentCarState leState)
        {
            return (muCurrentRaceCarState & static_cast<u32>(leState)) != 0;
        }

        // DWARF BrnStuntOffencesManager.h:64 (PS3 line table: body h:364..h:368, ResetStuntStatusInProgress h:493 inside it).
        void ResetInProrgessOutputValues()
        {
            mfInProgressBarrelRollAngle    = 0.0f;
            mfInProgressAirSpinAngle       = 0.0f;
            ResetStuntStatusInProgress();
            mfInProgressHandbreakTurnAngle = 0.0f;
            mfInProgressDriftTime          = 0.0f;
            mfInProgressDriftDistance      = 0.0f;
        }

    private:
        // DWARF BrnStuntOffencesManager.h:96 / :105 / :110 / :115 / :129; the PS3 line table inlines the bodies from h:493, h:382,
        // h:394, h:406 and h:443.
        void ResetStuntStatusInProgress() { muStuntActionInProgress = E_STUNT_ACTION_IN_PROGRESS_CLEAR; }
        void SetCurrentStuntInProgress(EStuntActionInProgress leStunt) { muStuntActionInProgress |= leStunt; }
        void ClearCurrentStuntInProgress(EStuntActionInProgress leStunt) { muStuntActionInProgress &= ~leStunt; }
        void SetCurrentStuntCompleted(EStuntActionComplete leStunt) { muStuntActionComplete |= leStunt; }
        void UnSetCurrentRaceCarState(ECurrentCarState leState) { muCurrentRaceCarState &= ~leState; }

        void SetCurrentCarInAirStatus(Vehicle::RaceCarPhysics* lpRaceCarPhysics, f32 lfTimeStep);   // @0x826135A8
        void CheckForTakenOffLanding(Vehicle::RaceCarPhysics* lpRaceCarPhysics);                    // @0x825BB078
        void UpdateInAirRotations(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                  BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                  f32 lfTimeStep);                                                  // @0x825BB168
        void CheckForRollsAndSpins(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                   BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                   f32 lfTimeStep);                                                 // @0x8263B508
        void CheckForHandBreakTurns(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                    BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                    f32 lfTimeStep);                                                // @0x825E3A38
        void CheckForCleanLanding(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                                  BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                                  f32 lfTimeStep);                                                  // @0x82614580
        void CheckForSuccessfulLanding(Vehicle::RaceCarPhysics* lpRaceCarPhysics, f32 lfTimeStep);  // @0x825BB320
        void CheckForDrift(Vehicle::RaceCarPhysics* lpRaceCarPhysics,
                           BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue,
                           f32 lfTimeStep);                                                         // @0x82613820

        void CheckForConvoy(Vehicle::RaceCarPhysics* lpaRaceCarPhysics,
                            Vehicle::VehicleDriver* lpaRaceCarDrivers,
                            EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                            const CgsContainers::BitArray<8>* lpUsedRaceCars, f32 lfTimeStep);      // @0x82628EC8
        s32  GetTailgaterIndex(EActiveRaceCarIndex leActiveRaceCarIndex,
                               Vehicle::RaceCarPhysics* lpaRaceCarPhysics,
                               Vehicle::VehicleDriver* lpaRaceCarDrivers,
                               const CgsContainers::BitArray<8>* lpRaceCarsToCheck);                // @0x82613F68
        s32  GetTailgateeIndex(EActiveRaceCarIndex leActiveRaceCarIndex,
                               Vehicle::RaceCarPhysics* lpaRaceCarPhysics,
                               Vehicle::VehicleDriver* lpaRaceCarDrivers,
                               const CgsContainers::BitArray<8>* lpRaceCarsToCheck);                // @0x82613960
        // @0x825BB290; not static: the callers pass `this` in r3 (0x82613D24, 0x82614344).
        bool IsWithinTailgatingCone(Vector3 lvForward, Vector3 lvFrom, Vector3 lvTo);

        // [stuntair] witness -- NOT IN THE X360 BINARY, opt-in on BRN_ROLL_PROBE=1, read-only.
        // Prints the CONSOLE'S OWN barrel-roll/air-spin quantities (the accumulator this class
        // integrates and the completion flags CheckForRollsAndSpins raises) plus the decomposition
        // of why a crash never scores one. Full banner at the definition.
        // DELETE-WHEN the barrel-roll frequency question is closed and banked.
        void StuntProbe(Vehicle::RaceCarPhysics* lpCar, f32 lfTimeStep);

        // @0x825C2D80. DWARF h:100; the PS3 line table inlines the body from h:341..h:350.
        void ResetCompleteOutputValues()
        {
            mfCompletedBarrelRollAngle    = 0.0f;
            mbSuccessfulLanding           = false;   // +0xAE
            mfCompletedAirSpinAngle       = 0.0f;
            mbConvoyComplete              = false;   // +0x1A8
            mfCompletedHandbreakTurnAngle = 0.0f;
            miCompletedBarrelRolls        = 0;       // +0x19C
            mfCompletedDriftTime          = 0.0f;
            miCompletedAirSpinTurns       = 0;       // +0x1AC
            mfCompletedDriftDistance      = 0.0f;
            miCompletedConvoyCount        = 0;       // +0x184
            mfCompletedAir                = 0.0f;
            mfCompletedAirDistance        = 0.0f;
            // the 3 parallel completed-tailgate arrays + flag (ARTIST's loop base this+0x13C = the middle array, which the XDK
            // takes when the stores are written in memory order A, B, C; A is the -1 seed ARTIST stores with `stw`
            // (li r7,-1 at 0x825C2D90, stw -0x20(r11) at 0x825C2DD0), so it is an integer array, not a float one).
            for (s32 li = 0; li < 8; ++li)
            {
                maCompletedTailgateA[li] = -1;   // asm stw -1 (0x825C2DD0)
                maCompletedTailgateB[li] = 0.0f;
                maCompletedTailgateC[li] = 0.0f;
                maCompletedTailgateFlag[li] = 0;
            }
            muStuntActionComplete = 0;
        }
        void OutputStuntsCompleted(BrnGameState::GameStateModuleIO::GameEventQueue* lpGameEventQueue); // @0x8263B3E8

        static void _AssertLayout();   // never called; pins offsets

        // ==========================================================================================
        // LAYOUT -- byte offsets are asm-proven (see the per-member // +0x.. note). Vector3/Vector2 are
        // 16-byte SIMD registers. Named members sit at their console offsets; `mPadNNNN[]` runs bridge
        // the holes the compiler left between reordered members so each named field lands exactly.
        // ==========================================================================================

        Vector3   mvCurrentInAirRotations;      // +0x000  integrated body angular velocity while airborne (.y spin axis, .z roll axis)
        Vector3   mvStuntRollInProgress;        // +0x010  running roll/spin angle accumulator this airborne pass
        f32       mfTimeInTheAirSoFar;          // +0x020  seconds airborne this jump
        f32       mfLastAirTime;                // +0x024  air time of the last completed jump
        u32       muCurrentRaceCarState;        // +0x028  ECurrentCarState bitfield
        u32       muStuntActionInProgress;      // +0x02C  EStuntActionInProgress bitfield
        u32       muStuntActionComplete;        // +0x030  EStuntActionComplete bitfield
        u8        mPad0034[0x040 - 0x034];      // align to the +0x40 Vector3
        Vector3   mvRaceCarPositionLastFrame;   // +0x040  car flattened position/at-vector last frame (handbrake bearing)
        f32       mfBearingLastFrame;           // +0x050  car heading last frame (atan2 of at-vector)
        f32       mfHandBreakAngleSoFar;        // +0x054  accumulated handbrake-turn angle (deg)
        f32       mfHandBrakeStabiliseTime;     // +0x058  stable-hold timer after a handbrake turn
        bool      mbHandbreakTurnAttempting;    // +0x05C  a handbrake turn is being tracked
        u8        mPad005D[0x060 - 0x05D];      // align to the +0x60 Vector3
        Vector3   mvTakeOffVector;              // +0x060  flattened car heading at takeoff (clean-landing compare)
        Vector3   mvLandingVector;              // +0x070  flattened landing heading (clean-landing compare)
        bool      mbKeepCheckingForCleanLanding;// +0x080  clean-landing geometry check armed
        u8        mPad0081[0x084 - 0x081];      // align to +0x84 float
        f32       mfCleanLandingCheckTimeSoFar; // +0x084  time spent in the clean-landing window
        u8        mPad0088[0x090 - 0x088];      // gap to the +0x90 Vector2
        Vector2   mvPositionAtTakeoff;          // +0x090  flattened car position at takeoff (jump-distance origin)
        f32       mfDistanceInAirSoFar;         // +0x0A0  horizontal distance travelled this jump (m)
        f32       mfDistanceOfLastJump;         // +0x0A4  distance of the last completed jump (m)
        f32       mfSuccesssfulLandingCheckTimeSoFar; // +0x0A8  big-air landing-check countdown (>=0 while armed)
        bool      mbKeepCheckingForSuccessfulLanding; // +0x0AC  big-air "successful landing" check armed
        bool      mbInAirLastFrame;             // +0x0AD
        bool      mbSuccessfulLanding;          // +0x0AE  a successful landing fired this frame
        bool      mbTookOffInReverse;           // +0x0AF  car left the ground travelling backwards
        bool      mbWasDriftingLastFrame;       // +0x0B0  a drift was live last frame
        u8        mPad00B1[0x0B4 - 0x0B1];      // align to +0xB4 float
        f32       mfTimeDriftingLastFrame;      // +0x0B4  drift time accumulated last frame

        // ---- per-link convoy slots: 3 parallel f32[8] @ +0xB8 / +0xD8 / +0xF8. Construct's stride-4
        //      loop base = this+0xD8, writing *v7 (+0xD8 timer, zero), v7[8] (+0xF8 dist2, zero), and
        //      *(v7-8) (+0xB8 dist, NaN == "no link this slot"). The convoy code fills these per link.
        s32       maConvoyDistance[8];          // +0x0B8  active race car index of each convoy link (-1 == no link; `stw` 0x825E8CB4)
        f32       maConvoyTimer[8];             // +0x0D8  per-link convoy timer  (loop base; zero-seeded)
        f32       maConvoyDistance2[8];         // +0x0F8  per-link convoy second distance (zero-seeded)
        s32       miConvoyCount;                // +0x118  live convoy chain length (abuts maConvoyDistance2)

        // ---- COMPLETED-stunt output block. ResetCompleteOutputValues stride-4 loop base = this+0x13C:
        //      *v2 (+0x13C), *(v2-8) (+0x11C, NaN), v2[8] (+0x15C), flag byte @ this+0x17C+i.
        s32       maCompletedTailgateA[8];      // +0x11C  seeded -1
        f32       maCompletedTailgateB[8];      // +0x13C  zero-seeded (loop base)
        f32       maCompletedTailgateC[8];      // +0x15C  zero-seeded
        u8        maCompletedTailgateFlag[8];   // +0x17C  per-link complete flag
        s32       miCompletedConvoyCount;       // +0x184  completed convoy length
        f32       mfCompletedBarrelRollAngle;   // +0x188  total barrel-roll angle (deg)
        f32       mfCompletedAirSpinAngle;      // +0x18C  total air-spin angle (deg)
        f32       mfCompletedHandbreakTurnAngle;// +0x190  handbrake-turn angle (deg)
        f32       mfCompletedDriftTime;         // +0x194  drift duration (s)
        f32       mfCompletedDriftDistance;     // +0x198  drift distance (m)
        s32       miCompletedBarrelRolls;       // +0x19C  whole barrel rolls counted
        f32       mfCompletedAir;               // +0x1A0  air time (s)
        f32       mfCompletedAirDistance;       // +0x1A4  jump distance (m)
        bool      mbConvoyComplete;             // +0x1A8  the convoy fully broke this frame (Reset clears; event byte v25)
        u8        mPad01A9[0x1AC - 0x1A9];      // align to +0x1AC
        s32       miCompletedAirSpinTurns;      // +0x1AC  whole air-spin turns (Reset clears; abuts +0x1B0)

        f32       mfInProgressBarrelRollAngle;  // +0x1B0
        f32       mfInProgressAirSpinAngle;     // +0x1B4
        f32       mfInProgressHandbreakTurnAngle;// +0x1B8
        f32       mfInProgressDriftTime;        // +0x1BC
        f32       mfInProgressDriftDistance;    // +0x1C0

        // DWARF BrnStuntOffencesManager.h:260..:271 (values: BrnStuntOffencesManager.cpp).
        static const f32 KF_MIN_TIME_IN_THE_AIR;
        static const f32 KF_MIN_ANGLE_FOR_AIR_SPIN;
        static const f32 KF_MIN_ANGLE_FOR_BARREL_ROLL_COMPLETED;
        static const f32 KF_MIN_ANGLE_FOR_BARREL_ROLL_IN_PROGRESS;
        static const f32 KF_MAX_HANDBREAK_HOLD_TIME;
        static const f32 KF_MIN_FOR_HANDBREAK_TURN;
        static const f32 KF_HANDBRAKE_STABLE_END_TIME;
        static const f32 KF_MAX_TIME_FOR_CLEAN_LANDING_CHECK;
        static const f32 KF_MAX_TIME_FOR_SUCCESSFUL_LANDING_CHECK;
        static const f32 KF_MAX_ANGLE_FOR_CLEAN_LANDING;
        static const f32 KF_MIN_AMOUNT_AIR_TIME_FOR_CLEAN_LANDING;
        static const f32 KF_MIN_AMOUNT_AIR_TIME_FOR_SUCCESSFUL_LANDING;
    };
}
