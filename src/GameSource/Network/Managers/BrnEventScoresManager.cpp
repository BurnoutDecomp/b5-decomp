// Bodies for the online event-scores upload manager, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct                  @ 0x82556AB0
//   Destruct                   @ 0x82556B58
//   GetScoreboardIndexForEvent @ 0x8254B4B0
//   OnAutoLogin                @ 0x8254B5C0
//   OnLeaveOnline              @ 0x8254B678
//   ProcessAfterSimulation     @ 0x82565430
//   ProcessBeforeSimulation    @ 0x8256FEF0
//   ProcessNetworkEvents       @ 0x82561520
//   StoreEventScoreForUpload   @ 0x8255DFB0
//   UpdateLoggedIn             @ 0x82556BB8
//   UpdateUploadEventScores    @ 0x8256C010
//   _UploadEventScoreCallback  @ 0x825654A0
//
// The manager accumulates per-event scores the player posts during a session, batches the pending
// records into one EventScoreData, and pushes them to the server via ServerInterfaceCustomCommands::
// UploadEventScoreData -- retrying on a downloaded interval -- under a small state machine
// (meState) pumped from ProcessBeforeSimulation. The inbound network-event queue is drained in
// ProcessAfterSimulation -> ProcessNetworkEvents.
//
// Notes:
//   * ProcessNetworkEvents gates the score-leaderboard store on the downloadable-content
//     feature table (both event leaderboards enabled).
//   * GetScoreboardIndexForEvent scans the per-mode event scoreboard tables
//     (BrnNetworkEventScoreData.h).

#include "GameSource/Network/Managers/BrnEventScoresManager.h"
#include "GameSource/Resource/BrnDLCManager.h"                                // g_DLCFeatureAvailability (leaderboard gate)
#include "GameSource/Network/BrnNetworkModule.h"                    // BrnNetworkModule::GetNetworkManager / GetNetworkEventQueue
#include "GameSource/Network/BrnNetworkManager.h"                   // BrnNetworkManager::OnAutoLoginProcessComplete
#include "GameSource/Network/BrnServerInterfaceBase.h"              // GetCustomCommandsComponent / GetDownloadableConfigComponent / GetStatus
#include "GameSource/Network/BrnNetworkModuleIO.h"                  // PostSimulationInputBuffer, NetworkEventQueue
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"          // NetworkOutUploadedModeScoresEvent
#include "GameSource/Network/Components/BrnServerInterfaceCustomCommands.h" // UploadEventScoreData
#include "GameSource/Network/Components/BrnServerInterfaceDownloadableConfig.h" // TimeBetweenRoadRulesUploads
#include "GameSource/Network/Parameters/BrnNetworkEventScoreData.h" // EventScoreData
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // EComponents / EStatus
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"    // VariableEventQueue<14000,16> (GetFirstEvent/GetNextEvent/AddEvent)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                  // CGS_ASSERT
#define CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkEventScoresManager.cpp"
// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkEventScoresManager.cpp".

namespace BrnNetwork
{
    // Game-mode selectors the manager dispatches on (X360-authoritative: StoreEventScoreForUpload
    // @ 0x8255DFB0 and GetScoreboardIndexForEvent @ 0x8254B4B0 both branch on cmpwi 5 / cmpwi 7).
    // 5 keeps the MINIMUM score for an event (e.g. timed events -- lower is better); 7 keeps the
    // MAXIMUM (e.g. score events). FLAG: replace with the committed EGameModeType enumerators once
    // its home can be included without a cycle; the compared values 5/7 must not change.
    static const s32 KI_GAME_MODE_KEEP_MIN = 5;   // cmpwi 5
    static const s32 KI_GAME_MODE_KEEP_MAX = 7;   // cmpwi 7

    // Network-event type codes walked by ProcessNetworkEvents (X360: cmpwi r3, 0x38 / 0x39).
    static const s32 KI_NETEVENT_SCORE_LEADERBOARD  = 0x38;   // 56 -- one event score to maybe upload
    static const s32 KI_NETEVENT_NON_UPLOADED_SCORES = 0x39;  // 57 -- the persisted pending-list snapshot

