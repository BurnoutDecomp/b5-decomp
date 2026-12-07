// ============================================================================
// b5-decomp/src/GameSource/Network/BrnNetworkModule.cpp
// ============================================================================
// BrnNetwork::BrnNetworkModule -- constructor, the staged lifecycle (Construct / Prepare / Release /
// Destruct), the player-ID cache pair, the two mapping-table forwards, the lock-guarded sub-object
// accessors, the per-frame update (ProcessBeforeSimulation / ProcessAfterSimulation) and the
// compile-time layout pins.
//
// Every accessor asserts mbIsUpdating ("Can not use this function unless module is updating") and
// then returns the address of its embedded member.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Network/BrnNetworkModule.cpp"
#include "GameSource/Network/BrnNetworkModule.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#define CGS_ARTIST_FILE_BRNNETWORKMODULE "..\\..\\..\\GameSource\\Network/BrnNetworkModule.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"                         // CgsDev::PerfMonCpu::AddMonitor
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"            // CgsDev::DebugInterface (the two update-message toggles)
#include "GameShared/GameClasses/Network/Utilities/CgsNetworkImageConverter.h"                     // CgsNetwork::NetworkImageConverter::SetupPerfmons
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"                               // CgsNetwork::PlayerManager::GetNextPlayerID
#include "GameShared/GameClasses/Network/Players/CgsNetworkPlayer.h"                               // CgsNetwork::KI_INVALID_PLAYER_ID
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h" // CgsNetwork::ServerInterfaceGames::IsPlayerInGame
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h" // CgsNetwork::ServerInterfaceConnection::IsLoggedIn
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                                          // the memory checks' log line
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h"                                 // AllocatorList::GetHeapAllocator
#include "GameSource/Resource/BrnResourceAllocator.h"                                              // PrintConsoleMemory, GetAvailableMemory, BRN_RESOURCE_MEMORY_CHECK
#include <cstddef>       // offsetof

// Asserts pass __FILE__; ARTIST's reads "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Network/BrnNetworkModule.cpp".

namespace BrnNetwork
{
    namespace
    {
        // Unevaluated pointer-to-member checks preserve the exact field-type gates
        // with the original compiler (which predates decltype/type_traits).
        template <class T, class C> char CheckNativeMemberType(T C::*);
    }

    // The console constructor has no stores of its own past the base and the embedded manager:
    // every store it makes is an inlined member constructor.
    //   - the four module-owned VariableEventQueues and the two queues nested in the vehicle
    //     driver-input / vehicle output interfaces: BaseVariableEventQueue() clears
    //     mbIsConstructed (one byte store at each queue's first byte);
    //   - mActiveRaceCarInterface's maCarsInTheRace array: Array() takes the unconstructed
    //     sentinel (-1 at interface +0x200);
    //   - mTimerStatusOutputInterface: the two embedded CgsSystem::Time members zero themselves.
    // The body is empty, as DWARF has it (no variable hints and no call list for the constructor:
    // _compile/BrnNetworkUnity.cpp names none, and "MarkUnconstructed" occurs nowhere in the dumps):
    // the members' own constructors make the stores (DWARF declares BaseVariableEventQueue() and Array()),
    // and explicit MarkUnconstructed() calls stored each flag a second time (264 B against ARTIST's
    // 240 B, 44.4 -> 87.6). Everything else (mbIsUpdating, the stages, the cache, the perf-monitor
    // ids) is left for Construct(bool), exactly as on the console.
    // Remaining difference (87.6, 244 vs 240 B): ARTIST schedules the offset set-up of the last
    // queue stores and the two Time stores a few instructions earlier (0x827E5E74 .. 0x827E5EDC).
    BrnNetworkModule::BrnNetworkModule()
    {
    }

    // The memory-map bank Prepare carves the manager's heap from ("Network Memory", bank 27).
    static const s32 KI_NETWORK_HEAP_BANK = 27;

