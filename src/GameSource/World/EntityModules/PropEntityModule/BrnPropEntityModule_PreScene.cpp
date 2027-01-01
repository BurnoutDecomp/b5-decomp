// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModule_PreScene.cpp
//
// BrnWorld::PropEntityModule::PreSceneUpdate @0x82309A40 (2289 insns) -- THE per-frame
// entry point of the whole prop subsystem. Landed 2026-08-12 (prop-spawn wave, agent B5).
//
// Nothing else calls the prop streaming machine: until this runs, UpdateInstanceStreaming
// is never entered, no "PRP_INST_<zone>" request is ever issued, no reply is ever drained,
// and LoadZone -- the actual spawner -- is never reached. Sibling TU of
// BrnPropEntityModule.cpp (lifecycle, B1), BrnPropEntityModule_Streaming.cpp (the state
// machine, B2) and BrnPropEntityModule_Render.cpp (dispatch, B3); all four define members
// of the ONE class declared in BrnPropEntityModule.h.
//
// ---- WHAT THE FRAME DOES, IN EXECUTION ORDER --------------------------------------
//   1  latch mbResourceSystemStalled from the update set; check the replay serialiser's
//      previous frame; take the buffer locks; run the replay hook.
//   2  copy the player index + position out of the input buffer, and normalise the eight
//      race-car velocities into maRaceCarVelocity (xyz verbatim, w = speed in MPH).
//   3  fold the three tri-state game-action latches into the module's flags, then the
//      profile round-trip (install the persistent hit-props bit array) / reset legs of
//      the streaming state machine.
//   4  drain the "prop graphics UNLOADED" queue -> drop each zone's graphics list.
//   5  drain the "prop graphics LOADED" queue   -> request each zone's "PRP_GL__<n>".
//   6  scene/sim/contact-gen removal for the props+parts recycled last frame, each loop
//      terminated by its own list Clear().
//   7  on a player reset, clear the props around the reset point.
//   8  UpdateInstanceStreaming -- decide which zone to ask for and ask for it.
//   9  PropCellManager::Update inside the miCollisionStreamingPM monitor -- the cell
//      activation sweep that puts prop volumes into CONTACT GENERATION.
//  10  BreakPropIntoParts for everything broken last frame (skipped on network catch-up).
//  11  drain the GameData receiver queue: type 62 == a zone's prop instances arrived
//      -> **LoadZone**, the step that actually spawns props; type 63 == a zone's prop
//      graphics list arrived -> bind it into mapGraphicsLists.
//  12  publish the frame timestep, advance the corona phases, append the
//      overhead-sign scores, release the locks.
//
// ---- LAYOUT DISCIPLINE --------------------------------------------------------------
// Not one console byte offset appears in the code below; every access is by named member
// on both sides (module and IO buffer). The offset -> member decode used to READ the asm
// is recorded per section. The recurring project bug -- transcribing a console offset or
// stride onto the x64 host -- cannot bite here because nothing is indexed by a constant.
//
// ---- THE OFFSET -> MEMBER DECODE (console; PROVENANCE ONLY) -------------------------
// Module (r16/a1 in the listing; every one of these was read off the ASSEMBLY):
//   +0xCD970 mReceiverQueue          +0xCDD88 mpPropPhysicsDataHeader
//   +0xCDDA8 mVFXPropCollection      +0xCDDD0 mLastPlayerResetPosition
//   +0xCDDE0 mbPlayerWasJustReset    +0xCDDE4 maRecentlyBrokenProps (count +0xCDE64)
//   +0xCDE68 maRecentlyRecycledProps (count +0xCDEA4)
//   +0xCDEA8 maRecentlyRecycledParts (count +0xCDF20)
//   +0xCDF24 mapGraphicsLists[500]   (stride 0x20: `slwi r11,zone,5` + 0xD0000-0x20DC)
//   +0xD1DA4 mVisibleOverheadSigns   +0xD3180 mPropEntitySerialiser
//   +0xD3200 meStreamingMode         +0xD320C muNumberOfLoadedZones
//   +0xD3210 mu8PlayerIndex          +0xD3220 mPlayerPosition
//   +0xD3230 maRaceCarVelocity[8]
//   +0xD32B0 mabWaitingForGraphics   (`8*(zone>>6 + 0x1A656)`  == 0xD32B0)
//   +0xD32F0 mabWaitingForInstances  (`8*(zone>>6 + 0x1A65E)`  == 0xD32F0)
//   +0xD33A0 mabLoadedWorldGraphics  (`8*(zone>>6 + 0x1A674)`  == 0xD33A0)
//   +0xD3340/41/42/43/44/45  mbCurrentlyOnline / mbEasySmashProps /
//                            mbAllowPropProgression / mbPlayerCrashing /
//                            mbPlayerWrecked / mbResourceSystemStalled
//   +0xD3360 miCollisionStreamingPM  +0xD3364 miLoadingPM     +0xD3378 mrTimestep
//   +0x280   mZoneManager   (its mauStartIndexOfZone[] at module+836930 + 2*zone)
// ⚠ The three 64-byte bit arrays sit 64 bytes apart and Hex-Rays prints all three bases
// as `8 * (idx + <constant>)`, so they are trivially confusable. Each one above was
// re-derived from the `addis/addi/slwi/ldx` triple in the ASSEMBLY, not the pseudocode:
// mabWaitingForGraphics is the one this function clears in step 4 and sets in step 5,
// mabLoadedWorldGraphics the one it asserts on and sets in step 5, and
// mabWaitingForInstances the one the type-62 reply clears in step 11.
//
// Input buffer (r29/a4): see BrnPropEntityModuleIO.h -- +0x6F0 mPlayerPos,
// +0x700..0x77F maRaceCarVelocity[8], +0x780 mpabHitPropBitArray, +0x784
// mfCurrentTimeStep, +0x788 miPlayerZoneNumber, +0x78C mu8PlayerCarIndex,
// +0x78D/E/F the three tri-state latches, +0x790/91/92/93/94 the five bools.
//
// ---- STATE OF THE INPUT SIDE ---------------------------------------------------------
// Both producers of PropEntityIO::InputBuffer_PreScene are bodied and mounted:
//   WorldModule::BridgeWorldModuleToPropModule_PreScene
//       -> GameSource/World/Bridges/WorldBridgeWorldModuleToPropModule.cpp
//   WorldModule::BridgeRaceCarModuleToPropModule_PreScene
//       -> GameSource/World/Bridges/WorldBridgeRaceCarToPropModule.cpp
// (both called from BrnWorldModule.cpp). CreateIOBuffer<T> runs T::Construct(), so
// miPlayerZoneNumber carries its real sentinel rather than 0.
// ============================================================================

