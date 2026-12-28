#pragma once

// Canonical (DWARF) home for BrnWorld::CrashModule (World/CrashModule/BrnCrashModule.h /
// BrnCrashModule.cpp). The crash module is a CgsModule::ModuleSingleBuffered that tracks every
// in-progress race-car crash and crashing-traffic vehicle the world is currently animating: it
// owns a small Array<RaceCarCrash,8> of active race-car wrecks, a larger Array<TrafficCrash,160>
// of crashing-traffic entries, per-traffic-vehicle bit masks, per-player crashing-traffic sets,
// and a recycled-traffic event queue mirrored from the vehicle manager. Class shape (member
// order/types/names, the two prepare/release stage enums, the nested FrozenTrafficTransform, and
// the method set) is taken verbatim from the DecFIGS DWARF (BrnCrashModule.h); behaviour of the
// three out-of-line methods reconstructed here comes from the X360 ARTIST spine.
//
// MINIMAL-COMPLETE BEHAVIOURAL SLICE: this header declares the full DWARF member set (so the
// embedded sub-objects land at their natural offsets and the slice's three methods access them
// by name) but only DEFINES the three methods the X360 emitted for this TU (BrnCrashModule.cpp):
//   CrashModule()                          @ 0x827DE960  -- the default ctor: base init + mark the
//                                                           two crash arrays unconstructed.
//   FindCrashForRaceCar(EActiveRaceCarIndex) const  @ 0x827C6AD8  -- linear search of mRaceCarCrashes
//                                                           for the crash owned by a race-car slot.
//   WillTrafficVehicleBeRecycledNextFrame(u16)      @ 0x827BBB10  -- is a traffic vehicle queued for
//                                                           recycling this frame.
// The remaining DWARF methods (Construct/Prepare/Release/PreSceneUpdate/... etc.) are declared so
// the class is the canonical CrashModule, but their bodies belong to their own ledger TUs.
//
// X360 MEMBER OFFSETS (authoritative, from the ctor / accessor asm):
//   vtable                 @ +0x000
//   base RWMutex (input)   @ +0x010   (ModuleSingleBuffered::mInputMutex  -- ctor RWMutex(+0x10))
//   base RWMutex (output)  @ +0x118   (ModuleSingleBuffered::mOutputMutex -- ctor RWMutex(+0x118))
//   mRaceCarCrashes        @ +0x230   (Array<RaceCarCrash,8>; count word @ +0x2F0 == +0x230+0xC0,
//                                      ctor stores -1 == Array::MarkUnconstructed)
//   mTrafficCrashes        @ +0x2F8   (Array<TrafficCrash,160>; count word @ +0x7F8 == +0x2F8+0x500,
//                                      ctor stores -1 == Array::MarkUnconstructed)
//   mRecycledTrafficQueue  @ +0x1530  (EventQueue<TrafficRemovedEvent,25>; miLength @ +0x1538)
// The PC build reproduces these offsets via the natural layout of the real (reconstructed) member
// types; they are documented rather than static_asserted because the base RWMutex/DataBuffer
// sub-object widths are platform ABI dependent.
#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                          // CgsModule::IOBuffer                 // CgsModule::ModuleSingleBuffered
#include "GameShared/GameClasses/Containers/CgsArray.h"                            // Array<T,N>
#include "GameShared/GameClasses/Containers/CgsSet.h"                              // CgsContainers::Set<T,N>
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"                     // CgsContainers::FastBitArray<N>
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"              // CgsSceneManager::VolumeInstanceId
#include "BrnCommonTypes.h"                                                        // EntityId, Matrix44Affine
#include "GameSource/BurnoutConstants.h"                                           // EActiveRaceCarIndex
#include "GameSource/World/CrashModule/BrnRaceCarCrash.h"                          // BrnWorld::RaceCarCrash
#include "GameSource/World/CrashModule/BrnTrafficCrash.h"                          // BrnWorld::TrafficCrash
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleTrafficIOInterfaces.h" // CrashIO::TrafficInputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h" // VehicleManagerOutputInterface
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"                // BrnPhysics::Vehicle::eCrashTrafficType
#include "SharedClasses/BrnSharedConstants.h"                                     // BrnUpdateSet
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

namespace CgsModule { struct IOBufferStack; }
namespace BrnWorld { namespace CrashIO { struct InputBuffer_PreScene; struct OutputBuffer_PreScene; struct InputBuffer_PostPhysics; struct OutputBuffer_PostPhysics; } }