    // The uploaded-scores event the callback re-queues is the typed NetworkOutUploadedModeScoresEvent
    // (type 74, 128 bytes; X360 _UploadEventScoreCallback @ 0x825654A0 posts it with AddEvent(queue, &event, 0x4A, 0x80)).

    // meState values (X360-authoritative from the state stores / compares).
    static const s32 KI_STATE_IDLE             = 0;   // nothing to do
    static const s32 KI_STATE_LOGGED_IN        = 1;   // ProcessBeforeSimulation -> UpdateLoggedIn
    static const s32 KI_STATE_UPLOADING        = 2;   // ProcessBeforeSimulation -> UpdateUploadEventScores
    static const s32 KI_STATE_UPLOAD_COMPLETE  = 3;   // callback leaves this state untouched

    // The auto-login process stage every OnAutoLoginProcessComplete call site passes (X360: li r4, 2).
    static const s32 KI_AUTOLOGIN_STAGE_SCORES_DONE = 2;

    namespace
    {
        // ---- network-event payloads (queue protocol; private to this manager) -------------------
        // The score-leaderboard event posted per scored event (type 0x38). Layout from the X360
        // ProcessNetworkEvents call site @ 0x82561678: ld 0(event)=eventID, lwz 0x8(event)=gameMode,
        // lwz 0xC(event)=score (the three reads feeding StoreEventScoreForUpload).
        struct ScoreLeaderboardEvent
        {
            u64 mu64EventID;   // +0x00
            s32 meGameMode;    // +0x08
            u32 muScore;       // +0x0C
        };

        // The persisted "non-uploaded scores" snapshot (type 0x39). The X360 @ 0x825615D0 loads a
        // POINTER from event+0 and hands it to Array<...,49>::AppendArray as the source array, so
        // the payload's first field is a pointer to the saved pending-uploads array.
        struct NonUploadedScoresEvent
        {
            const CgsContainers::Array<LocalEventScoreUploadData, 49>* mpPendingUploads;   // +0x00
        };

        // The "uploaded scores" event the callback re-queues (type 0x4A, 128-byte payload). The X360
        // callback drains each uploaded record's eventID into an Array<u64,15>-shaped buffer
        // (_int64_15_::Append), with a leading count word zeroed before the loop. Modelled as the
        // grounded fixed buffer; AddEvent copies the first 128 bytes.
        struct UploadedScoresEvent
        {
            // asm wire layout: the Array<u64,15> eventID body is at the buffer base (+0), the count
            // word trails at +0x78 (var_38). AddEvent copies the first 0x80 bytes from the base.
            u64 maEventIDs[15];       // +0x00  appended eventIDs (Array<u64,15> body)
            s32 miNumEvents;          // +0x78  count (zeroed before the drain loop)

            void Append( u64 lu64EventID )
            {
                CGS_ASSERT( miNumEvents >= 0 && miNumEvents < 15, "UploadedScoresEvent full" );
                maEventIDs[miNumEvents] = lu64EventID;
                ++miNumEvents;
            }
        };
    } // anonymous namespace

    // ---------------------------------------------------------------------------------------------
    // Construct  @ 0x82556AB0
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::Construct( BrnNetworkModule* lpNetworkModule,
                                        BrnServerInterfaceBase* lpServerInterface )
    {
        // The X360 constructs the embedded debug component first (DebugComponent::Construct(this+0x330, this)).
        mDebugComponent.Construct( this );

        mpNetworkModule    = lpNetworkModule;
        mpServerInterface  = lpServerInterface;

        CGS_ASSERT_AT( mpNetworkModule != 0,
            "mpNetworkModule", CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 67 /* ARTIST 0x82556AF4 */);
        CGS_ASSERT_AT( mpServerInterface != 0,
            "mpServerInterface", CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 68 /* ARTIST 0x82556B1C */);

        maPendingUploads.Clear();          // stw 0 -> +0x310 (live count word)
        miUploadCount = 0;                 // stw 0 -> +0x320
        mUploadRetryTimer.SetFloatVal( 0.0f ); // SetFloatVal(this+0x318, 0.0)
        meState = KI_STATE_IDLE;           // stw 0 -> +0x324
    }

    // ---------------------------------------------------------------------------------------------
    // Prepare / Release: nothing to acquire or free, always ready.
    // ---------------------------------------------------------------------------------------------
    bool EventScoresManager::Prepare()
    {
        return true;
    }

