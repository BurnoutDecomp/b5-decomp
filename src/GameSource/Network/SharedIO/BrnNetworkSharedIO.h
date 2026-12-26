#pragma once
#include "GameSource/Network/SharedIO/BrnBuddyInformation.h"

#include "BrnCommonTypes.h"
#include "GameSource/BurnoutConstants.h"   // ::EActiveRaceCarIndex (the one and only)
#include "GameShared/GameClasses/Core/CgsAssert.h"         // CGS_ASSERT_AT (EPaybackType's operator++)
#include "GameShared/GameClasses/Module/CgsEventQueue.h"   // CgsModule::EventQueue<T,N> (the road-rules queue typedefs)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"     // CgsCore::SPrintf / StrCat (TelemetryData::AddParameter)
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"   // CgsNetwork::KI_MAX_TELEMETRY_DATA_SIZE
#include "GameShared/GameClasses/System/Timer/CgsTime.h"   // CgsSystem::Time (TelemetryData::AddParameter)
#include "GameSource/GameState/BrnCgsPlayerName.h"          // CgsNetwork::PlayerName (the records' 16-byte name)
// CgsCore::MemSet (RoadRulesMessageData::Construct). The header pulls in <xtl.h>, whose windows.h min / max
// macros would break every includer that spells std::min / std::max (DECISIONS D11): keep their state.
#pragma push_macro("min")
#pragma push_macro("max")
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"
#pragma pop_macro("max")
#pragma pop_macro("min")


#define CGS_ARTIST_SHAREDIO_HEADER "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkSharedIO.h"

namespace BrnNetwork
{
    // The network event records' race-car slot indices are the ONE global enum
    // (BurnoutConstants.h); this alias only lets them be spelled BrnNetwork::EActiveRaceCarIndex.
    // Never make it an enum of its own -- that re-mangles every unqualified use in the headers
    // included after this one.
    typedef ::EActiveRaceCarIndex EActiveRaceCarIndex;
    // Per-car boost flavour (DWARF BrnNetworkSharedIO.h:14). StartNetworkGameEvent stores
    // this as a raw s32 field; the race-car output interfaces use the enum directly.
    enum EBoostType : s32
    {
        E_BOOST_TYPE_NORMAL     = 0,
        E_BOOST_TYPE_DANGER     = 1,
        E_BOOST_TYPE_AGGRESSION = 2,
        E_BOOST_TYPE_STUNT      = 3,
        E_BOOST_TYPE_INFINITE   = 4,
        E_BOOST_TYPE_COUNT      = 5,
    };
    // DWARF (BrnNetworkSharedIO.h:162) is the PS3 build and lists a fourth member,
    // E_PAYBACK_TYPE_SIX_AXIS_STEERING = 3, with COUNT = 4. ARTIST has no such member: its name
    // table has three entries (0x82001AC0..0x82001ACC, BrnArbStateRoaming), the inlined bound
    // assert leEnumIndex <= E_PAYBACK_TYPE_COUNT compares with 3 (BrnArbStateRoaming.cpp:626),
    // the dirty-trick asserts != E_PAYBACK_TYPE_COUNT test the stored 'none' value 3
    // (BrnPaybackManager.cpp:409 / :705), and the GUI's 'None' option is the pair {3, 0x8200169C}.
    // So on X360 COUNT == 3 and the 'none' word is COUNT itself.
    enum EPaybackType : s32
    {
        E_PAYBACK_TYPE_START                          = 0,
        E_PAYBACK_TYPE_REVERSE_STEERING               = 0,
        E_PAYBACK_TYPE_BOOST_LOCK                      = 1,
        E_PAYBACK_TYPE_AGGRESSORS_CONTROLS_AFFECTS_VICTIM = 2,
        E_PAYBACK_TYPE_COUNT                          = 3,
    };

