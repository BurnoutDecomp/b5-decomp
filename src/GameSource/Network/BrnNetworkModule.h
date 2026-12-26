#ifndef BRN_NETWORK_MODULE_H
#define BRN_NETWORK_MODULE_H
#define CGS_ARTIST_BRNNETWORKMODULE_FILE "..\\..\\..\\GameSource\\Network/BrnNetworkModule.h"
// ============================================================================
// b5-decomp/src/GameSource/Network/BrnNetworkModule.h
// ============================================================================
// BrnNetwork::BrnNetworkModule -- the engine's networking module. BrnGame::BrnGameModule owns it
// by value, constructs it, and drives it every frame through DoUpdate_NetworkPreSim
// (ProcessBeforeSimulation) and DoUpdate_NetworkPostSim (ProcessAfterSimulation).
//
// It is a full CgsModule::ModuleSingleBuffered. The console constructor stores the base vtable,
// builds the base's two RWMutexes (+0x10 / +0x118), then stores this class's vtable and builds the
// embedded BrnNetworkManager at +0x280.
//
// VTABLE (console, 18 slots). Slots 0..15 are the base's; this class overrides two of them and
// appends two new virtuals:
//   0 ModuleSingleBuffered::Construct()      1 ModuleSingleBuffered::Prepare()
//   2 BrnNetworkModule::Release()            3 BrnNetworkModule::Destruct()
//   4 ModuleSingleBuffered::Update()         5 ModuleSingleBuffered::SetMultiThreaded(bool)
//   6..9 the four Lock/Unlock hooks          10..13 the four DataStructure hooks
//   14 CreateInputDataStructure()            15 CreateOutputDataStructure()
//   16 BrnNetworkModule::Construct(bool)     17 BrnNetworkModule::Prepare(OutputBuffer*, ...)
// Construct(bool) and Prepare(...) are NEW virtuals that hide the base's argument-less
// Construct()/Prepare(); Release()/Destruct() are true overrides (marked `override`). The tree's
// CgsModule::Module adds a virtual destructor ahead of these (see CgsModule.h), so host slot
// numbers are one higher; every call is made by name, so the order stays self-consistent.
//
// LAYOUT (console byte offsets; the object is 866,560 bytes on the console). Every member below is
// the REAL typed member in declaration order. Host pointer widths move everything after the
// vtable pointer, so only pointer-free runs are pinned (relative offsets) in _AssertLayout().
//   +0x228   mbIsUpdating                    (every accessor asserts it)
//   +0x280   mNetworkManager                 BrnNetworkManager
//   +614656  mePrepareStage / +614660 meReleaseStage
//   +614664  mbOutputSendUpdateMessages / +614665 mbOutputRecvUpdateMessages / +614666 mbPadIdle
//   +614668  maCachedPlayerIDsInGame[8] / +614700 miCachedPlayersInGame
//   +614704  mVehicleDriverInputInterface    +620000 mVehicleInputInterface
//   +762176  mVehicleOutputInterface         +789840 mActiveRaceCarInterface
//   +800320  mTrafficNetworkInputInterface   +800432 mTrafficNetworkOutputInterface
//   +800576  mCrashNetworkInputInterface     +816080 mCrashNetworkOutputInterface
//   +818016  mTimerStatusOutputInterface     +818064 mGameStateToNetworkInterface
//   +818608  mNetworkToGameStateInterface    +827880 mPlayerVehicleControls
//   +827940  mGameEventQueue                 +829496 mTakedownEventInputQueue
//   +829832  mInputGuiEventQueue             +848280 mOutputGuiEventQueue
//   +852392  mNetworkEventQueue              +866408..+866444 the ten perf-monitor ids
// (+866448 .. +866560 is tail padding.)

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
// Order from ARTIST's network unity (0x82CD1384..0x82CD143C).
#include "GameSource/World/BrnWorldSharedConstants.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "SharedClasses/BrnSharedConstants.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "SharedClasses/BrnSharedConstants.h"                                   // BrnUpdateSet
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"              // CgsModule::ModuleSingleBuffered (base)
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"                     // CgsModule::IOBufferStack (the update legs' stacks)
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                        // CgsModule::EventQueue<T,N> (takedown input queue)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                // CgsModule::VariableEventQueue<N,16> (the three module-owned queues)
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                         // CgsGui::GuiEventQueueSmall (the output GUI queue)
#include "GameShared/GameClasses/System/Timer/CgsFrameRate.h"                   // CgsSystem::EFrameRate (Prepare)
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"        // CgsSystem::TimerStatusInterface (+818016)
#include "GameSource/Network/BrnNetworkManager.h"                               // BrnNetwork::BrnNetworkManager (+0x280)
#include "GameSource/Network/BrnNetworkModuleIO.h"                              // PreSimulationInputBuffer / PostSimulationInputBuffer / OutputBuffer
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"                     // NetworkPlayerID, EActiveRaceCarIndex
#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h"  // GameStateToNetworkInterface / NetworkToGameStateInterface
#include "GameSource/GameState/BrnGameStateModuleIO.h"                          // BrnGameState::GameStateModuleIO::GameEventQueue (+827940)
#include "GameSource/GameState/TakedownManager/BrnTakedownManagerTypes.h"       // BrnGameState::TakedownEvent
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h" // +614704
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"       // +620000
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"      // +762176
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // +789840
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficNetworkInterfaces.h"          // +800320 / +800432
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleNetworkIOInterfaces.h"                          // +800576 / +816080
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnPlayerVehicleControls.h"             // +827880

