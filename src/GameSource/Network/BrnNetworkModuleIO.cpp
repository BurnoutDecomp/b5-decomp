// ============================================================================
// b5-decomp/src/GameSource/Network/BrnNetworkModuleIO.cpp
// ============================================================================
// Bodies for the BrnNetwork::BrnNetworkModuleIO IO buffers' lock-guarded accessors and
// producer setters, plus the InGamePlayerStatusInterface / PlayerResultsInterface helpers.
//
// Every buffer accessor is the same console shape: test the lock bit (read = status bit 0x10,
// write = status bit 0x08), fire the "Not locked for reading\n" / "Not locked for writing\n"
// assert when it is clear, then return &member. The asserts keep ARTIST's locations (the header
// path below and its lines) where an ARTIST copy of the accessor shows them.
//
// The three buffers' Construct / Destruct run each member's own Construct / Clear in the
// console's emission order, which is not member order and constructs a few queues twice
// (kept as shipped).
//
// Not bodied here: the declarations with no out-of-line console body (header inlines on the
// console).
//
// InGamePlayerStatusData::operator= / Clear live in the SharedIO .cpp beside the struct.
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\network\\BrnNetworkModuleIO.h"
#include "GameSource/Network/BrnNetworkModuleIO.h"
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"
#include "GameSource/GameState/BrnGameStateModuleIO.h"   // BrnGameState::GameStateModuleIO::GameEventQueue (OutputBuffer storage)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::StrnCpy (SetGameName)
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"   // CgsCore::MemCpy (SetActiveRaceCarInterface)

namespace BrnNetwork
{
namespace BrnNetworkModuleIO
{
    // ========================================================================
    // PreSimulationInputBuffer
    // ========================================================================

    // The status byte to "constructed", the three scalars to their idle values (menu off, pad
    // idle, no controller port), then the timer-status pair cleared.
    void PreSimulationInputBuffer::Construct()
    {
        IOBuffer::Construct();
        mbSysMenuOnScreen = false;
        mbPadIdle         = true;
        miControllerPort  = -1;
        mTimerInterface.Clear();
    }

    // The same reset as Construct, then IOBuffer::Destruct.
    void PreSimulationInputBuffer::Destruct()
    {
        mbSysMenuOnScreen = false;
        mbPadIdle         = true;
        miControllerPort  = -1;
        mTimerInterface.Clear();
        IOBuffer::Destruct();
    }

    // ========================================================================
    // PostSimulationInputBuffer -- Construct / Destruct
    // ========================================================================

    // The two variable queues are constructed and prepared first, then every interface in
    // member order, then the GUI and game-action queues are constructed a second time and the
    // network event queue last. The crash, stats and game-state interfaces' Constructs each end in
    // their own Clear.
    void PostSimulationInputBuffer::Construct()
    {
        IOBuffer::Construct();

        mGuiEventQueue.Construct();
        mGuiEventQueue.Prepare();
        mGameActionQueue.Construct();
        mGameActionQueue.Prepare();

        mVehicleOutputInterface.Construct();
        mActiveRaceCarInterface.Clear();
        mTrafficNetworkOutputInterface.Construct();
        mCrashNetworkOutputInterface.Construct();
        mGameStateToNetworkInterface.Construct();
        mStatsInputInterface.Construct();
        mTakedownEventInputQueue.Construct();

        mGuiEventQueue.Construct();
        mGameActionQueue.Construct();
        mNetworkEventQueue.Construct();
    }

    // Only the game-action queue is released; the network event queue is destructed without a
    // release, and the base status byte goes last.
    void PostSimulationInputBuffer::Destruct()
    {
        mGameActionQueue.Release();
        mGameActionQueue.Destruct();
        mNetworkEventQueue.Destruct();
        IOBuffer::Destruct();
    }

    // ========================================================================
    // OutputBuffer -- Construct / Destruct
    // ========================================================================