namespace BrnWorld
{
    // BrnCrashModule.h:37-42 -- crash-module capacity constants (DWARF).
    const u32 KU_MAX_RACE_CAR_CRASHES        = 8;
    const u32 KU_MAX_TRAFFIC_CRASHES         = 160;
    const u32 KU_MAX_FROZEN_TRAFFIC_VEHICLES = 160;
    const f32 KF_PLAYER_NETWORK_CAR_RESET_SECONDS = 5.0f;   // :42, 0x820CA524

    // BrnCrashModule.h:182 -- the world's crash module (single-buffered).
    // ------------------------------------------------------------------------
    // ⛔ BrnWorld::CrashModuleIO::OutputBuffer_PostScene IS DELETED (2026-08-25, crash exit).
    // IT NEVER EXISTED. It was a phantom type invented from the mangled signatures of the three
    // post-scene crash bridges, modelled here as `u8 maDeferredPayload[16]`, and that placeholder
    // was recorded across the campaign as "the single structural blocker for the whole crash-exit
    // path". There was nothing to recover: the crash module is a ModuleSingleBuffered and has ONE
    // output buffer. The bridges' real parameter type is BrnWorld::CrashIO::OutputBuffer_PreScene,
    // which is already fully modelled with the exact accessors they call.
    // The proof is at the caller (WorldModule::Update @0x827D63E8): it creates exactly four crash
    // IO buffers and no post-scene one, hands `v202` (the OutputBuffer_PreScene) to
    // CrashModule::PreSceneUpdate as its OUTPUT, and then passes that same `v202` in argument
    // slot 38 of EntityModulePostSceneUpdate -- which is the argument the three bridges receive.
    // See the full write-up on OutputBuffer_PreScene in SharedIO/BrnCrashModuleIO.h.
    // ⛔ DO NOT RE-ADD. Anything that "needs" this type is reading the mangled name, not the code.
    // ------------------------------------------------------------------------

    struct CrashModule : public CgsModule::ModuleSingleBuffered
    {
        // BrnCrashModule.h:254 -- "no crash" sentinel returned by the Find* searches (== -1 as u32).
        static const u32 KU_INVALID_CRASH = 0xFFFFFFFFu;

        // BrnCrashModule.h:222 -- prepare/release progress (the module's staged setup/teardown).
        enum EPrepareStage
        {
            E_PREPARESTAGE_START   = 0,
            E_PREPARESTAGE_MANAGER = 1,
            E_PREPARESTAGE_DONE    = 2,
        };

        // BrnCrashModule.h:229
        enum EReleaseStage
        {
            E_RELEASESTAGE_START   = 0,
            E_RELEASESTAGE_MANAGER = 1,
            E_RELEASESTAGE_DONE    = 2,
        };

        // BrnCrashModule.h:239 -- a frozen traffic vehicle's saved transform.
        struct FrozenTrafficTransform
        {
            u16            muVehicleId;   // :241
            Matrix44Affine mTransform;    // :243
        };

        // X360 0x827DE960. Default ctor: base ModuleSingleBuffered init (the two RWMutexes), then
        // mark the two crash arrays unconstructed (count = -1). Called by WorldModule::WorldModule.
        // CrashModule() is implicit: ARTIST emits it (0x827DE960) among the compiler-made members.

        // ---- ADDITIVE (called from WorldModule::Update / EntityModulePostPhysicsUpdate).
        //      Bodies in BrnCrashModule_RaceCarCrashes.cpp. ----
        void PreSceneUpdate( CgsModule::IOBufferStack* lpInputBufferStack,
                             CgsModule::IOBufferStack* lpOutputBufferStack,
                             const CrashIO::InputBuffer_PreScene* lpInput,
                             CrashIO::OutputBuffer_PreScene* lpOutput,
                             BrnUpdateSet lUpdateSet );
        void PostPhysicsUpdate( CgsModule::IOBufferStack* lpInputBufferStack,
                                CgsModule::IOBufferStack* lpOutputBufferStack,
                                const CrashIO::InputBuffer_PostPhysics* lpInput,
                                CrashIO::OutputBuffer_PostPhysics* lpOutput,
                                BrnUpdateSet lUpdateSet );

        // ---- LIFECYCLE. Bodies in BrnCrashModule_Lifecycle.cpp. These overrides must stay
        // declared here: without them `mCrashModule.Construct()` in WorldModule::WorldModule
        // resolves to the BASE CgsModule::ModuleSingleBuffered::Construct, every tunable below
        // reads ZERO -- including mbClearUpEnabled, which gates TickCrashes -- and no crash ever
        // ends. See the .cpp banner.
        void Construct() ;   // 0x827CAA28
        bool Prepare() ;     // 0x827B16D8
        bool Release() ;     // 0x827B1780
        void Reset();                // 0x827BF318

