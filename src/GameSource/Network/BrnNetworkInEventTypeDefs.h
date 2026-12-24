#pragma once
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelformat.h"

// ===================================================================================
// BrnNetwork::BrnNetworkModuleIO network IN-event leaves -- owning header
//   b5-decomp/src/GameSource/Network/BrnNetworkInEventTypeDefs.h
//
// Each leaf is a NetworkEvent<N> (the empty Event spine + the compile-time event-type tag
// N it is queued under). N is the console tag the producers pass to
// VariableEventQueue<14000,16>::AddEvent, which drifts from the reference numbering for the
// later leaves (the select-scoreboard event is queued as 49, the reference says 47).
// A leaf whose tag is not yet attested is modelled on the empty Event base directly; both
// bases are byte-identical (no data members, first field at +0x00).
// ===================================================================================

#include "types.hpp"
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelformat.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"               // CGS_ASSERT (builder >= 0 guards)
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"      // BrnNetwork::Event, NetworkEvent<N>, TelemetryData
#include "GameSource/Network/Shared Server Types/BrnNetworkSharedServerTypes.h" // ServerGeneratedTypes::OfflineProgressionT
#include "GameShared/GameClasses/Containers/CgsArray.h"          // Array<T,N> (NetworkInNonUploadedScoresEvent)
#include "GameSource/GameState/BrnGameStateSharedIO.h"           // EMugshotResponse, EImageType, CompletedFburnChallenges, LastSecondChallengeSuccess
#include "GameSource/GameState/ModeManager/Scoring/BrnBurnoutSkillzData.h" // BrnGameState::BurnoutSkillzData
#include "SharedClasses/StreetData/BrnChallengeData.h"           // BrnStreetData::ChallengePlayerScoreEntry
#include "SharedClasses/World/BrnWorldRegion.h"                  // BrnWorld::WorldRegion
#include "GameSource/GameState/BrnCgsPlayerName.h"               // CgsNetwork::PlayerName (16 bytes)

#include <cstddef>   // offsetof (layout pins)
#define CGS_ARTIST_FILE_BRNNETWORKINEVENTTYPEDEFS_H "..\\..\\..\\GameSource\\Network/BrnNetworkInEventTypeDefs.h"

namespace CgsNetwork
{
    class NetworkTexture;   // GameShared/GameClasses/Network/Texture/CgsNetworkTexture.h (held by pointer only)
}

namespace BrnGameState { struct StreetManager; }             // NetworkInRoadRulesDataEvent (held by pointer only)
namespace BrnNetwork { struct LocalEventScoreUploadData; }  // NetworkInNonUploadedScoresEvent (held by pointer only)
namespace BrnNetwork { struct LiveRevengeProfile; }         // NetworkInLiveRevengeProfileLoaded (held by pointer only)

namespace BrnNetwork
{
namespace BrnNetworkModuleIO
{
    // The camera-feed user setting (options screen, saved in the GUI options profile at
    // +0x7364, carried to the network side by NetworkInSettingsUpdateEvent).
    enum ECameraUserOptions
    {
        CAMERA_USER_OFF          = 0,
        CAMERA_USER_ON           = 1,
        CAMERA_USER_FRIENDS_ONLY = 2,
    };

    // The IN-event that delivers a player's accumulated offline-play progress to the network
    // player-stats manager (tag 33). NetworkPlayerStatsManager::HandleOfflineProgressionEvent
    // copies exactly 0x44 bytes of it and reads the word at +0x40 as the freeburn-challenge
    // success count (its count argument to ServerInterfaceCustomCommands::UploadOfflineProgress):
    // the 64-byte OfflineProgressionT plus that trailing s32. The trailing field is missing from
    // the reference member list; FLAGGED as recovered from the consumer.
    struct NetworkInOfflineProgression : public NetworkEvent<33>
    {
        ServerGeneratedTypes::OfflineProgressionT mOfflineProgression; // +0x00 (64 bytes)
        s32                                       miFreeburnChallengeSuccessCount; // +0x40 (asm-recovered)
    };