    // Slot 16. Constructs the base and the embedded manager, resets the two stages, constructs
    // every owned queue and interface (in the console's call order), clears the player-ID cache,
    // then registers the ten perf monitors and the image converter's own monitors.
    // DWARF (_compile/BrnNetworkUnity.cpp, BrnNetworkModule.cpp:65) gives Construct one local, the
    // function-scope `int32_t liIndex`, and its call list names no ClearCachedNetworkPlayerIDsAtGameEnd
    // (that member has its own liIndex at :550): the cache clear is the loop written out here.
    // ARTIST computes the +0x96100 offset (mePrepareStage) before the +0x96104 one (0x825928EC /
    // 0x825928F0), so the two stage stores are written in that order.
    // Remaining difference (97.7, 1,320 vs 1,316 B): ARTIST keeps &mCrashNetworkOutputInterface in r27
    // across the queue Construct call and clears the queue through it (`stw r30,8(r27)`, 0x825929A8),
    // where ours forms this + 0xC73D8 again (lis/ori/stwx); ARTIST schedules the `std` of mUsedRaceCars
    // and the first flag store before the next call's argument setup (0x825929C8), ours after it.
    void BrnNetworkModule::Construct(bool lbEnableJuice)
    {
        s32 liIndex;

        mbIsUpdating = true;
        ModuleSingleBuffered::Construct();
        mNetworkManager.Construct(this, lbEnableJuice);

        mePrepareStage = E_PREPARESTAGE_START;
        meReleaseStage = E_RELEASESTAGE_DONE;

        GetGameEventQueue()->Construct();
        mInputGuiEventQueue.Construct();
        mOutputGuiEventQueue.Construct();
        mVehicleDriverInputInterface.Construct();
        mVehicleInputInterface.Construct();
        mTrafficNetworkInputInterface.Construct();       // inlined: queue Construct + mbDiverged = false
        mCrashNetworkInputInterface.Construct();
        mNetworkToGameStateInterface.Construct();        // inlined: the five queue Constructs + frame counter 0
        mCrashNetworkOutputInterface.Construct();        // the queue Construct...
        mCrashNetworkOutputInterface.Clear();            // ...then a second length reset
        mVehicleOutputInterface.Construct();             // inlined: three queues, used-cars bitset, flags
        mActiveRaceCarInterface.Clear();
        mGameStateToNetworkInterface.Construct();        // inlined: dirty-trick queue Construct + Clear()
        mTakedownEventInputQueue.Construct();
        mTrafficNetworkOutputInterface.Construct();
        mNetworkEventQueue.Construct();
        mTimerStatusOutputInterface.Clear();

        for (liIndex = 0; liIndex < KI_MAX_CACHED_PLAYERS_IN_GAME; ++liIndex)
        {
            maCachedPlayerIDsInGame[liIndex] = CgsNetwork::KI_INVALID_PLAYER_ID;
        }
        miCachedPlayersInGame = 0;

        mbIsUpdating  = false;
        mbIsNewModule = true;
        mbPadIdle     = true;

        miNetworkBeforeSimPM = CgsDev::PerfMonCpu::AddMonitor("Module - Process before",        CgsDev::E_PMP_8, false, 1.0f, true);
        miNetworkAfterSimPM  = CgsDev::PerfMonCpu::AddMonitor("Module - Process after",         CgsDev::E_PMP_8, false, 1.0f, true);
        miNetworkAfterSim1PM = CgsDev::PerfMonCpu::AddMonitor("Module - Process after 1",       CgsDev::E_PMP_9, false, 1.0f, true);
        miNetworkAfterSim2PM = CgsDev::PerfMonCpu::AddMonitor("Module - Process after 2",       CgsDev::E_PMP_9, false, 1.0f, true);
        miNetworkAfterSim3PM = CgsDev::PerfMonCpu::AddMonitor("Module - Process after 3",       CgsDev::E_PMP_9, false, 1.0f, true);
        miNetworkAfterSim4PM = CgsDev::PerfMonCpu::AddMonitor("Module - Process after 4",       CgsDev::E_PMP_9, false, 1.0f, true);
        miNetworkAfterSim5PM = CgsDev::PerfMonCpu::AddMonitor("Module - Process after 5",       CgsDev::E_PMP_9, false, 1.0f, true);
        miNetworkAfterSim6PM = CgsDev::PerfMonCpu::AddMonitor("Man - ProcessAfterSimulation()", CgsDev::E_PMP_9, false, 1.0f, true);
        miNetworkAfterSim7PM = CgsDev::PerfMonCpu::AddMonitor("Module - Process after 7",       CgsDev::E_PMP_9, false, 1.0f, true);
        miNetworkAfterSim8PM = CgsDev::PerfMonCpu::AddMonitor("Module - Process after 8",       CgsDev::E_PMP_9, false, 1.0f, true);

        CGS_ASSERT_AT(miNetworkBeforeSimPM >= 0,
            "miNetworkBeforeSimPM >= 0",
            CGS_ARTIST_FILE, 119 /* ARTIST 0x82592C54 */);
        CGS_ASSERT_AT(miNetworkAfterSimPM  >= 0,
            "miNetworkAfterSimPM >= 0",
            CGS_ARTIST_FILE, 120 /* ARTIST 0x82592C7C */);
        CGS_ASSERT_AT(miNetworkAfterSim1PM >= 0,
            "miNetworkAfterSim1PM >= 0",
            CGS_ARTIST_FILE, 121 /* ARTIST 0x82592CA4 */);
        CGS_ASSERT_AT(miNetworkAfterSim2PM >= 0,
            "miNetworkAfterSim2PM >= 0",
            CGS_ARTIST_FILE, 122 /* ARTIST 0x82592CCC */);
        CGS_ASSERT_AT(miNetworkAfterSim3PM >= 0,
            "miNetworkAfterSim3PM >= 0",
            CGS_ARTIST_FILE, 123 /* ARTIST 0x82592CF4 */);
        CGS_ASSERT_AT(miNetworkAfterSim4PM >= 0,
            "miNetworkAfterSim4PM >= 0",
            CGS_ARTIST_FILE, 124 /* ARTIST 0x82592D1C */);
        CGS_ASSERT_AT(miNetworkAfterSim5PM >= 0,
            "miNetworkAfterSim5PM >= 0",
            CGS_ARTIST_FILE, 125 /* ARTIST 0x82592D44 */);
        CGS_ASSERT_AT(miNetworkAfterSim6PM >= 0,
            "miNetworkAfterSim6PM >= 0",
            CGS_ARTIST_FILE, 126 /* ARTIST 0x82592D6C */);
        CGS_ASSERT_AT(miNetworkAfterSim7PM >= 0,
            "miNetworkAfterSim7PM >= 0",
            CGS_ARTIST_FILE, 127 /* ARTIST 0x82592D94 */);
        CGS_ASSERT_AT(miNetworkAfterSim8PM >= 0,
            "miNetworkAfterSim8PM >= 0",
            CGS_ARTIST_FILE, 128 /* ARTIST 0x82592DBC */);

        CgsNetwork::NetworkImageConverter::SetupPerfmons();
    }

