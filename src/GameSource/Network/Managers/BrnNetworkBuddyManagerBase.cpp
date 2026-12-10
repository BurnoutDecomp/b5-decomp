#include "GameSource/Network/Managers/BrnNetworkBuddyManagerBase.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkBuddyManagerBase.cpp"
#include <cstdlib>   // qsort
#include <cstring>   // memcpy, memset
#include <xtl.h>
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                  // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"                                // CgsCore::MemSet
#include "GameSource/GameState/BrnCgsPlayerName.h"                                       // CgsNetwork::PlayerName
#include "GameSource/Network/BrnServerInterface.h"                                       // BrnNetwork::BrnServerInterface
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceComponent.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h"  // IsLoggedIn
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGames.h"       // IsLocalPlayerInGame
#include "GameSource/Network/Components/BrnServerInterfaceCustomCommands.h"
#include "GameSource/Network/Components/BrnServerInterfaceDownloadableConfig.h"
#include "GameSource/Network/BrnNetworkModule.h"
#include "GameSource/Network/BrnNetworkManager.h"
#include "GameSource/Network/Managers/BrnNetworkStateManager.h"
#include "GameSource/Network/Managers/BrnNetworkInviteManager.h"                          // SetPreparingForInvite
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"                                 // NetworkOutInviteRequest

#include "lobbyname.h"   // LobbyNameCmp
#include "GameShared/GameClasses/Network/CgsNetworkUtils.h"   // CgsNetwork::UsernameCompare

// ===========================================================================
// BrnNetwork::BuddyManagerBase -- game-side buddy manager. See the header for
// the full description + member-offset map. Reconstructed from the X360 ARTIST
// asm spine; the DecFIGS DWARF supplied the declaration shape.
//
// The buddy lists are CgsNetwork::PlayerName (the type the base buddy queries
// take/return); the (type, byteSize) AddEvent immediates are X360-authoritative.
// ===========================================================================

namespace BrnNetwork
{
    // BrnNetworkBuddyManagerBase.cpp:24 -- delay (seconds) before the manager
    // acts on a detected buddy-list change. The asm stores this float into
    // mfBuddyListChangedTimer (a1[21425]) when a change is already pending.
    const f32 KF_DELAY_HANDLING_BUDDY_CHANGE = 10.0f;

    namespace
    {
        // The "retry get server buddies" hold-off (seconds) the buddy manager arms
        // mfTimeUntilRetryGetServerBuddies with when BuddyListHasChanged fires while
        // offline. X360 BuddyListHasChanged stores 210.0 (0x43520000) into the timer
        // when it currently reads the -1.0 sentinel.
        const f32 KF_RETRY_GET_SERVER_BUDDIES = 210.0f;

        // ---- network IN-event payloads posted to the module event queue -----
        // These are the buddy IN-events the network module dispatches. Each one is
        // posted through NetworkEventQueue::AddEvent(event, type, byteSize); the
        // (type, byteSize) pairs are X360-authoritative immediates. Only the fields
        // the asm stores are named; unknown spans are reserved as pads so the byte
        // size posted to the queue stays exact.

        // type 1, size 4 -- buddy-count reply (debug GetBuddyCount).
        struct BuddyCountEvent
        {
            s32 miNumBuddies;                            // +0x00
        };

    }

    // -- the server interface, viewed as the concrete game-side aggregate (the
    //    base mpServerInterface IS a BrnServerInterface; the X360 reaches its
    //    Brn getters through the derived type).
    static BrnServerInterface* AsBrnServerInterface(CgsNetwork::ServerInterface* lpServerInterface)
    {
        return static_cast<BrnServerInterface*>(lpServerInterface);
    }

    // =======================================================================
    // PopulateServerBuddyList -- the server's friends list is a run of 16-byte
    // name records ended by an empty one; copy it into maServerBuddyList.
    // =======================================================================
    void BuddyManagerBase::PopulateServerBuddyList(char* lpcServerData)
    {
        // ARTIST 0x82549B4C advances the read location before the index: both step in the body.
        s32 liBuddyIndex = 0;
        const char* lpcBuddyListReadLocation = lpcServerData;
        for (;;)
        {
            CGS_ASSERT_AT(static_cast<s32>(std::strlen(lpcBuddyListReadLocation)) < CgsNetwork::PlayerName::KI_USERNAME_LENGTH,
                "static_cast<int32_t>( strlen(lpcBuddyListReadLocation) ) < CgsNetwork::KI_BUDDIES_USERNAME_MAX_LENGTH",
                CGS_ARTIST_FILE, 1072 /* ARTIST 0x82549B0C */);
            if (lpcBuddyListReadLocation[0] == '\0')
            {
                break;
            }

            CGS_ASSERT_AT(liBuddyIndex < KI_MAX_BUDDIES,
                "liBuddyIndex < CgsNetwork::KI_MAX_BUDDIES",
                CGS_ARTIST_FILE, 1085 /* ARTIST 0x82549B38 */);
            maServerBuddyList[liBuddyIndex].Construct(lpcBuddyListReadLocation);
            lpcBuddyListReadLocation += CgsNetwork::PlayerName::KI_USERNAME_LENGTH;
            ++liBuddyIndex;
        }
        miNumServerBuddies = liBuddyIndex;
    }

    // =======================================================================
    // ProcessDebugEvents -- run the events the debug menu queued through the
    // normal network-queue path, empty that queue, then let the component log
    // what the manager produced.
    // =======================================================================
    void BuddyManagerBase::ProcessDebugEvents()
    {
        // DWARF cpp:871 lpEventQueue; the network queue is fetched with BrnNetworkModule::
        // GetNetworkEventQueue directly (DWARF), ARTIST loading the vptr first (0x825548B8).
        BrnNetworkModuleIO::NetworkEventQueue* lpEventQueue = mDebugComponent.GetEventQueue();
        if (lpEventQueue != 0)
        {
            ProcessNetworkQueue(lpEventQueue, mpNetworkModule->GetNetworkEventQueue());
            lpEventQueue->Clear();
            mDebugComponent.ProcessOutgoingEvents(mpNetworkModule->GetNetworkEventQueue());
        }
    }

