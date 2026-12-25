#define CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/CrashModule/BrnCrashModule.cpp"
#include "GameSource/World/CrashModule/BrnRaceCarCrash.h"
#include "GameSource/World/CrashModule/BrnCrashModule_Constants.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/BurnoutConstants.h"              // E_ACTIVE_RACE_CAR_INDEX_COUNT

#include "rw/math/vpu/vector3_operation.h"           // Magnitude
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"  // Abs<float>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint (opt-in witness)

#include <cmath>                                      // fabsf
#include <cstdlib>                                    // std::getenv (opt-in witness)

#include <cstddef>   // offsetof

// BrnWorld::RaceCarCrash accessors, reconstructed from BURNOUT_X360_ARTIST.XEX
// (semantic parity, not byte match). Both live in World/CrashModule/BrnCrashModule.cpp.

namespace BrnWorld
{
    // GetOwner @ 0x827B1538
    //   ld    r11, 0(this)        ; read the 64-bit mRaceCarVolumeInstanceId
    //   srdi  r11, r11, 32        ; take the HIGH dword (embedded entity word)
    //   extrwi r11, r11, 14, 8    ; extract the 14-bit entity index (bit 8 big-endian == [10..23])
    //   cmplwi r11, 8 / blt ...   ; assert index < E_ACTIVE_RACE_CAR_INDEX_COUNT (8), non-gating
    //   ...re-read + re-extract -> r3 (returns the index even when the assert tripped)
    // (BrnCrashModule.cpp:174). The 14-bit extraction is exactly
    // VolumeInstanceId::GetEntityIDEntityIndex() (the canonical accessor the assert message names);
    // reuse it instead of open-coding the shift/mask.
    EActiveRaceCarIndex RaceCarCrash::GetOwner() const
    {
        // ARTIST reads the id again for the return (0x827B1580..0x827B1588): no local.
        CGS_ASSERT_AT(mRaceCarVolumeInstanceId.GetEntityIDEntityIndex() < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "mRaceCarVolumeInstanceId.GetEntityIDEntityIndex() < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 174);
        return static_cast<EActiveRaceCarIndex>(mRaceCarVolumeInstanceId.GetEntityIDEntityIndex());
    }

    // SetSecondsBeforeCleanup @ 0x827B15A0
    //   fmr   f31, f1             ; lfSeconds
    //   lfs   f0, flt_82001CC0    ; 0.0f
    //   fcmpu f31, f0 / bgt ...   ; assert lfSeconds > 0.0f (non-gating)  (BrnCrashModule.cpp:194)
    //   stfs  f31, 0xC(this)      ; mfSecondsBeforeCleanup = lfSeconds  (a 32-bit float store)
    // The Hex-Rays `double a2 ... *(this+12) = a2` is the f32 store (`stfs`, not `stfd`) the asm
    // performs -- the value is held/compared/stored as a single-precision float.
    void RaceCarCrash::SetSecondsBeforeCleanup(f32 lfSeconds)
    {
        CGS_ASSERT_AT(lfSeconds > 0.0f,
            "lfSeconds > 0.0f",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                "../World/CrashModule/BrnCrashModule.cpp", 194 /* ARTIST 0x827B15D4 */);

        mfSecondsBeforeCleanup = lfSeconds;   // stfs @0xC
    }

    // ============================================================================================
    // Construct @ 0x827B14A0
    //
    //   0x827B14C4  rldicl/rlwinm ...             -- the entity-TYPE byte of the id's high word
    //   0x827B14CC  cmplwi cr6, r11, 1            -- assert owner == E_ENTITYTYPE_RACECAR (1)
    //               FireAssert(..., BrnCrashModule.cpp:79) -- NON-GATING, execution continues
    //   0x827B14F8  stfs f31, 0xC(this)           -- mfSecondsBeforeCleanup = lfSeconds
    //   0x827B14FC  std  r30, 0(this)             -- mRaceCarVolumeInstanceId (one 64-bit store)
    //   0x827B1500  lfs  f0, 0x1CC0(r11 == 0x8200)-- flt_82001CC0; READ FROM THE IMAGE == 0.0f
    //   0x827B1508  stfs f0, 8(this)              -- mfTimeCrashing   = 0.0f
    //   0x827B150C  stfs f0, 0x10(this)           -- mfTimeStationary = 0.0f
    //   0x827B1510  stb  r11(0), 0x14(this)       -- miNumTimeExtensionsDone = 0
    //   0x827B1514  stb  r11(0), 0x15(this)       -- mbHasBeenSkipped = 0
    //
    // The store ORDER is the compiler's, not the source's; what is load-bearing is the set of
    // fields and their values. Note the countdown is stored through the raw member here, NOT via
    // SetSecondsBeforeCleanup -- the console emits a plain `stfs` with no `lfSeconds > 0.0f`
    // tripwire, so adding one would invent an assert the console does not have.
    // ============================================================================================
    void RaceCarCrash::Construct(CgsSceneManager::VolumeInstanceId lRaceCarVolumeInstanceId,
                                 f32 lfSeconds)
    {
        // 1u == BrnWorld::E_ENTITYTYPE_RACECAR (the enum has no home in this tree; every other
        // consumer spells it the same way -- see BrnVehicleManager.h:2655).
        CGS_ASSERT_AT(lRaceCarVolumeInstanceId.GetEntityIDOwner() == 1u,
                   "lRaceCarVolumeInstanceId.GetEntityIDOwner() == E_ENTITYTYPE_RACECAR", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 79);   // ARTIST li r5,0x4F

        // Member declaration order (DWARF BrnCrashModule.h:89..:94): ARTIST's stores group the
        // floats before the two byte stores (0x827B14F8..0x827B1514).
        mRaceCarVolumeInstanceId = lRaceCarVolumeInstanceId;
        mfTimeCrashing           = 0.0f;
        mfSecondsBeforeCleanup   = lfSeconds;
        mfTimeStationary         = 0.0f;
        miNumTimeExtensionsDone  = 0;
        mbHasBeenSkipped         = false;
    }

    // Tick @ 0x827BF0B8 (DWARF BrnCrashModule.cpp:106). lbPlayerPressingBoost and lbIsInAGameMode are
    // passed by TickCrashes and never read here.
    void RaceCarCrash::Tick(f32 lfSimTimeStep,
                            const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                            bool lbPlayerPressingBoost,
                            s32 liMaxExtensions,
                            bool lbExtensionsAllowed,
                            bool lbIsPlayerCrash,
                            bool lbIsInAGameMode,
                            bool* lpbNeedToSendCrashFinishingMessage)
    {
        f32  lfTimeBeforeTick = mfSecondsBeforeCleanup;
        bool lbEndThresholdPassedThisFrame;
        bool lbTimeExtendedThisFrame = false;

        CGS_ASSERT_AT(lpActiveRaceCarInterface, "lpActiveRaceCarInterface", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 112);

        mfSecondsBeforeCleanup -= lfSimTimeStep;
        lbEndThresholdPassedThisFrame = mfSecondsBeforeCleanup < KF_CRASH_TIME_ENDING_THRESHOLD && lfTimeBeforeTick >= KF_CRASH_TIME_ENDING_THRESHOLD;

        EActiveRaceCarIndex leCrashOwner = GetOwner();
        if (lbExtensionsAllowed && lpActiveRaceCarInterface->GetPlayerActiveRaceCarIndex() == leCrashOwner)
        {
            f32 lfPlayerCarSpeed  = rw::math::vpu::Abs(lpActiveRaceCarInterface->GetRaceCarState(leCrashOwner)->mfSpeedMPH);
            f32 lfAngularVelocity = rw::math::vpu::Magnitude(lpActiveRaceCarInterface->GetRaceCarState(leCrashOwner)->mAngularVelocity);

            mfTimeCrashing   += lfSimTimeStep;
            mfTimeStationary += lfSimTimeStep;

            if (lfPlayerCarSpeed > KF_MIN_SPEED_FOR_CRASH_TIME_EXTENSION || lfAngularVelocity > KF_MIN_ANGULAR_SPEED_TIME_EXTENSION)
            {
                mfTimeStationary = 0.0f;
            }

            if (lbEndThresholdPassedThisFrame && miNumTimeExtensionsDone < liMaxExtensions && mfTimeStationary < KF_MAX_CAR_IDLE_TIME_FOR_CRASH_EXTENSION)
            {
                SetSecondsBeforeCleanup(KF_TIME_EXTENSION_SECONDS);
                ++miNumTimeExtensionsDone;
                lbTimeExtendedThisFrame = true;
            }
        }

        *lpbNeedToSendCrashFinishingMessage = !lbTimeExtendedThisFrame && lbEndThresholdPassedThisFrame && lbIsPlayerCrash;
    }

    // Layout pins (X360 accessor store offsets/widths).
    // DWARF BrnCrashModule.cpp:166. Expanded in CrashModule::OnContactFromNetworkPlayer (0x827C63B4: lfs 0x820CA5A8 ; stfs 0xC). It stands
    // here, not in that caller's file, because the unit's first 20.0f comes from it: ARTIST reads every later 20.0f from 0x820CA5A8.
    void RaceCarCrash::ResetNetworkTimeout()
    {
        mfSecondsBeforeCleanup = KF_NETWORK_CRASH_TIMEOUT;
    }

    void RaceCarCrash::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(RaceCarCrash, mRaceCarVolumeInstanceId) == 0),    "mRaceCarVolumeInstanceId @0");
        CGS_STATIC_ASSERT((offsetof(RaceCarCrash, mfSecondsBeforeCleanup)   == 0xC),  "mfSecondsBeforeCleanup @0xC");
        // [crash exit 2026-08-25] the four newly-named interior fields, each pinned by the
        // Construct/Tick store offsets quoted in the header.
        CGS_STATIC_ASSERT((offsetof(RaceCarCrash, mfTimeCrashing)           == 0x8),  "mfTimeCrashing @0x8 (Construct stfs 8)");
        CGS_STATIC_ASSERT((offsetof(RaceCarCrash, mfTimeStationary)         == 0x10), "mfTimeStationary @0x10 (Construct stfs 0x10)");
        CGS_STATIC_ASSERT((offsetof(RaceCarCrash, miNumTimeExtensionsDone)  == 0x14), "miNumTimeExtensionsDone @0x14 (Construct stb 0x14)");
        CGS_STATIC_ASSERT((offsetof(RaceCarCrash, mbHasBeenSkipped)            == 0x15), "mbHasBeenSkipped @0x15 (Construct stb 0x15)");
        // sizeof pin: the Array<RaceCarCrash,8> stride asm (index*24, count word @ +0xC0 == 8*24)
        // proves the element is 24 bytes wide (see BrnRaceCarCrash.h SIZE banner).
        CGS_STATIC_ASSERT((sizeof(RaceCarCrash) == 24), "sizeof RaceCarCrash == 24 (Array<,8> stride)");
    }
}