        // NOTE: the DWARF declares the full ModuleSingleBuffered override set
        // (Construct/Prepare/Release/Destruct), the PreSceneUpdate/PostPhysicsUpdate entry points
        // and the ~25 private crash-handling helpers. The traffic half, the network race-car
        // reset (ResetCrashedNetworkRaceCars / OnContactFromNetworkPlayer), the owned-traffic
        // publisher (GenerateOwnedTrafficUpdates) and its receive twin HandleNetworkCrashingTraffic
        // @0x827CB788 (G64-D2) are declared below.

    private:
        void HandleGameActions(const CrashIO::InputBuffer_PreScene* lpInput,
                               CrashIO::OutputBuffer_PreScene* lpOutput); // 0x827D08D0
        void ForceClearupAllCrashes(CrashIO::OutputBuffer_PreScene* lpOutput); // 0x827CDD28
        void OnNetworkPlayerDisconnected(EActiveRaceCarIndex lePlayer,
                                         CrashIO::OutputBuffer_PreScene* lpOutput); // 0x827CCEE8
        void OnTrafficCarRemovedFromCrash(u32 luVehicleIndex, EActiveRaceCarIndex leOwner); // 0x827C67E0
        // ---- the RACE-CAR crash half, landed 2026-08-25. Bodies in
        //      BrnCrashModule_RaceCarCrashes.cpp. (The traffic/network helpers PreSceneUpdate and
        //      PostPhysicsUpdate also call are PARKED there, with a loud one-shot each.)
        void ProcessCrashedRaceCarEvents( const CrashIO::InputBuffer_PostPhysics* lpInput,
                                          CrashIO::OutputBuffer_PostPhysics* lpOutput );   // 0x827CAAB8
        void TickCrashes( const CrashIO::InputBuffer_PreScene* lpInput );                  // 0x827C6490
        void ClearupCrashes( const CrashIO::InputBuffer_PreScene* lpInput,
                             CrashIO::OutputBuffer_PreScene* lpOutput );                   // 0x827CDE98
        void ResetRaceCarFromCrashIndex( CrashIO::OutputBuffer_PreScene* lpOutput,
                                         u32 luCrashIndex, bool lbRemoveRaceCar );         // 0x827C6C40

        // ---- the NETWORK race-car reset (crash parity 2026-09-23, G64-D4 / G65-D1). Bodies in
        //      BrnCrashModule_RaceCarCrashes.cpp; both run only in an online game mode.
        void ResetCrashedNetworkRaceCars( const CrashIO::InputBuffer_PreScene* lpInput,
                                          CrashIO::OutputBuffer_PreScene* lpOutput );      // 0x827CE6E0
        void OnContactFromNetworkPlayer( EActiveRaceCarIndex lePlayer );                   // 0x827C62E8
        // (G64-D3) the owned crashing-traffic transforms published for the other players.
        void GenerateOwnedTrafficUpdates( const CrashIO::InputBuffer_PostPhysics* lpInput,
                                          CrashIO::OutputBuffer_PostPhysics* lpOutput );   // 0x827C53F0
        // (G64-D2, crash parity FX-NETCRASH 2026-09-24; DWARF BrnCrashModule.cpp:1054) the other
        // players' crashing-traffic transforms: replayed onto the physics module, new wrecks
        // opened, stopped ones cleared up.
        void HandleNetworkCrashingTraffic( const CrashIO::InputBuffer_PreScene* lpInput,
                                           CrashIO::OutputBuffer_PreScene* lpOutput );     // 0x827CB788

        // X360 0x827C6AD8. Linear search of mRaceCarCrashes for the crash record owned by the
        // given active-race-car slot; returns its index, or KU_INVALID_CRASH (-1) if none.
        u32 FindCrashForRaceCar(EActiveRaceCarIndex leActiveRaceCarIndex) const;
        u32 FindCrashForTrafficVehicle(u32 luVehicleIndex) const;
        void AddCrashingTrafficVehicle(CgsSceneManager::VolumeInstanceId lVehicle, CgsSceneManager::EntityId lCrasher,
                                       BrnPhysics::Vehicle::eCrashTrafficType leType);
        void ProcessSlammedTrafficEvents(const CrashIO::InputBuffer_PostPhysics* lpInput);
        void HandleNewCrashingTraffic(const CrashIO::InputBuffer_PostPhysics* lpInput);
        void HandleRecoveredSlammedTraffic(const CrashIO::InputBuffer_PostPhysics* lpInput);
        void HandleCleanedUpTrafficEvents(const CrashIO::InputBuffer_PostPhysics* lpInput);
        void ClearUpRecycledTraffic(CrashIO::OutputBuffer_PreScene* lpOutput);