    // DWARF BrnNetworkSharedIO.h:176, header-inline (ARTIST 0x82208D2C..0x82208D50, its assert line 182).
    inline EPaybackType operator++(EPaybackType& leEnumIndex, int)
    {
        const EPaybackType leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<EPaybackType>(leEnumIndex + 1);
        CGS_ASSERT_AT(leEnumIndex <= E_PAYBACK_TYPE_COUNT, "leEnumIndex <= E_PAYBACK_TYPE_COUNT",
                      "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkSharedIO.h", 182);
        return leOldEnumIndex;
    }
    enum EDirtyTrickStatus   : s32 { E_DIRTY_TRICK_NONE = 0 };

    // The game-mode filter of an online game search. The custom-match screen's producers
    // store 0 (any), 1 (race) and 4 (freeburn lobby).
    enum ESearchGameModes
    {
        E_SEARCH_GAME_MODES_ANY              = 0,
        E_SEARCH_GAME_MODES_RACE             = 1,
        E_SEARCH_GAME_MODES_ROAD_RAGE        = 2,
        E_SEARCH_GAME_MODES_BURNING_HOME_RUN = 3,
        E_SEARCH_GAME_MODES_FREE_BURN_LOBBY  = 4,
        E_SEARCH_GAME_MODES_COUNT            = 5,
    };

    // The opponent filter of an online game search (GameSearchParams +0x28C).
    enum ESearchOpponentTypes
    {
        E_SEARCH_OPPONENT_TYPES_ANY                = 0,
        E_SEARCH_OPPONENT_TYPES_FRIENDS_AND_RIVALS = 1,
        E_SEARCH_OPPONENT_TYPES_FRIENDS            = 2,
        E_SEARCH_OPPONENT_TYPES_RIVALS             = 3,
        E_SEARCH_OPPONENT_TYPES_COUNT              = 4,
    };

    // Why the local player left an online game (StateManager +0xDC meLeftReason).
    enum ELeftGameReason
    {
        E_LEFT_GAME_REASON_LEFT         = 0,
        E_LEFT_GAME_REASON_COMMS_FAILED = 1,
        E_LEFT_GAME_REASON_KICKED       = 2,
        E_LEFT_GAME_REASON_GAME_DELETED = 3,
        E_LEFT_GAME_REASON_COUNT        = 4,
    };

    namespace Road { typedef s32 ChallengeIndex; }

    typedef s32 NetworkPlayerID;

    // The player name these records carry is CgsNetwork's 16-byte name, not a type of its own:
    // there is one PlayerName in the program, and the in-game status writer runs
    // CgsNetwork::PlayerName::Construct on the name inside these records. 16 bytes is
    // load-bearing for the RoadRules* event strides (RoadRulesDownloadEvent == 56,
    // RoadRulesRecvData == 264).
    using CgsNetwork::PlayerName;

    class RoadRulesMessageData
    {
    public:
        // DWARF :327. Header-inline: neither ARTIST nor the PS3 build holds an out-of-line copy, and the XDK
        // inlines it into every caller (ARTIST 0x8254E6DC: mChallengeIndex = 0, then XMemSet(maScores, 0, 8);
        // mu64RoadRulesID is left alone).
        void Construct()
        {
            mChallengeIndex = 0;
            CgsCore::MemSet(maScores, 0, sizeof(maScores));
        }
        s32 maScores[2];
        u64 mu64RoadRulesID;
        Road::ChallengeIndex mChallengeIndex;
    };

    class RoadRulesRecvData : public CgsModule::Event
    {
    public:
        RoadRulesMessageData maRoadRulesData[10];
        PlayerName           mPlayerName;
        NetworkPlayerID      mPlayerID;
        s32                  miNumRoadRulesScoresRecv;
    };

    // DWARF BrnNetworkSharedIO.h:376 -- RoadRulesDownloadEvent : Event. Two player names
    // (the winner + the previous holder being notified) followed by the road-rules score
    // payload. sizeof == 2*16 + 24 == 56, matching the X360 56-byte queue element stride.
    class RoadRulesDownloadEvent : public CgsModule::Event
    {
    public:
        PlayerName           maPlayerNames[2];   // :378
        RoadRulesMessageData mRoadRulesData;     // :379
        void Construct();                        // :376 (declared-only; body is its own TU)
    };