    // The GUI, game-event and takedown queues are constructed and prepared first (the
    // takedown queue's prepare is its length reset), the four state bytes cleared, then every
    // interface; the GUI and takedown queues are constructed a second time on the way. The
    // online-lobby interface is not touched. The countdown and the player's race-car slot are
    // stored last.
    void OutputBuffer::Construct()
    {
        // The game-event queue lives in size-exact storage (see the header banner).
        CGS_STATIC_ASSERT((sizeof(BrnGameState::GameStateModuleIO::GameEventQueue) == sizeof(maGameEventQueueStorage)),
                      "GameEventQueue must fill its storage exactly");

        // The storage is addressed at each use, with no local reference to it: ARTIST (0x82593420) computes
        // the queue's address where each call needs it.
        IOBuffer::Construct();

        mGuiEventQueue.Construct();
        reinterpret_cast<BrnGameState::GameStateModuleIO::GameEventQueue*>(&maGameEventQueueStorage[0])->Construct();
        mTakedownEventOutputQueue.Construct();
        // GuiEventQueueBase adds nothing to its base; the console calls the base Prepare.
        mGuiEventQueue.CgsModule::VariableEventQueue<4096, 16>::Prepare();
        reinterpret_cast<BrnGameState::GameStateModuleIO::GameEventQueue*>(&maGameEventQueueStorage[0])->Prepare();
        mTakedownEventOutputQueue.Clear();

        // The flag stores run +0x2C168, +0x2C16A, +0x2C169, +0x2C16B (ARTIST 0x8259349C..0x825934B8).
        mbIsPlaying    = false;
        mbIsInInvite   = false;
        mbIsConnected  = false;
        mbInvitesOpen  = false;

        mVehicleDriverInputInterface.Construct();
        mVehicleInputInterface.Construct();
        mCrashNetworkInputInterface.Construct();
        mTrafficNetworkInputInterface.Construct();
        mGuiEventQueue.Construct();
        mTakedownEventOutputQueue.Construct();
        mNetworkToGameStateInterface.Construct();
        mGameDataRequestInterface.Construct();
        mStatsOutputInterface.Construct();
        mNetworkToGuiInterface.Construct();
        mPlayerResultsInterface.Clear();
        mNetworkEventQueue.Construct();
        mInGamePlayerStatusInterface.Clear();

        mfStandingsReceivedCountDownTime = -1.0f;
        mePlayerActiveRaceCarIndex       = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
    }

    // The base status byte first, then the network event queue.
    void OutputBuffer::Destruct()
    {
        IOBuffer::Destruct();
        mNetworkEventQueue.Destruct();
    }

    // ========================================================================
    // InGamePlayerStatusInterface helpers
    // ========================================================================

    // Member-wise copy: the 8 records through InGamePlayerStatusData::operator= (312-byte
    // stride), the 36-byte game name, then the word at +2532, the word at +2536 and the byte at
    // +2540.
    InGamePlayerStatusInterface& InGamePlayerStatusInterface::operator=(const InGamePlayerStatusInterface& lOther)
    {
        for (s32 liIndex = 0; liIndex < 8; ++liIndex)
        {
            maInGamePlayerData[liIndex] = lOther.maInGamePlayerData[liIndex];
        }

        for (s32 liChar = 0; liChar < 36; ++liChar)
        {
            macGameName[liChar] = lOther.macGameName[liChar];
        }

        miNumPlayers         = lOther.miNumPlayers;           // +2532
        miTotalNumberPlayers = lOther.miTotalNumberPlayers;   // +2536
        mbLocalPlayerIsHost  = lOther.mbLocalPlayerIsHost;    // +2540
        return *this;
    }

    // CgsCore::StrnCpy into the 36-char macGameName (ARTIST 0x82580FEC asserts
    // CgsStringUtils.h:55, "String too long: " << lpcName).
    void InGamePlayerStatusInterface::SetGameName(const char* lpcName)
    {
        CgsCore::StrnCpy(macGameName, lpcName, sizeof(macGameName));
    }

    // ========================================================================
    // PlayerResultsInterface helpers
    // ========================================================================

    // Member-wise copy of the 8 PlayerResultsData records (28-byte stride).
    PlayerResultsInterface& PlayerResultsInterface::operator=(const PlayerResultsInterface& lOther)
    {
        for (s32 liIndex = 0; liIndex < 8; ++liIndex)
        {
            maPlayerResultsData[liIndex] = lOther.maPlayerResultsData[liIndex];
        }
        return *this;
    }

    // DWARF BrnNetworkModulePlayerResultsInterface.h:57 declares PlayerResultsData::Clear and :91 / :118 the
    // interface's Clear with its function-scope liIndex. ARTIST (PlayerResultsInterface::Clear 0x82355B10,
    // 124 B) emits the two race-car slots first, then the timed-out flag and the finish distance, the
    // out-of-line SetFloatVal(0.0f), and the elimination count and the other two flags after the call.
    void PlayerResultsData::Clear()
    {
        meActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
        meEliminatorIndex    = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
        mbTimedOut           = false;
        mfDistanceToFinish   = -1.0f;
        mFinishTime.SetFloatVal(0.0f);
        miEliminations       = 0;
        mbValid              = false;
        mbEliminated         = false;
    }

    // Resets all 8 records: PlayerResultsData::Clear inlined into an 8-iteration loop.
    void PlayerResultsInterface::Clear()
    {
        s32 liIndex;
        for (liIndex = 0; liIndex < 8; ++liIndex)
        {
            maPlayerResultsData[liIndex].Clear();
        }
    }
}
}

#undef CGS_ARTIST_FILE