#include "BrnPropEntityModule.h"

#include "BrnPropEntityModuleIO.h"   // PropEntityIO::InputBuffer_PreScene / OutputBuffer_PreScene
#include "BrnPropZoneManager.h"      // PropZoneManager, KU_MAX_ZONES

#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDCompress / CgsIDUnCompress
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // PerfMonCpu::Start/StopMonitor
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"     // resource handle declarations
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"               // GetGameDataEvent
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"     // RequestInterface<1024>::GetPropGraphicsList
#include "GameSource/Replays/Serialisers/BrnReplayPropEntitySerialiser.h" // PropEntitySerialiser
#include "SharedClasses/Physics/Props/BrnPhysicsPropZoneData.h"           // PropZoneData::GetZoneId
#include "SharedClasses/Physics/Props/BrnPropGraphicsList.h"              // PropGraphicsList::GetZoneNumber
#include "GameSource/Effects/Props/PropCollisions.h"                      // BrnParticle::VFXPropCollection (the corona clocks)
#include "SharedClasses/Physics/Props/BrnPropPhysicsDataHeader.h"         // PropPhysicsDataHeader

#include <cstdlib>   // atoi  (the X360 calls the CRT's, @0x82C0B868)
#include <cmath>     // sqrtf (the vrsqrtefp + two Newton refinements, lowered)
#define CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/PropEntityModule/BrnPropEntityModule.cpp"
#define CGS_ARTIST_FILE_BRNPROPZONEMANAGER_H "..\\..\\..\\GameSource\\World/EntityModules/PropEntityModule/BrnPropZoneManager.h"

namespace BrnWorld
{
    namespace
    {
        // ------------------------------------------------------------------
        // The pre-scene output buffer models its interface members as opaque sized spans
        // (BrnPropEntityModuleIO.h owns that decision). Re-type the handle exactly the way
        // BrnPropEntityModule.cpp / BrnPropEntityModule_Streaming.cpp already do -- same
        // idiom, same reason.
        // ------------------------------------------------------------------
        BrnResource::GameDataIO::RequestInterface<1024>*
        GetGameDataRequestInterface_PRESCENE( PropEntityIO::OutputBuffer_PreScene* lpOutput )
        {
            return reinterpret_cast<BrnResource::GameDataIO::RequestInterface<1024>*>(
                lpOutput->GetResourceRequestInterface() );
        }

