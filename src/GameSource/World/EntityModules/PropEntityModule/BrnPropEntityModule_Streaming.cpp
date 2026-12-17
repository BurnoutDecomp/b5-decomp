// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModule_Streaming.cpp
//
// BrnWorld::PropEntityModule -- the PROP STREAMING half of the module: the per-frame
// state machine that decides which prop zones should be resident, requests the missing
// zones' instance data from the GameData module, and drives PropZoneManager's
// LoadZone/UnloadZone (the spawner landed in BrnPropZoneManager.cpp).
//
// Landed 2026-08-12 (prop-spawn wave, phase 2, agent B2). Sibling TU of
// BrnPropEntityModule.cpp (lifecycle, agent B1) and BrnPropEntityModule_Render.cpp
// (dispatch, agent B3); all three define members of the ONE class declared in
// BrnPropEntityModule.h.
//
// Functions in this TU (X360 BURNOUT_X360_ARTIST.XEX):
//   PropEntityModule::UpdateInstanceStreaming  @0x82308330  (1007 insns)  the state machine
//   PropEntityModule::GenerateTargetList       @0x822DA730  (  63 insns)
//   PropEntityModule::LoadZone                 @0x823035D0  ( 112 insns)
//   PropEntityModule::UnloadZone               @0x82306FD0  (  99 insns)
//   PropEntityModule::ResetProps               (header inline; see its banner)
//
// PARKED (declared in BrnPropEntityModule.h, deliberately NOT bodied here) -- see the
// PARK LIST at the bottom of this banner.
//
// ---- THE STATE MACHINE ------------------------------------------------------------
// One call per frame from PreSceneUpdate @0x82309A40:
//     UpdateInstanceStreaming( lpInput->GetPropInstancesNeededForZoneQueue(),
//                              lpInput->miPlayerZoneNumber,     // the +0x788 word
//                              lpOutput );
//
//   [A] meStreamingMode == E_RESET_UNLOADING -> HARD RESET, in place:
//         log "RESETTING ALL PROPS\n", drop every serialiser zone record (unless the
//         replay is playing back), PropZoneManager::RemoveAllPropsAndParts, then
//         meStreamingMode = E_STREAM, mLoadedZones.Clear(), muNumberOfLoadedZones = 0,
//         maRecentlyBrokenProps.Clear().  Falls straight through into [B].
//
//   [B] GenerateTargetList -> lTargetList (see that function; in E_STREAM it is the
//       set of zone ids the world module said it NEEDS this frame).
//
//   [C] tripwire: every zone in mLoadedZones must really be loaded in the zone manager.
//
//   [D] lUnload = mLoadedZones \ lTargetList.  If NON-EMPTY: unload exactly ONE
//       zone (element [0]) inside the miUnloadingPM perf monitor and RETURN. Nothing
//       loads on a frame that unloads -- at most one zone transition per frame.
//
//   [E] lLoad = lTargetList \ mLoadedZones.
//       mbStreamingSettled = ( lUnload and lLoad are empty )   <-- the X360-only byte at
//       +0xD3204 that PrepareForReplay / RestoreFromReplay gate on. This is the ONLY
//       writer, which is what attests B1's descriptive name.
//
//   [F] if liPlayerZoneNumber is a real zone AND it is not loaded yet -> try to request THAT
//       zone's instances (the player's own zone jumps the queue) and stop.
//       Otherwise -> walk lLoad in order and request the FIRST zone that is
//       ready, then stop. At most ONE GetPropInstances request is issued per frame.
//
//   A request is "ready" only when   !mabWaitingForInstances.IsBitSet( zone )
//                              and    mabLoadedWorldGraphics.IsBitSet( zone )
//   -- i.e. we are not already waiting on that zone, and the world graphics for it are
//   resident (PreSceneUpdate sets mabLoadedWorldGraphics from the world module's
//   PropGraphicsLoaded events). Issuing the request SETS mabWaitingForInstances; the
//   reply (GameData event type 62, "PRP_INST_<zone>") is drained by PreSceneUpdate,
//   which calls LoadZone and clears the bit.
//
// ---- LAYOUT DISCIPLINE -------------------------------------------------------------
// Not one console byte offset appears in the code below; every access is by named
// member. The offset -> member decode used to READ the asm is recorded per function.
//
// ---- PARK LIST (no body here; reason each) -----------------------------------------
//  * PropEntityModule::PreSceneUpdate @0x82309A40 (2289 insns) -- PARKED. It is a TU of
//    its own, and it cannot be bodied from this lane: it needs ~10 accessors/members that
//    do not exist on PropEntityIO::InputBuffer_PreScene yet (the three input queues
//    @0x822B90A8 / 0x822B9150 / 0x822B91F8, the +0x6F0 player position, the +0x700..0x77F
//    8-entry race-car velocity array, the +0x788 player zone number, the +0x78C player
//    index, the +0x793/+0x794 crashing/wrecked bytes, and the +0x780 hit-props word
//    retyped to a `const HitPropsBitArray*`), and its remaining legs pull in
//    PropCellManager contact generation, Nicotine::DMixIO and BrnGui::OverheadSignScore.
//    The full decode is in the agent report -- inventing it here would be fabrication.
//  * PropEntityModule::BreakPropIntoParts @0x822FB000 (168 insns) -- PARKED. Physical /
//    breakable props are explicitly out of scope for this wave, and the body needs
//    PropEntityInstance::GetState/SetState, PropVolumeInstanceID::SetPropEntityId,
//    PropEntityID::SetPartIndex and PropCellManager::{Remove,Add}Prop*ContactGeneration,
//    none of which are declared in the committed headers this lane may touch.
//  * PropEntityModule::UpdateProps @0x822FB2A0 (148 insns) -- PARKED. Same wave scope,
//    plus it calls PropZoneManager::UpdateAnimation, which the committed
//    BrnPropZoneManager.h does not declare (and this lane must not edit it), and its
//    `lpUpdatePropEventQueue` parameter is still a `const void*` placeholder.
// ============================================================================

// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. PropEntityModule::UpdateInstanceStreaming 0x82308330): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#define CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/PropEntityModule/BrnPropEntityModule.cpp"
#include "BrnPropEntityModule.h"

#include "BrnPropEntityModuleIO.h"   // PropEntityIO::OutputBuffer_PreScene
#include "BrnPropZoneManager.h"      // PropZoneManager, KU_MAX_ZONES
#include "SharedIO/BrnPropGraphicsAndZoneEvents.h"   // PropInstancesNeededForZoneEvent

#include "GameShared/GameClasses/Core/CgsAssert.h"                       // CGS_ASSERT
#include "GameShared/GameClasses/Containers/CgsSet.h"                    // ::Set<T,N>
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                 // CgsModule::EventQueue
#include "GameShared/GameClasses/Development/Log/CgsLog.h"               // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // PerfMonCpu::Start/StopMonitor
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"        // RequestInterface<1024>::GetPropInstances
#include "GameSource/Replays/Serialisers/BrnReplayPropEntitySerialiser.h" // PropEntitySerialiser
#include "SharedClasses/Physics/Props/BrnPhysicsPropZoneData.h"          // PropZoneData::GetZoneId
#include "SharedClasses/Physics/Props/BrnPropPhysicsDataHeader.h"        // PropPhysicsDataHeader (ResourcePtr<T>)

namespace BrnWorld
{
    namespace
    {
        // ⭐ 2026-08-12 (agent B5): the file-local `AsNeededQueue()` re-typing helper that
        // stood here is GONE. It existed only because BrnPropEntityModule.h modelled the
        // "prop instances needed for zone" queue as an incomplete forward-declared class;
        // that declaration now names the real instantiation
        // (PropEntityModule::PropInstancesNeededForZoneQueue ==
        //  CgsModule::EventQueue<PropEntityIO::PropInstancesNeededForZoneEvent,30>), so the
        // parameter arrives already typed and the reinterpret_cast is unnecessary.