    // The select-scoreboard IN-event (reference home line 668). The GUI bridge and the
    // scoreboard debug component build it on the stack: Prepare() (inlined: the three headings
    // to KI_INVALID_HEADING, meType to E_TYPE_NONE), then ONE selector, then AddEvent. The
    // debug component skips Prepare, so its unset headings are stack garbage exactly as on the
    // console. ScoreboardManager::ProcessEventQueue pops it and reads it back through the
    // GetChosen* accessors (their asserts sit at the reference header's lines 1109/1124/1139).
    //
    //   +0x00 miCategory   GetIndexes     (asserts >= 0; reference line 1031)
    //   +0x04 miIndex      GetVariations  (asserts >= 0; reference line 1048)
    //   +0x08 miVariation  GetScoreboard  (asserts >= 0; reference line 1065)
    //   +0x0C meType       every selector
    //
    // GetIndexes / GetVariations / GetScoreboard are out of line on the console (their
    // asserts keep them from inlining); the rest inline at every call site.
    struct NetworkInSelectScoreboardEvent : public NetworkEvent<49>
    {
        enum EScoreboardEventType
        {
            E_TYPE_NONE           = 0,
            E_TYPE_GET_CATEGORY   = 1,
            E_TYPE_GET_INDEX      = 2,
            E_TYPE_GET_VARIATION  = 3,
            E_TYPE_GET_SCOREBOARD = 4,
            E_TYPE_PAGE_UP        = 5,
            E_TYPE_PAGE_DOWN      = 6,
            E_TYPE_COUNT          = 7,
        };

        static const s32 KI_INVALID_HEADING = -1;

        void Prepare()
        {
            miCategory  = KI_INVALID_HEADING;
            miIndex     = KI_INVALID_HEADING;
            miVariation = KI_INVALID_HEADING;
            meType      = E_TYPE_NONE;
        }

        void GetCategories() { meType = E_TYPE_GET_CATEGORY; }
        void GetIndexes(s32 liCategory)   // ARTIST 0x823A6350
        {
            CGS_ASSERT_AT(liCategory >= 0, "liCategory >= 0", CGS_ARTIST_FILE_BRNNETWORKINEVENTTYPEDEFS_H, 1031);
            miCategory = liCategory;
            meType = E_TYPE_GET_INDEX;
        }
        void GetVariations(s32 liIndex)   // ARTIST 0x823A63B8
        {
            CGS_ASSERT_AT(liIndex >= 0, "liIndex >= 0", CGS_ARTIST_FILE_BRNNETWORKINEVENTTYPEDEFS_H, 1048);
            miIndex = liIndex;
            meType = E_TYPE_GET_VARIATION;
        }
        void GetScoreboard(s32 liVariation)   // ARTIST 0x823A6420
        {
            CGS_ASSERT_AT(liVariation >= 0, "liVariation >= 0", CGS_ARTIST_FILE_BRNNETWORKINEVENTTYPEDEFS_H, 1065);
            miVariation = liVariation;
            meType = E_TYPE_GET_SCOREBOARD;
        }
        void PageUp()        { meType = E_TYPE_PAGE_UP; }
        void PageDown()      { meType = E_TYPE_PAGE_DOWN; }

        s32 GetChosenCategory() const
        {
            CGS_ASSERT_AT(miCategory != KI_INVALID_HEADING, "miCategory != KI_INVALID_HEADING", CGS_ARTIST_FILE_BRNNETWORKINEVENTTYPEDEFS_H, 1109);
            return miCategory;
        }
        s32 GetChosenIndex() const
        {
            CGS_ASSERT_AT(miIndex != KI_INVALID_HEADING, "miIndex != KI_INVALID_HEADING", CGS_ARTIST_FILE_BRNNETWORKINEVENTTYPEDEFS_H, 1124);
            return miIndex;
        }
        s32 GetChosenVariation() const
        {
            CGS_ASSERT_AT(miVariation != KI_INVALID_HEADING, "miVariation != KI_INVALID_HEADING", CGS_ARTIST_FILE_BRNNETWORKINEVENTTYPEDEFS_H, 1139);
            return miVariation;
        }
        EScoreboardEventType GetScoreboardEventType() { return meType; }