    bool EventScoresManager::Release()
    {
        return true;
    }

    // ---------------------------------------------------------------------------------------------
    // Destruct  @ 0x82556B58
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::Destruct()
    {
        meState           = KI_STATE_IDLE;     // +0x324 = 0
        miUploadCount     = 0;                 // +0x320 = 0
        mUploadRetryTimer.SetFloatVal( 0.0f ); // SetFloatVal(this+0x318, 0.0)
        maPendingUploads.Clear();              // +0x310 = 0
        mpServerInterface = 0;           // +0x32C = 0
        mpNetworkModule   = 0;           // +0x328 = 0
        mDebugComponent.Destruct();            // DebugComponent::Destruct(this+0x330)
    }

    // ---------------------------------------------------------------------------------------------
    // GetScoreboardIndexForEvent  @ 0x8254B4B0
    // Map an (eventID, gameMode) onto its scoreboard slot. Each game mode has its own scoreboard
    // table (mode 5: the burn-route events, mode 7: the stunt-run events); the slot index is the
    // position of lu64EventID in that mode's table, or -1 when absent.
    // ---------------------------------------------------------------------------------------------
    s32 EventScoresManager::GetScoreboardIndexForEvent( u64 lu64EventID, s32 leGameMode )
    {
        if ( leGameMode == KI_GAME_MODE_KEEP_MIN )
        {
            for ( s32 liScoreboard = 0; liScoreboard < KI_NUM_BURN_ROUTE_EVENT_SCOREBOARDS; ++liScoreboard )
            {
                if ( lu64EventID == KAU64_BURN_ROUTE_SCOREBOARD_EVENT_IDS[liScoreboard] )
                {
                    return liScoreboard;
                }
            }
            return -1;
        }

        if ( leGameMode == KI_GAME_MODE_KEEP_MAX )
        {
            for ( s32 liScoreboard = 0; liScoreboard < KI_NUM_STUNT_RUN_EVENT_SCOREBOARDS; ++liScoreboard )
            {
                if ( lu64EventID == KAU64_STUNT_RUN_SCOREBOARD_EVENT_IDS[liScoreboard] )
                {
                    return liScoreboard;
                }
            }
            return -1;
        }

        // Any other game mode means no scoreboard was set up for this event.
        CGS_FAIL_STREAM_AT("Trying to upload scores for event with no scoreboard set up\n", CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 408);
        return -1;
    }

    // ---------------------------------------------------------------------------------------------
    // OnAutoLogin  @ 0x8254B5C0
    // First call after sign-in arms the logged-in state; a second call (already armed) reports the
    // auto-login process complete to the network manager.
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::OnAutoLogin()
    {
        if ( meState != KI_STATE_IDLE )
        {
            CGS_ASSERT_AT( mpNetworkModule != 0, "mpNetworkModule" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 501);
            CGS_ASSERT_AT( mpNetworkModule->GetNetworkManager() != 0,
                        "mpNetworkModule->GetNetworkManager()" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 502);
            mpNetworkModule->GetNetworkManager()->OnAutoLoginProcessComplete( KI_AUTOLOGIN_STAGE_SCORES_DONE );
        }
        else
        {
            meState = KI_STATE_LOGGED_IN;
        }
    }

    // ---------------------------------------------------------------------------------------------
    // OnLeaveOnline  @ 0x8254B678
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::OnLeaveOnline()
    {
        meState = KI_STATE_IDLE;
    }

    // ---------------------------------------------------------------------------------------------
    // ProcessAfterSimulation  @ 0x82565430
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::ProcessAfterSimulation( const BrnNetworkModuleIO::PostSimulationInputBuffer* lpInput )
    {
        CGS_ASSERT_AT( lpInput != 0,
            "lpInput", CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 287 /* ARTIST 0x8256545C */);
        ProcessNetworkEvents( lpInput->GetNetworkEventQueue() );
    }

    // ---------------------------------------------------------------------------------------------
    // ProcessBeforeSimulation  @ 0x8256FEF0
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::ProcessBeforeSimulation( f32 lfTimeStep )
    {
        switch ( meState )
        {
        case KI_STATE_LOGGED_IN:
            UpdateLoggedIn();
            break;
        case KI_STATE_UPLOADING:
            UpdateUploadEventScores( lfTimeStep );
            break;
        default:
            break;
        }
    }