// Prepare's two pointer-only arguments. Neither is dereferenced by this header.
namespace BrnHW { struct LaunchData; }
namespace BrnResource { namespace GameDataIO { class AllocatorList; } }

namespace BrnNetwork
{
    // The module's output GUI event queue (+848280). Every AddOutputGuiEvent<T> instance publishes
    // through GetOutputGuiEventQueue()->AddEvent(event, T::GetEventType(), sizeof(T)).
    // DWARF: CgsGui::GuiEventQueueSmall, GuiEventQueueBase<4096,16> (CgsGuiEvent.h:188), which adds
    // no storage over VariableEventQueue<4096,16>.
    typedef CgsGui::GuiEventQueueSmall GuiEventQueueSmall;

    class BrnNetworkModule : public CgsModule::ModuleSingleBuffered
    {
    public:
        enum EPrepareStage
        {
            E_PREPARESTAGE_START           = 0,
            E_PREPARESTAGE_MODULE          = 1,
            E_PREPARESTAGE_NETWORK_MANAGER = 2,
            E_PREPARESTAGE_DONE            = 3,
        };

        enum EReleaseStage
        {
            E_RELEASESTAGE_START           = 0,
            E_RELEASESTAGE_NETWORK_MANAGER = 1,
            E_RELEASESTAGE_MODULE          = 2,
            E_RELEASESTAGE_DONE            = 3,
        };

        // ---- lifecycle -------------------------------------------------------------------------
        // Slot 16. Sets mbIsUpdating, runs the base Construct(), constructs the manager (handing it
        // this module and the juice flag), resets the stages, constructs every queue/interface,
        // clears the player-ID cache and registers the ten perf monitors.
        virtual void Construct(bool lbEnableJuice);

        // Slot 17. The staged prepare (EPrepareStage): base Prepare(), then the manager's Prepare
        // with the frame rate, the launch data and the network heap from the allocator list, then
        // the three module-owned queues' Prepare and the two update-message debug toggles. Returns
        // true once every stage is done. Holds the output buffer's write lock throughout.
        virtual bool Prepare(BrnNetworkModuleIO::OutputBuffer*                lpOutputBuffer,
                             CgsSystem::EFrameRate                            leFrameRate,
                             const BrnHW::LaunchData*                         lpLaunchData,
                             const BrnResource::GameDataIO::AllocatorList*    lpAllocatorList);

        // Slot 2. The staged release (EReleaseStage): the network-event queue and the two debug
        // toggles, then the manager, then the base Release().
        bool Release() ;

        // Slot 3. Destructs the manager and the game-event queue, clears the player-ID cache, then
        // the base Destruct().
        void Destruct() ;