        // ---- receiver-queue reply types (the two `cmpwi r3, 0x3E / 0x3F` arms) --------
        const s32 KI_EVENT_PROP_INSTANCES_LOADED    = 62;   // "PRP_INST_<zone>" arrived
        const s32 KI_EVENT_PROP_GRAPHICS_LIST_LOADED = 63;  // "PRP_GL__<zone>"  arrived
        const s32 KI_EVENT_QUEUE_EMPTY               = -1;

        // BrnUpdateSet bit 10. ASM 0x82309A5C `extrwi r10,r31,6,16 ; clrlwi r10,r10,31`
        // extracts exactly bit 0x400 of the update set into mbResourceSystemStalled. The
        // shared BrnUpdateSet header (SharedClasses/BrnSharedConstants.h) types the mask
        // but does not yet name its bits, so the one bit this TU reads is named here;
        // fold it into that header when its bit list lands.
        const BrnUpdateSet KU_UPDATESET_RESOURCE_SYSTEM_STALLED = 0x400;

        // BrnUpdateSet bit 0 (0x82309A74); the DWARF local it fills is lbSimPaused.
        const BrnUpdateSet KU_UPDATESET_SIM_PAUSED_PRESCENE = 0x1;

        // The eight per-car velocity slots the X360 loop walks (`li r9, 8`, stride 16).
        const s32 KI_NUM_RACE_CAR_VELOCITIES = 8;

        // BrnPhysics::Props::KU_MAX_LOADED_ZONES -- the prop-pool slot count. Pinned by
        // the type-62 arm's `cmpwi muNumberOfLoadedZones, 9` gate (and by LoadZone's own
        // "muZonesLoaded <= BrnPhysics::Props::KU_MAX_LOADED_ZONES" tripwire).
        const u32 KU_MAX_LOADED_ZONES_PRESCENE = 9;

        // ---- value tripwires for the facts this TU relies on -------------------------
        CGS_STATIC_ASSERT(( KU_MAX_ZONES == 500),
                       "the 0x1F4 bound every zone-index tripwire in this TU quotes" );
        CGS_STATIC_ASSERT(( KU_NUM_ZONE_SLOTS == KU_MAX_LOADED_ZONES_PRESCENE),
                       "one prop-pool slot per simultaneously-loaded zone" );
        CGS_STATIC_ASSERT(( KI_CGSID_STRING_LEN == 13),
                       "the literal 13 SPrintf's buffer size argument carries (li r4, 0xD)" );
    }