    // ---------------------------------------------------------------------------------------------
    // ProcessNetworkEvents  @ 0x82561520
    // Walk the inbound network-event queue: store each score-leaderboard event for upload (gated on
    // the DLC/entitlement capability flags) and absorb the persisted non-uploaded-scores snapshot.
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::ProcessNetworkEvents( const BrnNetworkModuleIO::NetworkEventQueue* lpNetworkEventQueue )
    {
        CGS_ASSERT_AT( lpNetworkEventQueue != 0, "lpNetworkEventQueue" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 308);


        const CgsModule::Event* lpEvent;
        s32 liSize;
        s32 leEventType = lpNetworkEventQueue->GetFirstEvent( &lpEvent, &liSize );

        while ( lpEvent != 0 )
        {
            // A switch, as ARTIST lays it out (0x8256159C: the leaderboard arm is placed after the
            // non-uploaded-scores arm, which an if / else-if chain would put first).
            switch ( leEventType )
            {
            case KI_NETEVENT_SCORE_LEADERBOARD:
                // Event scores are stored for upload only while both event leaderboards are enabled
                // by the downloadable content.
                if ( BrnResource::g_DLCFeatureAvailability.IsFeatureEnabled( BrnResource::E_DLC_FEATURE_LEADERBOARDS_BURNING_ROUTE )
                     && BrnResource::g_DLCFeatureAvailability.IsFeatureEnabled( BrnResource::E_DLC_FEATURE_LEADERBOARDS_STUNT_RUN ) )
                {
                    const ScoreLeaderboardEvent* lpScoreLeaderboardEvent =
                        reinterpret_cast<const ScoreLeaderboardEvent*>( lpEvent );
                    CGS_ASSERT_AT( lpScoreLeaderboardEvent != 0, "lpScoreLeaderboardEvent" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 323);
                    StoreEventScoreForUpload( lpScoreLeaderboardEvent->mu64EventID,
                                              lpScoreLeaderboardEvent->muScore,
                                              lpScoreLeaderboardEvent->meGameMode );
                }
                break;

            case KI_NETEVENT_NON_UPLOADED_SCORES:
            {
                const NonUploadedScoresEvent* lpNonUploadedScoresEvent =
                    reinterpret_cast<const NonUploadedScoresEvent*>( lpEvent );
                CGS_ASSERT_AT( lpNonUploadedScoresEvent != 0, "lpNonUploadedScoresEvent" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 339);
                // Replace the live pending list with the saved snapshot: clear (count word -> 0),
                // then append every record of the saved array.
                maPendingUploads.Clear();
                maPendingUploads.AppendArray( *lpNonUploadedScoresEvent->mpPendingUploads );
                break;
            }

            default:
                break;
            }

            // The next event is read back into lpEvent itself (ARTIST 0x82561690 passes the same stack slot
            // and zeroes nothing first), as NetworkImageManager::ProcessNetworkEvents does.
            leEventType = lpNetworkEventQueue->GetNextEvent( lpEvent, &lpEvent, &liSize );
        }
    }

    // ---------------------------------------------------------------------------------------------
    // StoreEventScoreForUpload  @ 0x8255DFB0
    // Merge one (eventID, score, gameMode) score into the pending list: update an existing record's
    // best score (game mode 5 keeps the min, 7 keeps the max) or append a new record.
    // (ASM register order: r4 lu64EventID, r5 luScore, r6 leGameMode.)
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::StoreEventScoreForUpload( u64 lu64EventID, u32 luScore, s32 leGameMode )
    {
        const u32 luCount = maPendingUploads.GetLength();
        for ( u32 luIndex = 0; luIndex < luCount; ++luIndex )
        {
            if ( maPendingUploads[luIndex].mu64EventID == lu64EventID )
            {
                // Existing record for this event: keep the better score for the mode.
                if ( leGameMode == KI_GAME_MODE_KEEP_MIN )
                {
                    if ( static_cast<s32>( luScore ) < maPendingUploads[luIndex].muScore )
                    {
                        maPendingUploads[luIndex].muScore = luScore;
                    }
                }
                else if ( leGameMode == KI_GAME_MODE_KEEP_MAX )
                {
                    if ( static_cast<s32>( luScore ) > maPendingUploads[luIndex].muScore )
                    {
                        maPendingUploads[luIndex].muScore = luScore;
                    }
                }
                else
                {
                    CGS_FAIL_STREAM_AT("Trying to upload scores for event with no scoreboard set up\n", CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 464);
                }
                return;
            }
        }

        // No existing record: append a fresh one.
        LocalEventScoreUploadData* lpNewRecord = maPendingUploads.AddNew();
        lpNewRecord->mu64EventID = lu64EventID;
        lpNewRecord->meGameMode  = leGameMode;
        lpNewRecord->muScore     = luScore;
    }