        // The pre-scene output buffer models its interface members as opaque sized spans
        // (BrnPropEntityModuleIO.h owns that decision, and it is another group's file).
        // Re-type the handle exactly the way BrnPropEntityModule.cpp and
        // BrnPropCellManager.cpp already do -- same idiom, same reason.
        BrnResource::GameDataIO::RequestInterface<1024>*
        GetGameDataRequestInterface(PropEntityIO::OutputBuffer_PreScene* lpOutput)
        {
            return reinterpret_cast<BrnResource::GameDataIO::RequestInterface<1024>*>(
                lpOutput->GetResourceRequestInterface());
        }

        // GetPropInstances' two literal arguments at both X360 call sites
        // (`li r5,0 ; mr r6,zone ; li r7,3`): event id 0, resource pool 3.
        const s32 KI_PROP_INSTANCES_EVENT_ID = 0;
        const s32 KI_PROP_INSTANCES_POOL_ID  = 3;

        // BrnPhysics::Props::KU_MAX_LOADED_ZONES -- the number of prop-pool zone slots.
        // Pinned by LoadZone's own tripwire (`cmplwi r10, 9 ; ble` guarding
        // "muZonesLoaded <= BrnPhysics::Props::KU_MAX_LOADED_ZONES") and equal to
        // PropZoneManager::KU_NUM_ZONE_SLOTS / PropSerialiserFrame::KU_MAX_LOADED_ZONES.
        const u32 KU_MAX_LOADED_ZONES = 9;

        // UpdateInstanceStreaming's "no priority zone this frame" sentinel
        // (`cmpwi cr6, r23, -1 ; beq` at 0x82308938).
        const s32 KI_NO_PRIORITY_ZONE = -1;

        // ---- value tripwires for the facts this TU relies on -------------------------
        // (Nothing here keys on a byte offset; these pin the SHAPES the bodies assume.)
        CGS_STATIC_ASSERT((sizeof(PropEntityIO::PropInstancesNeededForZoneEvent) == 2),
                      "PropInstancesNeededForZoneEvent is the bare u16 zone id");
        CGS_STATIC_ASSERT((PropEntityModule::PropInstancesNeededForZoneQueue::KI_LENGTH == 30),
                      "EventQueue<PropInstancesNeededForZoneEvent,30> (producer's typedef)");
        CGS_STATIC_ASSERT((PropEntityModule::KI_ZONE_SET_SIZE == 15),
                      "Set<u16,15> -- the X360 SetDifference<15,15> instantiation");
        CGS_STATIC_ASSERT((KU_MAX_ZONES == 500),
                      "the 0x1F4 bound every zone-index tripwire in this TU quotes");
        CGS_STATIC_ASSERT((KU_NUM_ZONE_SLOTS == KU_MAX_LOADED_ZONES),
                      "one prop-pool slot per simultaneously-loaded zone");
    }