    // ========================================================================
    // PropEntityModule::PreSceneUpdate @ 0x82309A40. DWARF BrnPropEntityModule.cpp:439; locals :441..:712.
    // ========================================================================
    void PropEntityModule::PreSceneUpdate( CgsModule::IOBufferStack* /*lpInputBufferStack*/,
                                           CgsModule::IOBufferStack* /*lpOutputBufferStack*/,
                                           const PropEntityIO::InputBuffer_PreScene* lpInput,
                                           PropEntityIO::OutputBuffer_PreScene* lpOutput,
                                           BrnUpdateSet lUpdateSet )
    {
        u32 luIndex;
        u32 luCoronaLoop;
        bool lbSimPaused = ( lUpdateSet & KU_UPDATESET_SIM_PAUSED_PRESCENE ) != 0;                          // 0x82309A74

        mbResourceSystemStalled = ( lUpdateSet & KU_UPDATESET_RESOURCE_SYSTEM_STALLED ) != 0;      // 0x82309A5C

        mPropEntitySerialiser.CheckPreviousFrameCleared();

        lpOutput->LockForWrite();
        lpInput->LockForRead();

        ReplayPreSceneUpdate( lpInput, lpOutput, lUpdateSet );

        mu8PlayerIndex  = lpInput->GetPlayerCarIndex();
        mPlayerPosition = lpInput->GetPlayerPosition();

        for ( s32 liRaceCarIndex = 0; liRaceCarIndex < KI_NUM_RACE_CAR_VELOCITIES; ++liRaceCarIndex )
        {
            SetRaceCarVelocity( liRaceCarIndex, lpInput->GetRaceCarVelocity( liRaceCarIndex ) );
        }

        if ( lpInput->HasJustChangedToOnline() )
        {
            mbCurrentlyOnline = true;
        }
        if ( lpInput->HasJustChangedToOffline() )
        {
            mbCurrentlyOnline = false;
        }
        if ( lpInput->HasJustChangedToEasySmashOn() )
        {
            mbEasySmashProps = true;
        }
        if ( lpInput->HasJustChangedToEasySmashOff() )
        {
            mbEasySmashProps = false;
        }
        if ( lpInput->HasPropProgressionBeenEnabled() )
        {
            mbAllowPropProgression = true;
        }
        if ( lpInput->HasPropProgressionBeenDisabled() )
        {
            mbAllowPropProgression = false;
        }

        // The profile came back: install its hit-prop bits and stream again.
        if ( lpInput->IsReloadingProfile() )
        {
            CGS_ASSERT_AT( meStreamingMode == E_WAITING_FOR_PROFILE_DATA, "meStreamingMode == E_WAITING_FOR_PROFILE_DATA",
                           CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 512 );
            mZoneManager.SetHitPropBitArray( lpInput->GetHitPropsBitArray() );
            meStreamingMode = E_STREAM;
        }

        mbPlayerCrashing = lpInput->IsPlayerCrashing();
        mbPlayerWrecked  = lpInput->IsPlayerWrecked();

        if ( lpInput->ShouldResetProps() )
        {
            ResetProps();
        }

        // The profile is about to take the prop progression: unload everything first.
        if ( lpInput->IsSendingPropProgression() )
        {
            CGS_ASSERT_AT( meStreamingMode != E_RESET_UNLOADING_FOR_PROFILE, "meStreamingMode != E_RESET_UNLOADING_FOR_PROFILE",
                           CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 528 );
            CGS_ASSERT_AT( meStreamingMode != E_WAITING_FOR_PROFILE_DATA, "meStreamingMode != E_WAITING_FOR_PROFILE_DATA",
                           CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 529 );
            meStreamingMode = E_RESET_UNLOADING_FOR_PROFILE;
        }

        u32 luLoadedZones;
        u32 luUnloadedZones;

        // The zones whose world graphics went away: drop their prop graphics lists.
        const PropEntityIO::InputBuffer_PreScene::PropGraphicsUnloadedQueue* lpUnloadedGraphics = lpInput->GetPropGraphicsUnloadedQueue();
        luUnloadedZones = lpUnloadedGraphics->GetLength();
        for ( luIndex = 0; luIndex < luUnloadedZones; ++luIndex )
        {
            u16 luZone = lpUnloadedGraphics->GetEvent( luIndex ).GetZone();
            CGS_ASSERT_AT( luZone < KU_MAX_ZONES, "luZone < BrnPhysics::Props::KU_MAX_ZONES",
                           CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 549 );

            mabWaitingForGraphics.UnSetBit( luZone );
            mapGraphicsLists[luZone] = CgsResource::NULLResourcePtr;

            CGS_ASSERT_STREAM_AT( mabLoadedWorldGraphics.IsBitSet( luZone ), "Graphics not loaded\n",
                                  CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 559 );
            mabLoadedWorldGraphics.UnSetBit( luZone );
        }

        // The zones whose world graphics arrived: ask for their prop graphics lists.
        const PropEntityIO::InputBuffer_PreScene::PropGraphicsLoadedQueue* lpLoadedGraphics = lpInput->GetPropGraphicsLoadedQueue();
        luLoadedZones = lpLoadedGraphics->GetLength();
        for ( luIndex = 0; luIndex < luLoadedZones; ++luIndex )
        {
            u16 luZone = lpLoadedGraphics->GetEvent( luIndex ).GetZone();

            GetGameDataRequestInterface_PRESCENE( lpOutput )->GetPropGraphicsList( &mReceiverQueue, 0, luZone );
            mabWaitingForGraphics.SetBit( luZone );

            CGS_ASSERT_AT( !mabLoadedWorldGraphics.IsBitSet( luZone ), "!mabLoadedWorldGraphics.IsBitSet( luZone )",
                           CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 580 );
            mabLoadedWorldGraphics.SetBit( luZone );
        }

        // Take the props recycled last frame out of contact generation and the scene.
        s32 liNumRecentlyBrokenProps = maRecentlyRecycledProps.GetLength();
        for ( s32 liRecentlyRecycledPropIndex = 0; liRecentlyRecycledPropIndex < liNumRecentlyBrokenProps; ++liRecentlyRecycledPropIndex )
        {
            PropEntityID lEntityId = maRecentlyRecycledProps.GetItem( liRecentlyRecycledPropIndex );
            PropEntityInstance* lpProp = mZoneManager.GetProp( lEntityId );
            const BrnPhysics::Props::PropTypeData* lpType = mpPropPhysicsDataHeader->GetType( lpProp->GetTypeId() );
            PropVolumeInstanceID lVolumeInstanceId;
            lVolumeInstanceId.Construct();
            lVolumeInstanceId.Set( lEntityId, 0 );
            CGS_ASSERT_AT( !lpProp->IsSmashed(), "!lpProp->IsSmashed()", CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 597 );

            if ( !lpProp->IsPhysical() )
            {
                if ( lpProp->IsAddedToContactGen() )
                {
                    mZoneManager.RemovePropFromContactGeneration( lpProp, lpType, lVolumeInstanceId, lpOutput->GetSceneInputInterface() );
                }
                if ( lpProp->IsAddedToScene() )
                {
                    mZoneManager.RemovePropFromScene( lpProp, lpType, lVolumeInstanceId, lpOutput->GetSceneInputInterface(),
                                                      &mPropEntitySerialiser );
                }
            }
        }
        maRecentlyRecycledProps.Clear();

        // The same for the parts, through the prop that owns them.
        s32 liNumRecentlyBrokenParts = maRecentlyRecycledParts.GetLength();
        for ( s32 liRecentlyRecycledPartIndex = 0; liRecentlyRecycledPartIndex < liNumRecentlyBrokenParts; ++liRecentlyRecycledPartIndex )
        {
            PropEntityID lEntityId = maRecentlyRecycledParts.GetItem( liRecentlyRecycledPartIndex );
            lEntityId.SetPartIndex( 0 );

            PropEntityInstance* lpProp = mZoneManager.GetProp( lEntityId );
            const BrnPhysics::Props::PropTypeData* lpType = mpPropPhysicsDataHeader->GetType( lpProp->GetTypeId() );
            PropVolumeInstanceID lVolumeInstanceId;
            lVolumeInstanceId.Construct();
            lVolumeInstanceId.Set( lEntityId, 0 );
            CGS_ASSERT_AT( lpProp->IsSmashed(), "lpProp->IsSmashed()", CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 628 );

            mZoneManager.RemovePropPartsFromSimIfPhysical( lpProp, lpType, lVolumeInstanceId, lpOutput );
            if ( lpProp->IsAddedToContactGen() )
            {
                mZoneManager.RemovePropPartsFromContactGeneration( lpProp, lpType, lVolumeInstanceId, lpOutput->GetSceneInputInterface() );
            }
            if ( lpProp->IsAddedToScene() )
            {
                mZoneManager.RemovePropPartsFromScene( lpProp, lpType, lVolumeInstanceId, lpOutput->GetSceneInputInterface(),
                                                       &mPropEntitySerialiser );
            }
        }
        maRecentlyRecycledParts.Clear();

        if ( mbPlayerWasJustReset )
        {
            mZoneManager.ClearPropsNearPosition( mLastPlayerResetPosition, KVF_MIN_DIST_FROM_PLAYER,
                                                 mpPropPhysicsDataHeader.GetMemoryResource(),
                                                 reinterpret_cast<PropCellManager::PropInputInterface*>( lpOutput->GetPropInputInterface() ),
                                                 lpOutput->GetSceneInputInterface(), &mPropEntitySerialiser );
            mbPlayerWasJustReset = false;
        }

        UpdateInstanceStreaming( lpInput->GetPropInstancesNeededForZoneQueue(), lpInput->GetPlayerZoneNumber(), lpOutput );

        CgsDev::PerfMonCpu::StartMonitor( miCollisionStreamingPM );
        mZoneManager.UpdateCollisionStreaming( mPlayerPosition, mpPropPhysicsDataHeader.GetMemoryResource(), &maRecentlyBrokenProps,
                                               lpOutput, mbInReplay, &mPropEntitySerialiser );
        CgsDev::PerfMonCpu::StopMonitor( miCollisionStreamingPM );

        if ( !lbSimPaused )
        {
            for ( luIndex = 0; luIndex < maRecentlyBrokenProps.GetLength(); ++luIndex )
            {
                BreakPropIntoParts( maRecentlyBrokenProps[luIndex], lpOutput );
            }
        }

        // The game data module's answers.
        s32 liEventSize;
        const CgsModule::Event* lpEvent;
        s32 liEventId = mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize );
        while ( liEventId != KI_EVENT_QUEUE_EMPTY )
        {
            switch ( liEventId )
            {
            case KI_EVENT_PROP_GRAPHICS_LIST_LOADED:
                {
                    const BrnResource::GameDataIO::GetPropGraphicsListResponse* lpGetPropGraphicsListResponse =
                        static_cast<const BrnResource::GameDataIO::GetPropGraphicsListResponse*>( lpEvent );
                    u32 luZoneIndex = lpGetPropGraphicsListResponse->GetZoneId();
                    CGS_ASSERT_STREAM_AT( luZoneIndex < KU_MAX_ZONES, luZoneIndex << "\n",
                                          CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 697 );

                    // The zone can have gone again while its list was on its way.
                    if ( mabWaitingForGraphics.IsBitSet( luZoneIndex ) )
                    {
                        CgsResource::ResourcePtr<PropGraphicsList> lpGraphicsList( lpGetPropGraphicsListResponse->GetPropGraphicsListObjectHandle() );
                        CGS_ASSERT_STREAM_AT( mbResourceSystemStalled || luZoneIndex == lpGraphicsList->GetZoneNumber(),
                                              luZoneIndex << "   " << lpGraphicsList->GetZoneNumber() << "\n",
                                              CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 702 );
                        mapGraphicsLists[luZoneIndex] = lpGraphicsList;
                        mabWaitingForGraphics.UnSetBit( luZoneIndex );
                    }
                }
                break;

            case KI_EVENT_PROP_INSTANCES_LOADED:
                {
                    const BrnResource::GameDataIO::GetPropInstancesResponse* lpGetPropInstancesResponse =
                        static_cast<const BrnResource::GameDataIO::GetPropInstancesResponse*>( lpEvent );
                    u16 luZoneId = static_cast<u16>( lpGetPropInstancesResponse->GetZoneId() );
                    CGS_ASSERT_STREAM_AT( mabWaitingForInstances.IsBitSet( luZoneId ),
                                          luZoneId << " CgsID: " << lpGetPropInstancesResponse->GetGameDataId() << "\n",
                                          CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 720 );
                    CGS_ASSERT_STREAM_AT( !mZoneManager.IsZoneLoaded( luZoneId ), luZoneId << "\n",
                                          CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 721 );

                    if ( !mbResourceSystemStalled && muNumberOfLoadedZones != KU_MAX_LOADED_ZONES_PRESCENE )
                    {
                        CgsResource::ResourcePtr<PropZoneData> lpZoneData( lpGetPropInstancesResponse->GetPropInstancesObjectHandle() );
                        CGS_ASSERT_STREAM_AT( mbResourceSystemStalled || luZoneId == lpZoneData->GetZoneId(),
                                              luZoneId << "   " << lpZoneData->GetZoneId() << "\n",
                                              CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP, 727 );

                        CgsDev::PerfMonCpu::StartMonitor( miLoadingPM );
                        LoadZone( lpZoneData.GetMemoryResource(), lpOutput );
                        CgsDev::PerfMonCpu::StopMonitor( miLoadingPM );
                    }

                    mabWaitingForInstances.UnSetBit( luZoneId );
                }
                break;
            }

            liEventId = mReceiverQueue.GetNextEvent( lpEvent, &lpEvent, &liEventSize );
        }
        mReceiverQueue.Clear();

        mrTimestep = lpInput->GetCurrentTimestep();

        // The prop coronas' clocks run while the simulation does, and in a replay (0x8230BBEC..0x8230BDCC).
        if ( !lbSimPaused || mPropEntitySerialiser.IsPlaying() )
        {
            for ( luCoronaLoop = 0; luCoronaLoop < mVFXPropCollection->GetNumberCoronaTypes(); ++luCoronaLoop )
            {
                mVFXPropCollection->GetCoronaTypeDataByOffset( luCoronaLoop )->UpdateMasterTime( mrTimestep );
            }
        }

        lpOutput->GetVisibleOverheadSignArray()->AppendArray( mVisibleOverheadSigns );

        lpInput->UnlockForRead();
        lpOutput->UnlockForWrite();
    }
}
#undef CGS_ARTIST_FILE_BRNPROPENTITYMODULE_CPP
#undef CGS_ARTIST_FILE_BRNPROPZONEMANAGER_H