    // ---------------------------------------------------------------------------------------------
    // UpdateLoggedIn  @ 0x82556BB8
    // Once logged in: if there are pending uploads, arm the retry timer and move to the uploading
    // state; otherwise report the auto-login process complete.
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::UpdateLoggedIn()
    {
        // u32 length tested `> 0`: ARTIST 0x82556C00 cmplwi + ble.
        if ( maPendingUploads.GetLength() > 0 )
        {
            miUploadCount = 0;                          // *(this+0x320) = 0
            mUploadRetryTimer.SetFloatVal( 0.0f );      // SetFloatVal(this+0x318, 0.0)
            meState = KI_STATE_UPLOADING;
        }
        else
        {
            CGS_ASSERT_AT( mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 208 /* ARTIST 0x82556C44 */ );
            CGS_ASSERT_AT( mpNetworkModule->GetNetworkManager() != 0,
                           "mpNetworkModule->GetNetworkManager()", CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 209 /* ARTIST 0x82556C70 */ );
            mpNetworkModule->GetNetworkManager()->OnAutoLoginProcessComplete( KI_AUTOLOGIN_STAGE_SCORES_DONE );
            meState = KI_STATE_IDLE;
        }
    }

    // ---------------------------------------------------------------------------------------------
    // UpdateUploadEventScores  @ 0x8256C010
    // When the retry timer has elapsed (and the custom-commands component is idle), batch the
    // pending records into one EventScoreData and upload it.
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::UpdateUploadEventScores( f32 lfTimeStep )
    {
        // Count the retry timer down by this frame's step.
        mUploadRetryTimer -=  lfTimeStep ;

        // lbReadyToUpload == (miUploadCount == 0) && !((seconds + fraction) > 0), i.e. the retry
        // window has expired and no batch is currently in flight.
        bool lbReadyToUpload = true;
        if ( miUploadCount != 0 )
        {
            lbReadyToUpload = false;
        }
        else
        {
            const f32 lfRemaining = static_cast<f32>( mUploadRetryTimer.GetSeconds() ) + mUploadRetryTimer.GetFraction();
            if ( lfRemaining > 0.0f )
            {
                lbReadyToUpload = false;
            }
        }

        if ( maPendingUploads.GetLength() != 0
             && lbReadyToUpload
             && mpServerInterface->GetStatus( CgsNetwork::E_COMPONENTS_CUSTOM_COMMANDS )
                    == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE )
        {
            EventScoreUploadData lEventScoreUploadData;
            lEventScoreUploadData.Construct();

            const u32 luCount = maPendingUploads.GetLength();
            for ( u32 luIndex = 0; luIndex < luCount; ++luIndex )
            {
                ++miUploadCount;
                const s32 liScoreboardIndex = GetScoreboardIndexForEvent( maPendingUploads[luIndex].mu64EventID,
                                                                          maPendingUploads[luIndex].meGameMode );
                // SetScoreData(scoreboardIndex, score, gameMode); stops once the batch is full.
                if ( lEventScoreUploadData.SetScoreData( liScoreboardIndex,
                                                         static_cast<s32>( maPendingUploads[luIndex].muScore ),
                                                         maPendingUploads[luIndex].meGameMode ) )
                {
                    break;
                }
            }

            CGS_ASSERT_AT( mpServerInterface != 0, "mpServerInterface" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 262);
            CGS_ASSERT_AT( mpServerInterface->GetCustomCommandsComponent() != 0,
                        "mpServerInterface->GetCustomCommandsComponent()" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 263);
            mpServerInterface->GetCustomCommandsComponent()->UploadEventScoreData(
                &lEventScoreUploadData, &EventScoresManager::_UploadEventScoreCallback, this );
        }
        else
        {
            if ( maPendingUploads.GetLength() == 0 )
            {
                meState = KI_STATE_LOGGED_IN;
            }
        }
    }