    // ========================================================================
    // PropEntityModule::GenerateTargetList   @ 0x822DA730   (63 insns)
    // ------------------------------------------------------------------------
    // Build the set of prop zones that SHOULD be resident this frame, and advance the
    // two "reset" states once everything has finished unloading.
    //
    // Offset decode (console, provenance only): r3+0xD3200 == meStreamingMode (the
    // switch selector, a real 6-entry jump table at jpt_822DA774), r3+0xD320C ==
    // muNumberOfLoadedZones, `stw 0, 0x20(r5)` == lOutTargetList.Clear() (Set<u16,15>'s
    // muLength sits past the 15 u16 elements + 2 bytes of pad), `lwz 8(r4)` ==
    // BaseEventQueue::miLength.
    //
    // NOTE the clear happens BEFORE the switch, so E_DONT_STREAM /
    // E_REQUESTING_PROFILE_DATA / E_WAITING_FOR_PROFILE_DATA all yield an EMPTY target
    // set -- which is what makes UpdateInstanceStreaming drain every loaded zone one per
    // frame in those states. That is deliberate, not a missing case.
    // ========================================================================
    void PropEntityModule::GenerateTargetList(
            const PropInstancesNeededForZoneQueue* lpTargetInstancesQueue,
            PropZonesSet& lOutTargetList )
    {
        // DecFIGS BrnPropEntityModule.cpp:884 / :885 / :886.
        const PropEntityIO::PropInstancesNeededForZoneEvent* lpTargetInstancesEvent;
        s32 liNeededZones;
        s32 liIndex;

        lOutTargetList.Clear();

        switch ( meStreamingMode )
        {
        case E_STREAM:
            liNeededZones = lpTargetInstancesQueue->GetLength();

            for ( liIndex = 0; liIndex < liNeededZones; ++liIndex )
            {
                lpTargetInstancesEvent = &lpTargetInstancesQueue->GetEvent( liIndex );
                lOutTargetList.Insert( lpTargetInstancesEvent->GetZone() );
            }
            break;

        // Nothing is wanted in these three -- the target set stays empty.
        case E_DONT_STREAM:
        case E_REQUESTING_PROFILE_DATA:
        case E_WAITING_FOR_PROFILE_DATA:
            break;

        // "Unload everything, then resume streaming."
        case E_RESET_UNLOADING:
            if ( muNumberOfLoadedZones == 0 )
            {
                meStreamingMode = E_STREAM;
            }
            break;

        // "Unload everything, then go and fetch the profile's prop progression."
        case E_RESET_UNLOADING_FOR_PROFILE:
            if ( muNumberOfLoadedZones == 0 )
            {
                meStreamingMode = E_REQUESTING_PROFILE_DATA;
            }
            break;

        default:
            CGS_FAIL_AT( "Bad streaming state\n" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 967);   // BrnPropEntityModule.cpp:967
            break;
        }
    }

    // ========================================================================
    // PropEntityModule::LoadZone   @ 0x823035D0   (112 insns)
    // ------------------------------------------------------------------------
    // The module-level wrapper around PropZoneManager::LoadZone (the real spawner):
    // bookkeeping + the replay record, then hand the zone to the manager with the
    // player's position so it can apply the "don't pop a prop on top of the player"
    // gate, and finally remember the zone as loaded.
    //
    // Offset decode (console, provenance only): r29+0x280 == mZoneManager,
    // r29+0xD3180 == mPropEntitySerialiser (`lwz 0(...)` == BaseSerialiser::meMode; the
    // 4/5/6 test is IsPlaying @0x821F3440 verbatim, inlined twice), r29+0xD320C ==
    // muNumberOfLoadedZones, r29+0xD3220 == mPlayerPosition (`lvx128 v127` -> LoadZone's
    // v1), r29+0xCDD88 == mpPropPhysicsDataHeader (`sub_822CA1E8` ==
    // ResourcePtr<T>::GetMemoryResource), r29+0xD337C == mLoadedZones, and
    // `lhz 0x18(r28)` == PropZoneData::GetZoneId().
    // ========================================================================
    void PropEntityModule::LoadZone( PropZoneData* lpZoneData,
                                     PropEntityIO::OutputBuffer_PreScene* lpOutput )
    {
        CGS_ASSERT_AT( !mZoneManager.IsZoneLoaded( lpZoneData->GetZoneId() ),
                    "!mZoneManager.IsZoneLoaded( lpZoneData->GetZoneId() )" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2182);  // cpp:2182

        // Only the RECORDING side keeps the loaded-zone table; on playback the table
        // comes out of the replay stream instead.
        if ( !mPropEntitySerialiser.IsPlaying() )
        {
            mPropEntitySerialiser.AddLoadedZone( lpZoneData->GetZoneId() );
        }

        ++muNumberOfLoadedZones;
        CGS_ASSERT_AT( muNumberOfLoadedZones <= KU_MAX_LOADED_ZONES,
                    "muZonesLoaded <= BrnPhysics::Props::KU_MAX_LOADED_ZONES" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2192);  // cpp:2192

        if ( CgsDev::Message::gxMessageFilterFlags & 1 )
        {
            *CgsDev::Log::gpDebugPrint
                << "PROPS Loading zone: " << static_cast<u32>( lpZoneData->GetZoneId() ) << "\n";
        }

        mZoneManager.LoadZone( lpZoneData,
                               mpPropPhysicsDataHeader.GetMemoryResource(),
                               mPlayerPosition,
                               lpOutput,
                               mPropEntitySerialiser.IsPlaying(),
                               &mPropEntitySerialiser );

        mLoadedZones.Insert( lpZoneData->GetZoneId() );
    }