        // X360 0x827BBB10. True when the traffic vehicle (luVehicle, < KU_MAX_TOTAL_TRAFFIC == 600)
        // is present in mRecycledTrafficQueue, i.e. it will be removed/recycled next frame.
        bool WillTrafficVehicleBeRecycledNextFrame(u16 luVehicle);

        // ----- members (DWARF order/types; offsets in the banner above) -----
        EPrepareStage mePrepareStage;                                     // :257
        EReleaseStage meReleaseStage;                                     // :258

        CgsContainers::Array<RaceCarCrash, 8>   mRaceCarCrashes;                         // :260  (@ +0x230)
        CgsContainers::Array<TrafficCrash, 160> mTrafficCrashes;                         // :261  (@ +0x2F8)

        CgsContainers::FastBitArray<8>   mCrashingRaceCars;               // :263
        CgsContainers::FastBitArray<600> mCrashingTraffic;                // :264
        CgsContainers::FastBitArray<600> mCrashingNetworkTraffic;         // :265
        // :266 declares int8_t[601] on PS3; ARTIST's array is 600 bytes: Reset memsets 600 from +0x8A8
        // (0x827BF38C) and maCrashingTrafficForPlayers starts right after it at +0xB00 (Reset clears
        // set[0]'s count at +0xC40 = +0xB00 + 320, 0x827BF3A0/0x827BF3B8; PreSceneUpdate stores
        // meLocalActiveRaceCarIndex at +0x1520, 0x827D3B20).
        s8                               maiSlammedTrafficOwners[600];

        CgsContainers::Set<u16, 160>                    maCrashingTrafficForPlayers[8];  // :268

        EActiveRaceCarIndex meLocalActiveRaceCarIndex;                    // :270
        f32                 mfPlayerCrashTime;                            // :271
        bool                mbFastCrashesForAI;                           // :272
        bool                mbIsOnlineGameMode;                           // :273
        bool                mbIsShowtimeGameMode;                         // :274
        bool                mbClearUpEnabled;                             // :275
        s8                  miNumCrashExtensions;                         // :276
        u8                  muNumFramesBeforeStateChange;                 // :277
        bool                mbNeedToSendEndingMessage;                    // :278
        bool                mbIsInAGameMode;                              // :279

        BrnPhysics::Vehicle::VehicleManagerOutputInterface::RemovedTrafficEventQueue
                            mRecycledTrafficQueue;                        // :283  (@ +0x1530)

        CrashIO::TrafficInputInterface::TrafficVehicleBits mTrafficRenderedLastFrame;      // :285
        CrashIO::TrafficInputInterface::TrafficVehicleBits mTrafficFarFromCameraLastFrame; // :286
    };
}

// Bodies whose asserts name this header: the original keeps them here, so every caller sees them.
#define CGS_BRNCRASHMODULE_H_BODY "..\\..\\..\\GameSource\\World/CrashModule/BrnCrashModule.h"

namespace BrnWorld
{
    // 0x827BBB10. True when the traffic vehicle luVehicle is queued in mRecycledTrafficQueue (the
    // vehicle-manager removed-traffic events mirrored for this frame), i.e. it will be recycled on
    // the next frame. Each queued TrafficRemovedEvent carries the removed vehicle's packed
    // EntityId; the X360 extracts its 14-bit Burnout entity index ((word >> 10) & 0x3FFF) and
    // compares it to luVehicle. Asserts luVehicle is a valid traffic index (< KU_MAX_TOTAL_TRAFFIC
    // == 600 == 0x258).
    inline bool CrashModule::WillTrafficVehicleBeRecycledNextFrame(u16 luVehicle)
    {
        CGS_ASSERT_AT(luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC, "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_BRNCRASHMODULE_H_BODY, 467);

        // DWARF (_compile/BrnWorldUnity.cpp) locals: liEvent (h:469) and the event reference
        // lRecycledEvent (h:474); the length is re-read every pass (ARTIST 0x827BBB7C).
        for (s32 liEvent = 0; liEvent < mRecycledTrafficQueue.GetLength(); ++liEvent)
        {
            const BrnPhysics::Vehicle::TrafficRemovedEvent& lRecycledEvent = mRecycledTrafficQueue.GetEvent(liEvent);
            if (((static_cast<u32>(lRecycledEvent.mRemovedVehicleEntityId) >> 10) & 0x3FFFu) == static_cast<u32>(luVehicle))
            {
                return true;
            }
        }

        return false;
    }
}

#undef CGS_BRNCRASHMODULE_H_BODY