    // =======================================================================
    // StartInvite -- hand the accepted invite to the game and put the invite
    // manager into its preparing state.
    // =======================================================================
    void BuddyManagerBase::StartInvite(BrnNetworkModuleIO::InviteOrJoinParams lInviteOrJoinParams)
    {
        // DWARF cpp:337 lRequestInviteEvent, posted through the typed NetworkEventQueue::
        // AddEvent<T> (ARTIST li r6,0x9C / li r5,6 / addi r4 at 0x82563714..1C).
        BrnNetworkModuleIO::NetworkOutInviteRequest lRequestInviteEvent;
        lRequestInviteEvent.mInviteParams = lInviteOrJoinParams;
        mpNetworkModule->GetNetworkEventQueue()->AddEvent(lRequestInviteEvent);

        CGS_ASSERT_AT(mpNetworkModule,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 343 /* ARTIST 0x8256374C */);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(),
            "mpNetworkModule->GetNetworkManager()",
            CGS_ARTIST_FILE, 344 /* ARTIST 0x82563778 */);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetNetworkInviteManager(),
            "mpNetworkModule->GetNetworkManager()->GetNetworkInviteManager()",
            CGS_ARTIST_FILE, 345 /* ARTIST 0x825637A8 */);
        mpNetworkModule->GetNetworkManager()->GetNetworkInviteManager()->SetPreparingForInvite();
    }

    // =======================================================================
    // Construct @ 0x82553FD0
    // =======================================================================
    void BuddyManagerBase::Construct(BrnNetworkModule* lpNetworkModule,
                                     BrnServerInterface* lpServerInterface)
    {
        CgsNetwork::BuddyManagerX360::Construct(
            reinterpret_cast<CgsNetwork::NetworkManager*>(lpNetworkModule->GetNetworkManager()), lpServerInterface);

        mpNetworkModule = lpNetworkModule;
        mDebugComponent.Construct(this);

        for (s32 li = 0; li < KI_MAX_BUDDIES; ++li)
        {
            maServerBuddyList[li].Clear();
        }

        meState = E_BUDDY_MANAGER_STATE_START;
        mTimeUntilRetryAfterFailedBuddyUpload.SetFloatVal(0.0f);

        miNextBuddyToSend = 100;
        mbOverwriteFriendsList = false;

        for (s32 li = 0; li < KI_MAX_BUDDIES; ++li)
        {
            maCachedBuddyListAtLastChange[li].Clear();
        }

        miCachedNumBuddiesAtLastChange = 0;
        mfBuddyListChangedTimer = -1.0f;
        mfTimeUntilRetryGetServerBuddies = -1.0f;
    }

    // =======================================================================
    // Destruct @ 0x825540D0
    // =======================================================================
    void BuddyManagerBase::Destruct()
    {
        mfTimeUntilRetryGetServerBuddies = -1.0f;
        mfBuddyListChangedTimer = -1.0f;

        for (s32 li = 0; li < KI_MAX_BUDDIES; ++li)
        {
            maCachedBuddyListAtLastChange[li].Clear();
        }

        miCachedNumBuddiesAtLastChange = 0;
        mTimeUntilRetryAfterFailedBuddyUpload.SetFloatVal(0.0f);
        mbOverwriteFriendsList = false;
        meState = E_BUDDY_MANAGER_STATE_START;
        mDebugComponent.Destruct();
        mpNetworkModule = NULL;

        for (s32 li = 0; li < KI_MAX_BUDDIES; ++li)
        {
            maServerBuddyList[li].Clear();
        }

        miNextBuddyToSend = 100;

        CgsNetwork::BuddyManagerX360::Destruct();
    }

    // =======================================================================
    // OnLeaveGame -- the console vtable slot holds an empty body.
    // =======================================================================
    void BuddyManagerBase::OnLeaveGame()
    {
    }

    // =======================================================================
    // Disconnect @ 0x825541D0
    // =======================================================================
    CgsNetwork::EBuddyErrorCodes BuddyManagerBase::Disconnect()
    {
        mbOverwriteFriendsList = false;

        for (s32 li = 0; li < KI_MAX_BUDDIES; ++li)
        {
            maServerBuddyList[li].Clear();
        }
        for (s32 li = 0; li < KI_MAX_BUDDIES; ++li)
        {
            maCachedBuddyListAtLastChange[li].Clear();
        }

        miCachedNumBuddiesAtLastChange = 0;
        meState = E_BUDDY_MANAGER_STATE_START;

        return CgsNetwork::BuddyManagerBase::Disconnect();
    }

    // =======================================================================
    // Prepare @ 0x825499B8
    // =======================================================================
    bool BuddyManagerBase::Prepare()
    {
        if (!CgsNetwork::BuddyManagerX360::Prepare())
        {
            return false;
        }

        mbOverwriteFriendsList = false;
        mDebugComponent.Prepare();
        return true;
    }

    // =======================================================================
    // Release @ 0x82549A28
    // =======================================================================
    bool BuddyManagerBase::Release()
    {
        if (!CgsNetwork::BuddyManagerX360::Release())
        {
            return false;
        }

        mbOverwriteFriendsList = false;
        mDebugComponent.Release();
        return true;
    }

    // =======================================================================
    // GetServerFriends @ 0x82554240
    // =======================================================================
    void BuddyManagerBase::GetServerFriends()
    {
        // ARTIST reloads the member (this+0x10) at every use: no local for the server interface.
        CGS_ASSERT_AT(mpServerInterface,
            "mpServerInterface",
            CGS_ARTIST_FILE, 410 /* ARTIST 0x82554278 */);
        CGS_ASSERT_AT(AsBrnServerInterface(mpServerInterface)->GetConnectionComponent(),
            "mpServerInterface->GetConnectionComponent()",
            CGS_ARTIST_FILE, 411 /* ARTIST 0x825542A4 */);

        if (!AsBrnServerInterface(mpServerInterface)->GetConnectionComponent()->IsLoggedIn())
        {
            return;
        }

        if (AsBrnServerInterface(mpServerInterface)->GetStatus(CgsNetwork::E_COMPONENTS_CUSTOM_COMMANDS)
            != BrnServerInterface::E_STATUS_IDLE)
        {
            return;
        }

        CGS_ASSERT_AT(AsBrnServerInterface(mpServerInterface)->GetCustomCommandsComponent(),
            "mpServerInterface->GetCustomCommandsComponent()",
            CGS_ARTIST_FILE, 419 /* ARTIST 0x825542FC */);
        ServerInterfaceCustomCommands* lpCustomCommandsComponent =
            AsBrnServerInterface(mpServerInterface)->GetCustomCommandsComponent();
        CGS_ASSERT_AT(lpCustomCommandsComponent,
            "lpCustomCommandsComponent",
            CGS_ARTIST_FILE, 421 /* ARTIST 0x82554328 */);

        mbOverwriteFriendsList = false;
        lpCustomCommandsComponent->GetFriendsListFromServer(_GetFriendsListFromServerComplete, this);
        meState = E_BUDDY_MANAGER_STATE_GETTING_SERVER_BUDDIES;
    }

    // =======================================================================
    // IsLocalPlayersBuddyListAlphabetical @ 0x82549B70
    // =======================================================================
    bool BuddyManagerBase::IsLocalPlayersBuddyListAlphabetical()
    {
        for (s32 liBuddyIndex = 0; liBuddyIndex < GetNumBuddies() - 1; ++liBuddyIndex)
        {
            CgsNetwork::PlayerName lPlayerName1;
            CgsNetwork::PlayerName lPlayerName2;

            CGS_ASSERT_AT(GetBuddyName(liBuddyIndex, &lPlayerName1),
                "GetBuddyName( liBuddyIndex, &lPlayerName1)",
                CGS_ARTIST_FILE, 1155 /* ARTIST 0x82549BD4 */);
            CGS_ASSERT_AT(GetBuddyName(liBuddyIndex + 1, &lPlayerName2),
                "GetBuddyName( liBuddyIndex + 1, &lPlayerName2)",
                CGS_ARTIST_FILE, 1156 /* ARTIST 0x82549C0C */);

            if (LobbyNameCmp(lPlayerName1.macName, lPlayerName2.macName) >= 0)
            {
                return false;
            }
        }

        return true;
    }

    // DWARF BrnNetworkBuddyManagerBase.h:142: no ARTIST copy (inlined at its one caller); the PS3 body
    // (DecFIGS 0x6171E0 call) orders the server list alphabetically with the _SortPlayerNames comparator.
    void BuddyManagerBase::SortServerBuddyList()
    {
        qsort(maServerBuddyList, miNumServerBuddies, sizeof(CgsNetwork::PlayerName), _SortPlayerNames);
    }

    // =======================================================================
    // GetBuddiesToAddAndRemoveFromServer @ 0x82554370
    //
    // Diffs the (alphabetically sorted) server buddy list against the live buddy
    // list, producing the names to add to / remove from the server. Sets
    // *lpbOverwriteServerFriends if the server list is corrupt (a leading '"' marker).
    // Locals are DWARF's (BrnNetworkBuddyManagerBase.cpp:550..555, :625 / :626 in the duplicate check);
    // the statement order follows the PS3 line table (DecFIGS 0x6170B4).
    // =======================================================================
    void BuddyManagerBase::GetBuddiesToAddAndRemoveFromServer(CgsNetwork::PlayerName* lpaPlayerNamesToAdd,
                                                              CgsNetwork::PlayerName* lpaPlayerNamesToRemove,
                                                              s32* lpiNumPlayersToAdd, s32* lpiNumPlayersToRemove,
                                                              bool* lpbOverwriteServerFriends)
    {
        CgsNetwork::PlayerName lServerBuddyName;
        CgsNetwork::PlayerName lBuddyName;
        s32 liServerBuddyIndex = 0;
        s32 liBuddyIndex;
        s32 liPlayerAddIndex = 0;
        s32 liPlayerRemoveIndex = 0;

        miNumBuddiesAtUpload = 0;

        CGS_ASSERT_AT(IsLocalPlayersBuddyListAlphabetical(), "IsLocalPlayersBuddyListAlphabetical()", CGS_ARTIST_FILE, 564);

        for (liBuddyIndex = 0; liBuddyIndex < GetNumBuddies(); ++liBuddyIndex)
        {
            CGS_ASSERT_AT(GetBuddyName(liBuddyIndex, &maBuddyListAtUpload[miNumBuddiesAtUpload]),
                       "GetBuddyName( liBuddyIndex, &maBuddyListAtUpload[miNumBuddiesAtUpload] )", CGS_ARTIST_FILE, 567);

            if (IsFullBuddy(&maBuddyListAtUpload[miNumBuddiesAtUpload]))
            {
                ++miNumBuddiesAtUpload;
            }
        }

        SortServerBuddyList();

        liBuddyIndex = 0;

        while (liServerBuddyIndex < miNumServerBuddies && liBuddyIndex < miNumBuddiesAtUpload)
        {
            CGS_ASSERT_AT(liServerBuddyIndex < miNumServerBuddies, "liServerBuddyIndex < miNumServerBuddies", CGS_ARTIST_FILE, 586);
            CGS_ASSERT_AT(liServerBuddyIndex < KI_MAX_BUDDIES, "liServerBuddyIndex < CgsNetwork::KI_MAX_BUDDIES", CGS_ARTIST_FILE, 587);
            CGS_ASSERT_AT(liBuddyIndex < GetNumBuddies(), "liBuddyIndex < GetNumBuddies()", CGS_ARTIST_FILE, 588);
            CGS_ASSERT_AT(liBuddyIndex < KI_MAX_BUDDIES, "liBuddyIndex < CgsNetwork::KI_MAX_BUDDIES", CGS_ARTIST_FILE, 589);

            lServerBuddyName = maServerBuddyList[liServerBuddyIndex];
            lBuddyName       = maBuddyListAtUpload[liBuddyIndex];

            if (lServerBuddyName.macName[0] == 0x22)
            {
                *lpbOverwriteServerFriends = true;
                return;
            }

            if (CgsNetwork::UsernameCompare(lServerBuddyName.macName, lBuddyName.macName) != 0)
            {
                if (IsFullBuddy(&lServerBuddyName))
                {
                    if (CgsNetwork::UsernameCompare(lBuddyName.macName, lServerBuddyName.macName) < 0)
                    {
                // live list has a name the server lacks -> add it.
                lpaPlayerNamesToAdd[liPlayerAddIndex].Construct(lBuddyName.macName);
                ++liPlayerAddIndex;
                ++liBuddyIndex;
                    }
                    else
                    {
                // the server buddy is missing from the live list -- verify it is a
                // genuine duplicate (an earlier server entry of the same name) before removing it.
                s32 liServerBuddyCheckIndex;
                bool lbFoundMatchingEntry = false;
                for (liServerBuddyCheckIndex = 0; liServerBuddyCheckIndex < liServerBuddyIndex; ++liServerBuddyCheckIndex)
                {
                    if (CgsNetwork::UsernameCompare(maServerBuddyList[liServerBuddyCheckIndex].macName, lServerBuddyName.macName) == 0)
                    {
                        lbFoundMatchingEntry = true;
                        break;
                    }
                }

                CGS_ASSERT_STREAM_AT(lbFoundMatchingEntry, "Suspected duplicate server buddy but didn't find one\n",
                                     CGS_ARTIST_FILE, 638);

                lpaPlayerNamesToRemove[liPlayerRemoveIndex].Construct(lServerBuddyName.macName);
                ++liPlayerRemoveIndex;
                ++liServerBuddyIndex;
                    }
                }
                else
                {
                // server-side entry that is no longer a full buddy -> remove it.
                lpaPlayerNamesToRemove[liPlayerRemoveIndex].Construct(lServerBuddyName.macName);
                ++liPlayerRemoveIndex;
                ++liServerBuddyIndex;
                }
            }
            else
            {
                // identical -- present on both sides, keep.
                ++liBuddyIndex;
                ++liServerBuddyIndex;
            }
        }

        // remaining server buddies (past the live list) -> all removals.
        while (liServerBuddyIndex < miNumServerBuddies)
        {
            lServerBuddyName = maServerBuddyList[liServerBuddyIndex];
            lpaPlayerNamesToRemove[liPlayerRemoveIndex].Construct(lServerBuddyName.macName);
            ++liPlayerRemoveIndex;
            ++liServerBuddyIndex;
        }

        // remaining live buddies (past the server list) -> all additions.
        while (liBuddyIndex < miNumBuddiesAtUpload)
        {
            lBuddyName = maBuddyListAtUpload[liBuddyIndex];
            lpaPlayerNamesToAdd[liPlayerAddIndex].Construct(lBuddyName.macName);
            ++liPlayerAddIndex;
            ++liBuddyIndex;
        }

        *lpiNumPlayersToAdd = liPlayerAddIndex;
        *lpiNumPlayersToRemove = liPlayerRemoveIndex;
    }

    // =======================================================================
    // UploadServerFriends @ 0x8255C418
    // =======================================================================
    void BuddyManagerBase::UploadServerFriends()
    {
        CGS_ASSERT_AT(mpServerInterface, "mpServerInterface", CGS_ARTIST_FILE, 450);
        CGS_ASSERT_AT(AsBrnServerInterface(mpServerInterface)->GetConnectionComponent(), "mpServerInterface->GetConnectionComponent()", CGS_ARTIST_FILE, 451);

        if (!AsBrnServerInterface(mpServerInterface)->GetConnectionComponent()->IsLoggedIn())
        {
            return;
        }

        if (AsBrnServerInterface(mpServerInterface)->GetStatus(CgsNetwork::E_COMPONENTS_CUSTOM_COMMANDS)
            != BrnServerInterface::E_STATUS_IDLE)
        {
            return;
        }

        // DWARF (_compile/BrnNetworkManagerUnity.cpp, cpp:443..448): the six function-scope locals.
        CgsNetwork::PlayerName laBuddiesToAdd[KI_MAX_BUDDIES];
        CgsNetwork::PlayerName laBuddiesToRemove[KI_MAX_BUDDIES];
        s32  liNumPlayersToAdd;
        s32  liNumPlayersToRemove;
        ServerInterfaceCustomCommands* lpCustomCommandsComponent;
        bool lbOverwriteServerFriends = false;

        GetBuddiesToAddAndRemoveFromServer(laBuddiesToAdd, laBuddiesToRemove,
                                           &liNumPlayersToAdd, &liNumPlayersToRemove, &lbOverwriteServerFriends);

        if (lbOverwriteServerFriends || mbOverwriteFriendsList)
        {
            CGS_ASSERT_AT(AsBrnServerInterface(mpServerInterface)->GetCustomCommandsComponent(), "mpServerInterface->GetCustomCommandsComponent()", CGS_ARTIST_FILE, 470);
            lpCustomCommandsComponent = AsBrnServerInterface(mpServerInterface)->GetCustomCommandsComponent();
            CGS_ASSERT_AT(lpCustomCommandsComponent, "lpCustomCommandsComponent", CGS_ARTIST_FILE, 472);

            lpCustomCommandsComponent->OverWriteServerFriendsRecord(maBuddyListAtUpload, miNumBuddiesAtUpload);

            CgsCore::MemCpy(maServerBuddyList, maBuddyListAtUpload, sizeof(maBuddyListAtUpload));
            mbOverwriteFriendsList = false;
            miNumServerBuddies = miNumBuddiesAtUpload;
            meState = E_BUDDY_MANAGER_STATE_SERVER_BUDDIES_UPDATED;
        }
        else if (liNumPlayersToAdd > 0 || liNumPlayersToRemove > 0)
        {
            if (laBuddiesToAdd[0].IsEmpty() && laBuddiesToRemove[0].IsEmpty())
            {
                // Dump both lists, then fail (ARTIST 0x8255C53C..0x8255C6B8: the log lines come before
                // BeginAssert, which follows with no test of its own).
                s32 liBuddyIndex;
                for (liBuddyIndex = 0; liBuddyIndex < GetNumBuddies(); ++liBuddyIndex)
                {
                    CgsNetwork::PlayerName lPlayerName;
                    CGS_ASSERT_AT(GetBuddyName(liBuddyIndex, &lPlayerName), "GetBuddyName( liBuddyIndex, &lPlayerName )",
                                  CGS_ARTIST_FILE, 498);
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "Buddy[" << liBuddyIndex << "]: " << lPlayerName.GetPlayerName() << "\n";
                }
                for (liBuddyIndex = 0; liBuddyIndex < miNumServerBuddies; ++liBuddyIndex)
                {
                    CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                        << "ServerBuddy[" << liBuddyIndex << "]: " << maServerBuddyList[liBuddyIndex].GetPlayerName() << "\n";
                }
                CGS_FAIL_STREAM_AT("We are trying to change the server buddy list but haven't got any names!",
                                   CGS_ARTIST_FILE, 507);
            }

            CGS_ASSERT_AT(AsBrnServerInterface(mpServerInterface)->GetCustomCommandsComponent(), "mpServerInterface->GetCustomCommandsComponent()", CGS_ARTIST_FILE, 510);
            lpCustomCommandsComponent = AsBrnServerInterface(mpServerInterface)->GetCustomCommandsComponent();
            CGS_ASSERT_AT(lpCustomCommandsComponent, "lpCustomCommandsComponent", CGS_ARTIST_FILE, 512);

            lpCustomCommandsComponent->UpdateServerFriendsRecord(
                laBuddiesToAdd, laBuddiesToRemove,
                liNumPlayersToAdd, liNumPlayersToRemove,
                _UploadFriendsToServerComplete, this);
            meState = E_BUDDY_MANAGER_STATE_UPLOADING_SERVER_BUDDIES;
        }
        else
        {
            meState = E_BUDDY_MANAGER_STATE_SERVER_BUDDIES_UPDATED;
        }
    }

    // =======================================================================
    // Update @ 0x8256B3C8
    // =======================================================================
    void BuddyManagerBase::Update(bool lbCanBlock, f32 lfTimeStep)
    {
        CgsNetwork::BuddyManagerX360::Update(lbCanBlock);

        switch (meState)
        {
            case E_BUDDY_MANAGER_STATE_FAILED:
            {
                CGS_ASSERT_AT(mpNetworkModule,
                    "mpNetworkModule",
                    CGS_ARTIST_FILE, 162 /* ARTIST 0x8256B474 */);
                CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(),
                    "mpNetworkModule->GetNetworkManager()",
                    CGS_ARTIST_FILE, 163 /* ARTIST 0x8256B49C */);

                // ARTIST 0x8256B4A4..0x8256B4D4 (DWARF: GetNetworkManager, GetTimeStep, Time::Time,
                // Time::operator-=): the retry countdown is stepped in place by the manager's time step.
                CgsSystem::Time lTimeStep(mpNetworkModule->GetNetworkManager()->GetTimeStep());
                mTimeUntilRetryAfterFailedBuddyUpload -= lTimeStep;

                // ARTIST 0x8256B4D8..0x8256B534 reloads mpServerInterface (+0x10) at every use: no cached local.
                CGS_ASSERT_AT(mpServerInterface,
                    "mpServerInterface",
                    CGS_ARTIST_FILE, 168 /* ARTIST 0x8256B4F8 */);
                CGS_ASSERT_AT(AsBrnServerInterface(mpServerInterface)->GetGameComponent(),
                    "mpServerInterface->GetGameComponent()",
                    CGS_ARTIST_FILE, 169 /* ARTIST 0x8256B524 */);

                if (!AsBrnServerInterface(mpServerInterface)->GetGameComponent()->IsLocalPlayerInGame())
                {
                    if (mTimeUntilRetryAfterFailedBuddyUpload.GetFloatVal() < 0.0f)
                    {
                        meState = E_BUDDY_MANAGER_STATE_START_GET_SERVER_BUDDIES;
                    }
                }
                break;
            }

            case E_BUDDY_MANAGER_STATE_START_GET_SERVER_BUDDIES:
                GetServerFriends();
                break;

            case E_BUDDY_MANAGER_STATE_START_UPLOAD_SERVER_BUDDIES:
                UploadServerFriends();
                break;

            default:
                break;
        }

        if (miNextBuddyToSend < GetNumBuddies())
        {
            SendBuddyInformation(mpNetworkModule->GetNetworkEventQueue());
        }

        if (mfBuddyListChangedTimer >= 0.0f)
        {
            mfBuddyListChangedTimer -= lfTimeStep;
            if (mfBuddyListChangedTimer < 0.0f)
            {
                HandleBuddyListChange();
                mfBuddyListChangedTimer = -1.0f;
            }
        }

        if (mfTimeUntilRetryGetServerBuddies >= 0.0f)
        {
            mfTimeUntilRetryGetServerBuddies -= lfTimeStep;
            if (mfTimeUntilRetryGetServerBuddies < 0.0f)
            {
                CGS_ASSERT_AT(mpNetworkModule,
                    "mpNetworkModule",
                    CGS_ARTIST_FILE, 211 /* ARTIST 0x8256B61C */);
                CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager(),
                    "mpNetworkModule->GetNetworkManager()",
                    CGS_ARTIST_FILE, 212 /* ARTIST 0x8256B644 */);
                CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetStateManager(),
                    "mpNetworkModule->GetNetworkManager()->GetStateManager()",
                    CGS_ARTIST_FILE, 213 /* ARTIST 0x8256B678 */);

                StateManager* lpStateManager = mpNetworkModule->GetNetworkManager()->GetStateManager();
                if (lpStateManager->IsInLimbo())
                {
                    lpStateManager->CloseLimboGame();
                }
                mfTimeUntilRetryGetServerBuddies = -1.0f;
            }
        }
    }

    // =======================================================================
    // SendEmptyBuddyInformation @ 0x825637E0
    // =======================================================================
    void BuddyManagerBase::SendEmptyBuddyInformation(BrnNetworkModuleIO::NetworkEventQueue* lpEventQueue)
    {
        CGS_ASSERT_STREAM_AT(GetNumBuddies() == 0, "Too Many buddies to send empty info : " << GetNumBuddies(), CGS_ARTIST_FILE, 785);

        // DWARF BrnNetworkOutEventTypeDefs.h:104: the real event record, not a local copy. ARTIST
        // clears the 5 x 132 B record array only (XMemSet 0x294 at event +0), then stores the
        // count, first index and connected flag at +0x294/+0x298/+0x29C.
        BrnNetworkModuleIO::NetworkOutBuddyInformation lEvent;
        CgsCore::MemSet(lEvent.mBuddyInformation, 0, sizeof(lEvent.mBuddyInformation));

        lEvent.miNumberOfBuddiesInEvent = 0;
        lEvent.miIndexOfFirstBuddyInFullBuddyList = 0;
        lEvent.mbConnected = IsConnectedToNetworkService();

        lpEventQueue->AddEvent(lEvent);
    }

    // =======================================================================
    // SendBuddyInformation @ 0x825638D8
    // =======================================================================
    void BuddyManagerBase::SendBuddyInformation(BrnNetworkModuleIO::NetworkEventQueue* lpEventQueue)
    {
        BrnNetworkModuleIO::NetworkOutBuddyInformation lEvent;

        s32 liBuddySlotIndex = 0;
        lEvent.miNumberOfBuddiesInEvent = 0;
        lEvent.miIndexOfFirstBuddyInFullBuddyList = miNextBuddyToSend;

        do
        {
            if (miNextBuddyToSend >= GetNumBuddies())
            {
                break;
            }

            BrnNetworkModuleIO::BuddyInformation& lRecord = lEvent.mBuddyInformation[liBuddySlotIndex];

            CGS_ASSERT_AT(GetBuddyName(miNextBuddyToSend, &lRecord.mPlayerName),
                "GetBuddyName( miNextBuddyToSend, &lEvent.mBuddyInformation[liBuddySlotIndex].mPlayerName )",
                CGS_ARTIST_FILE, 818 /* ARTIST 0x82563978 */);
            CGS_ASSERT_AT(lRecord.mPlayerName.macName[0] != 0,
                "!lEvent.mBuddyInformation[liBuddySlotIndex].mPlayerName.IsEmpty()",
                CGS_ARTIST_FILE, 820 /* ARTIST 0x8256399C */);

            lRecord.miTotalMessages  = GetTotalNumberOfMessages(&lRecord.mPlayerName);
            lRecord.miUnreadMessages = GetNumberOfUnreadMessages(&lRecord.mPlayerName);
            lRecord.mbIsJoinable    = IsBuddyJoinable(&lRecord.mPlayerName);
            lRecord.mbIsOnline      = IsBuddyOnline(&lRecord.mPlayerName);
            lRecord.mbIsFullBuddy   = IsFullBuddy(&lRecord.mPlayerName);
            lRecord.mbIsInSameLobby = false;

            CgsCore::SPrintf(lRecord.macPresenceData, 100, "%s", "PRESENCE_OFFLINE");
            GetBuddyPresence(&lRecord.mPlayerName, lRecord.macPresenceData);

            if (HasBuddyInvitedMe(&lRecord.mPlayerName))
            {
                lRecord.miInviteStatus = 2;
            }
            else if (HaveIInvitedMyBuddy(&lRecord.mPlayerName))
            {
                lRecord.miInviteStatus = 1;
            }
            else
            {
                lRecord.miInviteStatus = 0;
            }

            ++lEvent.miNumberOfBuddiesInEvent;
            ++liBuddySlotIndex;
            ++miNextBuddyToSend;
        }
        while (lEvent.miNumberOfBuddiesInEvent < 5);

        lEvent.mbConnected = true;

        lpEventQueue->AddEvent(lEvent);
    }

    // =======================================================================
    // ProcessEvent @ 0x8256B6C0
    // =======================================================================
    void BuddyManagerBase::ProcessEvent(const CgsModule::Event* lpEvent, s32 liEventType)
    {
        switch (liEventType)
        {
            case 1:
            {
                BuddyCountEvent lEvent;
                lEvent.miNumBuddies = GetNumBuddies();
                mpNetworkModule->GetNetworkEventQueue()->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lEvent), 1, 4);
                break;
            }
            case 2:
            {
                miNextBuddyToSend = 0;
                if (GetNumBuddies() == 0)
                {
                    SendEmptyBuddyInformation(mpNetworkModule->GetNetworkEventQueue());
                }
                break;
            }
            // The arms follow DWARF's source order (lpInviteEvent :722, lpDeclineEvent :729, lpRevokeEvent :736,
            // lpJoinEvent :743): accept (10), decline (11), revoke (9), join (12); the XDK lays arms out in
            // source order (ARTIST 0x8256B7A4 / 0x8256B7B0 / 0x8256B7BC / 0x8256B7C8).
            case 10:
                AcceptInvite(reinterpret_cast<const CgsNetwork::PlayerName*>(lpEvent));
                break;
            case 11:
                DeclineInvite(reinterpret_cast<const CgsNetwork::PlayerName*>(lpEvent));
                break;
            case 9:
                // ARTIST8256B7BC/C0 selects slot0x20; r4 still carries
                // the original event's leading PlayerName through the call.
                RevokeInvite(reinterpret_cast<const CgsNetwork::PlayerName*>(lpEvent));
                break;
            case 12:
                // ARTIST8256B7C8/CC selects slot0x10 (JoinBuddy), not
                // CancelInvites. Preserve the selected buddy payload.
                JoinBuddy(reinterpret_cast<const CgsNetwork::PlayerName*>(lpEvent));
                break;
            default:
                break;
        }
    }

    // =======================================================================
    // BuddyListHasChanged @ 0x82563AF0
    // =======================================================================
    void BuddyManagerBase::BuddyListHasChanged()
    {
        // DWARF locals cpp:939-941 (liBuddyIndex, liNumNewOnlineBuddies, lEvent), :959 lBuddyName,
        // :984/985 and :998 the two lBuddyNotificationEvent records; every post is the typed
        // NetworkEventQueue::AddEvent<T> (DWARF AddEvent<NetworkOutBuddyNotification> /
        // AddEvent<NetworkOutBuddyListChanged>).
        s32 liBuddyIndex;
        s32 liNumNewOnlineBuddies;
        BrnNetworkModuleIO::NetworkOutBuddyListChanged lEvent;

        CgsNetwork::BuddyManagerBase::BuddyListHasChanged();

        CGS_ASSERT_AT(mpNetworkModule,
            "mpNetworkModule",
            CGS_ARTIST_FILE, 945 /* ARTIST 0x82563B34 */);
        CGS_ASSERT_AT(mpNetworkModule->GetNetworkEventQueue(),
            "mpNetworkModule->GetNetworkEventQueue()",
            CGS_ARTIST_FILE, 946 /* ARTIST 0x82563B60 */);

        if (meState == E_BUDDY_MANAGER_STATE_START)
        {
            meState = E_BUDDY_MANAGER_STATE_START_GET_SERVER_BUDDIES;
            miCachedNumBuddiesAtLastChange = 0;
            for (liBuddyIndex = 0; liBuddyIndex < GetNumBuddies(); ++liBuddyIndex)
            {
                CgsNetwork::PlayerName lBuddyName;
                GetBuddyName(liBuddyIndex, &lBuddyName);
                if (IsFullBuddy(&lBuddyName))
                {
                    CGS_ASSERT_AT(miCachedNumBuddiesAtLastChange < KI_MAX_BUDDIES,
                        "miCachedNumBuddiesAtLastChange < CgsNetwork::KI_MAX_BUDDIES",
                        CGS_ARTIST_FILE, 968);
                    maCachedBuddyListAtLastChange[miCachedNumBuddiesAtLastChange] = lBuddyName;
                    ++miCachedNumBuddiesAtLastChange;
                }
            }
        }
        else
        {
            mfBuddyListChangedTimer = KF_DELAY_HANDLING_BUDDY_CHANGE;
        }

        liNumNewOnlineBuddies = GetNumberOfNewOnlineBuddies();
        if (liNumNewOnlineBuddies == 1)
        {
            BrnNetworkModuleIO::NetworkOutBuddyNotification lBuddyNotificationEvent;
            const s32 liIndexOfLastBuddyToComeOnline = GetIndexOfLastBuddyToComeOnline();
            CGS_ASSERT_AT(liIndexOfLastBuddyToComeOnline != CgsNetwork::BuddyManagerBase::KI_INVALID_BUDDY_INDEX,
                "liIndexOfLastBuddyToComeOnline != CgsNetwork::BuddyManager::KI_INVALID_BUDDY_INDEX",
                CGS_ARTIST_FILE, 988);
            CGS_ASSERT_AT(GetBuddyName(liIndexOfLastBuddyToComeOnline, &lBuddyNotificationEvent.mBuddyName),
                "GetBuddyName( liIndexOfLastBuddyToComeOnline, &lBuddyNotificationEvent.mBuddyName )",
                CGS_ARTIST_FILE, 990);
            lBuddyNotificationEvent.meBuddyNotification = 1;
            lBuddyNotificationEvent.miNumBuddies        = 1;
            mpNetworkModule->GetNetworkEventQueue()->AddEvent(lBuddyNotificationEvent);
        }
        else if (liNumNewOnlineBuddies > 1)
        {
            BrnNetworkModuleIO::NetworkOutBuddyNotification lBuddyNotificationEvent;
            lBuddyNotificationEvent.meBuddyNotification = 2;
            // DWARF: CgsNetwork::PlayerName::Clear, made before the count call (ARTIST 0x82563D0C).
            lBuddyNotificationEvent.mBuddyName.Clear();
            lBuddyNotificationEvent.miNumBuddies        = GetNumOnlineBuddies();
            mpNetworkModule->GetNetworkEventQueue()->AddEvent(lBuddyNotificationEvent);
        }

        mpNetworkModule->GetNetworkEventQueue()->AddEvent(lEvent);

        // ARTIST dispatches vtable slot +0x38 here (0x82563D58), BuddyManagerX360::
        // AreAnyInvitesOpen 0x8287FF78 in the vtable at 0x820D0170 (+0x60 is
        // IsConnectedToNetworkService 0x8287FF30, which the tree called before).
        if (!AreAnyInvitesOpen())
        {
            if (mfTimeUntilRetryGetServerBuddies == -1.0f)
            {
                mfTimeUntilRetryGetServerBuddies = KF_RETRY_GET_SERVER_BUDDIES;
            }
        }
        else
        {
            mfTimeUntilRetryGetServerBuddies = -1.0f;
        }
    }

    // =======================================================================
    // HandleBuddyListChange @ 0x82563530
    // =======================================================================
    void BuddyManagerBase::HandleBuddyListChange()
    {
        // DWARF locals (cpp:235/234, :251, :258): lbUpdateServerBuddies, liNumFullBuddies,
        // liCachedBuddyIndex; a dropped buddy is posted as NetworkOutBuddyRemovedEvent through
        // the typed NetworkEventQueue::AddEvent<T> (ARTIST li r6,16 / li r5,14 / addi r4 at
        // 0x825635B0..B8).
        bool lbUpdateServerBuddies = false;

        const s32 liNumFullBuddies = GetNumFullBuddies();
        if (miCachedNumBuddiesAtLastChange < liNumFullBuddies)
        {
            lbUpdateServerBuddies = true;
        }
        else if (miCachedNumBuddiesAtLastChange > liNumFullBuddies)
        {
            for (s32 liCachedBuddyIndex = 0; liCachedBuddyIndex < miCachedNumBuddiesAtLastChange; ++liCachedBuddyIndex)
            {
                if (!IsFullBuddy(&maCachedBuddyListAtLastChange[liCachedBuddyIndex]))
                {
                    BrnNetworkModuleIO::NetworkOutBuddyRemovedEvent lBuddyRemovedEvent;
                    lBuddyRemovedEvent.mRemovedBuddyName = maCachedBuddyListAtLastChange[liCachedBuddyIndex];
                    mpNetworkModule->GetNetworkEventQueue()->AddEvent(lBuddyRemovedEvent);
                }
            }
            lbUpdateServerBuddies = true;
        }

        if (meState == E_BUDDY_MANAGER_STATE_SERVER_BUDDIES_UPDATED && lbUpdateServerBuddies)
        {
            meState = E_BUDDY_MANAGER_STATE_START_GET_SERVER_BUDDIES;
        }

        miCachedNumBuddiesAtLastChange = 0;
        for (s32 liBuddyIndex = 0; liBuddyIndex < GetNumBuddies(); ++liBuddyIndex)
        {
            CgsNetwork::PlayerName lBuddyName;
            GetBuddyName(liBuddyIndex, &lBuddyName);
            if (IsFullBuddy(&lBuddyName))
            {
                CGS_ASSERT_AT(miCachedNumBuddiesAtLastChange < KI_MAX_BUDDIES,
                    "miCachedNumBuddiesAtLastChange < CgsNetwork::KI_MAX_BUDDIES",
                    CGS_ARTIST_FILE, 291 /* ARTIST 0x82563670 */);
                maCachedBuddyListAtLastChange[miCachedNumBuddiesAtLastChange] = lBuddyName;
                ++miCachedNumBuddiesAtLastChange;
            }
        }
    }

    // =======================================================================
    // _GetFriendsListFromServerComplete @ 0x82549C58 (static callback)
    // =======================================================================
    void BuddyManagerBase::_GetFriendsListFromServerComplete(void* lpData, void* lpResult, bool lbSuccess)
    {
        BuddyManagerBase* lpBuddyManager = reinterpret_cast<BuddyManagerBase*>(lpData);
        CGS_ASSERT_AT(lpBuddyManager,
            "lpBuddyManager",
            CGS_ARTIST_FILE, 1186 /* ARTIST 0x82549C94 */);

        BrnServerInterface* lpServerInterface = AsBrnServerInterface(lpBuddyManager->mpServerInterface);
        CGS_ASSERT_AT(lpServerInterface,
            "lpServerInterface",
            CGS_ARTIST_FILE, 1189 /* ARTIST 0x82549CBC */);

        if (lbSuccess)
        {
            lpBuddyManager->PopulateServerBuddyList(reinterpret_cast<char*>(lpResult));
            lpBuddyManager->meState = E_BUDDY_MANAGER_STATE_START_UPLOAD_SERVER_BUDDIES;
        }
        else if (lpServerInterface->GetCustomCommandsComponent()->GetLastError()
                 == CgsNetwork::E_BUDDY_ERROR_CODES_BADPARAMS)
        {
            lpBuddyManager->miNumServerBuddies = 0;
            lpServerInterface->GetCustomCommandsComponent()->ClearLastError();
            lpBuddyManager->mbOverwriteFriendsList = true;
            lpBuddyManager->meState = E_BUDDY_MANAGER_STATE_START_UPLOAD_SERVER_BUDDIES;
        }
        else
        {
            lpBuddyManager->meState = E_BUDDY_MANAGER_STATE_FAILED;

            CGS_ASSERT_AT(lpServerInterface->GetDownloadableConfigComponent(),
                "lpServerInterface->GetDownloadableConfigComponent()",
                CGS_ARTIST_FILE, 1217 /* ARTIST 0x82549D70 */);
            lpBuddyManager->mTimeUntilRetryAfterFailedBuddyUpload.SetFloatVal(
                lpServerInterface->GetDownloadableConfigComponent()->TimeUntilRetryAfterFailedBuddyUpload());

            CGS_ASSERT_AT(lpServerInterface->GetCustomCommandsComponent(),
                "lpServerInterface->GetCustomCommandsComponent()",
                CGS_ARTIST_FILE, 1222 /* ARTIST 0x82549DAC */);
            ServerInterfaceCustomCommands* lpCustomCommands = lpServerInterface->GetCustomCommandsComponent();
            // ARTIST 0x82549DB8 reads meStatus (+8): the component's status, not its error code.
            if (lpCustomCommands->GetStatus() == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_ERROR)
            {
                lpCustomCommands->ClearLastError();
            }
        }
    }

    // =======================================================================
    // _UploadFriendsToServerComplete @ 0x82549DD0 (static callback)
    // =======================================================================
    void BuddyManagerBase::_UploadFriendsToServerComplete(void* lpData, void* lpResult, bool lbSuccess)
    {
        BuddyManagerBase* lpBuddyManager = reinterpret_cast<BuddyManagerBase*>(lpData);
        CGS_ASSERT_AT(lpBuddyManager,
            "lpBuddyManager",
            CGS_ARTIST_FILE, 1246 /* ARTIST 0x82549E08 */);

        if (lbSuccess)
        {
            XMemCpy(lpBuddyManager->maServerBuddyList, lpBuddyManager->maBuddyListAtUpload,
                   sizeof(lpBuddyManager->maServerBuddyList));
            lpBuddyManager->miNumServerBuddies = lpBuddyManager->miNumBuddiesAtUpload;
        }
        else
        {
            BrnServerInterface* lpServerInterface = AsBrnServerInterface(lpBuddyManager->mpServerInterface);
            CGS_ASSERT_AT(lpServerInterface,
                "lpServerInterface",
                CGS_ARTIST_FILE, 1259 /* ARTIST 0x82549E70 */);
            CGS_ASSERT_AT(lpServerInterface->GetCustomCommandsComponent(),
                "lpServerInterface->GetCustomCommandsComponent()",
                CGS_ARTIST_FILE, 1262 /* ARTIST 0x82549E98 */);

            ServerInterfaceCustomCommands* lpCustomCommands = lpServerInterface->GetCustomCommandsComponent();
            if (lpCustomCommands->GetStatus() == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_ERROR)
            {
                lpCustomCommands->ClearLastError();
            }
        }

        lpBuddyManager->meState = E_BUDDY_MANAGER_STATE_SERVER_BUDDIES_UPDATED;
    }

    // -- sort comparator used by GetBuddiesToAddAndRemoveFromServer's qsort
    //    (X360 sub_8287DCF0 -- a LobbyNameCmp wrapper over two PlayerName slots).
    int BuddyManagerBase::_SortPlayerNames(const void* lpA, const void* lpB)
    {
        return LobbyNameCmp(reinterpret_cast<const CgsNetwork::PlayerName*>(lpA)->macName,
                            reinterpret_cast<const CgsNetwork::PlayerName*>(lpB)->macName);
    }

    // =======================================================================
    // _AssertLayout -- never called; pins the recovered member RELATIONSHIPS.
    //
    // The X360 image is 32-bit (4-byte pointers + vtable), so the raw absolute
    // byte offsets the asm uses (mDebugComponent @ +80160, the lists, the
    // scalar tail @ +85668..) assume that pointer width and the 32-bit base
    // sub-object size. The PC gate is 64-bit, so we pin the ABI-stable
    // *relationships* recovered from the asm rather than the raw 32-bit offsets:
    // the three 100-entry PlayerName lists are contiguous (1600 bytes apart),
    // each PlayerName is 16 bytes, and the trailing scalar block keeps the asm's
    // member order/spacing (each scalar 4 bytes apart; the Time is 8). Same
    // approach as the sibling CgsBuddyManagerDirtySockX360::_AssertLayout.
    // =======================================================================
    void BuddyManagerBase::_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(CgsNetwork::PlayerName) == 16), "PlayerName is 16 bytes (X360 KI_USERNAME_LENGTH)");

        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, maBuddyListAtUpload)
                      - offsetof(BuddyManagerBase, maServerBuddyList) == 1600),
                      "maServerBuddyList[100] precedes maBuddyListAtUpload");
        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, maCachedBuddyListAtLastChange)
                      - offsetof(BuddyManagerBase, maBuddyListAtUpload) == 1600),
                      "maBuddyListAtUpload[100] precedes maCachedBuddyListAtLastChange");

        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, miNumServerBuddies)
                      - offsetof(BuddyManagerBase, mTimeUntilRetryAfterFailedBuddyUpload) == 8),
                      "mTimeUntilRetryAfterFailedBuddyUpload (Time, 8B) precedes miNumServerBuddies");
        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, miNumBuddiesAtUpload)
                      - offsetof(BuddyManagerBase, miNumServerBuddies) == 4),
                      "miNumServerBuddies precedes miNumBuddiesAtUpload");
        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, miCachedNumBuddiesAtLastChange)
                      - offsetof(BuddyManagerBase, miNumBuddiesAtUpload) == 4),
                      "miNumBuddiesAtUpload precedes miCachedNumBuddiesAtLastChange");
        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, meState)
                      - offsetof(BuddyManagerBase, miCachedNumBuddiesAtLastChange) == 4),
                      "miCachedNumBuddiesAtLastChange precedes meState");
        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, mfTimeUntilRetryGetServerBuddies)
                      - offsetof(BuddyManagerBase, meState) >= 4),
                      "meState + mpNetworkModule precede the float timers");
        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, mfBuddyListChangedTimer)
                      - offsetof(BuddyManagerBase, mfTimeUntilRetryGetServerBuddies) == 4),
                      "mfTimeUntilRetryGetServerBuddies precedes mfBuddyListChangedTimer");
        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, miNextBuddyToSend)
                      - offsetof(BuddyManagerBase, mfBuddyListChangedTimer) == 4),
                      "mfBuddyListChangedTimer precedes miNextBuddyToSend");
        CGS_STATIC_ASSERT((offsetof(BuddyManagerBase, mbOverwriteFriendsList)
                      - offsetof(BuddyManagerBase, miNextBuddyToSend) == 4),
                      "miNextBuddyToSend precedes mbOverwriteFriendsList");
    }
}

#undef CGS_ARTIST_FILE