    // ------------------------------------------------------------------------------------
    // ETelemetryHook -- DWARF BrnNetworkSharedIO.h:207, values verbatim (0..50). The hook id a
    // TelemetryData record carries (meHook). Producer-pinned immediates: GameStateModule::
    // ProcessTakedownEvents @0x8238FC50 selects 13 / 11 / 10 / 14 (`li r11, 0xD` @0x8238FF58,
    // `0xB` @0x8238FF14, `0xA` @0x8238FF0C, `0xE` @0x8238FF9C) == TAKEDOWN_TBONE / TAKEDOWN_VERTICAL
    // / TAKEDOWN / TAKEDOWN_MARKED_MAN below. [takedown P1 wave 2026-09-03, additive.]
    // ------------------------------------------------------------------------------------
    enum ETelemetryHook : s32
    {
        E_TELEMETRY_UNKNOWN                        = 0,
        E_TELEMETRY_EVENT_STARTED                  = 1,
        E_TELEMETRY_EVENT_STARTED_ONLINE           = 2,
        E_TELEMETRY_EVENT_FINISHED                 = 3,
        E_TELEMETRY_EVENT_QUIT                     = 4,
        E_TELEMETRY_EVENT_DISCONNECT               = 5,
        E_TELEMETRY_CRASHED_INTO_WORLD             = 6,
        E_TELEMETRY_CRASHED_INTO_TRAFFIC           = 7,
        E_TELEMETRY_CRASHED_INTO_RACE_CAR          = 8,
        E_TELEMETRY_CRASHED_STARTED_SHOWTIME       = 9,
        E_TELEMETRY_TAKEDOWN                       = 10,
        E_TELEMETRY_TAKEDOWN_VERTICAL              = 11,
        E_TELEMETRY_TAKEDOWN_AFTERTOUCH            = 12,
        E_TELEMETRY_TAKEDOWN_TBONE                 = 13,
        E_TELEMETRY_TAKEDOWN_MARKED_MAN            = 14,
        E_TELEMETRY_RIVAL_ADDED                    = 15,
        E_TELEMETRY_RIVAL_REMOVED                  = 16,
        E_TELEMETRY_MUGSHOT_GAMERPIC               = 17,
        E_TELEMETRY_MUGSHOT_PHOTO                  = 18,
        E_TELEMETRY_ROAD_RULES_NEW_PB_TIME         = 19,
        E_TELEMETRY_ROAD_RULES_NEW_PB_CRASH        = 20,
        E_TELEMETRY_EVENT_CAR_MODEL                = 21,
        E_TELEMETRY_EVENT_EARNED_LICENCE           = 22,
        E_TELEMETRY_NETWORK_CONNECT                = 23,
        E_TELEMETRY_NETWORK_GAME_CREATED           = 24,
        E_TELEMETRY_NETWORK_GAME_JOINED            = 25,
        E_TELEMETRY_NETWORK_GAME_STARTED           = 26,
        E_TELEMETRY_NETWORK_CHALLENGE_STARTED      = 27,
        E_TELEMETRY_NETWORK_CHALLENGE_FINISHED     = 28,
        E_TELEMETRY_NETWORK_CHALLENGE_CANCELLED    = 29,
        E_TELEMETRY_NETWORK_HOST_PLAYERS_IN_GAME   = 30,
        E_TELEMETRY_NETWORK_HOST_TRACKID           = 31,
        E_TELEMETRY_NETWORK_HOST_NUMBER_OF_ROUNDS  = 32,
        E_TELEMETRY_NETWORK_HOST_IS_RANKED         = 33,
        E_TELEMETRY_GAME_FINISH_TIME               = 34,
        E_TELEMETRY_GAME_FINISH_TIMEOUT            = 35,
        E_TELEMETRY_DRIVE_THRU_PAINT_SHOP          = 36,
        E_TELEMETRY_DRIVE_THRU_BODY_SHOP           = 37,
        E_TELEMETRY_DRIVE_THRU_JUNK_YARD           = 38,
        E_TELEMETRY_DRIVE_THRU_CAR_WASH            = 39,
        E_TELEMETRY_DRIVE_THRU_AUTO_PARTS          = 40,
        E_TELEMETRY_DRIVE_THRU_GAS_STATION         = 41,
        E_TELEMETRY_NEWS_READ                      = 42,
        E_TELEMETRY_LEADERBOARD_VIEWED             = 43,
        E_TELEMETRY_CUSTOM_ROUTE_CREATED           = 44,
        E_TELEMETRY_EASY_DRIVE_OPENED              = 45,
        E_TELEMETRY_NETWORK_GAME_LEFT              = 46,
        E_TELEMETRY_ACHIEVEMENT_EARNT              = 47,
        E_TELEMETRY_DIRTYSOCK_UPNP                 = 48,
        E_TELEMETRY_DIRTYSOCK_CONNECTION           = 49,
        E_TELEMETRY_HOOKS_COUNT                    = 50,
    };