        // ---- per-frame update (non-virtual; called by the game module's network legs) ----------
        // Returns whether the local player is in a game (DoUpdate_NetworkPreSim stores it).
        bool ProcessBeforeSimulation(CgsModule::IOBufferStack*                          lpInputBufferStack,
                                     CgsModule::IOBufferStack*                          lpOutputBufferStack,
                                     const BrnNetworkModuleIO::PreSimulationInputBuffer* lpInputBuffer,
                                     BrnNetworkModuleIO::OutputBuffer*                  lpOutputBuffer,
                                     BrnUpdateSet                                       lUpdateSet);

        void ProcessAfterSimulation(CgsModule::IOBufferStack*                           lpInputBufferStack,
                                    CgsModule::IOBufferStack*                           lpOutputBufferStack,
                                    const BrnNetworkModuleIO::PostSimulationInputBuffer* lpInputBuffer,
                                    BrnUpdateSet                                        lUpdateSet);

        void CacheNetworkPlayerIDsAtGameStart();
        void ClearCachedNetworkPlayerIDsAtGameEnd();

        // ---- accessors (each asserts the module is updating, then hands back its member) --------
        BrnGameState::GameStateModuleIO::GameEventQueue* GetGameEventQueue()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 328);
            return &mGameEventQueue;
        }

        // DecFIGS BrnNetworkModule.h:446, streamed assert h:448 (ARTIST 0x82542B38 li r5,0x1C0;
        // never inlined: its 64 callers call 0x82542AB8).
        BrnNetworkManager* GetNetworkManager()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 448);
            return &mNetworkManager;
        }

        // DecFIGS BrnNetworkModule.h:466, streamed assert h:468 (ARTIST 0x82542B58 li r5,0x1D4;
        // never inlined: its 16 callers, every AddOutputGuiEvent<T> among them, call it).
        GuiEventQueueSmall* GetOutputGuiEventQueue()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 468);
            return &mOutputGuiEventQueue;
        }

        // ??$AddOutputGuiEvent@V<T>...@BrnNetworkModule@BrnNetwork@@QAAXAAV<T>... == void
        // AddOutputGuiEvent<T>(T&) (DecFIGS BrnNetworkModule.h:477, streamed assert h:479; 15 ARTIST
        // instances, e.g. 0x825658C8): the queue's inline GuiEventQueueBase::AddGuiEvent<T> gives
        // ARTIST's `li r6,size / li r5,id / mr r4,ev` AddEvent call.
        template<typename TEvent>
        void AddOutputGuiEvent(TEvent& lEvent)
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 479);
            GetOutputGuiEventQueue()->AddGuiEvent(lEvent);
        }

        // DecFIGS BrnNetworkModule.h:493 (header inline).
        BrnNetworkModuleIO::GameStateToNetworkInterface* GetGameStateToNetworkInterface()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 495);
            return &mGameStateToNetworkInterface;
        }

        // Convenience forwards onto the GameState->Network mapping table (the network managers call
        // them directly). Declared-only; bodies land with the mapping-table TU.
        // DecFIGS BrnNetworkModule.h:545 (header inline; ARTIST keeps no copy).
        EActiveRaceCarIndex GetActiveRaceCarIndex(NetworkPlayerID lNetworkPlayerID)
        {
            return mGameStateToNetworkInterface.GetActiveRaceCarIndex(lNetworkPlayerID);
        }
        NetworkPlayerID GetNetworkPlayerID(EActiveRaceCarIndex leActiveRaceCarIndex)
        {
            return mGameStateToNetworkInterface.GetNetworkPlayerID(leActiveRaceCarIndex);
        }

        // DecFIGS BrnNetworkModule.h:374 (header inline).
        BrnPhysics::Vehicle::VehicleDriverInputInterface* GetVehicleDriverInputInterface()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 376);
            return &mVehicleDriverInputInterface;
        }
        // DecFIGS BrnNetworkModule.h:390 (header inline).
        BrnTraffic::BrnTrafficIO::TrafficNetworkInputInterface* GetTrafficInputInterface()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 392);
            return &mTrafficNetworkInputInterface;
        }
        // DecFIGS BrnNetworkModule.h:398 (header inline).
        const BrnTraffic::BrnTrafficIO::TrafficNetworkOutputInterface* GetTrafficOutputInterface() const
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 400);
            return &mTrafficNetworkOutputInterface;
        }
        // DecFIGS BrnNetworkModule.h:406 (header inline).
        BrnWorld::CrashIO::NetworkInputInterface* GetCrashInputInterface()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 408);
            return &mCrashNetworkInputInterface;
        }
        // DecFIGS BrnNetworkModule.h:414 (header inline).
        const BrnWorld::CrashIO::NetworkOutputInterface* GetCrashOutputInterface() const
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 416);
            return &mCrashNetworkOutputInterface;
        }
        // DecFIGS BrnNetworkModule.h:485 (header inline).
        BrnNetworkModuleIO::NetworkToGameStateInterface* GetNetworkToGameStateInterface()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 487);
            return &mNetworkToGameStateInterface;
        }
        // DecFIGS BrnNetworkModule.h:429 (header inline).
        BrnWorld::PlayerVehicleControls* GetPlayerVehicleControls()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 431);
            return &mPlayerVehicleControls;
        }
        // DecFIGS BrnNetworkModule.h:358 (header inline). ARTIST's out-of-line copy 0x82581658 (called from
        // BrnNetworkPlayer::HandleSendingUpdateMessage 0x8258EA3C) fires the streamed assert with line 360 (li r5,0x168;
        // FireAssert 0x825816E4): the declaration line plus two, as GetPlayerVehicleControls (:429 -> :431,
        // 0x82581834) and every other accessor of this class.
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* GetActiveRaceCarInterface() const
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 360);
            return &mActiveRaceCarInterface;
        }
        // DecFIGS BrnNetworkModule.h:310 (header inline).
        const CgsModule::EventQueue<BrnGameState::TakedownEvent, 8>* GetTakedownEventInputQueue() const
        {
            // ARTIST 0x825426C8 (164 B): the streamed assert at line 312 keeps this accessor out of line.
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 312);
            return &mTakedownEventInputQueue;
        }
        // DecFIGS BrnNetworkModule.h:456 places it in the header; kept out of line (see the .cpp).
        CgsModule::VariableEventQueue<18432, 16>*                         GetInputGuiEventQueue();

        // Returns the tree-wide pointer-only name BrnNetworkModuleIO::NetworkEventQueue (declared in
        // BrnNetworkModuleIO.h); the member itself is the real VariableEventQueue<14000,16>.
        // DecFIGS BrnNetworkModule.h:528 (header inline).
        BrnNetworkModuleIO::NetworkEventQueue* GetNetworkEventQueue()
        {
            CGS_ASSERT_STREAM_AT(mbIsUpdating,
                "Can not use this function unless module is updating\n",
                CGS_ARTIST_BRNNETWORKMODULE_FILE, 530);
            return &mNetworkEventQueue;
        }

        // DecFIGS BrnNetworkModule.h:512 places it in the header; kept out of line (see the .cpp).
        bool IsSendUpdateMessageToBeShown() const;
        // DecFIGS BrnNetworkModule.h:520 places it in the header; kept out of line (see the .cpp).
        bool IsRecvUpdateMessageToBeShown() const;

    private:
        // Never called: compile-time pins of the pointer-free member runs (BrnNetworkModule.cpp).
        static void _AssertLayout();

        static const s32 KI_MAX_CACHED_PLAYERS_IN_GAME = 8;

        bool                                                    mbIsUpdating;                     // +0x228
        BrnNetworkManager                                       mNetworkManager;                  // +0x280
        EPrepareStage                                           mePrepareStage;                   // +614656
        EReleaseStage                                           meReleaseStage;                   // +614660
        bool                                                    mbOutputSendUpdateMessages;       // +614664
        bool                                                    mbOutputRecvUpdateMessages;       // +614665
        bool                                                    mbPadIdle;                        // +614666
        NetworkPlayerID                                         maCachedPlayerIDsInGame[KI_MAX_CACHED_PLAYERS_IN_GAME]; // +614668
        s32                                                     miCachedPlayersInGame;            // +614700
        BrnPhysics::Vehicle::VehicleDriverInputInterface        mVehicleDriverInputInterface;     // +614704
        BrnPhysics::Vehicle::VehicleInputInterface              mVehicleInputInterface;           // +620000
        BrnPhysics::Vehicle::VehicleOutputInterface             mVehicleOutputInterface;          // +762176
        BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface mActiveRaceCarInterface; // +789840
        BrnTraffic::BrnTrafficIO::TrafficNetworkInputInterface  mTrafficNetworkInputInterface;    // +800320
        BrnTraffic::BrnTrafficIO::TrafficNetworkOutputInterface mTrafficNetworkOutputInterface;   // +800432
        BrnWorld::CrashIO::NetworkInputInterface                mCrashNetworkInputInterface;      // +800576
        BrnWorld::CrashIO::NetworkOutputInterface               mCrashNetworkOutputInterface;     // +816080
        CgsSystem::TimerStatusInterface                         mTimerStatusOutputInterface;      // +818016
        BrnNetworkModuleIO::GameStateToNetworkInterface         mGameStateToNetworkInterface;     // +818064
        BrnNetworkModuleIO::NetworkToGameStateInterface         mNetworkToGameStateInterface;     // +818608
        BrnWorld::PlayerVehicleControls                         mPlayerVehicleControls;           // +827880
        BrnGameState::GameStateModuleIO::GameEventQueue         mGameEventQueue;                  // +827940
        CgsModule::EventQueue<BrnGameState::TakedownEvent, 8>   mTakedownEventInputQueue;         // +829496
        CgsModule::VariableEventQueue<18432, 16>                mInputGuiEventQueue;              // +829832
        GuiEventQueueSmall                                      mOutputGuiEventQueue;             // +848280
        BrnNetworkModuleIO::NetworkEventQueue                   mNetworkEventQueue;               // +852392

        // Perf-monitor ids registered by Construct ("Module - Process before", "Module - Process
        // after", "... after 1".."... after 5", "Man - ProcessAfterSimulation()", "... after 7",
        // "... after 8").
        s32                                                     miNetworkBeforeSimPM;             // +866408
        s32                                                     miNetworkAfterSimPM;              // +866412
        s32                                                     miNetworkAfterSim1PM;             // +866416
        s32                                                     miNetworkAfterSim2PM;             // +866420
        s32                                                     miNetworkAfterSim3PM;             // +866424
        s32                                                     miNetworkAfterSim4PM;             // +866428
        s32                                                     miNetworkAfterSim5PM;             // +866432
        s32                                                     miNetworkAfterSim6PM;             // +866436
        s32                                                     miNetworkAfterSim7PM;             // +866440
        s32                                                     miNetworkAfterSim8PM;             // +866444
    };
}

#ifndef CGS_ARTIST_BRNNETWORKMODULE_H_FILE
#define CGS_ARTIST_BRNNETWORKMODULE_H_FILE "..\\..\\..\\GameSource\\Network/BrnNetworkModule.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnNetwork {
    // ARTIST keeps the copies 0x825818F8 / 0x825819A0; their asserts name this header.
    inline CgsModule::VariableEventQueue<18432, 16>* BrnNetworkModule::GetInputGuiEventQueue()
    {
        CGS_ASSERT_STREAM_AT(mbIsUpdating,
            "Can not use this function unless module is updating\n",
            CGS_ARTIST_BRNNETWORKMODULE_H_FILE, 458);
        return &mInputGuiEventQueue;
    }

    inline bool BrnNetworkModule::IsRecvUpdateMessageToBeShown() const
    {
        CGS_ASSERT_STREAM_AT(mbIsUpdating,
            "Can not use this function unless module is updating\n",
            CGS_ARTIST_BRNNETWORKMODULE_H_FILE, 522);
        return mbOutputRecvUpdateMessages;
    }
}

#endif

#undef CGS_ARTIST_BRNNETWORKMODULE_FILE