    // ---------------------------------------------------------------------------------------------
    // _UploadEventScoreCallback  @ 0x825654A0
    // The LobbyApi completion trampoline. On success (and while uploading), drain the just-uploaded
    // records out of the pending list onto a network event, re-arm the retry timer from the
    // downloaded interval, and clear the in-flight counter. On failure, clear the component error,
    // reset the upload state and report the auto-login process complete.
    // ---------------------------------------------------------------------------------------------
    void EventScoresManager::_UploadEventScoreCallback( void* lpData, void* lpResult, bool lbSuccess )
    {
        (void)lpResult;

        EventScoresManager* lpEventScoresManager = static_cast<EventScoresManager*>( lpData );
        CGS_ASSERT_AT( lpEventScoresManager != 0, "lpEventScoresManager" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 566);

        BrnServerInterfaceBase* lpServerInterface = lpEventScoresManager->mpServerInterface;
        CGS_ASSERT_AT( lpServerInterface != 0, "lpServerInterface" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 570);

        if ( lbSuccess && lpEventScoresManager->meState == KI_STATE_UPLOADING )
        {
            // Move every uploaded record off the pending list onto a fresh "uploaded scores" event.
            BrnNetworkModuleIO::NetworkOutUploadedModeScoresEvent lUploadedScoresEvent;
            lUploadedScoresEvent.maUploadedModeScores.Construct();

            for ( s32 liIndex = 0; liIndex < lpEventScoresManager->miUploadCount; ++liIndex )
            {
                lUploadedScoresEvent.maUploadedModeScores.Append( lpEventScoresManager->maPendingUploads[0].mu64EventID );
                lpEventScoresManager->maPendingUploads.Erase( 0 );
            }

            CGS_ASSERT_AT( lpEventScoresManager->mpNetworkModule != 0,
                        "lpEventScoresManager->mpNetworkModule" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 595);
            CGS_ASSERT_AT( lpEventScoresManager->mpNetworkModule->GetNetworkEventQueue() != 0,
                        "lpEventScoresManager->mpNetworkModule->GetNetworkEventQueue()" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 596);
            lpEventScoresManager->mpNetworkModule->GetNetworkEventQueue()->AddEvent( lUploadedScoresEvent );

            CGS_ASSERT_AT( lpServerInterface->GetDownloadableConfigComponent() != 0,
                        "lpServerInterface->GetDownloadableConfigComponent()" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 600);
            lpEventScoresManager->mUploadRetryTimer.SetFloatVal(
                lpServerInterface->GetDownloadableConfigComponent()->TimeBetweenRoadRulesUploads() );
            lpEventScoresManager->miUploadCount = 0;
        }
        else
        {
            CGS_ASSERT_AT( lpServerInterface->GetCustomCommandsComponent() != 0,
                        "lpServerInterface->GetCustomCommandsComponent()" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 609);
            ServerInterfaceCustomCommands* lpCustomCommands = lpServerInterface->GetCustomCommandsComponent();
            if ( lpCustomCommands->GetStatus() == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_ERROR )
            {
                lpCustomCommands->ClearLastError();
            }

            if ( lpEventScoresManager->meState != KI_STATE_UPLOAD_COMPLETE )
            {
                lpEventScoresManager->meState = KI_STATE_IDLE;
            }

            CGS_ASSERT_AT( lpEventScoresManager->mpNetworkModule != 0,
                        "lpEventScoresManager->mpNetworkModule" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 622);
            CGS_ASSERT_AT( lpEventScoresManager->mpNetworkModule->GetNetworkManager() != 0,
                        "lpEventScoresManager->mpNetworkModule->GetNetworkManager()" , CGS_ARTIST_BRNEVENTSCORESMANAGER_FILE, 623);
            lpEventScoresManager->mpNetworkModule->GetNetworkManager()->OnAutoLoginProcessComplete(
                KI_AUTOLOGIN_STAGE_SCORES_DONE );
        }
    }
} // namespace BrnNetwork