    namespace BrnNetworkModuleIO
    {
        // The lifecycle event a freeburn challenge broadcasts over the network (DWARF
        // BrnNetworkSharedIO.h:458). COUNT is the count, not a valid event. Used by
        // BrnNetwork::FreeburnChallengeMessage and the ChallengeManager.
        //
        // The console carries one enumerator more than the reference list, ahead of ENDED, so ENDED
        // is 5, RESULTS_FINISHED 6 and COUNT 7. Attested by the producers and consumers:
        // ChallengeManager::EndChallenge stores 5, UpdateResults stores 6, the arbitration reset
        // of every action slot stores 4; BridgeGameStateToNetwork tests 5 for the "challenge
        // finished" telemetry and filters 6 out of the network event; FreeburnChallengeMessage's
        // constructor seeds its "no event" value as 7.
        // FLAG: the name of value 4 is unrecovered; it is named after its one producer.
        enum EChallengeEventType
        {
            E_CHALLENGE_EVENT_SELECTED         = 0,
            E_CHALLENGE_EVENT_TRIGGERED        = 1,
            E_CHALLENGE_EVENT_ACTION_SUCCESS   = 2,
            E_CHALLENGE_EVENT_RESET            = 3,
            E_CHALLENGE_EVENT_RESET_ACTIONS    = 4,   // FLAG name
            E_CHALLENGE_EVENT_ENDED            = 5,
            E_CHALLENGE_EVENT_RESULTS_FINISHED = 6,
            E_CHALLENGE_EVENT_COUNT            = 7,
        };

        // ------------------------------------------------------------------------
        // NetworkEvent<N> -- the BrnNetwork module-IO event spine.
        //   DWARF: struct NetworkEvent<N> : public Event { int32_t GetEventType() const; }, the Event being
        //   CgsModule::Event (CgsBaseEventQueue.h:46: the DWARF has no BrnNetwork::Event)
        //   (references/DecFIGS/dwarfdump/.../BrnNetworkEvent.h:43). It carries NO data
        //   members -- the empty Event base + a single GetEventType() that returns the
        //   compile-time event-type tag N -- so every leaf event's first member lands at
        //   offset 0 (confirmed by NetworkPlayerDisconnectedEvent::Construct @0x82581088,
        //   whose first store is mNetworkPlayerID at +0x00). Modelled generic-first so any
        //   NetworkEvent<N> leaf can reuse the base by name.
        template <s32 N>
        struct NetworkEvent : public CgsModule::Event
        {
            static const s32 KI_EVENT_TYPE = N;
            s32 GetEventType() const { return N; }
        };

        // FLAG (additive header grow): the Xbox-Live invite/join parameters block, homed here
        // because BrnGameStateInviteManager.cpp embeds one by value (mInviteOrJoinParams) and
        // needs its exact layout. Members + order are DWARF-authoritative
        // (BrnNetworkSharedIO.h:523-527, struct BrnNetwork::BrnNetworkModuleIO::InviteOrJoinParams).
        // Offsets are X360-pinned by the InviteManager bodies: miUserControllerPort lands at +0x14
        // (read in UpdatePrepareForInvite case BIND) and mbIsLocalUserChangeNeeded at +0x98 (read
        // in CheckPreparedForInvite). PlayerName is the committed 16-byte X360 width, so the block
        // is 0x9C bytes (padded to s32). This is layout-only (no methods); the BrnNetwork invite
        // TUs that construct/consume it own its behaviour.
        struct InviteOrJoinParams
        {
            PlayerName mPlayerName;               // +0x00 (16B)
            s32        miGameID;                  // +0x10
            s32        miUserControllerPort;      // +0x14
            char       macSessionID[128];         // +0x18 .. +0x98
            bool       mbIsLocalUserChangeNeeded; // +0x98
        };