    // Slot 17. Each stage stores its own number and falls through to the next; a failing stage
    // breaks out with false so the next call resumes there. The output buffer stays write-locked
    // for the whole call and the heap is fetched before the switch.
    bool BrnNetworkModule::Prepare(BrnNetworkModuleIO::OutputBuffer*             lpOutputBuffer,
                                   CgsSystem::EFrameRate                         leFrameRate,
                                   const BrnHW::LaunchData*                      lpLaunchData,
                                   const BrnResource::GameDataIO::AllocatorList* lpAllocatorList)
    {
        mbIsUpdating = true;
        lpOutputBuffer->LockForWrite();

        CgsMemory::HeapMalloc* lpHeapMalloc = lpAllocatorList->GetHeapAllocator(KI_NETWORK_HEAP_BANK);

        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
            mePrepareStage = E_PREPARESTAGE_START;
            // fall through
        case E_PREPARESTAGE_MODULE:
            mePrepareStage = E_PREPARESTAGE_MODULE;
            if (!ModuleSingleBuffered::Prepare())
            {
                break;
            }
            BrnResource::PrintConsoleMemory("Network prepare start");
            // fall through
        case E_PREPARESTAGE_NETWORK_MANAGER:
            mePrepareStage = E_PREPARESTAGE_NETWORK_MANAGER;
            if (!mNetworkManager.Prepare(leFrameRate, lpLaunchData, lpHeapMalloc))
            {
                break;
            }
            // fall through
        case E_PREPARESTAGE_DONE:
        {
            mePrepareStage = E_PREPARESTAGE_DONE;
            meReleaseStage = E_RELEASESTAGE_START;

            CGS_ASSERT_AT(mInputGuiEventQueue.Prepare(),
                "mInputGuiEventQueue.Prepare()",
                CGS_ARTIST_FILE, 198 /* ARTIST 0x8259B448 */);
            CGS_ASSERT_AT(mOutputGuiEventQueue.Prepare(),
                "mOutputGuiEventQueue.Prepare()",
                CGS_ARTIST_FILE, 199 /* ARTIST 0x8259B47C */);
            CGS_ASSERT_AT(mNetworkEventQueue.Prepare(),
                "mNetworkEventQueue.Prepare()",
                CGS_ARTIST_FILE, 200 /* ARTIST 0x8259B4B0 */);

            CgsDev::DebugInterface lDebugInterface;
            mbOutputSendUpdateMessages = false;
            mbOutputRecvUpdateMessages = false;
            lDebugInterface.RegisterVariable(&mbOutputSendUpdateMessages, "Network", "Output SendUpdateMessages");
            lDebugInterface.RegisterVariable(&mbOutputRecvUpdateMessages, "Network", "Output RecvUpdateMessages");

            mbPadIdle = true;
            lpOutputBuffer->UnlockForWrite();
            mbIsUpdating = false;
            return true;
        }
        default:
            CGS_FAIL_AT(
                "unknown prepare stage",
                CGS_ARTIST_FILE, 221 /* ARTIST 0x8259B55C */);
            break;
        }