    // ========================================================================
    // PropEntityModule::UnloadZone   @ 0x82306FD0   (99 insns)
    // ------------------------------------------------------------------------
    // The mirror of LoadZone.
    //
    // Offset decode (console, provenance only): r31+0x280 == mZoneManager,
    // r31+0xD320C == muNumberOfLoadedZones, r31+0xCDDE4 == maRecentlyBrokenProps,
    // r31+0xD3334 == mbInReplay, r31+0xD3180 == mPropEntitySerialiser,
    // r31+0xD337C == mLoadedZones, r31+0xCDD9C == mpPropPhysicsDataHeader's handle.
    //
    // ARTIST constructs the temporary ResourcePtr from the source handle at 0x823070D4.
    // UnloadZone takes ownership of that copy and forwards mbInReplay to the cell manager.
    // ========================================================================
    void PropEntityModule::UnloadZone( u16 lu16ZoneId,
                                       PropEntityIO::OutputBuffer_PreScene* lpOutput )
    {
        CGS_ASSERT_AT( mZoneManager.IsZoneLoaded( lu16ZoneId ),
                    "mZoneManager.IsZoneLoaded( luZone )" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 2213);   // cpp:2213

        --muNumberOfLoadedZones;

        if ( CgsDev::Message::gxMessageFilterFlags & 1 )
        {
            *CgsDev::Log::gpDebugPrint
                << "PROPS Unloading zone: " << lu16ZoneId << "\n";
        }

        mZoneManager.UnloadZone( lu16ZoneId,
                                 mpPropPhysicsDataHeader,
                                 &maRecentlyBrokenProps,
                                 lpOutput,
                                 mbInReplay,
                                 &mPropEntitySerialiser );

        mLoadedZones.Erase( lu16ZoneId );

        if ( !mPropEntitySerialiser.IsPlaying() )
        {
            mPropEntitySerialiser.RemoveLoadedZone( lu16ZoneId );
        }
    }

    // ========================================================================
    // PropEntityModule::UpdateInstanceStreaming   @ 0x82308330   (1007 insns)
    // ------------------------------------------------------------------------
    // THE state machine. See the file banner for the [A]..[F] walkthrough; the step
    // markers below match it.
    //
    // Offset decode (console, provenance only):
    //   +0xD3200 meStreamingMode         +0xD3204 mbStreamingSettled
    //   +0xD320C muNumberOfLoadedZones   +0xD337C mLoadedZones (count word +0xD339C)
    //   +0xD3180 mPropEntitySerialiser   +0xCDE64 maRecentlyBrokenProps' count word
    //   +0xD32F0 mabWaitingForInstances  (8*(idx>>6 + 0x1A65E), i.e. base 0xD32F0)
    //   +0xD33A0 mabLoadedWorldGraphics  (8*(idx>>6 + 0x1A674))
    //   +0xD3368 miUnloadingPM           +0xCD970 mReceiverQueue
    //   +0x280   mZoneManager   (its mauStartIndexOfZone[] at 2*(zone + 0x662A1))
    // ⚠️ The two bit arrays are 64 bytes apart and 0xD32B0 (mabWaitingForGraphics) is
    // NOT touched by this function -- an easy mis-read, because Hex-Rays prints both
    // bases as `8 * (idx + <constant>)`.
    //
    // ONE OMITTED DEAD STORE: the asm zeroes stack var_E0 at 0x82308360 and again at
    // 0x8230842C under `if ( mbResetPropPosition )`. var_E0 is never read anywhere in
    // the function (verified by grepping the whole listing), so it is a local the
    // optimiser could not eliminate; it is not reproduced, and no behaviour depends on
    // it. The mbResetPropPosition READ is therefore the only surviving trace.
    // ========================================================================
    void PropEntityModule::UpdateInstanceStreaming(
            const PropInstancesNeededForZoneQueue* lpTargetInstancesQueue,
            s32 liPlayerZoneNumber,
            PropEntityIO::OutputBuffer_PreScene* lpOutput )
    {
        // ARTIST stores the empty length into lTargetList on entry (0x82308360, before
        // the meStreamingMode test at 0x82308364): the Construct.
        PropZonesSet lTargetList;
        lTargetList.Construct();

        // ---- [A] the hard reset ------------------------------------------------
        if ( meStreamingMode == E_RESET_UNLOADING )
        {
            if ( CgsDev::Message::gxMessageFilterFlags & 1 )
            {
                *CgsDev::Log::gpDebugPrint << "RESETTING ALL PROPS\n";
            }

            if ( !mPropEntitySerialiser.IsPlaying() )
            {
                mPropEntitySerialiser.RemoveAllLoadedZones();
            }

            mZoneManager.RemoveAllPropsAndParts( lpOutput );

            meStreamingMode       = E_STREAM;
            mLoadedZones.Clear();
            muNumberOfLoadedZones = 0;
            maRecentlyBrokenProps.Clear();
        }

        // ---- [B] what SHOULD be resident this frame ----------------------------
        // Again after GenerateTargetList under mbResetPropPosition
        // (0x82308418..0x8230842C: lbz 0xD3346 ; beq ; stw 0, 0x180(r1), the Clear).
        GenerateTargetList( lpTargetInstancesQueue, lTargetList );
        if ( mbResetPropPosition )
        {
            lTargetList.Clear();
        }

        // ---- [C] tripwire: the loaded set and the zone manager must agree -------
        // 0x823084B0..0x8230863C: signed `cmpw` against the length word, one streamed
        // assert (cpp:807, 0x82308560..0x8230862C) whose message is the zone id alone.
        s32 liIndex;
        for ( liIndex = 0; liIndex < static_cast<s32>( mLoadedZones.GetLength() ); ++liIndex )
        {
            CGS_ASSERT_STREAM_AT( mZoneManager.IsZoneLoaded( mLoadedZones[liIndex] ),
                                  mLoadedZones[liIndex],
                                  CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 807 );
        }

        // ---- [D] unload leg: at most ONE zone, then stop for the frame ----------
        PropZonesSet lUnload;
        lUnload.Construct();
        lUnload.SetDifference( mLoadedZones, lTargetList );

        if ( lUnload.GetLength() > 0 )
        {
            s32 liUnloadZoneId = lUnload[0];

            CGS_ASSERT_AT( mZoneManager.IsZoneLoaded( liUnloadZoneId ),
                        "mZoneManager.IsZoneLoaded( liUnloadZoneId )" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 822);              // cpp:822
            CGS_ASSERT_AT( !mabWaitingForInstances.IsBitSet( liUnloadZoneId ),
                        "!mabWaitingForInstances.IsBitSet( liUnloadZoneId )" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 823);        // cpp:823

            CgsDev::PerfMonCpu::StartMonitor( miUnloadingPM );
            UnloadZone( liUnloadZoneId, lpOutput );
            CgsDev::PerfMonCpu::StopMonitor( miUnloadingPM );
            return;
        }

        // ---- [E] what is still missing -----------------------------------------
        PropZonesSet lLoad;
        lLoad.Construct();
        lLoad.SetDifference( lTargetList, mLoadedZones );

        // The ONLY writer of mbStreamingSettled: nothing left to unload and nothing
        // left to load. ARTIST re-tests lUnload's length (0x823086A8 cmplwi r31,0 ; bne
        // 0x82308908, settled = 0) before lLoad's 0xE3 tripwire (0x823086B0), and runs
        // that tripwire again for liNumZonesToLoad at 0x82308910.
        mbStreamingSettled = ( lUnload.GetLength() == 0 ) && ( lLoad.GetLength() == 0 );
        s32 liNumZonesToLoad = lLoad.GetLength();

        // ---- [F] load leg: at most ONE request per frame ------------------------
        // The player's own zone jumps the queue and the scan does not run at all this
        // frame (0x82308938..0x82308C84; the scan starts at 0x82308C88). Each request is
        // ARTIST's own inline expansion: the waiting/graphics IsBitSet tripwires
        // (CgsBitArray.h:203), SetBit (:222), GetPropInstances, SetBit again (:222).
        if ( liPlayerZoneNumber != KI_NO_PRIORITY_ZONE
             && !mZoneManager.IsZoneLoaded( liPlayerZoneNumber ) )
        {
            if ( !mabWaitingForInstances.IsBitSet( liPlayerZoneNumber )
                 && mabLoadedWorldGraphics.IsBitSet( liPlayerZoneNumber ) )
            {
                mabWaitingForInstances.SetBit( liPlayerZoneNumber );

                GetGameDataRequestInterface( lpOutput )->GetPropInstances(
                    &mReceiverQueue,
                    KI_PROP_INSTANCES_EVENT_ID,
                    liPlayerZoneNumber,
                    KI_PROP_INSTANCES_POOL_ID );

                mabWaitingForInstances.SetBit( liPlayerZoneNumber );
            }
            return;
        }

        for ( s32 liLoadIndex = 0; liLoadIndex < liNumZonesToLoad; ++liLoadIndex )
        {
            s32 liLoadZoneId = lLoad[liLoadIndex];

            CGS_ASSERT_AT( !mZoneManager.IsZoneLoaded( liLoadZoneId ),
                        "!mZoneManager.IsZoneLoaded( liLoadZoneId )" , CGS_ARTIST_UNITY_BRNPROPENTITYMODULE_CPP_FILE, 871);   // cpp:871

            if ( !mabWaitingForInstances.IsBitSet( liLoadZoneId )
                 && mabLoadedWorldGraphics.IsBitSet( liLoadZoneId ) )
            {
                mabWaitingForInstances.SetBit( liLoadZoneId );

                GetGameDataRequestInterface( lpOutput )->GetPropInstances(
                    &mReceiverQueue,
                    KI_PROP_INSTANCES_EVENT_ID,
                    liLoadZoneId,
                    KI_PROP_INSTANCES_POOL_ID );

                mabWaitingForInstances.SetBit( liLoadZoneId );
                break;
            }
        }
    }

    // ========================================================================
    // PropEntityModule::ResetProps   (BrnPropEntityModule.h:386 -- a header inline the
    // X360 never emitted out of line)
    // ------------------------------------------------------------------------
    // Ask the state machine to drop and re-stream every prop zone. Attested by its TWO
    // inlined expansions, which agree exactly:
    //   * PropEntityDebugComponent::ResetProps @0x822A9758 -- the debug menu's "Reset
    //     props" action: `lwz r11,0x34(r3) ; li r9,2 ; stwx r9,r11,0xD3200`.
    //   * PreSceneUpdate @0x82309A40 -- the game-action latch:
    //     `if ( lpInput->mbResetProps ) <module>+0xD3200 = 2`.
    // Both store 2 == E_RESET_UNLOADING and nothing else, so the body is exact even
    // though no out-of-line symbol exists.
    // ========================================================================
    void PropEntityModule::ResetProps()
    {
        meStreamingMode = E_RESET_UNLOADING;
    }
}