        // The two road-rules download queues the network hands the game state inside
        // NetworkToGameStateInterface (+0xE80 and +0x1750 on the console). Element strides are
        // 56 and 24 bytes; both queue spans (2256 and 976 bytes) are the 16-byte header plus
        // 40 elements.
        typedef CgsModule::EventQueue<RoadRulesDownloadEvent, 40> RoadRulesDownloadedQueue;
        typedef CgsModule::EventQueue<RoadRulesMessageData, 40>   LocalRoadRulesDownloadedQueue;

        class DirtyTrickEvent
        {
        public:
            EActiveRaceCarIndex meAggressorActiveRaceCarIndex;
            EActiveRaceCarIndex meVictimActiveRaceCarIndex;
            EPaybackType        meDirtyTrickType;
            EDirtyTrickStatus   meDirtyTrickStatus;

            // DWARF BrnNetworkSharedIO.h:507, header-inline (PaybackManager::ResetState's DWARF call list names
            // it; ARTIST stores the four words inline at 0x8236D17C..0x8236D190): the "no event" sentinel
            // {-1, -1, 3, 5}. 3 is the X360's "no dirty trick" EPaybackType (PaybackManager::KE_NO_DIRTY_TRICK),
            // 5 one past the last EDirtyTrickStatus (DWARF E_DIRTY_TRICK_STATUS_COUNT).
            void Clear()
            {
                meAggressorActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                meVictimActiveRaceCarIndex    = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                meDirtyTrickType              = static_cast<EPaybackType>(3);
                meDirtyTrickStatus            = static_cast<EDirtyTrickStatus>(5);
            }
        };

        // ------------------------------------------------------------------------------------
        // TelemetryData -- DWARF BrnNetworkSharedIO.h:540. The 20-byte record every
        // E_ACTION_SEND_TELEMETRY (228) post carries: GameStateModule::ProcessTakedownEvents
        // @0x8238FF7C..0x8238FF8C posts it as `li r5, 0xE4 / li r6, 0x14` (20 bytes).
        //   +0x00  ETelemetryHook meHook       (DWARF :542)  `stw hook, var_D0`  @0x8238FF5C
        //   +0x04  char           macBuffer[16] (DWARF :543)  `stb 0, var_CC`     @0x8238FEF8
        // Parameters are dot-separated inside macBuffer (AddParameter(const char*) @0x82354010
        // StrCat's "." then the parameter; CgsNetwork::KI_MAX_TELEMETRY_DATA_SIZE == 16 is the
        // cap it asserts). Bodies: BrnNetworkSharedIO_Telemetry.cpp.
        // Only the members with a reconstructed body are declared: the DWARF's remaining
        // overload (:570 ClearParameter) has no body in the tree yet; add it with its body, not before.
        // [takedown P1 wave 2026-09-03, additive.]
        // ------------------------------------------------------------------------------------
        struct TelemetryData
        {
            // DWARF :548, header-inline (PS3 body h:633; no ARTIST copy): {hook, ""}.
            void Construct(ETelemetryHook leHook)
            {
                meHook       = leHook;
                macBuffer[0] = 0;
            }
            // The overloads are header inlines too (DWARF :553..): ARTIST emits a copy in each unit that calls one
            // (0x82354010, 0x82354200, 0x82354250, 0x823A6208, 0x823A6290). Parameters are dot-separated in the buffer.
            void AddParameter(const char* lpcParam)
            {
                CGS_ASSERT_AT(static_cast<s32>(strlen(lpcParam) + strlen(macBuffer)) <= CgsNetwork::KI_MAX_TELEMETRY_DATA_SIZE,
                              "static_cast< int32_t >( strlen( lpcParam ) + strlen( macBuffer ) ) <= CgsNetwork::KI_MAX_TELEMETRY_DATA_SIZE",
                              CGS_ARTIST_SHAREDIO_HEADER, 680);

                if (strlen(macBuffer) != 0)
                {
                    CgsCore::StrCat(macBuffer, sizeof(macBuffer), ".");
                }
                CgsCore::StrCat(macBuffer, sizeof(macBuffer), lpcParam);
            }
            void AddParameter(Vector3 lVector);          // DWARF :575 -- X360 sub_8236A8B8 ("%i.%i" of X and Z)
            void AddParameter(s32 liParam)
            {
                char lacParam[16];
                CgsCore::SPrintf(lacParam, sizeof(lacParam), "%i", liParam);
                AddParameter(lacParam);
            }
            void AddParameter(f32 lfParam)               // hundredths
            {
                char lacParam[16];
                CgsCore::SPrintf(lacParam, sizeof(lacParam), "%i", static_cast<s32>(lfParam * 100.0f));
                AddParameter(lacParam);
            }
            // DWARF :562 (PS3 body h:664..666). ARTIST 0x82354250.
            void AddParameter(u32 luParam)
            {
                char lacBuffer[16];
                CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%x", luParam);
                AddParameter(lacBuffer);
            }
            // DWARF :580 (PS3 body h:698..700); ARTIST expands its one call at 0x823E2CC4.
            void AddParameter(CgsID lCgsID)
            {
                char lacBuffer[16];
                CgsIDConvertToString(lCgsID, lacBuffer);
                AddParameter(lacBuffer);
            }
            void AddParameter(CgsSystem::Time lTime)     // hundredths of a second
            {
                char lacParam[16];
                CgsCore::SPrintf(lacParam, sizeof(lacParam), "%i", static_cast<s32>(lTime.GetFloatVal() * 100.0f));
                AddParameter(lacParam);
            }