        lpOutputBuffer->UnlockForWrite();
        mbIsUpdating = false;
        return false;
    }

    // Slot 2. The mirror of Prepare: drop the debug toggles and release the network-event queue,
    // then the manager, then the base; the last stage clears the game-event queue and re-arms the
    // prepare stages.
    bool BrnNetworkModule::Release()
    {
        mbIsUpdating = true;

        switch (meReleaseStage)
        {
        case E_RELEASESTAGE_START:
        {
            meReleaseStage = E_RELEASESTAGE_START;
            CgsDev::DebugInterface lDebugInterface;
            lDebugInterface.UnregisterVariable(&mbOutputSendUpdateMessages);
            lDebugInterface.UnregisterVariable(&mbOutputRecvUpdateMessages);
            CGS_ASSERT_AT(mNetworkEventQueue.Release(),
                "mNetworkEventQueue.Release()",
                CGS_ARTIST_FILE, 257 /* ARTIST 0x82592E8C */);
        }
            // fall through
        case E_RELEASESTAGE_NETWORK_MANAGER:
            meReleaseStage = E_RELEASESTAGE_NETWORK_MANAGER;
            if (!mNetworkManager.Release())
            {
                break;
            }
            // fall through
        case E_RELEASESTAGE_MODULE:
            meReleaseStage = E_RELEASESTAGE_MODULE;
            if (!ModuleSingleBuffered::Release())
            {
                break;
            }
            // fall through
        case E_RELEASESTAGE_DONE:
            GetGameEventQueue()->Clear();
            mbIsUpdating   = false;
            meReleaseStage = E_RELEASESTAGE_DONE;
            mePrepareStage = E_PREPARESTAGE_START;
            mbPadIdle      = true;
            return true;
        default:
            CGS_FAIL_AT(
                "unknown release stage",
                CGS_ARTIST_FILE, 300 /* ARTIST 0x82592F30 */);
            break;
        }

        mbIsUpdating = false;
        return false;
    }

    // Slot 3.
    void BrnNetworkModule::Destruct()
    {
        mbIsUpdating = true;
        mNetworkManager.Destruct();
        mGameEventQueue.Destruct();
        ClearCachedNetworkPlayerIDsAtGameEnd();
        ModuleSingleBuffered::Destruct();
        mbIsUpdating = false;
    }

    // Records, in registry order, every player the games component reports as in the game.
    void BrnNetworkModule::CacheNetworkPlayerIDsAtGameStart()
    {
        CGS_ASSERT_AT(mNetworkManager.GetServerInterface(),
            "mNetworkManager.GetServerInterface()", CGS_ARTIST_FILE, 515 /* ARTIST 0x82581A70 */);


        CgsNetwork::ServerInterfaceGames* lpServerInterfaceGames = mNetworkManager.GetServerInterface()->GetGameComponent();
        CgsNetwork::PlayerManager*        lpPlayerManager        = mNetworkManager.GetPlayerManager();
        NetworkPlayerID                   lPlayerID              = CgsNetwork::KI_INVALID_PLAYER_ID;

        CGS_ASSERT_AT(lpServerInterfaceGames,
            "lpServerInterfaceGames", CGS_ARTIST_FILE, 521 /* ARTIST 0x82581AA4 */);

        CGS_ASSERT_AT(lpPlayerManager,
            "lpPlayerManager", CGS_ARTIST_FILE, 522 /* ARTIST 0x82581AC8 */);

        miCachedPlayersInGame = 0;
        while (lpPlayerManager->GetNextPlayerID(&lPlayerID, CgsNetwork::PlayerManager::E_CONSIDER_PLAYERS_WHO_HAVE_FINALISED))
        {
            if (lpServerInterfaceGames->IsPlayerInGame(lPlayerID))
            {
                maCachedPlayerIDsInGame[miCachedPlayersInGame] = lPlayerID;
                ++miCachedPlayersInGame;
            }
        }
    }

    void BrnNetworkModule::ClearCachedNetworkPlayerIDsAtGameEnd()
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_CACHED_PLAYERS_IN_GAME; ++liIndex)
        {
            maCachedPlayerIDsInGame[liIndex] = CgsNetwork::KI_INVALID_PLAYER_ID;
        }
        miCachedPlayersInGame = 0;
    }

    // Returns whether the local player is in the game (DoUpdate_NetworkPreSim keeps it). Snapshots
    // the pre-sim input under its read lock, runs the manager, then publishes the module's staged
    // queues and interfaces into the output buffer and empties the module-side queues.
    bool BrnNetworkModule::ProcessBeforeSimulation(CgsModule::IOBufferStack*                          lpInputBufferStack,
                                                   CgsModule::IOBufferStack*                          lpOutputBufferStack,
                                                   const BrnNetworkModuleIO::PreSimulationInputBuffer* lpInputBuffer,
                                                   BrnNetworkModuleIO::OutputBuffer*                  lpOutputBuffer,
                                                   BrnUpdateSet                                       lUpdateSet)
    {
        CgsDev::PerfMonCpu::StartMonitor(miNetworkBeforeSimPM);
        mbIsUpdating = true;

        lpOutputBuffer->LockForWrite();
        lpInputBuffer->LockForRead();

        mbPadIdle                   = lpInputBuffer->IsPadIdle();
        mTimerStatusOutputInterface = *lpInputBuffer->GetTimerStatusInterface();
        mNetworkManager.SetActiveControllerPort(lpInputBuffer->GetControllerPort());
        mNetworkManager.SetSysMenuOnScreen(lpInputBuffer->IsSysMenuOnScreen());

        lpInputBuffer->UnlockForRead();

        mNetworkManager.ProcessBeforeSimulation(lpInputBuffer, lpOutputBuffer,
                                                mTimerStatusOutputInterface.GetGameTimerStatus(), lUpdateSet);

        lpOutputBuffer->SetIsPlaying(mNetworkManager.GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame() &&
                                     mNetworkManager.GetServerInterface()->GetGameComponent()->IsGameStarted());
        lpOutputBuffer->SetIsInInvite(mNetworkManager.GetNetworkInviteManager()->IsInInvite());
        lpOutputBuffer->SetConnected(mNetworkManager.GetServerInterface()->GetConnectionComponent()->IsLoggedIn());

        *lpOutputBuffer->GetGameEventQueue() = *GetGameEventQueue();
        GetGameEventQueue()->Clear();

        lpOutputBuffer->GetGuiEventQueue()->Append(*GetOutputGuiEventQueue());
        GetOutputGuiEventQueue()->Clear();

        *lpOutputBuffer->GetVehicleDriverInputInterface() = mVehicleDriverInputInterface;
        *lpOutputBuffer->GetVehicleInputInterface()       = mVehicleInputInterface;

        *lpOutputBuffer->GetTrafficNetworkInputInterface() = mTrafficNetworkInputInterface;

        *lpOutputBuffer->GetCrashNetworkInputInterface()  = mCrashNetworkInputInterface;
        *lpOutputBuffer->GetNetworkToGameStateInterface() = mNetworkToGameStateInterface;

        lpOutputBuffer->GetNetworkEventQueue()->Append(*GetNetworkEventQueue());
        GetNetworkEventQueue()->Clear();

        lpOutputBuffer->UnlockForWrite();

        const bool lbLocalPlayerInGame = GetNetworkManager()->GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame();

        mbIsUpdating = false;
        CgsDev::PerfMonCpu::StopMonitor(miNetworkBeforeSimPM);
        return lbLocalPlayerInGame;
    }

    // Takes the post-sim input under its read lock: resets the module's network-side inputs, copies
    // the sim's outputs into the module's interfaces, merges the GUI input events, then runs the
    // manager. Ten perf monitors bracket the legs, and four memory checks compare the free memory
    // against the reading taken on entry.
    void BrnNetworkModule::ProcessAfterSimulation(CgsModule::IOBufferStack*                           lpInputBufferStack,
                                                  CgsModule::IOBufferStack*                           lpOutputBufferStack,
                                                  const BrnNetworkModuleIO::PostSimulationInputBuffer* lpInputBuffer,
                                                  BrnUpdateSet                                        lUpdateSet)
    {
        u32 luAvailableMemory = BrnResource::GetAvailableMemory();
        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 426);

        CgsDev::PerfMonCpu::StartMonitor(miNetworkAfterSimPM);
        mbIsUpdating = true;

        CgsDev::PerfMonCpu::StartMonitor(miNetworkAfterSim1PM);
        lpInputBuffer->LockForRead();
        CgsDev::PerfMonCpu::StopMonitor(miNetworkAfterSim1PM);

        CgsDev::PerfMonCpu::StartMonitor(miNetworkAfterSim2PM);
        if (mNetworkManager.GetServerInterface()->GetGameComponent()->IsLocalPlayerInGame() &&
            mNetworkManager.GetServerInterface()->GetGameComponent()->IsGameStarted() &&
            lpInputBuffer->GetGameStateToNetworkInterface()->GetIsInOnlineGameMode())
        {
            CGS_ASSERT_STREAM_AT(mTimerStatusOutputInterface.GetSimTimerStatus()->GetTimeStepMultiplier() == 1.0f,
                       "Some criminal has put an online game into slowmo!\n", CGS_ARTIST_FILE, 444);
        }
        CgsDev::PerfMonCpu::StopMonitor(miNetworkAfterSim2PM);

        CgsDev::PerfMonCpu::StartMonitor(miNetworkAfterSim3PM);
        mVehicleDriverInputInterface.Clear();
        mVehicleInputInterface.Construct();
        mTrafficNetworkInputInterface.Construct();
        mCrashNetworkInputInterface.Clear();
        mNetworkToGameStateInterface.Construct();
        CgsDev::PerfMonCpu::StopMonitor(miNetworkAfterSim3PM);

        CgsDev::PerfMonCpu::StartMonitor(miNetworkAfterSim4PM);
        mVehicleOutputInterface        = *lpInputBuffer->GetVehicleOutputInterface();
        mActiveRaceCarInterface        = *lpInputBuffer->GetActiveRaceCarInterface();
        mPlayerVehicleControls         = *lpInputBuffer->GetPlayerVehicleControls();
        mTrafficNetworkOutputInterface = *lpInputBuffer->GetTrafficNetworkOutputInterface();
        mCrashNetworkOutputInterface.Append(lpInputBuffer->GetCrashNetworkOutputInterface());
        mGameStateToNetworkInterface   = *lpInputBuffer->GetGameStateToNetworkInterface();
        mTakedownEventInputQueue.Clear();
        mTakedownEventInputQueue.Append(*lpInputBuffer->GetTakedownEventInputQueue());
        CgsDev::PerfMonCpu::StopMonitor(miNetworkAfterSim4PM);

        CgsDev::PerfMonCpu::StartMonitor(miNetworkAfterSim5PM);
        mInputGuiEventQueue.Clear();
        GetInputGuiEventQueue()->Append(*lpInputBuffer->GetGuiEventQueue());
        CgsDev::PerfMonCpu::StopMonitor(miNetworkAfterSim5PM);

        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 475);

        CgsDev::PerfMonCpu::StartMonitor(miNetworkAfterSim6PM);
        mNetworkManager.ProcessAfterSimulation(lpInputBuffer, lUpdateSet);
        // [PC HARNESS, not console code] the LAN test harness samples the manager's sign-in / game state;
        // inert unless BRN_NET_HOST or BRN_NET_JOIN is set.
        CgsDev::PerfMonCpu::StopMonitor(miNetworkAfterSim6PM);

        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 480);

        CgsDev::PerfMonCpu::StartMonitor(miNetworkAfterSim7PM);
        lpInputBuffer->UnlockForRead();
        CgsDev::PerfMonCpu::StopMonitor(miNetworkAfterSim7PM);

        CgsDev::PerfMonCpu::StartMonitor(miNetworkAfterSim8PM);
        CgsDev::PerfMonCpu::StopMonitor(miNetworkAfterSim8PM);

        mbIsUpdating = false;
        CgsDev::PerfMonCpu::StopMonitor(miNetworkAfterSimPM);

        BRN_RESOURCE_MEMORY_CHECK_AT(luAvailableMemory, CGS_ARTIST_FILE, 498);
    }

    // The other member accessors are header inline, as DecFIGS places them (BrnNetworkModule.h:
    // 310..545). These three stay out of line for now: their only ARTIST callers
    // (BrnNetworkPlayer::HandleSendingUpdateMessage, TellNetworkCarAboutRecievedUpdateMessage,
    // ProcessAfterSimulation) call the copies 0x825818F8 / 0x825819A0 / 0x82581850, while our
    // larger reconstructions of those callers would inline them and drop the exact copies.
    CgsModule::VariableEventQueue<18432, 16>* BrnNetworkModule::GetInputGuiEventQueue()
    {
        CGS_ASSERT_STREAM_AT(mbIsUpdating,
            "Can not use this function unless module is updating\n",
            CGS_ARTIST_FILE_BRNNETWORKMODULE, 458);
        return &mInputGuiEventQueue;
    }

    bool BrnNetworkModule::IsSendUpdateMessageToBeShown() const
    {
        CGS_ASSERT_STREAM_AT(mbIsUpdating,
            "Can not use this function unless module is updating\n",
            CGS_ARTIST_FILE_BRNNETWORKMODULE, 514);
        return mbOutputSendUpdateMessages;
    }

    bool BrnNetworkModule::IsRecvUpdateMessageToBeShown() const
    {
        CGS_ASSERT_STREAM_AT(mbIsUpdating,
            "Can not use this function unless module is updating\n",
            CGS_ARTIST_FILE_BRNNETWORKMODULE, 522);
        return mbOutputRecvUpdateMessages;
    }

    // Never called. The object starts with a vtable pointer, so no member has a meaningful ABSOLUTE
    // host offset; what is pinned is (a) that every sub-object is the real type, never a byte blob,
    // and (b) the pointer-free runs, as console deltas from the run's first member.
    void BrnNetworkModule::_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(CheckNativeMemberType<BrnNetworkManager>(&BrnNetworkModule::mNetworkManager)) == 1),
                      "mNetworkManager must be the real BrnNetworkManager");
        CGS_STATIC_ASSERT((sizeof(CheckNativeMemberType<BrnPhysics::Vehicle::VehicleDriverInputInterface>(&BrnNetworkModule::mVehicleDriverInputInterface)) == 1),
                      "mVehicleDriverInputInterface must be the real type");
        CGS_STATIC_ASSERT((sizeof(CheckNativeMemberType<BrnPhysics::Vehicle::VehicleInputInterface>(&BrnNetworkModule::mVehicleInputInterface)) == 1),
                      "mVehicleInputInterface must be the real type");
        CGS_STATIC_ASSERT((sizeof(CheckNativeMemberType<BrnPhysics::Vehicle::VehicleOutputInterface>(&BrnNetworkModule::mVehicleOutputInterface)) == 1),
                      "mVehicleOutputInterface must be the real type");
        CGS_STATIC_ASSERT((sizeof(CheckNativeMemberType<BrnGameState::GameStateModuleIO::GameEventQueue>(&BrnNetworkModule::mGameEventQueue)) == 1),
                      "mGameEventQueue must be the real GameStateModuleIO::GameEventQueue");

        // The stage/flag/cache run after the manager: +614656 .. +614704 on the console.
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, meReleaseStage)             - offsetof(BrnNetworkModule, mePrepareStage) == 4),  "meReleaseStage @ +4");
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, mbOutputSendUpdateMessages) - offsetof(BrnNetworkModule, mePrepareStage) == 8),  "mbOutputSendUpdateMessages @ +8");
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, mbOutputRecvUpdateMessages) - offsetof(BrnNetworkModule, mePrepareStage) == 9),  "mbOutputRecvUpdateMessages @ +9");
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, mbPadIdle)                  - offsetof(BrnNetworkModule, mePrepareStage) == 10), "mbPadIdle @ +10");
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, maCachedPlayerIDsInGame)    - offsetof(BrnNetworkModule, mePrepareStage) == 12), "maCachedPlayerIDsInGame @ +12");
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, miCachedPlayersInGame)      - offsetof(BrnNetworkModule, mePrepareStage) == 44), "miCachedPlayersInGame @ +44");

        // The player controls and the game-event queue are pointer-free: +827880 -> +827940.
        CGS_STATIC_ASSERT((sizeof(BrnWorld::PlayerVehicleControls) == 60), "PlayerVehicleControls console span 60");
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, mGameEventQueue) - offsetof(BrnNetworkModule, mPlayerVehicleControls) == 60),
                      "mGameEventQueue @ mPlayerVehicleControls + 60");

        // The three module-owned GUI/network queues and the perf-monitor ids are pointer-free:
        // +829832 -> +848280 -> +852392 -> +866408 .. +866444.
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, mOutputGuiEventQueue)  - offsetof(BrnNetworkModule, mInputGuiEventQueue) == 848280 - 829832), "mOutputGuiEventQueue delta");
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, mNetworkEventQueue)    - offsetof(BrnNetworkModule, mInputGuiEventQueue) == 852392 - 829832), "mNetworkEventQueue delta");
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, miNetworkBeforeSimPM)  - offsetof(BrnNetworkModule, mInputGuiEventQueue) == 866408 - 829832), "miNetworkBeforeSimPM delta");
        CGS_STATIC_ASSERT((offsetof(BrnNetworkModule, miNetworkAfterSim8PM)  - offsetof(BrnNetworkModule, miNetworkBeforeSimPM) == 36),            "the ten perf-monitor ids are contiguous");
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNNETWORKMODULE
