#define CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/CrashModule/BrnCrashModule.cpp"
#include "GameSource/World/CrashModule/BrnTrafficCrash.h"
#include "GameSource/World/CrashModule/BrnCrashModule_Constants.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstddef>

namespace BrnWorld
{
    // ARTIST827B1608: owner r4, vehicle r5, float f1 (argument slot r6), bool r7.
    // DecFIGS confirms four explicit arguments; Hex-Rays invented a double and extra integer.
    void TrafficCrash::Construct(s32 liOwner, u16 luVehicleIndex, f32 lfTimeTillClearup, bool lbNetwork)
    {
        CGS_ASSERT_AT(liOwner >= E_ACTIVE_RACE_CAR_INDEX_0, "liOwner >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 211);
        CGS_ASSERT_AT(liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT, "liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 212);
        miOwner = static_cast<s8>(liOwner);
        muVehicleIndex = luVehicleIndex;
        CGS_ASSERT_AT(luVehicleIndex < 600u, "muVehicleIndex < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 216);
        mfTimeTillClearup = lfTimeTillClearup;
        // Two stores, the clear then the unconfirmed-network bit (0x827B16AC..0x827B16C8).
        mxFlags = 0;
        if (lbNetwork)
        {
            mxFlags |= 2;
        }
    }

    // Inlined ARTIST TickCrashes827C6798..827C67C4; DWARF TrafficCrash::Tick(float).
    void TrafficCrash::Tick(f32 lfTimeStep)
    {
        f32 lfTimeToCleanup = mfTimeTillClearup - lfTimeStep;   // :239
        // fcmpu/bgt: unordered also takes the request path, as on the console.
        if (!(mxFlags & 1) && !(lfTimeToCleanup > 0.0f))
        {
            mxFlags |= 1;
            lfTimeToCleanup = KF_MIN_TRAFFIC_OFFSCREEN_TIME_FOR_CLEARUP; // one grace period, never restarted here
        }
        mfTimeTillClearup = lfTimeToCleanup;
    }

    // Inlined ClearupCrashes827CE4E4..827CE518: postpone requested cleanup while visible/near.
    void TrafficCrash::MarkVehicleAsOnscreen()
    {
        CGS_ASSERT_AT(WantsToBeClearedUp(), "WantsToBeClearedUp()", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 264);
        mfTimeTillClearup = KF_MIN_TRAFFIC_OFFSCREEN_TIME_FOR_CLEARUP;
    }

    // DWARF BrnCrashModule.h:130, body BrnCrashModule.cpp:278 (crash parity FX-NETCRASH, G64-D2).
    // No out-of-line X360 symbol; CrashModule::HandleNetworkCrashingTraffic inlines it twice, once
    // on each arm of its new-crashing-traffic loop (0x827CC02C..0x827CC064 and 0x827CC248..
    // 0x827CC284):
    //   lbz 1 ; rlwinm 0,30,30 ; bne   else assert "IsUnconfirmedNetwork()" (:280, non-gating)
    //   stb leConfirmedOwner, 0        miOwner = the confirmed owner
    //   andi. 0xF9 ; ori 4 ; stb 1     mxFlags: drop "unconfirmed" (0x2) and "confirmed" (0x4),
    //                                  then set "confirmed" -- bit 0 (cleanup) is kept
    void TrafficCrash::ConfirmNetworkOwner(EActiveRaceCarIndex leConfirmedOwner)
    {
        CGS_ASSERT_AT(IsUnconfirmedNetwork(), "IsUnconfirmedNetwork()", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 280);
        miOwner = static_cast<s8>(leConfirmedOwner);
        mxFlags = static_cast<u8>((mxFlags & 0xF9u) | 4u);
    }

    // DWARF BrnCrashModule.cpp:295. Expanded in CrashModule::OnContactFromNetworkPlayer (0x827C644C..0x827C6478).
    void TrafficCrash::ResetNetworkTimeout()
    {
        CGS_ASSERT_AT(IsConfirmedNetwork(), "IsConfirmedNetwork()", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 297);
        mfTimeTillClearup = KF_NETWORK_CRASH_TIMEOUT;
    }

    // DWARF BrnCrashModule.h:138, body BrnCrashModule.cpp:310 (crash parity FX-NETCRASH, G64-D2).
    // The network owner stopped sending this wreck: clear it up now. No out-of-line X360 symbol;
    // inlined by CrashModule::HandleNetworkCrashingTraffic's cleared-up loop (0x827CCAA0..
    // 0x827CCAE0):
    //   lbz 1 ; rlwinm 0,29,29 ; bne   else assert "IsConfirmedNetwork()" (:312, non-gating)
    //   stfs f31, 4                     mfTimeTillClearup = flt_820037C8 (x360rd 0xBF800000, -1.0)
    //   ori 1 ; stb 1                   mxFlags |= 1 (WantsToBeClearedUp)
    // Same two stores as OnOwnerDisconnected below, behind the confirmed-only tripwire.
    void TrafficCrash::SetNetworkVehicleClearedUp()
    {
        CGS_ASSERT_AT(IsConfirmedNetwork(), "IsConfirmedNetwork()", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 312);
        mfTimeTillClearup = -1.0f;                                   // flt_820037C8
        mxFlags |= 1;
    }

    void TrafficCrash::OnOwnerDisconnected()
    {
        // ARTIST 0x827CD05C..0x827CD070 expands this diagnostic at line 328.
        CGS_ASSERT_AT(IsConfirmedNetwork() || IsUnconfirmedNetwork(),
                      "IsConfirmedNetwork() || IsUnconfirmedNetwork()", CGS_ARTIST_UNITY_BRNCRASHMODULE_CPP_FILE, 328);
        mfTimeTillClearup = -1.0f;
        mxFlags |= 1;
    }

    void TrafficCrash::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(TrafficCrash, miOwner) == 0), "miOwner @0");
        CGS_STATIC_ASSERT((offsetof(TrafficCrash, mxFlags) == 1), "mxFlags @1");
        CGS_STATIC_ASSERT((offsetof(TrafficCrash, muVehicleIndex) == 2), "muVehicleIndex @2");
        CGS_STATIC_ASSERT((offsetof(TrafficCrash, mfTimeTillClearup) == 4), "mfTimeTillClearup @4");
        CGS_STATIC_ASSERT((sizeof(TrafficCrash) == 8), "TrafficCrash size 8");
    }
}