            ETelemetryHook meHook;                       // +0x00
            char           macBuffer[16];                // +0x04
        };
        CGS_STATIC_ASSERT((sizeof(TelemetryData) == 20), "X360 posts TelemetryData as 20 bytes (li r6, 0x14 @0x8238FF7C)");
    }
}

#undef CGS_ARTIST_SHAREDIO_HEADER

#ifndef CGS_ARTIST_BRNNETWORKSHAREDIO_H_FILE
#define CGS_ARTIST_BRNNETWORKSHAREDIO_H_FILE "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkSharedIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnNetwork { namespace BrnNetworkModuleIO {
    inline void TelemetryData::AddParameter(Vector3 lVector)
    {
        char lacBuffer[16];   // DWARF BrnNetworkSharedIO.h:688

        // The four range checks compare the VMX lanes (vspltw / vcmpgtfp.): the asserts name the
        // header and its lines 721, 722, 724 and 725 (li r5, 0x2D1 .. 0x2D5).
        CGS_ASSERT_AT(lVector.GetX() < 10000.0f, "lVector.GetX() < 10000.0f",
                      CGS_ARTIST_BRNNETWORKSHAREDIO_H_FILE, 721);
        CGS_ASSERT_AT(lVector.GetZ() < 10000.0f, "lVector.GetZ() < 10000.0f",
                      CGS_ARTIST_BRNNETWORKSHAREDIO_H_FILE, 722);
        CGS_ASSERT_AT(lVector.GetX() > -10000.0f, "lVector.GetX() > -10000.0f",
                      CGS_ARTIST_BRNNETWORKSHAREDIO_H_FILE, 724);
        CGS_ASSERT_AT(lVector.GetZ() > -10000.0f, "lVector.GetZ() > -10000.0f",
                      CGS_ARTIST_BRNNETWORKSHAREDIO_H_FILE, 725);

        CgsCore::SPrintf(lacBuffer, static_cast<u32>(sizeof(lacBuffer)), "%i.%i",
                         static_cast<s32>(lVector.GetX()), static_cast<s32>(lVector.GetZ()));
        AddParameter(lacBuffer);
    }
}}