    private:
        s32                  miCategory;    // +0x00
        s32                  miIndex;       // +0x04
        s32                  miVariation;   // +0x08
        EScoreboardEventType meType;        // +0x0C

        static void _AssertLayout();
    };

    // The telemetry IN-event (reference home line 273, tag 16 on both builds): one
    // TelemetryData record, queued with its full 20-byte size.
    struct NetworkInTelemetryEvent : public NetworkEvent<16>
    {
        TelemetryData mEventData;   // +0x00
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInTelemetryEvent) == 20), "NetworkInTelemetryEvent is queued as 20 bytes");

    // The compressed camera-picture request (reference home line 776). Queued as tag 53 with
    // the console size 12; the texture pointer makes the host record wider, so producers queue
    // sizeof().
    struct NetworkInReqCamPicEvent : public NetworkEvent<53>
    {
        s32                         miQualitySetting;            // +0x00
        renderengine::PixelFormat   meCompressedFormat;          // +0x04
        CgsNetwork::NetworkTexture* mpTextureToCompressedInto;   // +0x08 (4 bytes on the console)
    };

    // ====================================================================================
    // [network wave N1] the IN-events BrnGameModule::BridgeGameStateToNetwork queues. Tags
    // are the console's (the bridge's AddEvent immediates), sizes the console's AddEvent sizes;
    // three records carry a pointer and are wider on the host, so producers queue sizeof().
    // The later tags drift from the reference numbering: the console inserted 45 and 46 ahead
    // of the gamer-card event (reference 45 -> 47, 46 -> 48) and three more after the
    // local-player-crashes event (reference 51 -> 54; 55, 56, 57 are console-only).
    // ====================================================================================

    struct NetworkInUpdateRichPresence : public NetworkEvent<15>
    {
        char macRichPresenceString[100];                          // +0x00
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInUpdateRichPresence) == 100), "queued as 100 bytes");

    // Console 16 bytes; the street-manager pointer is 8 bytes on the host.
    struct NetworkInRoadRulesDataEvent : public NetworkEvent<18>
    {
        void Construct(u64 lu64RoadRulesID, u32 luTimeStamp, BrnGameState::StreetManager* lpStreetManager)
        {
            mu64RoadRulesID                    = lu64RoadRulesID;
            muTimeStampOfLastRoadRulesDownload = luTimeStamp;
            mpStreetManager                    = lpStreetManager;
        }
        // Copy the street manager's per-challenge local scores (liSizeInBytes of them) into lpDest.
        // Inline; defined beside its one user (the road-rules manager), where StreetManager is
        // complete.
        inline void GetRoadRulesScoreData(BrnStreetData::ChallengePlayerScoreEntry* lpDest, s32 liSizeInBytes) const;
        u32 GetTimeStampOfLastRoadRulesDownload() const { return muTimeStampOfLastRoadRulesDownload; }
        u64 GetRoadRulesID() const                      { return mu64RoadRulesID; }

    private:
        u64                          mu64RoadRulesID;                     // +0x00
        u32                          muTimeStampOfLastRoadRulesDownload;  // +0x08
        BrnGameState::StreetManager* mpStreetManager;                     // +0x0C (console 4 bytes)
    };

    struct NetworkInRoadRulesPBEvent : public NetworkEvent<19>
    {
        BrnStreetData::ChallengePlayerScoreEntry mPersonalBestScore;      // +0x00 (40)
        Road::ChallengeIndex                     mChallengeIndex;         // +0x28
        bool                                     mbLobbyPersonalBest;     // +0x2C
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInRoadRulesPBEvent) == 48), "queued as 48 bytes");

    // Empty signal, queued as one byte.
    struct NetworkInRoadRulesOverwriteServerRecord : public NetworkEvent<20> {};

    struct NetworkInPaybackMugshotEvent : public NetworkEvent<29>
    {
        EActiveRaceCarIndex                               meTakedownAggressorIndex;          // +0x00
        EActiveRaceCarIndex                               meTakedownVictimIndex;             // +0x04
        BrnGameState::GameStateModuleIO::EMugshotResponse meMugshotResponse;                 // +0x08
        BrnGameState::GameStateModuleIO::EImageType       meMugshotType;                     // +0x0C
        CgsID                                             mRoadRuleBeatenRoadID;             // +0x10
        bool                                              mbIsTakedownAggressorLocalPlayer;  // +0x18
        bool                                              mbMugshotRequiresBroadcast;        // +0x19
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInPaybackMugshotEvent) == 32), "queued as 32 bytes");

    // Empty signal, queued as one byte.
    struct NetworkInAbortMugshotCaptureEvent : public NetworkEvent<30> {};

    struct NetworkInPaybackIntialised : public NetworkEvent<31>
    {
        EActiveRaceCarIndex mePaybackAggressorIndex;              // +0x00
        EActiveRaceCarIndex mePaybackVictimIndex;                 // +0x04
    };

    struct NetworkInPaybackSucceeded : public NetworkEvent<32>
    {
        EActiveRaceCarIndex mePaybackAggressorIndex;              // +0x00
        EActiveRaceCarIndex mePaybackVictimIndex;                 // +0x04
    };

    struct NetworkInSwitchBurningHomeRunRunner : public NetworkEvent<34>
    {
        NetworkPlayerID mNewRunnerID;                             // +0x00
    };

    struct NetworkInBurnoutSkillzEvent : public NetworkEvent<35>
    {
        enum EEventType
        {
            E_EVENT_TYPE_SEND_TO_ALL_PLAYERS       = 0,
            E_EVENT_TYPE_SEND_TO_A_SPECIFIC_PLAYER = 1,
            E_EVENT_TYPE_COUNT                     = 2,
        };

        BrnGameState::BurnoutSkillzData mNewSkillzData;           // +0x00 (56)
        NetworkPlayerID                 mPlayerID;                // +0x38
        EEventType                      meEventType;              // +0x3C
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInBurnoutSkillzEvent) == 64), "queued as 64 bytes");

    struct NetworkInShowtimeUpdateEvent : public NetworkEvent<36>
    {
        s32             miShowtimeScore;                          // +0x00
        NetworkPlayerID mPlayerID;                                // +0x04
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInShowtimeUpdateEvent) == 8), "queued as 8 bytes");

    struct NetworkInShowtimeSwitchEvent : public NetworkEvent<37>
    {
        s32             miFinalShowtimeScore;                     // +0x00
        NetworkPlayerID mPlayerID;                                // +0x04
        bool            mbEnteringShowtime;                       // +0x08
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInShowtimeSwitchEvent) == 12), "queued as 12 bytes");

    struct NetworkInFreeburnChallengeEvent : public NetworkEvent<38>
    {
        NetworkPlayerID                mPlayerID;                        // +0x00
        CgsID                          mChallengeID;                     // +0x08
        EChallengeEventType            meEventType;                      // +0x10
        BrnGameState::EChallengeStatus meChallengeStatus;                // +0x14
        s32                            miActionIndex;                    // +0x18
        s32                            miNumberOfCompletedChallenges;    // +0x1C
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInFreeburnChallengeEvent) == 32), "queued as 32 bytes");

    struct NetworkInFburnChallengeStatusEvent : public NetworkEvent<39>
    {
        BrnGameState::GameStateModuleIO::CompletedFburnChallengesData::CompletedFburnChallenges mCompletedChallenges;  // +0x000 (256)
        NetworkPlayerID                                           mPlayerID;             // +0x100
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInFburnChallengeStatusEvent) == 0x108), "queued as 0x108 bytes");

    struct NetworkInFburnSuccessUpdateEvent : public NetworkEvent<40>
    {
        BrnGameState::GameStateModuleIO::LastSecondChallengeSuccess mChallengeSuccessUpdate;  // +0x00 (8)
        s32                                                          miActionIndex;           // +0x08
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInFburnSuccessUpdateEvent) == 16), "queued as 16 bytes");

    struct NetworkInFburnChallengeSuccessEvent : public NetworkEvent<41>
    {
        f32  mafActionScores[2];                                  // +0x00
        bool mabSuccessfulActions[2];                             // +0x08
        bool mabAccumulationThisFrame[2];                         // +0x0A
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInFburnChallengeSuccessEvent) == 12), "queued as 12 bytes");

    struct NetworkInActiveFburnChallengeEvent : public NetworkEvent<42>
    {
        EActiveRaceCarIndex maePlayersInChallengeARCI[7];         // +0x00
        CgsID               mChallengeID;                         // +0x20
        NetworkPlayerID     mPlayerToSendToID;                    // +0x28
        s32                 miNumPlayersInChallenge;              // +0x2C
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInActiveFburnChallengeEvent) == 48), "queued as 48 bytes");

    struct NetworkInChangeDistrictEvent : public NetworkEvent<43>
    {
        BrnWorld::WorldRegion mNewWorldRegion;                    // +0x00 (8)
    };

    struct NetworkInLocalPlayerReachesCheckpoint : public NetworkEvent<44>
    {
        s32 miCheckpointIndex;                                    // +0x00
    };

    // FLAG name (console-only tag): StateManager::ProcessNetworkEvents hands the word to
    // BrnNetworkPlayer::SendStuntScoreUpdatedMessage for every remote player.
    struct NetworkInStuntScoreUpdatedEvent : public NetworkEvent<45>
    {
        s32 miStuntScore;                                         // +0x00
    };

    // FLAG name (console-only tag): StateManager::ProcessNetworkEvents hands the 8-byte record
    // whole to BrnNetworkPlayer::SendStuntMultiplierMessage for every remote player. The record is
    // the stunt multiplier message's own MultiplierInfo (BrnStuntMultiplierMessage.h): the game-side
    // action, this event, the message and CarScoreData all carry that one 8-byte type, so the bridge
    // copies it whole (one ld/std on the console) and the send stamps it into the message as it is.
    struct NetworkInStuntMultiplierEvent : public NetworkEvent<46>
    {
        BrnNetwork::StuntMultiplierMessage::MultiplierInfo mMultiplierInfo;   // +0x00 (8)
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInStuntMultiplierEvent) == 8), "queued as 8 bytes");

    struct NetworkInShowGamerCard : public NetworkEvent<47>
    {
        PlayerName mPlayerName;                                   // +0x00 (16)
    };

    // Console 20 bytes; the texture pointer is 8 bytes on the host.
    struct NetworkInDxtDecodeImageEvent : public NetworkEvent<48>
    {
        CgsNetwork::NetworkTexture* mpTextureToDecode;            // +0x00 (console 4 bytes)
        PlayerName                  mPlayerName;                  // +0x04 on the console
    };

    struct NetworkInLocalPlayerCrashesEvent : public NetworkEvent<54>
    {
        EActiveRaceCarIndex meCrasherRaceCarIndex;                // +0x00
    };

    // FLAG name (console-only tag): StateManager::ProcessNetworkEvents passes the 64-bit id to
    // the gamer-card manager's ShowGamerCardForXuid.
    struct NetworkInShowGamerCardForXuidEvent : public NetworkEvent<55>
    {
        u64 mu64Xuid;                                             // +0x00
    };

    // FLAG name (console-only tag): EventScoresManager::ProcessNetworkEvents hands {+0x00 id,
    // +0x0C score, +0x08 game mode} to StoreEventScoreForUpload.
    struct NetworkInScoreLeaderboardEvent : public NetworkEvent<56>
    {
        CgsID mEventID;                                           // +0x00
        s32   meGameModeType;                                     // +0x08 (GameStateModuleIO::EGameModeType)
        s32   miScore;                                            // +0x0C
    };
    CGS_STATIC_ASSERT((sizeof(NetworkInScoreLeaderboardEvent) == 16), "queued as 16 bytes");

    // FLAG name (console-only tag): EventScoresManager::ProcessNetworkEvents appends the pointed-to
    // array onto its pending uploads. Console 4 bytes; the pointer is 8 bytes on the host.
    struct NetworkInNonUploadedScoresEvent : public NetworkEvent<57>
    {
        const CgsContainers::Array<LocalEventScoreUploadData, 49>* mpNonUploadedScores;  // +0x00
    };

    // ====================================================================================
    // The IN-events BrnGameModule::TranslateGuiEventsToNetworkEvents queues (tags and sizes
    // are the translator's AddEvent immediates) and StateManager::ProcessNetworkEvents drains.
    // ====================================================================================

    // The buddy requests (DWARF h:71..h:82; empty records).
    struct NetworkInBuddyCountRequest : public NetworkEvent<1> {};
    struct NetworkInGetBuddies : public NetworkEvent<2> {};

    // The Guide's friends UI closed. Empty signal, queued as one byte.
    struct NetworkInFriendsUtilShut : public NetworkEvent<6> {};

    struct NetworkInAcceptInvite : public NetworkEvent<10>        // DWARF h:167
    {
        CgsNetwork::PlayerName mBuddyName;                        // +0x00
    };
    struct NetworkInDeclineInvite : public NetworkEvent<11>       // DWARF h:181
    {
        CgsNetwork::PlayerName mBuddyToDecline;                   // +0x00
    };
    struct NetworkInJoinBuddy : public NetworkEvent<12>           // DWARF h:259
    {
        CgsNetwork::PlayerName mBuddyToJoin;                      // +0x00
    };
    struct NetworkInShowProfile : public NetworkEvent<13>         // DWARF h:195
    {
        CgsNetwork::PlayerName mBuddyToShowProfile;               // +0x00
    };
    struct NetworkInReqPostEventScalpsEvent : public NetworkEvent<21> {};

    // Invite a buddy (an empty name: sign in and create a game first). 16 bytes.
    struct NetworkInSendInvite : public NetworkEvent<8>
    {
        CgsNetwork::PlayerName mBuddyToSendTo;                    // +0x00
    };

    // Revoke an invite. 17 bytes.
    struct NetworkInRevokeInvite : public NetworkEvent<9>
    {
        CgsNetwork::PlayerName mBuddyToRevokeInviteTo;            // +0x00
        bool                   mbHasOnlineGameBeenStarted;        // +0x10
    };

    // Empty signals, queued as one byte.
    typedef NetworkEvent<14> NetworkInInstantFreeburn;

    // The voice-chat volume option changed (the option screen's 0..10 step). 4 bytes.
    struct NetworkInVoipEvent : public NetworkEvent<17>
    {
        s32 miVoipVolume;                                         // +0x00
    };

    // The camera-feed option changed. 4 bytes.
    struct NetworkInSettingsUpdateEvent : public NetworkEvent<23>
    {
        ECameraUserOptions meCameraFeedSetting;                   // +0x00
    };

    // The live-revenge profile finished loading. Console 4 bytes; the pointer is 8 bytes on
    // the host.
    struct NetworkInLiveRevengeProfileLoaded : public NetworkEvent<24>
    {
        LiveRevengeProfile* mpLiveRevengeProfile;                 // +0x00
    };

    // Empty signals, queued as one byte.
    typedef NetworkEvent<25> NetworkInLoadingScreenShown;
    typedef NetworkEvent<26> NetworkInLeftPostEvent;
    typedef NetworkEvent<27> NetworkInCancelLogin;
    struct NetworkInLeavingJunkyard : public NetworkEvent<28> {};

    // FLAG name (console-only tag): the scoreboard's "challenge this score" request, handed to
    // ScoreboardManager::HandleEvScoreTargetEvent. 36 bytes. The translator copies the GUI
    // request's name to +0x00, its four words to +0x10..+0x1C and its flag to +0x20.
    struct NetworkInScoreTargetEvent : public NetworkEvent<50>
    {
        CgsNetwork::PlayerName mPlayerName;                       // +0x00
        s32                    miScore;                           // +0x10
        s32                    miCategory;                        // +0x14
        s32                    miIndex;                           // +0x18
        s32                    miVariation;                       // +0x1C
        bool                   mbIsCurrentTarget;                 // +0x20
    };

    // Empty signal, queued as one byte.
    typedef NetworkEvent<51> NetworkInRequestAccountSettings;

    // The account's data-sharing settings were edited. 3 bytes.
    struct NetworkInAccountUpdate : public NetworkEvent<52>
    {
        bool mbAgreeToShareInfoEA;                                // +0x00
        bool mbAgreeToShareInfoPartners;                          // +0x01
        bool mbTelemetryEnable;                                   // +0x02
    };

    // Layout pins for the pointer-free records above (console offsets and AddEvent sizes).
    // Never called.
    inline void AssertNetworkInGuiEventLayouts()
    {
        CGS_STATIC_ASSERT((sizeof(NetworkInFriendsUtilShut) == 1), "tag 6 size");
        CGS_STATIC_ASSERT((sizeof(NetworkInSendInvite) == 16), "tag 8 size");
        CGS_STATIC_ASSERT((offsetof(NetworkInRevokeInvite, mbHasOnlineGameBeenStarted) == 0x10), "tag 9 +0x10");
        CGS_STATIC_ASSERT((sizeof(NetworkInRevokeInvite) == 17), "tag 9 size");
        CGS_STATIC_ASSERT((sizeof(NetworkInInstantFreeburn) == 1), "tag 14 size");
        CGS_STATIC_ASSERT((sizeof(NetworkInVoipEvent) == 4), "tag 17 size");
        CGS_STATIC_ASSERT((sizeof(NetworkInSettingsUpdateEvent) == 4), "tag 23 size");
        CGS_STATIC_ASSERT((sizeof(NetworkInLoadingScreenShown) == 1), "tag 25 size");
        CGS_STATIC_ASSERT((sizeof(NetworkInLeftPostEvent) == 1), "tag 26 size");
        CGS_STATIC_ASSERT((sizeof(NetworkInCancelLogin) == 1), "tag 27 size");
        CGS_STATIC_ASSERT((sizeof(NetworkInLeavingJunkyard) == 1), "tag 28 size");
        CGS_STATIC_ASSERT((offsetof(NetworkInScoreTargetEvent, miScore) == 0x10), "tag 50 +0x10");
        CGS_STATIC_ASSERT((offsetof(NetworkInScoreTargetEvent, miVariation) == 0x1C), "tag 50 +0x1C");
        CGS_STATIC_ASSERT((offsetof(NetworkInScoreTargetEvent, mbIsCurrentTarget) == 0x20), "tag 50 +0x20");
        CGS_STATIC_ASSERT((sizeof(NetworkInScoreTargetEvent) == 36), "tag 50 size");
        CGS_STATIC_ASSERT((sizeof(NetworkInRequestAccountSettings) == 1), "tag 51 size");
        CGS_STATIC_ASSERT((offsetof(NetworkInAccountUpdate, mbTelemetryEnable) == 0x02), "tag 52 +0x02");
        CGS_STATIC_ASSERT((sizeof(NetworkInAccountUpdate) == 3), "tag 52 size");
    }
}
} // namespace BrnNetwork

#undef CGS_ARTIST_FILE_BRNNETWORKINEVENTTYPEDEFS_H
