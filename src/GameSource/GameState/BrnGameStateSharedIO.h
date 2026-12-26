#pragma once

// Order from ARTIST: BrnGameStateUnity and BrnSharedClassesUnity run these headers' constants first, in this sequence
// (0x82CD05AC..0x82CD0614 and 0x82CD1BE0..0x82CD1C48).
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameSource/World/BrnWorldSharedConstants.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SharedClasses/BrnSharedConstants.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include <cstddef>                                              // offsetof (CarScoreData / OnlineScoringOutputInterface layout asserts)
#include "BrnCommonTypes.h"
#include "GameSource/GameState/SharedIO/BrnChainableMultiplierInfo.h"
#include "GameSource/GameState/BrnGameStateTypes.h"             // BrnGameState::LandmarkIndex
#include "SharedClasses/World/BrnWorldRegion.h"                 // BrnWorld::ECounty (SetUpAllEventStartsInterface::EventStart::meCounty, DWARF h:830)
#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"       // BrnTraffic::LightTriggerId (event / event-start trigger handles)
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"     // BrnNetwork::NetworkPlayerID
#include "GameShared/GameClasses/Containers/CgsBitArray.h"      // CgsContainers::BitArray<N> (CarCheckpointData)
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"  // CgsContainers::FastBitArray<60> (LastSecondChallengeSuccess)
#include "GameSource/BurnoutConstants.h"                        // EActiveRaceCarIndex (FlybyRivalData)
#include "GameSource/GameState/BrnCgsPlayerName.h"              // CgsNetwork::PlayerName (shared 16-byte home)
#include "GameShared/GameClasses/System/Timer/CgsTime.h"        // CgsSystem::Time (CarScoreData)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // CgsModule::VariableEventQueue<13312,16> (GameActionQueue's base)
#include "GameSource/GameState/BrnBaseGameActionQueue.h"         // BaseGameActionQueue<N> (DWARF BrnGameActions.h:492)
#include "GameShared/GameClasses/Containers/CgsArray.h"         // Array<T,N> (CarScoreData::GetChainableStuntMultipliers)
#include "GameSource/GameState/Progression/BrnInterestManager.h"  // BrnProgression::InterestData (InterestInterface)
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h" // BrnGameState::StuntToDisplay (ScoringOutputInterface::maStunts[1] by value); clean header (types.hpp + BrnCommonTypes.h + BrnGameStateTypes.h only, no cycle back here)

namespace BrnGameState
{
    // Opaque-enum forward declaration with the committed underlying type
    // (BrnScoringSystem.h:132 `enum ECurrentMedalTargetTime : s32`). Cannot #include
    // BrnScoringSystem.h here -- it includes THIS header (cycle). A fixed-underlying-type
    // enum is complete for the by-value ScoringOutputInterface members below.
    enum ECurrentMedalTargetTime ;
}

namespace BrnGameState
{
    namespace GameStateModuleIO
    {
        // ====================================================================
        // GameActionQueue -- the ONE game-action queue type.
        //
        // DWARF (BrnGameActions.h:492):
        //     struct BrnGameState::GameStateModuleIO::BaseGameActionQueue<13312>
        //         : public VariableEventQueue<13312,16> {};
        // and BrnGameStateModuleIO.h spells the OutputBuffer member / accessors as
        // `InputBuffer::GameActionQueue` (the typedef lives on GameStateModuleIO::
        // InputBuffer and OutputBuffer re-uses it);
        // `typedef BaseGameActionQueue<KI_EVENT_MANAGER_DEFAULT_ACTION_QUEUE_LENGTH> GameActionQueue`.
        //
        // BaseGameActionQueue<13312> adds no data to its base, only the AddGameAction<T>
        // member template (h:501; BrnBaseGameActionQueue.h). The bridges still see one
        // queue image: BrnGameModule::BridgeGameStateToDirector @0x823CD170 calls the
        // base's CgsModule::VariableEventQueue<13312,16>::Append<13312,16> with the
        // director input buffer's queue and the game-state output buffer's queue.
        //
        // REPLACES a global-scope `namespace InputBuffer { class GameActionQueue; }`
        // forward declaration that used to sit in BrnCarSelectManager.h /
        // BrnGameStateModule.h / BrnDriveThruManager.h. That class could never be
        // defined by any TU, so every signature mangled with it was permanently
        // unsatisfiable -- the same fork shape as the DebugPrinter::ActualPrint trap.
        // ====================================================================
        typedef BaseGameActionQueue<13312> GameActionQueue;

        // Identifies which game mode is active. Recovered verbatim from the DecFIGS DWARF
        // (BrnGameStateSharedIO.h:51); the X360 build attests these values via the mode
        // classes and the ModeManager's current-mode-type field. The duplicate values are
        // intentional (the online block re-uses the offline-count slot as its start, and
        // E_MODE_ONLINE_RACE aliases E_MODE_ONLINE_MODE_START == 10).
        enum EGameModeType
        {
            E_MODE_NONE                    = -1,
            E_MODE_OFFLINE_RACE            = 0,
            E_MODE_FACE_OFF                = 1,
            E_MODE_OFFLINE_SHOWTIME        = 2,
            E_MODE_ROAD_RAGE               = 3,
            E_MODE_PURSUIT                 = 4,
            E_MODE_BURNING_ROUTE           = 5,
            E_MODE_ELIMINATOR              = 6,
            E_MODE_STUNT_ATTACK            = 7,
            E_MODE_MARKED_MAN              = 8,
            E_MODE_TRAFFIC_ATTACK          = 9,
            E_MODE_OFFLINE_COUNT           = 10,
            E_MODE_ONLINE_MODE_START       = 10,
            E_MODE_ONLINE_RACE             = 10,
            E_MODE_ONLINE_ROAD_RAGE        = 11,
            E_MODE_ONLINE_FUGITIVE         = 12,
            E_MODE_ONLINE_BURNING_HOME_RUN = 13,
            E_MODE_ONLINE_FREE_BURN        = 14,
            E_MODE_ONLINE_FREE_BURN_LOBBY  = 15,
            E_MODE_ONLINE_SHOWTIME         = 16,
            E_MODE_ONLINE_MODE_END         = 17,
            E_MODE_COUNT                   = 17,
        };

        // DWARF BrnGameStateSharedIO.cpp:306.
        const char* GetModeDebugName(EGameModeType leGameModeType);

        // DWARF BrnGameStateSharedIO.h (defined in the .cpp at :62): challenge slot in the save game -> road.
        extern const ::CgsID KI_SAVE_GAME_CHALLENGE_INDEX_ROAD_ID_MAPPING[64];

        // ADDITIVE GROW (BrnCarSelectMain wave G): which flavour of car-select flow is
        // running. DWARF BrnGameStateSharedIO.h:177; X360-attested by the CarSelectMain
        // consumers -- the GuiCache::GetCurrentCarSelectType() assert string
        // "meCarSelectType > GsmIO::E_CAR_SELECT_TYPE_NONE" (BrnGuiCache.h:4378, inlined
        // @0x824C8B34 / @0x824C8CF4) and ExitCarSelection's `== 1` (JUNKYARD) branch
        // @0x824C8D30. (BrnGuiCache.h keeps its meCarSelectType/GetCurrentCarSelectType
        // surface as raw s32 per its boundary-header convention -- see
        // GetCurrentGameModeType there; consumers include this header for the values.)
        enum ECarSelectType
        {
            E_CAR_SELECT_TYPE_NONE               = 0,
            E_CAR_SELECT_TYPE_JUNKYARD           = 1,
            E_CAR_SELECT_TYPE_ONLINE_EVENT_START = 2,
            E_CAR_SELECT_TYPE_COUNT              = 3,
        };

        // The car-select step the GUI asks for (CarSelectStateChangedEvent::meState). Values are
        // the ones ProcessGameEvents' car-select-state arm switches on: MODEL starts the model
        // carousel, LIVERY enters modification, WAIT_FOR_HOST and ACCEPT_CAR are online only, EXIT
        // leaves.
        enum ECarSelectState
        {
            E_CAR_SELECT_STATE_MODEL         = 0,
            E_CAR_SELECT_STATE_LIVERY        = 1,
            E_CAR_SELECT_STATE_WAIT_FOR_HOST = 2,
            E_CAR_SELECT_STATE_ACCEPT_CAR    = 3,
            E_CAR_SELECT_STATE_EXIT          = 4,
            E_CAR_SELECT_STATE_COUNT         = 5,
        };

        // ADDITIVE GROW (BrnMugshotManager TU): the photo/"mugshot" image-type enum. DWARF
        // BrnGameStateSharedIO.h:529 (== BrnGameStateImageManagerBase.h:1153). The MugshotManager
        // stores E_IMAGE_TYPE_COUNT (6) as the cleared meCaptureMugshotType / meShowMugshotType and
        // uses the lower values to tag each kind of capture it requests. FLAG: declared here (the
        // SharedIO enum home) for the MugshotManager TU; the ImageManager TU shares the same values.
        enum EImageType
        {
            E_IMAGE_TYPE_START                  = 0,
            E_IMAGE_TYPE_FREEBURN_MUGSHOT       = 0,
            E_IMAGE_TYPE_MUGSHOT                = 1,
            E_IMAGE_TYPE_PAYBACK_MUGSHOT        = 2,
            E_IMAGE_TYPE_ROAD_RULE_TIME_MUGSHOT = 3,
            E_IMAGE_TYPE_ROAD_RULE_CRASH_MUGSHOT = 4,
            E_IMAGE_TYPE_VICTORY_MUGSHOT        = 5,
            E_IMAGE_TYPE_COUNT                  = 6,
        };

        // The step a payback-mugshot action (E_ACTION_PAYBACK_MUGSHOT, record +0x10) asks the
        // network side to perform. The MugshotManager's producers store 0 when a capture is
        // requested and 1 / 3 / 5 from its capture and show steps.
        enum EMugshotResponse
        {
            E_MUGSHOT_RESPONSE_PREPARE_CAPTURE    = 0,
            E_MUGSHOT_RESPONSE_CAPTURE            = 1,
            E_MUGSHOT_RESPONSE_TAKE               = 2,
            E_MUGSHOT_RESPONSE_SHOW               = 3,
            E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT    = 4,
            E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT = 5,
            E_MUGSHOT_RESPONSE_COUNT              = 6,
        };

        // ADDITIVE GROW (BrnGameStateImageManagerBase TU): the gallery-image-type enum the in-game
        // photo gallery is keyed on. DWARF BrnGameStateSharedIO.h:518-525 (X360-gated). The two
        // road-rule EImageType variants both fold to the single ROAD_RULE gallery; COUNT == 5.
        enum EImageGalleryType
        {
            E_IMAGE_GALLERY_TYPE_START            = 0,
            E_IMAGE_GALLERY_TYPE_FREEBURN_MUGSHOT = 0,
            E_IMAGE_GALLERY_TYPE_PAYBACK_MUGSHOT  = 1,
            E_IMAGE_GALLERY_TYPE_ROAD_RULE_MUGSHOT = 2,
            E_IMAGE_GALLERY_TYPE_VICTORY_MUGSHOT  = 3,
            E_IMAGE_GALLERY_TYPE_MUGSHOT          = 4,
            E_IMAGE_GALLERY_TYPE_COUNT            = 5,
        };

        // PS3 line table BrnGameStateSharedIO.h:240, expanded in Profile::Construct (ARTIST 0x82370BC4..0x82370BF4).
        inline EImageGalleryType operator++(EImageGalleryType& leEnumIndex, int)
        {
            const EImageGalleryType leOldIndex = leEnumIndex;
            leEnumIndex = static_cast<EImageGalleryType>(static_cast<s32>(leEnumIndex) + 1);
            CGS_ASSERT_AT(leEnumIndex <= E_IMAGE_GALLERY_TYPE_COUNT,
                          "leEnumIndex <= E_IMAGE_GALLERY_TYPE_COUNT",
                          "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedEnums.h", 237);
            return leOldIndex;
        }

        // ADDITIVE GROW (BrnGameStateImageManagerBase TU): the gallery UI request kind, switched on
        // by GameStateImageManagerBase::HandleImageGalleryRequest. DWARF BrnGameStateSharedIO.h:1450
        // (X360-gated); the switch immediates in the X360 asm match these values.
        enum EImageGalleryRequest
        {
            E_IMAGE_GALLERY_REQUEST_NEW_IMAGE_TYPE  = 0,
            E_IMAGE_GALLERY_REQUEST_NEW_IMAGES      = 1,
            E_IMAGE_GALLERY_REQUEST_SCROLL_RIGHT    = 2,
            E_IMAGE_GALLERY_REQUEST_SCROLL_LEFT     = 3,
            E_IMAGE_GALLERY_REQUEST_ASK_DELETE      = 4,
            E_IMAGE_GALLERY_REQUEST_DELETE          = 5,
            E_IMAGE_GALLERY_REQUEST_LOCK            = 6,
            E_IMAGE_GALLERY_REQUEST_EXPORT          = 7,
            E_IMAGE_GALLERY_REQUEST_SHOW_GAMERCARD  = 8,
            E_IMAGE_GALLERY_REQUEST_COUNT           = 9,
        };

        // Drives the per-mode state machine (GameMode's nested GameModeState set).
        // DWARF: BrnGameStateSharedIO.h:93. Slot 1 (E_GMS_INTRO) is IntroState's state.
        enum EGameModeState
        {
            E_GMS_INVALID        = -1,
            E_GMS_COUNTDOWN      = 0,
            E_GMS_INTRO          = 1,
            E_GMS_IN_PROGRESS    = 2,
            E_GMS_OUTRO          = 3,
            E_GMS_RESULTS        = 4,
            E_GMS_QUIT           = 5,
            E_GMS_ONLINE_LOADING = 6,
            E_GMS_ONLINE_SPLASH  = 7,
            E_GMS_COUNT          = 8,
        };

        // EventQueue element type. DWARF BrnGameStateSharedIO.h:288-291: an s32 network player id
        // followed by a FastBitArray<2000> bit store. The X360 build bakes a 264-byte element stride
        // into BaseEventQueue<...>::AddEvent (0x8258C160) and ::Append (0x823C46A8): s32@0x00 (4B) +
        // 4B implicit pad (u64 alignment) + 256B bit array == 264B, align 8. alignas(16) is DROPPED:
        // with it sizeof would round up to 272 != 264.
        class CompletedFburnChallengesData
        {
        public:
            // DWARF BrnGameStateSharedIO.h:277: the per-player completion bit store is this nested
            // typedef (every user spells CompletedFburnChallengesData::CompletedFburnChallenges);
            // ARTIST clears it through FastBitArray::UnSetAll's u64 loop (cmpldi 0x20,
            // FburnChallengeEveryPlayerStatusData::Construct 0x82326380) and tests it through the
            // inlined IsBitSet (CgsFastBitArray.h:396 assert, ChallengeListComponent::Update 0x82434EA8).
            typedef CgsContainers::FastBitArray<2000> CompletedFburnChallenges;

            s32                      mNetworkPlayerID;             // 0x00 (BrnNetwork::NetworkPlayerID == s32)
            CompletedFburnChallenges mCompletedFreeburnChallenges; // 0x08 (FastBitArray<2000>, 256B)
        };

        // Per-player-per-action freeburn-challenge success state (DWARF home
        // BrnGameStateSharedIO.h:541; previously mirrored by value in the committed
        // BrnGuiFreeburnChallengeManager.h -- THIS is the owning definition). Stored in
        // ChallengeManager::maaePlayersSuccessStatus[8][2] and FreeburnChallengeUpdateAction::
        // maaeCompleted; the ChallengeManager per-action player counters test CONTRIBUTING(2)
        // and DONE(3) (X360 GetNumPlayersContributing/GetNumPlayerSucceeding).
        enum EFreeburnChallengeSuccess
        {
            E_FREEBURN_CHALLENGE_SUCCESS_NONE             = 0,
            E_FREEBURN_CHALLENGE_SUCCESS_NOT_IN_CHALLENGE = 1,
            E_FREEBURN_CHALLENGE_SUCCESS_CONTRIBUTING     = 2,
            E_FREEBURN_CHALLENGE_SUCCESS_DONE             = 3,
            E_FREEBURN_CHALLENGE_SUCCESS_COUNT            = 4,
        };

        // Per-player last-second success bit set carried by the freeburn success-update
        // action/event and cached in ChallengeManager::mLastSecondSuccessStatus (DWARF home
        // BrnGameStateSharedIO.h:313: typedef FastBitArray<60> LastSecondChallengeSuccess --
        // one u64 field; the X360 zero/latch stores are single `std`s).
        typedef CgsContainers::FastBitArray<60> LastSecondChallengeSuccess;

        // ===== Added by the GameMode/ModeManager leaf batch (Group B IO family) =====

        // Per-player scoring slot (online). Minimal home; enumerators mirror the
        // EActiveRaceCarIndex pattern (8 players + invalid). DWARF: BrnGameStateSharedIO.h.
        enum EPlayerScoringIndex : s32
        {
            E_PLAYER_SCORING_INDEX_INVALID = -1,
            E_PLAYER_SCORING_INDEX_0       = 0,
            E_PLAYER_SCORING_INDEX_1       = 1,
            E_PLAYER_SCORING_INDEX_2       = 2,
            E_PLAYER_SCORING_INDEX_3       = 3,
            E_PLAYER_SCORING_INDEX_4       = 4,
            E_PLAYER_SCORING_INDEX_5       = 5,
            E_PLAYER_SCORING_INDEX_6       = 6,
            E_PLAYER_SCORING_INDEX_7       = 7,
            E_PLAYER_SCORING_INDEX_COUNT   = 8
        };

        // The scoring-slot postfix iterator carries the original inclusive end check.
        inline EPlayerScoringIndex operator++(EPlayerScoringIndex& leEnumIndex, int)
        {
            const EPlayerScoringIndex leOldIndex = leEnumIndex;
            leEnumIndex = static_cast<EPlayerScoringIndex>(static_cast<s32>(leEnumIndex) + 1);
            CGS_ASSERT_AT(leEnumIndex <= E_PLAYER_SCORING_INDEX_COUNT,
                          "leEnumIndex <= E_PLAYER_SCORING_INDEX_COUNT",
                          "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedEnums.h", 155);
            return leOldIndex;
        }

        // Online team selector. DWARF: BrnGameStateSharedIO.h:32.
        enum EPlayerTeam : s32
        {
            E_PLAYER_TEAM_NONE      = 0,
            E_PLAYER_TEAM_RED_TEAM  = 1,
            E_PLAYER_TEAM_BLUE_TEAM = 2,
            // The console bound is 9, not 3: every team range assert and team loop compares against
            // 9 (ScoringSystem::GetNextTeamMember, PlayerParamsBase:: GetPlayerTeam,
            // ModeManager::PrepareForMode, StateManager::StartGameMode and
            // StartFreeBurnLobbyGameMode, the sat-nav icon team getter, OnlineStuntRunMode::
            // ShouldFinish), and the scoring output keeps 9 per-team stunt scores.
            E_PLAYER_TEAM_COUNT     = 9
        };

        // The team postfix iterator carries the original inclusive end check (ARTIST asserts
        // "leEnumIndex <= E_PLAYER_TEAM_COUNT" at BrnGameStateSharedEnums.h line 112, `li r5,0x70`, in
        // every team loop it is inlined into: GetWinnerTeam 0x8232F950, GetLeadingStuntTeam 0x823206E0,
        // UpdatePlayerPoints 0x82338B90, OnlineStuntRunMode::ShouldFinish).
        inline EPlayerTeam operator++(EPlayerTeam& leEnumIndex, int)
        {
            const EPlayerTeam leOldIndex = leEnumIndex;
            leEnumIndex = static_cast<EPlayerTeam>(static_cast<s32>(leEnumIndex) + 1);
            CGS_ASSERT_AT(leEnumIndex <= E_PLAYER_TEAM_COUNT,
                          "leEnumIndex <= E_PLAYER_TEAM_COUNT",
                          "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedEnums.h", 112);
            return leOldIndex;
        }

        // How the blue team finished an online team round. DWARF: BrnGameStateSharedIO.h:478.
        // Stored per-slot in OnlineScoringOutputInterface::maeBlueTeamFinishTypes[].
        enum EBlueTeamFinishType : s32
        {
            E_BLUE_TEAM_FINISH_TYPE_ELIMINATED = 0,
            E_BLUE_TEAM_FINISH_TYPE_SURVIVED   = 1,
            E_BLUE_TEAM_FINISH_TYPE_ESCAPED    = 2,
            E_BLUE_TEAM_FINISH_TYPE_COUNT      = 3,
        };

        // How the player crashed during an online Road-Rage round (DWARF home
        // BrnGameStateSharedIO.h:447). Passed by value to ScoringSystem::OnRoadRagePlayerCrashed;
        // grown here in its committed home so the keystone (BrnScoringSystem.h) can name it.
        enum ERoadRageCrashType : s32
        {
            E_ROADRAGE_CRASHTYPE_NONE      = -1,
            E_ROADRAGE_CRASHTYPE_TAKENDOWN = 0,
            E_ROADRAGE_CRASHTYPE_WRECKED   = 1,
            E_ROADRAGE_CRASHTYPE_COUNT     = 2,
        };

        // Per-event assert ceiling on landmarks (DWARF BrnGameStateSharedIO.h:1850).
        const s32 KI_MAX_LANDMARKS_IN_MODE = 16;

        // [stuntrace waveB fix round, 2026-08-26] Per-event assert ceiling on ONLINE ROUNDS. The
        // console assert string names this constant verbatim; ModeManager::SetupGameMode @0x8234B158
        // fires it off `cmplwi r26, 0xA` @0x8234B254, i.e. the bound is 10. It had no home in this
        // tree (BrnGuiCache.h:1428 mentions it only in a comment), so the ModeManager setup partfile
        // carried a TU-local copy; that copy's own banner says to delete it the moment this lands.
        // [!] Deleting it is the setup partfile's edit, not this header's -- the two do NOT collide
        // meanwhile (the local is at BrnGameState scope, this one is inside GameStateModuleIO).
        const u32 KU_MAX_ONLINE_ROUNDS_IN_MODE = 10;

        // X360-only stunt-score output record (no DWARF/PS3/SDK shape: the FIGS build predates the online
        // stunts). The layout is read from ARTIST's stores: StuntScoreInfo::Clear (0x82356EA0) writes seven
        // bytes at +0..+6, the 12-byte MultiplierOutInfo at +8 (halfwords +8/+0xA/+0xC, bytes +0xE..+0x12),
        // a word at +0x14 and a byte at +0x18; StuntModeScoringOnline::CalculateChainedMultipliers
        // (0x8232D494..0x8232D4CC) fills the seven bytes and Update (0x82340D1C, 0x82340D88, 0x82340E90)
        // passes `info + 8` to CalculateMultiplier and stores the multiplier byte and the score word.
        // PROVISIONAL NAMES (nothing names them): the seven bytes count, per stunt category, how many chained
        // multipliers carried it (the categories are the bit indices CalculateChainedMultipliers sums:
        // AIR 2, SPIN 0, BARREL_ROLL 1, SUPER_JUMP 4, BILLBOARD 6, 16 the online car leap), the last one being
        // their total. Single owner: grow in place, do not fork.
        struct StuntScoreInfo
        {
            // The seven bytes are one record: ChallengeManager::UpdateStuntScores copies them as a unit (0x82334784..0x823347A4)
            // before the 12-byte one behind them (0x823347A8..0x823347C8).
            struct ChainedMultiplierInfo
            {
                u8  mu8ChainedAirCount;          // +0x00 (category 2)
                u8  mu8ChainedSpinCount;         // +0x01 (category 0)
                u8  mu8ChainedBarrelRollCount;   // +0x02 (category 1)
                u8  mu8ChainedSuperJumpCount;    // +0x03 (category 4)
                u8  mu8ChainedBillboardCount;    // +0x04 (category 6)
                u8  mu8ChainedCarLeapCount;      // +0x05 (category 16)
                u8  mu8ChainedTotal;             // +0x06 (the u16 total, truncated)
            };

            ChainedMultiplierInfo               mChainedInfo;      // +0x00 (7 bytes)
            StuntModeScoring::MultiplierOutInfo mMultiplierInfo;   // +0x08 (12 bytes)
            s32 miScore;                     // +0x14 (the banked stunt's score this frame, never below zero)
            bool mbFlag18;                   // +0x18 (a stunt was performed recently; the "scored" flag of skill 36)

            void Clear();   // X360 0x82356EA0
        };

        // DWARF BrnGameStateSharedIO.h:872. The per-mode "specific game-mode event" interface: a
        // fixed Array<Event,175> of per-event records keyed by event id. The nested Event record
        // holds the event's landmark set + traffic-light trigger id + the event id. Grown by the
        // SpecificGameModeEventInterface TU (AddEvent @ 0x82361500, Event::GetLandmark @ 0x8240E7E0;
        // the X360 emits the per-element push as the generic Array<Event,175>::Append @ 0x8235BA28).
        class SpecificGameModeEventInterface
        {
        public:
            // maEvents capacity. The X360 over-capacity asserts compare the live length against
            // 0xAF == 175 (BrnGameStateSharedIO.h:1976 + the inlined CgsArray.h:226 capacity).
            static const u32 KU_MAX_EVENTS = 175;

            class Event
            {
            public:
                // X360 0x82354340 (the out-of-line COMDAT copy). Header-inline: DWARF places it in
                // BrnGameStateSharedIO.h (local liIndex), ARTIST's assert names the header at :1850 and
                // GuiEventNetworkGameParams::Construct / GuiEventNetworkCreateGame::Construct (0x824820C8 /
                // 0x82481F50) carry its three stores inline for each of their ten events, while
                // SetFromGameParams (0x82481FC8) calls the copy.
                void Construct(s32 liEventID, BrnTraffic::LightTriggerId lTrafficLightTriggerId,
                               LandmarkIndex* lpaLandmarkIndices, s32 liNumLandmarks)
                {
                    CGS_ASSERT_AT(liNumLandmarks <= KI_MAX_LANDMARKS_IN_MODE,
                                  "liNumLandmarks <= KI_MAX_LANDMARKS_IN_MODE",
                                  "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateSharedIO.h", 1850);

                    miEventID              = liEventID;
                    mTrafficLightTriggerId = lTrafficLightTriggerId;
                    miNumLandmarks         = liNumLandmarks;

                    for (s32 liIndex = 0; liIndex < miNumLandmarks; ++liIndex)
                    {
                        maLandmarkIndices[liIndex] = lpaLandmarkIndices[liIndex];
                    }
                }

                // X360 0x8240E7E0. Indexed accessor for one of this event's landmark indices:
                // returns maLandmarkIndices[liIndex] by value (sizeof(LandmarkIndex)==2). Bounds-
                // asserts liIndex in [0, miNumLandmarks) (BrnGameStateSharedIO.h:1929/1930); the
                // X360 assert text streams the count as "GetNumLandmarks()" (== miNumLandmarks).
                LandmarkIndex GetLandmark(s32 liIndex) const; // X360 0x8240E7E0

                // Inline read of the event id (matched by AddEvent's linear scan) and the landmark
                // count (no standalone X360 symbol; inlined at the call/assert sites).
                s32 GetEventID() const      { return miEventID; }
                s32 GetNumLandmarks() const { return miNumLandmarks; }

                // Inline read of this event's traffic-light trigger id (the X360 reads the
                // +0x20 field directly; e.g. GuiEventNetworkCreateGame::SetFromGameParams
                // @0x82481FC8 forwards it into a destination Event::Construct).
                BrnTraffic::LightTriggerId GetTrafficLightTriggerId() const { return mTrafficLightTriggerId; }

            private:
                LandmarkIndex maLandmarkIndices[KI_MAX_LANDMARKS_IN_MODE]; // 0x00
                BrnTraffic::LightTriggerId mTrafficLightTriggerId;         // 0x20 (DWARF h:1907 LightTriggerId)
                s32           miNumLandmarks;                              // 0x24
                s32           miEventID;                                   // 0x28
            };

            // X360 0x82361500. Find the event whose id == liEventID (linear scan of maEvents by
            // Event::GetEventID); if found, do nothing. Otherwise Construct a fresh Event
            // (from the supplied trigger id + landmark array) and Append it. DWARF declares it void
            // (BrnGameStateSharedIO.h:1014) and ARTIST ends on the Append call with no result. The X360
            // asserts the over-capacity guard
            // (maEvents.GetLength() < maEvents.GetCapacity(), BrnGameStateSharedIO.h:1976) before
            // the Append; the push itself is the generic Array<Event,175>::Append (0x8235BA28).
            void AddEvent(s32 liEventID, BrnTraffic::LightTriggerId lTrafficLightTriggerId,
                          LandmarkIndex* lpaLandmarkIndices, s32 liNumLandmarks);

            // The live count of registered per-mode event records (maEvents.GetLength()). The
            // The shipped build emits no standalone symbol: the producer never reads it back
            // and the GUI
            // side reads the same count word off its own copy of the record.
            u32 GetNumEvents() const { return maEvents.GetLength(); }

            // DWARF h:919, header-inline: ARTIST's COMDAT 0x8241E430 asserts the index against the
            // live length (BrnGameStateSharedIO.h:2014) and calls Array<Event,175>::operator[]
            // const 0x8241D4F8 (GuiCache::GetPresetEvent 0x8241E5C4 calls it).
            const Event* GetEvent(u32 luEventIndex) const
            {
                CGS_ASSERT_AT(luEventIndex < maEvents.GetLength(), "luEventIndex < maEvents.GetLength()",
                              "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h", 2014);
                return &maEvents[luEventIndex];
            }

            // The producer's local interface is Construct'd (count -1 -> 0) before its first
            // AddEvent, which is what keeps the CgsArray "Array used before Construct/Clear was
            // called" guard silent. Same shape as SetUpAllEventStartsInterface::Construct below.
            void Construct() { maEvents.Construct(); }

            // Layout pin. NEVER CALLED; in-class because the member it measures is private.
            static void _AssertLayout()
            {
                CGS_STATIC_ASSERT((sizeof(Event) == 44), "Event stride -- 16 LandmarkIndex + 3 words");
                CGS_STATIC_ASSERT((sizeof(SpecificGameModeEventInterface) == 0x1E18),
                              "SpecificGameModeEventInterface -- the 0x1E18 the producer memcpys "
                              "and AddGuiEvent<GuiEventSpecificPresetRaces> sizes");
            }

        private:
            CgsContainers::Array<Event, KU_MAX_EVENTS> maEvents; // +0x00 (Event stride 44; miCount @ +0x1E14 == 175*44)
        };

        // DWARF BrnGameStateSharedIO.h:790 (X360 asserts :1723/:1728/:1766). The per-mode "set up
        // all event starts" interface: a fixed Array<EventStart,175> of per-event start records
        // keyed by the junction id. Twin of SpecificGameModeEventInterface above (same 175
        // capacity, same linear-scan-then-Append AddXxx shape) but the EventStart element is 48
        // bytes wide.
        //   AddEventStart        X360 0x82361398 (BrnGameStateSharedIO.h:1700)
        //   the per-element push X360 0x8235B7D8 (the inlined generic Array<EventStart,175>::Append;
        //                        Hex-Rays truncated the symbol to "...::EventSta")
        //   GetEventStart        X360 0x824F7688 (COMDAT: asserts :1766 then Array::operator[] const
        //                        0x824F65E0; GuiCache's four lookups call it)
        // The X360 over-capacity guard compares the live length against 0xAF == 175
        // (BrnGameStateSharedIO.h:1728, inlined CgsArray.h:226).
        class SetUpAllEventStartsInterface
        {
        public:
            // maEventStarts capacity. The X360 over-capacity asserts compare the live length
            // against 0xAF == 175 (BrnGameStateSharedIO.h:1728 + the inlined CgsArray.h:226).
            static const u32 KU_MAX_EVENT_STARTS = 175;

            // One per-event start record, DWARF BrnGameStateSharedIO.h:794. 48-byte stride
            // (X360-authoritative: AddEventStart builds the record then the append copies 6 QWORDs ==
            // 48 bytes into &maElements[miCount], and 175 * 48 == 0x20D0 == the miCount offset).
            //
            // Member names and getters are DWARF's (mPosition :826 .. mu16SectionIndex :831). The
            // roles come from the ONE producer, GameStateModule::SendSetUpAllEventStartsMessage
            // @0x823759D0, whose AddEventStart call setup (0x82375C7C..0x82375CAC) names all six
            // arguments:
            //     v1 = lvx128 v127, r30, 0x110   -> JunctionLogicBox::mPosition   -> +0x00
            //     r6 = r29                        -> the packed LightTriggerId     -> +0x10
            //     r4 = lwz r27, 0(r30)            -> JunctionLogicBox::muID        -> +0x14
            //     r5 = lwz r28, 0x38(r30)         -> JunctionLogicBox::muEventJunctionID -> +0x18
            //     r7 = WorldRegion::DistrictToCounty(WorldMap2D::GetValue(pos))    -> +0x1C
            //     r8 = AISectionsData::FindNearestAISection(pos, pointMap)         -> +0x20
            // and the console's own WARNING print in the miss arm labels r27 "junction id" and r28
            // "event junction id". GuiCache::RecEvent's case 203 copies the whole interface into
            // its mCachedEventStarts.
            //
            // ⚠️ mPosition IS 16-BYTE ALIGNED AND THAT IS LOAD-BEARING: it is what makes
            // sizeof(EventStart) == 0x30 and sizeof(SetUpAllEventStartsInterface) == 0x20E0 (8416),
            // the two literals the console bakes into the bridge memcpy and AddEvent size. The
            // static_asserts at the bottom of this class pin both.
            class EventStart
            {
            public:
                // DWARF :804. AddEventStart builds the record field-by-field from its arguments.
                void Construct(u32 luJunctionID, s32 liEventID, BrnTraffic::LightTriggerId lLightTriggerID,
                               Vector3 lPosition, BrnWorld::ECounty leCounty, u16 lu16SectionIndex)
                {
                    mPosition = lPosition;
                    mTrafficLightTriggerId = lLightTriggerID;
                    muJunctionID = luJunctionID;
                    miEventID = liEventID;
                    meCounty = leCounty;
                    mu16SectionIndex = lu16SectionIndex;
                }

                // DWARF :807..:822, header-inline: no standalone X360 symbol, every one renders as
                // a bare load at its consumer.
                u32               GetJunctionID() const     { return muJunctionID; }
                s32               GetEventID() const        { return miEventID; }
                BrnTraffic::LightTriggerId GetLightTriggerID() const { return mTrafficLightTriggerId; }
                Vector3           GetPosition() const       { return mPosition; }
                BrnWorld::ECounty GetCounty() const         { return meCounty; }
                u16               GetSectionIndex() const   { return mu16SectionIndex; }

            private:
                Vector3           mPosition;               // +0x00  DWARF :826
                BrnTraffic::LightTriggerId mTrafficLightTriggerId;  // +0x10  DWARF :827
                u32               muJunctionID;            // +0x14  DWARF :828 JunctionLogicBox::GetID(); AddEventStart's scan key
                s32               miEventID;               // +0x18  DWARF :829 JunctionLogicBox::GetEventJunctionID()
                BrnWorld::ECounty meCounty;                // +0x1C  DWARF :830
                u16               mu16SectionIndex;        // +0x20  DWARF :831 nearest AI section
                u8                maPad0x22[0x30 - 0x22];  // pad the record to its 0x30 (48-byte) stride
            };

            // X360 0x82361398. Find the EventStart whose junction id == luJunctionID (linear scan of
            // maEventStarts by EventStart::GetJunctionID); if found, assert its event id matches
            // luEventID and return. Otherwise assert the over-capacity guard
            // (maEventStarts.GetLength() < maEventStarts.GetCapacity(), :1728), build a fresh
            // EventStart from the supplied fields and Append it (Array<EventStart,175>::Append, X360 0x8235B7D8).
            void AddEventStart(u32 luJunctionID, s32 luEventID, BrnTraffic::LightTriggerId lTrafficLightTriggerId,
                               Vector3 lPosition, BrnWorld::ECounty leCounty, u16 lu16SectionIndex);

            // DWARF :847, header-inline: GuiCache::GetNumEventStarts 0x8241E4C8 and the four lookups
            // inline it (the CgsArray.h:336 guard inside GetLength) and ARTIST holds no copy.
            u32 GetNumEventStarts() const { return maEventStarts.GetLength(); }

            // DWARF :851, X360 0x824F7688 (an out-of-line COMDAT where the GuiCache lookups call
            // it): the index assert BrnGameStateSharedIO.h:1766, then Array<EventStart,175>::
            // operator[] const 0x824F65E0.
            const EventStart* GetEventStart(u32 luEventStartIndex) const
            {
                CGS_ASSERT_AT(luEventStartIndex < maEventStarts.GetLength(), "luEventStartIndex < maEventStarts.GetLength()",
                              "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h", 1766);
                return &maEventStarts[luEventStartIndex];
            }

            // The console's own `stw r11, var_C0(r1)` with r11 == 0 @0x82375A94 -- the local
            // interface SendSetUpAllEventStartsMessage builds is Construct'd (count -1 -> 0)
            // before the first AddEventStart, which is what keeps the CgsArray.h:336
            // "Array used before Construct/Clear was called" guard silent.
            void Construct() { maEventStarts.Construct(); }

            // Layout pin. NEVER CALLED; in-class because the member it measures is private.
            static void _AssertLayout()
            {
                CGS_STATIC_ASSERT((sizeof(EventStart) == 0x30),
                              "EventStart stride -- the X360 append copies 6 QWORDs");
                CGS_STATIC_ASSERT((sizeof(SetUpAllEventStartsInterface) == 0x20E0),
                              "SetUpAllEventStartsInterface -- the 0x20E0 the console memcpys "
                              "(0x82375E44) and AddGuiEvent<GuiEventUpdateEventStarts> sizes (0x823D1394)");
            }

        private:
            CgsContainers::Array<EventStart, KU_MAX_EVENT_STARTS> maEventStarts; // +0x00 (EventStart stride 48; miCount @ +0x20D0 == 175*48)
        };

        // DWARF BrnGameStateSharedIO.h:936. The "every player" freeburn completion-status block:
        // 7 per-player slots {bit-array, player id} + the local player's bit array. Minimal slice:
        // only Construct (0x82326360) + AddCompletionStatus (0x823263C8) are owned here.
        class FburnChallengeEveryPlayerStatusData
        {
        public:
            void Construct();
            void AddCompletionStatus(const CompletedFburnChallengesData::CompletedFburnChallenges* lpCompletedChallenges,
                                     BrnNetwork::NetworkPlayerID lPlayerID);

            // ADDITIVE GROW (ChallengeManager keystone, wave C). DWARF BrnGameStateSharedIO.h:944:
            // stamp the LOCAL player's completion bit store into the trailing private member. The
            // X360 build inlines it at its sole reconstructed callsite
            // (ChallengeManager::OutputFreeburnChallengeEveryPlayerStatusEvent @ 0x823480A0:
            // memcpy(event+0x738, manager+0xD00, 0x100)) -- the member copy below emits exactly
            // that 256-byte copy. Defined inline so the inlining call sites stay store-for-store.
            // DWARF :947; ARTIST FriendsListComponent::UpdateAllChallengesEntryData
            // reads this tail at completedData+0x738 (manager+0x7F0).
            const CompletedFburnChallengesData::CompletedFburnChallenges* GetLocalPlayerCompletionStatus() const
            { return &mLocalChallengeCompletionData; }

            void AddLocalPlayerCompletionStatus(const CompletedFburnChallengesData::CompletedFburnChallenges* lpCompletedChallenges)
            {
                mLocalChallengeCompletionData = *lpCompletedChallenges;
            }

        private:
            static const s32 KI_NUM_PLAYER_SLOTS = 7;
            struct CompletedChallenges
            {
                CompletedFburnChallengesData::CompletedFburnChallenges mCompletedChallenges; // slot+0   (256 bytes)
                BrnNetwork::NetworkPlayerID                            mPlayerID;            // slot+256 (sentinel -1)
            };
            CompletedChallenges                                    maCompletedChallenges[KI_NUM_PLAYER_SLOTS];
            CompletedFburnChallengesData::CompletedFburnChallenges mLocalChallengeCompletionData;
        };

        // ===== Added by the CarCheckpointData TU (checkpoint bit-set IO) =====
        //
        // X360-only per-car checkpoint tracker. Absent from the PS3 DecFIGS DWARF; the layout
        // is recovered from the X360 Hex-Rays of its four methods (0x8231BDF8 / 0x8231BF90 /
        // 0x823261D0 / 0x823C4D50). Every method's inlined bit math is byte-for-byte the
        // CgsContainers::BitArray<16> template instantiation (one u64 field, 16 valid bits). So
        // the class is a thin semantic wrapper: a "checkpoints still remaining" bit set where a
        // set bit == checkpoint not yet reached. KI_MAX_LANDMARKS_IN_MODE (==16) is the committed
        // capacity and equals BitArray<16>::GetCapacity(), so it is the NUMBITS.
        //
        // MINIMAL SLICE: the only data member the four bodies touch is the embedded BitArray<16>
        // (its single u64 sits at offset 0).
        class CarCheckpointData
        {
        public:
            // X360 0x8231BDF8. Initialise the tracker for an event with liNumCheckpoints checkpoints:
            // clear all bits, then mark checkpoints [0, liNumCheckpoints) as remaining (bit set).
            void SetupCheckpoints(s32 liNumCheckpoints);

            // X360 0x8231BF90. Mark checkpoint liCheckpointIndex as reached by clearing its remaining
            // bit. Asserts the index is in range and the bit was still set (not already hit).
            void MarkCheckpointAsHit(s32 liCheckpointIndex);

            // X360 0x823261D0. Index of the next (lowest-indexed) checkpoint still to be reached,
            // or -1 if none. Asserts at least one checkpoint is set.
            s32 GetNextCheckpointIndex() const;

            // X360 0x823C4D50. Write the indices of every remaining checkpoint, in ascending order,
            // into lpaiCheckpointIndexes; returns how many were written.
            s32 GetAllRemainingCheckpointIndexes(s32* lpaiCheckpointIndexes) const;

            // The two inline operations ARTIST expands in ModeManager; no build names them (X360-only class), the
            // spellings here are ours: the set-bit count (0x8231E9E8..0x8231EA5C) and the empty set (0x82337BD0).
            s32  GetNumCheckpointsRemaining() const { return static_cast<s32>(mCheckpointsRemaining.CountSetBits()); }
            void Clear()                            { mCheckpointsRemaining.UnSetAll(); }

        private:
            // Sole data member (offset 0x00, 8 bytes). NUMBITS == KI_MAX_LANDMARKS_IN_MODE (16).
            CgsContainers::BitArray<KI_MAX_LANDMARKS_IN_MODE> mCheckpointsRemaining;
        };

        // Per-car race-distance interface (DWARF BrnGameStateSharedIO.h:706-708, 40 bytes): the
        // eight cars' distance-to-finish + total race distance + active-car count. RaceCarRaceDistanceInterface::Clear
        // (X360 0x82357470) zeroes them all.
        //
        // The inline get/set accessors: SetRaceCarDistToFinish / SetTotalRaceDistance /
        // SetNumActiveRaceCars and their getters. ModeManager::FillInRaceDistanceInterface (X360
        // 0x82327B98) is the producer (it writes miNumActiveRaceCars @+0x24, mfTotalRaceDistance @+0x20
        // and the 8 per-car floats @+0x00 directly; the X360 inlines these setters into it). The per-car
        // index assert ceiling is BrnWorld::KI_MAX_ACTIVE_RACE_CARS (== 8) -- the array width.
        class RaceCarRaceDistanceInterface
        {
        public:
            static const s32 KI_MAX_ACTIVE_RACE_CARS = 8;   // mafRaceCarDistanceToFinish width

            void Clear();

            // No ARTIST function calls or inlines this getter (DWARF h:684 declares it, no body), so no assert site of
            // its own can be read; the PC-era index asserts that stood here are gone (the two ARTIST sites with
            // that text, 0x82327C94 / 0x82327CB4, are SetRaceCarDistToFinish's, below).
            f32 GetRaceCarDistToFinish(s32 liRaceCarIndex) const
            {
                return mafRaceCarDistanceToFinish[liRaceCarIndex];
            }
            f32 GetTotalRaceDistance() const { return mfTotalRaceDistance; }
            s32 GetNumActiveRaceCars() const { return miNumActiveRaceCars; }

            // The assert lines are ARTIST's (BrnGameStateSharedIO.h:1404 / :1405 and :1421, ModeManager::
            // FillInRaceDistanceInterface 0x82327C94 / 0x82327CB4 / 0x82327BDC; the header path 0x82002774).
            void SetRaceCarDistToFinish(s32 liRaceCarIndex, f32 lfDistanceToFinish)
            {
                CGS_ASSERT_AT(liRaceCarIndex >= 0, "liRaceCarIndex >= 0",
                              "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h", 1404);
                CGS_ASSERT_AT(liRaceCarIndex < KI_MAX_ACTIVE_RACE_CARS, "liRaceCarIndex < BrnWorld::KI_MAX_ACTIVE_RACE_CARS",
                              "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h", 1405);
                mafRaceCarDistanceToFinish[liRaceCarIndex] = lfDistanceToFinish;
            }
            void SetTotalRaceDistance(f32 lfDistance)        { mfTotalRaceDistance = lfDistance; }
            void SetNumActiveRaceCars(s32 liNumActiveRaceCars)
            {
                CGS_ASSERT_AT(liNumActiveRaceCars <= KI_MAX_ACTIVE_RACE_CARS,
                              "liNumActiveRaceCars <= BrnWorld::KI_MAX_ACTIVE_RACE_CARS",
                              "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h", 1421);
                miNumActiveRaceCars = liNumActiveRaceCars;
            }

        private:
            f32 mafRaceCarDistanceToFinish[8]; // +0x00 (8 floats)
            f32 mfTotalRaceDistance;           // +0x20
            s32 miNumActiveRaceCars;           // +0x24
        }; // sizeof == 40

        // ===== FlybyData / FlybyRivalData (full reconstruction; OnlineGameResults still a slice) =====
        //
        // X360-authoritative layout (proven from AddCar/AddMessage/Prepare displacements + the
        // 196-byte per-rival stride 0xC4): the PS3 DecFIGS DWARF's KI_MAX_PARAMTER_LENGTH==20 /
        // maacMessageParameter[2][20] is drift -- the X360 strides/copies 16 (slwi r22,4; strncpy
        // count 0x10), which is the only width that closes the record at 196 bytes. So
        // KI_MAX_PARAMTER_LENGTH==16 and maacMessageParameter is char[2][16]. (CgsNetwork::PlayerName
        // is the shared 16-byte home; not the 20-byte BrnNetwork::PlayerName.)
        struct FlybyRivalData
        {
            static const s32 KI_MAX_CARS_IN_FLYBY     = 3;   // flyby capacity (lives on the rival type, X360 spelling)
            static const s32 KI_MAX_MESSAGES          = 2;   // per-rival message slots
            static const s32 KI_MAX_MESSAGE_ID_BUFFER = 64;  // string-id buffer width (no drift)
            static const s32 KI_MAX_PARAMTER_LENGTH   = 16;  // X360-authoritative (NOT the DWARF 20)
            static const s32 KI_MAX_PARAMETERS        = 1;   // per-message parameter ceiling

            // Style applied to the flyby message (X360 Prepare defaults to NEUTRAL == 1).
            enum EMessageStyle
            {
                E_MESSAGE_STYLE_GOOD    = 0,
                E_MESSAGE_STYLE_NEUTRAL = 1,
                E_MESSAGE_STYLE_BAD     = 2,
                E_MESSAGE_TYPE_COUNT    = 3,
            };

            void Prepare();   // X360 cpp:267 (inlined into FlybyData::Prepare): per-slot reset.

            EActiveRaceCarIndex    meRaceCarIndex;                                   // +0x00 (4)
            char                   maacMessageIDs[KI_MAX_MESSAGES][KI_MAX_MESSAGE_ID_BUFFER]; // +0x04 (128)
            char                   maacMessageParameter[KI_MAX_MESSAGES][KI_MAX_PARAMTER_LENGTH]; // +0x84 (132) (32)
            s32                    maiNumberOfParameters[KI_MAX_MESSAGES];           // +0xA4 (164) (8)
            EMessageStyle          meMessageStyle;                                   // +0xAC (172) (4)
            s32                    miNumberOfMessages;                               // +0xB0 (176) (4)
            CgsNetwork::PlayerName mPlayerName;                                      // +0xB4 (180) (16)
        }; // sizeof == 196

        // X360 GameStateModuleIO::FlybyData. miNumberOfCars header + KI_MAX_CARS_IN_FLYBY rival slots.
        // sizeof == 592 (4 + 3*196), matching FlybyManager+0x10..+0x260.
        struct FlybyData
        {
            bool Prepare();                                              // X360 0x82363A08
            void AddCar(EActiveRaceCarIndex leRaceCarIndex,
                        const CgsNetwork::PlayerName* lpPlayerName);     // X360 0x82356EF0
            void AddMessage(const char* lpcMessage, const char* lpcParameter); // X360 0x82357070

            void SetMessageStyle(FlybyRivalData::EMessageStyle leMessageStyle);   // DWARF :150; ARTIST expands it at 0x82386670..0x823866C8

            // X360 0x821F2A90. Indexed accessor for one of the rival records. Bounds asserts at
            // BrnGameStateSharedIO.h:1110/1111.
            s32 GetNumberOfCarsToShow() const { return miNumberOfCars; }     // DWARF h:990 (PS3), header-inline
            const FlybyRivalData* GetCarFlybyData(s32 liRivalIndex) const;   // DWARF BrnGameStateSharedIO.h

            s32            miNumberOfCars;                               // +0x00
            FlybyRivalData mRivalsToShow[FlybyRivalData::KI_MAX_CARS_IN_FLYBY]; // +0x04, 196-byte stride
        }; // sizeof == 592

        CGS_STATIC_ASSERT((sizeof(FlybyRivalData) == 196), "FlybyRivalData layout drift");
        CGS_STATIC_ASSERT((sizeof(FlybyData)      == 592), "FlybyData layout drift");

        // ===== CarScoreData (per-car scoring record) =====
        //
        // The ARTIST record occupies 296 bytes. Its constructor (0x822A45A8), reset
        // (0x821F2B28), and assignment (0x821F4740) establish the field boundaries.
        // The per-team timers span the nine EPlayerTeam entries at +0x74, and the
        // chainable stunt record at +0xC8 is the eight-byte multiplier-message payload.
        // GetChainableStuntMultipliers (0x8231C170) copies that record into the shared
        // scoring table with the race-car index and multiplier.
        //
        // DecFIGS corroborates the base times and the per-team timer array.
        class CarScoreData
        {
        public:
            // No user-declared constructor: DWARF (BrnGameStateSharedIO.h:464) lists none, so the original's
            // is the implicit one. ARTIST's out-of-line copy is 0x822A45A8 (flat, 160 B; seven callers), and
            // ScoringSystem::ScoringSystem 0x827E0998 inlines it into its per-car loop with the Time arrays
            // built by `vector constructor iterator`. An explicit out-of-line definition here kept the
            // XDK from inlining it there.
            void ClearData();                                     // 0x821F2B28
            // The assignment is implicit too (DWARF lists none): 0x821F4740 copies the members in order and skips the alignment gaps
            // +0x46, +0xBD and +0xDA; the Time copies are Time::operator=.

            void CopyFromNativeRecord(const u8* lpRecord);
            void GetChainableStuntMultipliers(s32 liMaxMultiplier, s32 liSuppliedValue,
                                              CgsContainers::Array<ChainableMultiplierInfo, 8>* lpaMultiplierInfo) const; // 0x8231C170, inline below the class

            // ===== Online-mode scoring accessors (grown for the online-mode scorers) =====
            //
            // The two online scorers (OnlineRaceModeScoring / OnlineBurningHomeRunModeScoring)
            // read these per-car fields when building their finishing-order sort rows, and write
            // back the awarded points + finishing rank. Every offset below is PROVEN from the X360
            // scorer pseudocode (UpdatePlayerPoints @ 0x8232EB70 / 0x8232F6C0, which read/write the
            // CarData record returned by ScoringSystem::GetCarData; CarData embeds CarScoreData at
            // offset 0, so these reads/writes land inside CarScoreData) cross-checked against this
            // record's ctor (0x822A45A8) and ClearData (0x821F2B28). Inline so the scorer TUs need
            // no out-of-line body. NOTE: GetRaceCarIndex / GetNetworkPlayerID are NOT here -- in the
            // X360 binary they read CarData fields at +0x144 / +0x148 (past sizeof(CarScoreData)),
            // so they live on CarData (see BrnScoringSystem.h), not on this record.
            const CgsSystem::Time& GetFinishTime() const  { return mTotalTime; }              // +0x00
            void            SetFinishTime(const CgsSystem::Time& lTime) { mTotalTime = lTime; }  // +0x00 (RegisterFinishForCar writes the accumulated total race time)
            f32             GetDistanceToFinish() const     { return mfDistanceToFinish; }      // +0x48
            s32             GetTakedowns() const            { return miTakedowns; }             // +0x4C
            void            SetTakedowns(s32 liTakedowns)   { miTakedowns = liTakedowns; }      // +0x4C (UpdateTakedowns/UpdatePaybackTakedowns @0x8232AC88/0x82338320 increment the aggressor's takedown count)
            bool            GetTimedOut() const             { return mbTimedOut; }              // +0x68
            void            SetTimedOut(bool lbTimedOut)    { mbTimedOut = lbTimedOut; }        // +0x68 (UpdateNetworkPlayerResults stb 0x68)
            bool            GetDisconnected() const         { return mbDisconnected; }          // +0x69
            void            SetDisconnected(bool lbDisconnected) { mbDisconnected = lbDisconnected; } // +0x69 (Set/Clear-PlayerDisconnected)
            const CgsSystem::Time& GetTimeAsRunner() const         { return maTimeInTeam[E_PLAYER_TEAM_BLUE_TEAM]; }           // +0x84
            bool            GetCompletedBurningHomeRun() const { return mbCompletedBurningHomeRun; } // +0xBC
            // [FX-GS 2026-09-23, crash-parity G11-D4] the flag's one writer:
            // ModeManager::HandleOnlineBurningHomeRunCheckForModeFinished `stb 1, 0xBC(r3)` @0x82328B3C.
            void            SetCompletedBurningHomeRun(bool lbCompleted) { mbCompletedBurningHomeRun = lbCompleted; } // +0xBC
            s32             GetCumulativeCheckpoints() const { return miCumulativeCheckpoints; } // +0xC4
            // The checkpoint tallies ModeManager::HasRaceCarHitValidCheckpoint bumps (ARTIST 0x82329B24 / 0x82329B3C).
            void            IncrementCumulativeCheckpoints() { ++miCumulativeCheckpoints; }     // +0xC4
            void            IncrementCheckpointValueC0()     { ++muOnlinePostEventValueC0; }    // +0xC0

            // Writeback. Both scorers write the same two physical slots in the same order: first the
            // descending points/finish-position countdown value at +0x58 (X360 stw ...,0x58), then
            // the sorted standings rank at +0x5C (X360 stw ...,0x5C). The Race scorer spells the
            // first call SetOnlineRacePoints, the Burning-Home-Run scorer spells it
            // SetOnlineFinishPosition; both target +0x58, so they are unified here. Likewise the
            // second slot (+0x5C, ClearData = -1) is the standings rank.
            void SetOnlineRacePoints(s32 liPoints)          { miOnlineFinishPositionScore = liPoints; } // +0x58
            void SetOnlineFinishPosition(s32 liPosition)    { miOnlineStandingsPosition = liPosition; } // +0x5C

            // ===== Race / team-stat scoring accessors (grown for ScoringSystem query/update) =====
            //
            // The ScoringSystem query/update methods read and write these named per-car fields.
            // Inline so the ScoringSystem TU needs no out-of-line body. Offsets are the X360-proven
            // field offsets documented on each member in the private section below.
            s32             GetRacePosition() const                { return muRacePosition; }            // +0x08
            void            SetRacePosition(s32 liPosition)        { muRacePosition = liPosition; }       // +0x08

            s32             GetHighestRacePosition() const         { return muHighestPosition; }      // +0x0C
            void            SetHighestRacePosition(s32 liPosition) { muHighestPosition = liPosition; } // +0x0C

            s32             GetCompletedLaps() const               { return muCompletedLaps; }            // +0x10
            void            SetCompletedLaps(s32 liLaps)           { muCompletedLaps = liLaps; }          // +0x10

            s32             GetFinishPosition() const              { return muFinishPosition; }           // +0x14
            void            SetFinishPosition(s32 liPosition)      { muFinishPosition = liPosition; }     // +0x14

            f32             GetDistanceToFinishLive() const        { return mfDistanceToFinishLive; }     // +0x18
            void            SetDistanceToFinishLive(f32 lfDistance) { mfDistanceToFinishLive = lfDistance; } // +0x18

            // Per-lap times, KU_MAX_LAPS == 4 (8-byte Time stride at +0x24).
            // ARTIST's callers (e.g. ScoringSystem::GetRaceCarFastestLapTime 0x8231F880) read and store the lap slot
            // with no range assert (no "luLap < 4" string exists anywhere in the image), so neither accessor asserts.
            const CgsSystem::Time& GetLapTime(u32 luLap) const
            {
                return maaLapTimes[luLap];
            }
            void SetLapTime(u32 luLap, const CgsSystem::Time& lTime)
            {
                maaLapTimes[luLap] = lTime;
            }

            bool            GetHasFinished() const                 { return mbHasFinished; }              // +0x45
            void            SetHasFinished(bool lbHasFinished)     { mbHasFinished = lbHasFinished; }     // +0x45

            // Getter for mfDistanceToFinish already exists above (GetDistanceToFinish, +0x48);
            // add the matching setter (SetPlayerEliminated captures the live distance into this slot).
            void            SetDistanceToFinish(f32 lfDistance)    { mfDistanceToFinish = lfDistance; }   // +0x48

            s32             GetTakedownsAgainst() const            { return miTakedownsAgainst; }         // +0x50
            void            SetTakedownsAgainst(s32 liTakedowns)   { miTakedownsAgainst = liTakedowns; }  // +0x50
            s32             GetMarkedManTakedownsFor() const       { return miMarkedManTakedownsFor; }       // +0x54
            void            SetMarkedManTakedownsFor(s32 li)       { miMarkedManTakedownsFor = li; }         // +0x54 (UpdateCrashes @0x8231F9B8 increments this per primary crash -- see crash-tally FLAG below)
            s32             GetTraitorousTakedownsFor() const      { return miTraitorousTakedownsFor; }      // +0x120
            void            SetTraitorousTakedownsFor(s32 li)      { miTraitorousTakedownsFor = li; }        // +0x120 (UpdateTakedowns @0x8232AC88 increments on a same-team "traitorous" takedown)
            s32             GetTraitorousTakedownsAgainst() const  { return miTraitorousTakedownsAgainst; }  // +0x124
            void            SetTraitorousTakedownsAgainst(s32 li)  { miTraitorousTakedownsAgainst = li; }    // +0x124 (UpdateTakedowns @0x8232AC88 increments on a same-team "traitorous" takedown)

            // Marked-man takedown-event tallies (UpdateTakedowns @0x8232AC88 increments the +0x108
            // aggressor / +0x10C victim slot when TakedownEvent::mbMarkedManTakeDown is set).
            s32             GetMarkedManTakedownEventsFor() const         { return miMarkedManTakedownEventsFor; }     // +0x108
            void            SetMarkedManTakedownEventsFor(s32 li)         { miMarkedManTakedownEventsFor = li; }       // +0x108
            s32             GetMarkedManTakedownEventsAgainst() const     { return miMarkedManTakedownEventsAgainst; } // +0x10C
            void            SetMarkedManTakedownEventsAgainst(s32 li)     { miMarkedManTakedownEventsAgainst = li; }   // +0x10C

            // Payback / dirty-trick takedown tallies (UpdatePaybackTakedowns @0x82338320 increments
            // the for/against pair selected by the DirtyTrickEvent status word: status 2 -> +0x110/+0x114,
            // status 4 -> +0x118/+0x11C).
            s32             GetPaybackTakedownsType2For() const           { return miPaybackTakedownsType2For; }       // +0x110
            void            SetPaybackTakedownsType2For(s32 li)           { miPaybackTakedownsType2For = li; }         // +0x110
            s32             GetPaybackTakedownsType2Against() const       { return miPaybackTakedownsType2Against; }   // +0x114
            void            SetPaybackTakedownsType2Against(s32 li)       { miPaybackTakedownsType2Against = li; }     // +0x114
            s32             GetPaybackTakedownsType4For() const           { return miPaybackTakedownsType4For; }       // +0x118
            void            SetPaybackTakedownsType4For(s32 li)           { miPaybackTakedownsType4For = li; }         // +0x118
            s32             GetPaybackTakedownsType4Against() const       { return miPaybackTakedownsType4Against; }   // +0x11C
            void            SetPaybackTakedownsType4Against(s32 li)       { miPaybackTakedownsType4Against = li; }     // +0x11C

            // Setter for +0x58 already exists above (SetOnlineRacePoints); add the matching getter
            // (UpdateCumulativeResults reads this slot).
            s32             GetOnlineFinishPositionScore() const   { return miOnlineFinishPositionScore; } // +0x58
            s32             GetOnlineStandingsPosition() const     { return miOnlineStandingsPosition; }  // +0x5C
            // ARTIST 823EF070 loads this original 32-bit slot into the online
            // results record. Its gameplay name is not attested by DecFIGS.
            u32             GetOnlinePostEventValueC0() const      { return muOnlinePostEventValueC0; }   // +0xC0
            // ModeManager::HandleBurningHomeRunRunnerSwitch zeroes it for both runners (`stw 0, 0xC0`).
            void            SetOnlinePostEventValueC0(u32 luValue) { muOnlinePostEventValueC0 = luValue; } // +0xC0

            EActiveRaceCarIndex GetEliminatorRaceCarIndex() const  { return meEliminatorRaceCarIndex; }   // +0x60
            void            SetEliminatorRaceCarIndex(EActiveRaceCarIndex leIndex) { meEliminatorRaceCarIndex = leIndex; } // +0x60

            s32             GetNumEliminations() const             { return miNumEliminations; }          // +0x64
            void            SetNumEliminations(s32 liEliminations) { miNumEliminations = liEliminations; } // +0x64

            CgsSystem::Time& GetTimeInCurrentTeam() { return mTimeInCurrentTeam; }
            void SetTimeInCurrentTeam(CgsSystem::Time lTime) { mTimeInCurrentTeam = lTime; }
            CgsSystem::Time& GetTimeInTeam(EPlayerTeam leTeam) { return maTimeInTeam[leTeam]; }

            bool            GetEliminated() const                  { return mbEliminated; }               // +0xD9
            void            SetEliminated(bool lbEliminated)       { mbEliminated = lbEliminated; }       // +0xD9

            // +0x6B flag. ClearData (0x821F2B28) zeroes it (stb 0,0x6B); UpdateNetworkPlayerResults
            // (0x8231FA90) sets it to 1 (stb 1,0x6B) for each car that received a valid per-player
            // network result this update. FLAG: identity inferred from those two writes only -- no
            // DWARF name -- so "HasNetworkResults" is a best-guess for the results-applied/valid
            // semantic; treat as provisional (the byte itself is the X360-proven +0x6B slot).
            bool            GetHasNetworkResults() const            { return mbHasNetworkResults; }        // +0x6B
            void            SetHasNetworkResults(bool lbHasResults) { mbHasNetworkResults = lbHasResults; } // +0x6B

            CgsSystem::Time GetTimeInFirstPlace() const            { return mTimeInFirstPlace; }          // +0xE0
            void            SetTimeInFirstPlace(CgsSystem::Time lTime) { mTimeInFirstPlace = lTime; }     // +0xE0

            CgsSystem::Time GetTimeInLastPlace() const             { return mTimeInLastPlace; }           // +0xE8
            void            SetTimeInLastPlace(CgsSystem::Time lTime) { mTimeInLastPlace = lTime; }       // +0xE8

            CgsSystem::Time GetTimeBoosting() const                { return mTimeBoosting; }              // +0xF0
            void            SetTimeBoosting(CgsSystem::Time lTime) { mTimeBoosting = lTime; }             // +0xF0

            // Distance-to-player (f32). UpdateDistanceToPlayer (X360 0x8232B408) computes
            // |GetPlayerPosition() - thisCar.mPosition| each frame and stores it here (X360
            // stfs 0x1C(GetCarData)). First of the two f32 words ClearData zeroes at +0x1C/+0x20.
            f32             GetDistanceToPlayer() const            { return mfDistanceToPlayer; }         // +0x1C
            void            SetDistanceToPlayer(f32 lfDistance)    { mfDistanceToPlayer = lfDistance; }   // +0x1C
            f32             GetDistanceToNextCheckpointLive() const { return mfDistanceToNextCheckpointLive; }  // +0x20
            void            SetDistanceToNextCheckpointLive(f32 lf) { mfDistanceToNextCheckpointLive = lf; }    // +0x20
            bool            GetRacePositionImproved() const         { return mbRacePositionImproved; }          // +0x44
            void            SetRacePositionImproved(bool lbImproved) { mbRacePositionImproved = lbImproved; }   // +0x44

            // Per-frame distance accumulator (f32). UpdateGeneralStats (X360 0x8232B8C0) reads it,
            // adds |currentSpeed| * deltaTime, and writes it back each frame
            // (X360 v27[55] == byte offset 0xDC on GetCarData == this record).
            f32             GetDistanceAccumulator() const         { return mfDistanceAccumulator; }      // +0xDC
            void            SetDistanceAccumulator(f32 lfDistance) { mfDistanceAccumulator = lfDistance; } // +0xDC

            // Longest-drift / longest-continuous-run max distance (f32). UpdateGeneralStats
            // (X360 0x8232B8C0) writes the recorded maximum here (stfs 0xF8(GetCarData)).
            f32             GetLongestDrift() const                { return mfLongestDrift; }             // +0xF8
            void            SetLongestDrift(f32 lfDistance)        { mfLongestDrift = lfDistance; }       // +0xF8

            // Per-car online stunt score (+0xD4). Summed per-team by ScoringSystem::GetTeamStuntScore
            // and read by the online stunt-run scorer's gather loop.
            s32             GetOnlineStuntScore() const            { return miOnlineStuntScore; }         // +0xD4
            void            SetOnlineStuntScore(s32 liScore)       { miOnlineStuntScore = liScore; }      // +0xD4

            const BrnNetwork::StuntMultiplierMessage::MultiplierInfo& GetStuntMultiplierInfo() const
            {
                return mStuntMultiplierInfo;
            }
            void SetStuntMultiplierInfo(BrnNetwork::StuntMultiplierMessage::MultiplierInfo lInfo)
            {
                mStuntMultiplierInfo = lInfo;
            }
            void ClearStuntMultiplierInfo()
            {
                mStuntMultiplierInfo.muMultiplierStuntTypes = 0;
                mStuntMultiplierInfo.mu16FlatSpins = 0;
                mStuntMultiplierInfo.mu16BarrelRolls = 0;
            }
            s32 GetCurrentChainableMultiplier() const { return miCurrentChainableMultiplier; }
            void SetCurrentChainableMultiplier(s32 liMultiplier) { miCurrentChainableMultiplier = liMultiplier; }
            bool GetChainActive() const { return mbChainActive != 0; }
            void SetChainActive(bool lbActive) { mbChainActive = lbActive ? 1 : 0; }

            // ===== Per-car barrel-roll tally (carved from old maStorageFC; +0xFC) =====
            //
            // PlayerPerformedBarrelRolls (X360 0x823634D0) adds the supplied count to this per-car slot
            // (asm 0x8236352C lwz 0xFC(r3) / add / 0x82363534 stw 0xFC(r3)). Carved as a named s32 out of
            // the old maStorageFC[12] pad PRESERVING the record's sizeof (an 8-byte pad now covers
            // +0x100..+0x108; ClearData zeroes +0xFC/+0x100/+0x104).
            s32             GetBarrelRollCount() const             { return miBarrelRollCount; }          // +0xFC
            void            SetBarrelRollCount(s32 liCount)        { miBarrelRollCount = liCount; }       // +0xFC
            void            AddBarrelRolls(s32 liCount)            { miBarrelRollCount += liCount; }      // +0xFC

            // The members are public: DWARF prints the struct (BrnGameStateSharedIO.h:464) with no access specifier ahead of
            // :467..:519, and ScoringSystem works on them in place (StopModeTimer passes &mfDistanceToFinish, 0x8231F81C).
            CgsSystem::Time mTotalTime;            // +0x00 (8)  Time(0) in ClearData; the finish time
            u32  muRacePosition;                   // +0x08      live race position (ClearData=8 == last-of-8). GetCarRacePosition return *(CarData+8); also read by RaceCarHasReachedCheckPointWithinEvent (lwz 8(r28) compared to total-1). The checkpoint COUNTER it increments lives on CarData @+0x154 (lbz/stb 0x154), not here -- so +0x08 is unambiguously the race position. (was miField08)
            u32  muHighestPosition;                // +0x0C      best (lowest) race position seen; ClearData=9. ClearHighestPositions copies +0x08 -> +0x0C (result[3]=result[2]). (was miField0C)
            u32  muCompletedLaps;                  // +0x10      completed-lap count; ClearData=0. GetRaceCarNumCompletedLaps return *(r3+0x10); RegisterFinishForCar increments it. (was miField10)
            u32  muFinishPosition;                 // +0x14      race finish position; ClearData=9. GetCarRaceFinishPosition return *(r3+0x14); RegisterFinishForCar writes it. (was miField14)
            f32  mfDistanceToFinishLive;           // +0x18      live distance-to-finish (f32). GetRaceCarDistanceToFinish: lfs f1,0x18(r3). DISTINCT from mfDistanceToFinish@+0x48 -- SetPlayerEliminated copies +0x18 -> +0x48 (lfs 0x18 / stfs 0x48), i.e. captures the live distance into the +0x48 slot at elimination, proving two separate fields. (carved from old maStorage18)
            f32  mfDistanceToPlayer;               // +0x1C      distance-to-player (f32). UpdateDistanceToPlayer (X360 0x8232B408) stfs 0x1C(GetCarData). First of the two f32 words ClearData zeroes at +0x1C/+0x20. (carved from old maStorage1C[8])
            f32  mfDistanceToNextCheckpointLive;   // +0x20      live distance-to-next-checkpoint (f32; name provisional, offset X360-proven from UpdateRacePositions 0x8232A668; ClearData stfs 0x20). (carved from old maStorage20)
            CgsSystem::Time maaLapTimes[4];        // +0x24..+0x44  per-lap times, KU_MAX_LAPS==4 (8-byte Time stride). RegisterFinishForCar: base addi r28,r31,0x24; stride +=8; element[laps] write stw 0x24(r11)/stfs 0x28(r11) with r11=laps<<3. GetRaceCarTotalTime sums [0..laps); GetRaceCarFastestLapTime mins [1..laps). ClearData inits 4 elements from +0x24 stride 8.
            bool mbRacePositionImproved;           // +0x44      race-position-improved flag (name provisional, offset X360-proven from UpdateRacePositions; ClearData stb 0x44). (carved from old maStorage44)
            bool mbHasFinished;                    // +0x45       has-crossed-the-line flag; RegisterFinishForCar stb 1,0x45(r31) at finish; ClearData stb 0,0x45. (carved from old maStorage18)
            f32  mfDistanceToFinish;               // +0x48      captured/finish distance-to-finish (Race gather lfs 0x48; written from +0x18 by SetPlayerEliminated)
            s32  miTakedowns;                      // +0x4C      takedown count (BHR gather lwz 0x4C)
            s32  miTakedownsAgainst;               // +0x50      takedowns-against count; ClearData=0. GetNumberOfTakedownsAgainst: lwz r3,0x50(r3). (carved from old maStorage50)
            s32  miMarkedManTakedownsFor;          // +0x54      marked-man takedowns-for; ClearData=0. SaveNetworkRoundData reads lwz 0x54. (carved from old maStorage54)
            s32  miOnlineFinishPositionScore;      // +0x58      ClearData = 0; online points/finish-position countdown writeback. UpdateCumulativeResults reads it (lwz 0x58) and adds into CarData cumulative @+0x130.
            s32  miOnlineStandingsPosition;        // +0x5C      ClearData = -1; online standings rank writeback (was miInvalidIndex5C)
            EActiveRaceCarIndex meEliminatorRaceCarIndex; // +0x60  race-car index that eliminated this car; ClearData = -1 == E_ACTIVE_RACE_CAR_INDEX_INVALID. GetRaceCarEliminatorIndex return *(r3+0x60); SetPlayerEliminated stw a3,0x60(r31). (was miInvalidIndex60)
            s32  miNumEliminations;                // +0x64      number of cars this car eliminated; ClearData=0. GetNumberOfEliminations: lwz *(r3+0x64); SetPlayerEliminated increments the ELIMINATOR's +0x64. (carved from old maStorage64)
            bool mbTimedOut;                       // +0x68      timed-out flag (both gathers lbz 0x68)
            bool mbDisconnected;                   // +0x69      disconnected flag (both gathers lbz 0x69)
            u8   maStorage6A[1];                    // +0x6A       byte (carved from old maStorage6A[2])
            bool mbHasNetworkResults;              // +0x6B       per-car "valid network result applied" flag; ClearData stb 0,0x6B / UpdateNetworkPlayerResults stb 1,0x6B. PROVISIONAL name (no DWARF). (carved from old maStorage6A[2])
            CgsSystem::Time mTimeInCurrentTeam;    // +0x6C (8)  time spent in the current team; reset to 0 by SetPlayerTeam on a team change (addi r3,r11,0x6C; SetFloatVal), accumulated by UpdateTeamStats (addi r3,r31,0x6C; Time::operator+=). Ctor zeroes via stw 0x6C/stfs 0x70. (carved from old maStorage6A)
            // ARTIST UpdateTeamStats indexes all nine EPlayerTeam values at +0x74.
            // Burning Home Run reads the blue-team entry (team 2) at +0x84.
            CgsSystem::Time maTimeInTeam[E_PLAYER_TEAM_COUNT]; // +0x74..+0xBC
            bool mbCompletedBurningHomeRun;        // +0xBC      completed-burning-home-run flag (BHR gather lbz 0xBC)
            u32  muOnlinePostEventValueC0;         // +0xC0 (ARTIST 823EF070 -> GUI online record +0x28; uninterpreted word)
            s32  miCumulativeCheckpoints;          // +0xC4      cumulative checkpoints (BHR gather lwz 0xC4)
            BrnNetwork::StuntMultiplierMessage::MultiplierInfo mStuntMultiplierInfo; // +0xC8
            s32  miCurrentChainableMultiplier;     // +0xD0      guard (this[52] < liMaxMultiplier) + source
            s32  miOnlineStuntScore;               // +0xD4      per-car online stunt score. ScoringSystem::GetTeamStuntScore (0x82320650) sums this across cars whose team matches (lwz 0xD4(GetCarData)); also the gather source for OnlineStuntRunModeScoring::GetTeamScore/UpdatePlayerPoints (X360 *(CarData+212)). (carved from old maStorageD4[4])
            u8   mbChainActive;                    // +0xD8      guard flag (*(this+216))
            bool mbEliminated;                     // +0xD9      eliminated flag; ClearData stb 0,0xD9. SetPlayerEliminated/HasStuntAttackModeEnded stb 1,0xD9(r3); IsBlueTeamEliminated reads lbz 0xD9 (team==2 && !eliminated). (carved from old maStorageTail head)
            f32  mfDistanceAccumulator;            // +0xDC      per-frame distance accumulator (f32). UpdateGeneralStats (X360 0x8232B8C0) v27[55] (== byte 0xDC): reads, adds |speed|*dt, writes back. (carved from old maStorageDA[6])
            CgsSystem::Time mTimeInFirstPlace;     // +0xE0 (8)  time spent in 1st place. GetTimeSpentInFirstPlace: lwz 0xE0(r11)/lfs 0xE4(r11). Ctor/ClearData zero via +0xE0. (carved from old maStorageTail)
            CgsSystem::Time mTimeInLastPlace;      // +0xE8 (8)  time spent in last place. GetTimeSpentInLastPlace: *(CarData+232)/+236 == +0xE8/+0xEC. (carved from old maStorageTail)
            CgsSystem::Time mTimeBoosting;         // +0xF0 (8)  time spent boosting. GetTimeSpentBoosting: *(CarData+240)/+244 == +0xF0/+0xF4. (carved from old maStorageTail)
            f32  mfLongestDrift;                   // +0xF8      longest-drift / longest-continuous-run max distance (f32). UpdateGeneralStats (X360 0x8232B8C0) keeps a per-frame run accumulator on CarData @+0x138 (lfs/stfs 0x138(r30), fmadds |*(carIO+0x3CC)|*dt while *(carIO+0x400)!=0); when that condition lapses it compares the run length (+0x138) against this max (asm 0x8232BC44 lfs f13,0xF8(r30) / 0x8232BC48 fcmpu) and, if greater, stores it here (0x8232BC50 stfs f0,0xF8(r30)) then resets +0x138 to 0.0 (0x8232BC54 stfs f31,0x138). r30 is GetCarData(==CarData), CarScoreData embedded at 0, so +0xF8 lands inside this record. (carved from old maStorageF8; gameplay identity inferred from the max-of-a-conditional-accumulator pattern -- name is provisional, see FLAG)
            s32  miBarrelRollCount;                // +0xFC      per-car barrel-roll tally. PlayerPerformedBarrelRolls (X360 0x823634D0) adds the supplied count here (lwz/add/stw 0xFC). ClearData zeroes +0xFC. (carved from old maStorageFC[12] head)
            u32  mauScoreFields100[2];             // +0x100..+0x108. ARTIST clears and copies two words.
            // ===== Marked-man takedown-event tallies (carved from old maStorageFC) =====
            // UpdateTakedowns (X360 0x8232AC88) increments these ONLY when the current TakedownEvent's
            // mbMarkedManTakeDown flag is set (lbz 0x24 of the 40-byte event): the aggressor's +0x108
            // and the victim's +0x10C (asm 0x8232ADD8 lwz/stw 0x108(r31) aggressor; 0x8232ADE4 lwz/stw
            // 0x10C(r30) victim; r31/r30 == sub_8231DCD0 == CarScoreData*). These are DISTINCT from
            // miMarkedManTakedownsFor@+0x54 (written by UpdateCrashes, a separate path) -- see FLAG.
            s32  miMarkedManTakedownEventsFor;     // +0x108     marked-man takedown events made (aggressor)
            s32  miMarkedManTakedownEventsAgainst; // +0x10C     marked-man takedown events suffered (victim)
            // ===== Payback / dirty-trick takedown tallies (carved from old maStorageFC) =====
            // UpdatePaybackTakedowns (X360 0x82338320) switches on the DirtyTrickEvent status word
            // (meDirtyTrickStatus, the 4th event word). For status==2 it increments aggressor's +0x110
            // (asm 0x823384BC lwz/stw 0x110(r30)) and victim's +0x114 (0x823384C8 lwz/stw 0x114(r31));
            // for status==4 it increments aggressor's +0x118 (0x82338438 lwz/stw 0x118(r30)) and
            // victim's +0x11C (0x82338444 lwz/stw 0x11C(r31)). Names keep the X360-proven status value;
            // EDirtyTrickStatus only names E_DIRTY_TRICK_NONE==0 so the 2/4 semantics stay provisional.
            s32  miPaybackTakedownsType2For;       // +0x110     dirty-trick status-2 payback made (aggressor)
            s32  miPaybackTakedownsType2Against;   // +0x114     dirty-trick status-2 payback suffered (victim)
            s32  miPaybackTakedownsType4For;       // +0x118     dirty-trick status-4 payback made (aggressor)
            s32  miPaybackTakedownsType4Against;   // +0x11C     dirty-trick status-4 payback suffered (victim)
            s32  miTraitorousTakedownsFor;         // +0x120     traitorous takedowns-for; SaveNetworkRoundData reads lwz 0x120. (carved from old maStorageF8)
            s32  miTraitorousTakedownsAgainst;     // +0x124     traitorous takedowns-against; SaveNetworkRoundData reads lwz 0x124. (carved from old maStorageF8)
            // Byte accounting (each named field carved at its X360-proven offset, blobs padding the
            // gaps so total stays 0x128). Region carves (each sums to the old blob it replaced):
            //   old maStorage18[48]@0x18 -> mfDistanceToFinishLive(4)@0x18 + mfDistanceToPlayer(4)@0x1C +
            //       maStorage20[4]@0x20 + maaLapTimes[4](32)@0x24 + maStorage44[1]@0x44 + mbHasFinished(1)@0x45 +
            //       maStorage46[2]@0x46 = 48.
            //   old maStorage50[8]@0x50 -> miTakedownsAgainst(4)@0x50 + maStorage54[4]@0x54 = 8.
            //   old maStorage64[4]@0x64 -> miNumEliminations(4)@0x64 = 4.
            //   old maStorage6A[26]@0x6A -> maStorage6A[1]@0x6A + mbHasNetworkResults(1)@0x6B +
            //       mTimeInCurrentTeam(8)@0x6C + the first two entries of maTimeInTeam(16)@0x74 = 26.
            //   old maStorageTail[79]@0xD9 -> mbEliminated(1)@0xD9 + maStorageDA[2]@0xDA +
            //       mfDistanceAccumulator(4)@0xDC + mTimeInFirstPlace(8)@0xE0 + mTimeInLastPlace(8)@0xE8 +
            //       mTimeBoosting(8)@0xF0 + mfLongestDrift(4)@0xF8 + maStorageFC[36]@0xFC +
            //       miTraitorousTakedownsFor(4)@0x120 + miTraitorousTakedownsAgainst(4)@0x124 = 79.
            //   (the +0x120/+0x124 traitorous fields and +0xF8 longest-drift are carved from the same
            //    tail region; the old single maStorageF8[40]@0xF8 -> mfLongestDrift(4)@0xF8 + maStorageFC[36]@0xFC.)
            //   old maStorageFC[36]@0xFC -> miBarrelRollCount(4)@0xFC + mauScoreFields100[2]@0x100 +
            //       miMarkedManTakedownEventsFor(4)@0x108 +
            //       miMarkedManTakedownEventsAgainst(4)@0x10C + miPaybackTakedownsType2For(4)@0x110 +
            //       miPaybackTakedownsType2Against(4)@0x114 + miPaybackTakedownsType4For(4)@0x118 +
            //       miPaybackTakedownsType4Against(4)@0x11C = 36. (UpdateTakedowns 0x8232AC88 writes
            //       +0x108/+0x10C; UpdatePaybackTakedowns 0x82338320 writes +0x110/+0x114/+0x118/+0x11C.)
            //   FLAG: UpdateCrashes (0x8231F9B8) increments +0x54 per crash event (the field this header
            //   already names miMarkedManTakedownsFor). The "marked-man" label on +0x54 predates this work
            //   and may be a misnomer for a crash-aggressor tally; left UNCHANGED (committed field, grow-only).
            // Unchanged named anchors: mTotalTime@0x00, mfDistanceToFinish@0x48, miTakedowns@0x4C,
            // miOnlineFinishPositionScore@0x58, miOnlineStandingsPosition@0x5C, mbTimedOut@0x68,
            // mbDisconnected@0x69, maTimeInTeam@0x74, mbCompletedBurningHomeRun@0xBC,
            // maStorageBD@0xBD, miCumulativeCheckpoints@0xC4, miChainable*@0xC8, mbChainActive@0xD8.
            // Carved-from-blob: miOnlineStuntScore(4)@0xD4 replaces the old maStorageD4[4]@0xD4;
            // miBarrelRollCount(4)@0xFC carved from the old maStorageFC[12] head (8-byte mauScoreFields100 span).
            // Renamed placeholders: miField08/0C/10/14 -> muRacePosition/
            // muHighestPosition/muCompletedLaps/muFinishPosition; miInvalidIndex60 -> meEliminatorRaceCarIndex.

            // Compile-time offset guards on the X360-proven scoring-gather slots. offsetof needs CarScoreData as a
            // complete type, which it is inside a member-function body. Never called; the static_asserts
            // fire at compile time. Do NOT change the offsets -- they pin the on-disk record layout.
            static void _AssertLayout()
            {
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mfDistanceToPlayer)          == 0x1C), "CarScoreData::mfDistanceToPlayer offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mfDistanceToNextCheckpointLive) == 0x20), "CarScoreData::mfDistanceToNextCheckpointLive offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mbRacePositionImproved)      == 0x44), "CarScoreData::mbRacePositionImproved offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mfDistanceToFinish)          == 0x48), "CarScoreData::mfDistanceToFinish offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mfDistanceAccumulator)       == 0xDC), "CarScoreData::mfDistanceAccumulator offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mfLongestDrift)              == 0xF8), "CarScoreData::mfLongestDrift offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miTakedowns)                 == 0x4C), "CarScoreData::miTakedowns offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miOnlineFinishPositionScore) == 0x58), "CarScoreData::miOnlineFinishPositionScore offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miOnlineStandingsPosition)   == 0x5C), "CarScoreData::miOnlineStandingsPosition offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mbTimedOut)                  == 0x68), "CarScoreData::mbTimedOut offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mbDisconnected)              == 0x69), "CarScoreData::mbDisconnected offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, maTimeInTeam)                == 0x74), "CarScoreData::maTimeInTeam offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mbCompletedBurningHomeRun)   == 0xBC), "CarScoreData::mbCompletedBurningHomeRun offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, muOnlinePostEventValueC0)    == 0xC0), "CarScoreData::online result value offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miCumulativeCheckpoints)     == 0xC4), "CarScoreData::miCumulativeCheckpoints offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, mStuntMultiplierInfo)            == 0xC8), "CarScoreData::mStuntMultiplierInfo offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miOnlineStuntScore)          == 0xD4), "CarScoreData::miOnlineStuntScore offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miBarrelRollCount)           == 0xFC), "CarScoreData::miBarrelRollCount offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miMarkedManTakedownsFor)     == 0x54),  "CarScoreData::miMarkedManTakedownsFor offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miMarkedManTakedownEventsFor)     == 0x108), "CarScoreData::miMarkedManTakedownEventsFor offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miMarkedManTakedownEventsAgainst) == 0x10C), "CarScoreData::miMarkedManTakedownEventsAgainst offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miPaybackTakedownsType2For)       == 0x110), "CarScoreData::miPaybackTakedownsType2For offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miPaybackTakedownsType2Against)   == 0x114), "CarScoreData::miPaybackTakedownsType2Against offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miPaybackTakedownsType4For)       == 0x118), "CarScoreData::miPaybackTakedownsType4For offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miPaybackTakedownsType4Against)   == 0x11C), "CarScoreData::miPaybackTakedownsType4Against offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miTraitorousTakedownsFor)    == 0x120), "CarScoreData::miTraitorousTakedownsFor offset");
                CGS_STATIC_ASSERT((offsetof(CarScoreData, miTraitorousTakedownsAgainst)== 0x124), "CarScoreData::miTraitorousTakedownsAgainst offset");
            }
        };
        // Per-member offset guards live in CarScoreData::_AssertLayout above; this one pins the total record size.
        CGS_STATIC_ASSERT((sizeof(CarScoreData) == 296), "CarScoreData layout drift (0x128)");

        // Header-inline: the assert is this header's line 1547. ARTIST keeps a copy at 0x8231C170, among the scoring unit's
        // functions, and folds the body into ScoringSystem::UpdateOnlineStuntModeScorePreWorld (0x8234CED4..0x8234CF34).
        inline void CarScoreData::GetChainableStuntMultipliers(s32 liMaxMultiplier, s32 liSuppliedValue,
                                                               CgsContainers::Array<ChainableMultiplierInfo, 8>* lpaMultiplierInfo) const
        {
            if (mbChainActive && miCurrentChainableMultiplier < liMaxMultiplier)
            {
                ChainableMultiplierInfo* lpInfo = lpaMultiplierInfo->Grow();
                CGS_ASSERT_AT(lpInfo != 0, "lpChainableMultiplierInfo", "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h", 1547);
                lpInfo->mMultiplierInfo = mStuntMultiplierInfo;
                lpInfo->miRaceCarIndex  = liSuppliedValue;
                lpInfo->miMultiplier    = miCurrentChainableMultiplier;
            }
        }

        // True for exactly E_MODE_ONLINE_FREE_BURN_LOBBY (15) and E_MODE_ONLINE_SHOWTIME (16).
        // Header-inline: PS3 DecFIGS has no out-of-line copy, and ARTIST inlines it in
        // ModeManager::StopModeIntro 0x82343F80 / MarkedManLoaded (BrnGameStateScoringAndModesUnity)
        // although its .cpp home is in BrnGameStateUnity; the standalone 0x821F2B08 is the COMDAT
        // the callers that do not inline it emit (MugshotManager::ProcessTakedownEvents 0x82383270).
        inline bool IsOnlineFreeBurnLobby(EGameModeType leGameMode)
        {
            return (leGameMode == E_MODE_ONLINE_FREE_BURN_LOBBY)
                || (leGameMode == E_MODE_ONLINE_SHOWTIME);
        }

        // True for the online event modes E_MODE_ONLINE_MODE_START..E_MODE_ONLINE_MODE_END. Header-inline:
        // DWARF BrnGameStateSharedIO.h:1017 (BrnNetworkManagerUnity lists it with no out-of-line body);
        // ARTIST's callers (StateManager::LeaveGameForOfflineGameFinishedCallback 0x8256E8A4) materialise
        // it as `(mode - 10) <= 7` into a bool.
        inline bool IsOnlineEvent(EGameModeType leGameModeType)
        {
            return leGameModeType >= E_MODE_ONLINE_MODE_START && leGameModeType <= E_MODE_ONLINE_MODE_END;
        }

        // Offline or online showtime. There is no out-of-line body: GameStateModule::
        // IsShowtimeGameMode compares its mode against 2 and 16 in place.
        inline bool IsShowtimeGameMode(EGameModeType leGameMode)
        {
            return leGameMode == E_MODE_OFFLINE_SHOWTIME || leGameMode == E_MODE_ONLINE_SHOWTIME;
        }

        // X360-only (no PS3 DWARF): ARTIST's assert texts name it "IsOnlineStuntRun( meEventType )"
        // (OnlineGameResults::SetStuntResults 0x8230F370) and "GsmIO::IsOnlineStuntRun(
        // meGameModeType )" (GuiCache); it has no standalone copy and every one of its 40 inlined
        // sites (e.g. ModeManager::StartModeIntro 0x823432E8) tests 14, then 12, then 17 into a
        // materialised bool.
        inline bool IsOnlineStuntRun(EGameModeType leGameMode)
        {
            return leGameMode == E_MODE_ONLINE_FREE_BURN || leGameMode == E_MODE_ONLINE_FUGITIVE ||
                   leGameMode == E_MODE_ONLINE_MODE_END;
        }

        // OnlineGameResults re-homed to its DWARF home BrnGameActions.h (typed members +
        // GameAction<E_ACTION_ONLINE_GAME_RESULT> base, which is visible there). The provisional
        // u32 mauWords[65] blob + its operator= that used to live here are removed.

        // ===== Added for the RaceCarEntityModuleIO IO-buffer unlock (scoring_director group) =====

        // Scoring snapshot the ScoringSystem publishes each frame. Embedded BY VALUE in
        // RaceCarEntityModuleIO::InputBuffer_PrePhysics (mScoringInterface, IO header :445; the
        // buffer typedefs RaceCarEntityModuleIO::ScoringOutputInterface as ScoringInterface).
        //
        // Layout recovered VERBATIM from the DecFIGS DWARF (BrnGameStateSharedIO.h:538-579) -- the
        // member set + order below is the DWARF order. Cross-checked against what
        // ScoringSystem::WriteDataToOutput (X360 0x8232AE98) writes: a per-car loop memcpy's
        // CarScoreData[8] (296B each) into +0, then writes the cumulative score (CarData+76 ==
        // miFinishPosition), the car id (CarData+37, stored as a QWORD == CgsID), and the
        // per-car eliminated flag (CarData+217 == CarScoreData::mbEliminated); the online/offline
        // tails then fill the per-mode scalar/enum members. The X360 build has internal alignment
        // padding between the array blocks (its dst offsets are not densely packed), but there is
        // NO sizeof assert on this type -- it is accessed BY NAME, never sized -- so the DWARF
        // member set/types/order is authoritative and exact byte size is not required.
        //
        // maStunts[1] (StuntToDisplay) is embedded by value (see #include above);
        // ECurrentMedalTargetTime is forward-declared opaquely (cycle with BrnScoringSystem.h).
        // No Vector*/Matrix*/SIMD/EventQueue member in the DWARF -> natural alignment.
        struct ScoringOutputInterface
        {
            CarScoreData            maCarScoreData[8];          // :538  per-car score records (X360: memcpy 296B/car)
            // ARTIST 823EECE8..ED40 indexes eight 64-bit checkpoint masks at
            // scoring +0x940. They are an X360 addition absent from DecFIGS.
            CarCheckpointData       maCarCheckpointData[8];     // +0x940..+0x980
            s32                     maiCumulativeScoreData[8];  // :539  (X360: CarData+76 per car; dst +0x980)
            s32                     maiNumRoadsRuled[8];        // :540  (dst +0x9A0 gap; not written by WriteDataToOutput)
            CgsID                   maCarIds[8];                // :541  (X360: CarData+37 per car, stored as QWORD; dst +0x9C0)
            bool                    mabPlayerEliminated[8];     // :542  (X360: CarData+217 per car; dst +0xA00)
            bool                    mabValid[8];                // :543  (dst +0xA08)
            // Per-team stunt-score output array. X360-AUTHORITATIVE: WriteDataToOutput
            // (0x8232AE98) sets r28 = out+0xA10 then loops t in [0, E_PLAYER_TEAM_COUNT==9)
            // writing out[+0xA10 + 4*t] = ScoringSystem::GetTeamStuntScore(t) (asm
            // 0x8232B050 addi r28,r30,0xA10 / 0x8232B0A4 stw r3,0(r28) / 0x8232B0A8 addi
            // r28,r28,4 / 0x8232B0AC cmpwi r29,9). It sits between mabValid[8] (dst +0xA08)
            // and the two scalars below; 9*4==36 bytes (+0xA10..+0xA34) with NO padding after
            // it. (Not in the recorded DWARF member list -- X360-only output slot.)
            //
            // ⛔ COMMENT CORRECTED 2026-08-11 (player-input wave). The previous revision claimed
            // "4 bytes natural-alignment pad before the +0xA38 enum" and put mePlayerRaceCarIndex
            // at +0xA38. There is no pad -- the array ends 4-aligned at +0xA34 and the enum lands
            // there, which puts miNumPlayersInGame at +0xA38. THE C++ LAYOUT WAS ALREADY RIGHT
            // (no pad is emitted); only the two offsets in the comments were off by one slot.
            // A ten-point fit against WriteDataToOutput @0x8232AE98 settles it, and the two
            // FLOAT stores are what make it unambiguous:
            //   +0xA38 `lwz 0x4EE8 ; stw`  -> miNumPlayersInGame  (and it is the value
            //           ProcessPlayerVehicleInput @0x823004C4 divides by for online-race
            //           catch-up: `(position-1) / (miNumPlayersInGame-1)`, which is nonsense
            //           for a race-car index)
            //   +0xA4C/+0xA50 two `stw`    -> miRoadRageNumTakedowns / miRoadRageTakedownTarget
            //   +0xA54/+0xA58/+0xA5C `stw` -> miShowtimeCarsCrashed / ScoreMultiplier / ComboMultiplier
            //   +0xA60 `lfs 0x328 ; stfs`  -> mfShowtimeDistanceTravelled   [FLOAT]
            //   +0xA64/+0xA68 `stw`        -> miCurrentScore / miTargetScore
            //   +0xA6C/+0xA70/+0xA74/+0xA78 -> miComboScore / miComboMultiplier / muCurrentStunts
            //                                  / muAllStunts
            //   +0xA7C `addi r5, r30, 0xA7C` -> maStunts[1]
            //   +0xA84 `stfs`              -> mfComboWarningTimeActive       [FLOAT]
            //   +0xA88/+0xA89 two `stb`    -> mbComboWarningActive / mbComboInProgress
            // Shifting everything one slot later (the old reading) puts both stfs on integer
            // members and both stb inside maStunts.
            s32                     maiTeamStuntScores[9];      // dst +0xA10 (per-team stunt score)
            EActiveRaceCarIndex     mePlayerRaceCarIndex;       // :544  (dst +0xA34)
            s32                     miNumPlayersInGame;         // :545  (dst +0xA38)
            EGameModeType           meGameModeType;             // :546
            bool                    mbIsOnlineGameMode;         // :547
            s32                     miPursuitCarDamageLeft;     // :550
            f32                     mfPursuitCarDistanceFromPlayer; // :551
            s32                     miRoadRageNumTakedowns;     // :552
            s32                     miRoadRageTakedownTarget;   // :553
            s32                     miShowtimeCarsCrashed;      // :554
            s32                     miShowtimeScoreMultiplier;  // :555
            s32                     miShowtimeComboMultiplier;  // :556
            f32                     mfShowtimeDistanceTravelled;// :557
            s32                     miCurrentScore;             // :559
            s32                     miTargetScore;              // :560
            s32                     miComboScore;               // :561
            s32                     miComboMultiplier;          // :562
            u32                     muCurrentStunts;            // :563
            u32                     muAllStunts;                // :564
            BrnGameState::StuntToDisplay maStunts[1];           // :565
            f32                     mfComboWarningTimeActive;   // :566
            bool                    mbComboWarningActive;       // :567
            bool                    mbComboInProgress;          // :568
            s32                     miNumberOfRivals;           // :570
            f32                     mfModeTimeElapsed;          // :571
            f32                     mfModeTimeRemaining;        // :572
            f32                     mfCurrentTargetModeTime;    // :573
            BrnGameState::ECurrentMedalTargetTime meCurrentMedalTarget;   // :574
            BrnGameState::ECurrentMedalTargetTime meCurrentMedalAchieved; // :575
            f32                     mfDistanceDrivenInCurrentCar; // :577
            bool                    mbTimerActive;              // :579

            void operator=(const ScoringOutputInterface&);      // :583 (declare-only)
        };

        CGS_STATIC_ASSERT((sizeof(CarCheckpointData) == 8), "ARTIST per-car checkpoint mask width");
        CGS_STATIC_ASSERT((offsetof(ScoringOutputInterface, maCarCheckpointData) == 0x940),
                      "ARTIST checkpoint mask array offset");
        CGS_STATIC_ASSERT((offsetof(ScoringOutputInterface, maiCumulativeScoreData) == 0x980),
                      "ARTIST cumulative score array offset");
        CGS_STATIC_ASSERT((offsetof(ScoringOutputInterface, meGameModeType) == 0xA3C),
                      "ARTIST game mode sentinel offset");
        CGS_STATIC_ASSERT((sizeof(ScoringOutputInterface) == 2736),
                      "ARTIST complete scoring snapshot width");

        // Network output interface for the online-mode scoring results. Embedded BY VALUE in
        // RaceCarEntityModuleIO::InputBuffer_PrePhysics (mOnlineScoringInterface, IO header :446)
        // and written by the online scorers' WriteDataToOutput. Layout is X360-AUTHORITATIVE:
        // OnlineBurningHomeRunModeScoring::WriteDataToOutput (X360 0x82315650) copies three 8-word
        // blocks into this struct at dst offsets +0x20 (maOnlineAwards), +0x40
        // (maiOnlineAwardVariables) and +0x60 (maePlayerTeam) -- which pins maiNumEliminations[8]
        // at +0x00, maOnlineAwards[8] at +0x20, maiOnlineAwardVariables[8] at +0x40 and
        // maePlayerTeam[8] at +0x60. The remaining members are from the recorded DWARF layout
        // (BrnGameStateSharedIO.h:655-660): maeBlueTeamFinishTypes[8] at +0x80 then mbRedTeamWon.
        // Single owner: grow in place, do not fork.
        struct OnlineScoringOutputInterface
        {
            s32                 maiNumEliminations[8];        // +0x00  (base WriteDataToOutput writes this; BHR omits it)
            EOnlineAwardID      maOnlineAwards[8];            // +0x20
            s32                 maiOnlineAwardVariables[8];   // +0x40
            EPlayerTeam         maePlayerTeam[8];             // +0x60
            EBlueTeamFinishType maeBlueTeamFinishTypes[8];    // +0x80
            bool                mbRedTeamWon;                 // +0xA0

            // DWARF BrnGameStateSharedIO.h:664. Header-inline (no ARTIST copy): RaceCarEntityModuleIO::
            // InputBuffer_PrePhysics::Construct 0x822EA760..0x822EA778 stores -1 (E_ONLINE_AWARD_INVALID) into the
            // eight maOnlineAwards words (+0x20 of the interface, +0x33C70 of the buffer); no other member is touched.
            void Clear();
        };

        inline void OnlineScoringOutputInterface::Clear()
        {
            for (s32 liAward = 0; liAward < 8; ++liAward)
            {
                maOnlineAwards[liAward] = E_ONLINE_AWARD_INVALID;
            }
        }
        CGS_STATIC_ASSERT((offsetof(OnlineScoringOutputInterface, maOnlineAwards)          == 0x20), "OnlineScoringOutputInterface +0x20 drift");
        CGS_STATIC_ASSERT((offsetof(OnlineScoringOutputInterface, maiOnlineAwardVariables) == 0x40), "OnlineScoringOutputInterface +0x40 drift");
        CGS_STATIC_ASSERT((offsetof(OnlineScoringOutputInterface, maePlayerTeam)           == 0x60), "OnlineScoringOutputInterface +0x60 drift");
        CGS_STATIC_ASSERT((offsetof(OnlineScoringOutputInterface, maeBlueTeamFinishTypes)  == 0x80), "OnlineScoringOutputInterface +0x80 drift");

        // DWARF BrnGameStateSharedIO.h:720 (console 0xC8: eight 24-byte records and the count word at +0xC0, which
        // OutputBuffer::Construct 0x82382AD0 zeroes).
        struct InterestInterface
        {
            void Construct() { maInterestDataArray.Construct(); }   // :724

        private:
            CgsContainers::Array<BrnProgression::InterestData, 8> maInterestDataArray;   // :738
        };

        // DWARF BrnGameStateSharedIO.h:596 (its home). The sound side typedefs it as
        // RootInputBuffer::GameModeOutputInterface (BrnSoundLogicSharedIO.h:64); moved here from
        // BrnGameStateModuleIO.h so the sound header can name it without the whole module IO.
        // OutputBuffer +176344 (console span 16; phase C3b). COMPLETE as of the sound pass
        // (2026-09-15): the layout is attested from BOTH ends -- the writer ModeManager::
        // PreWorldUpdate @0x823537B8 (BrnModeManager_WorldTick.cpp: +0 previous type, +4 previous
        // state, +8 current type, +12 current state or -1 with no mode) and the readers
        // MusicEffect::GetMusicType @0x8269CE70 (+8/+12), CollisionStateManager (+8) and
        // PhysicsControl (+12). BridgeGameStateToSound copies the 16 bytes verbatim into
        // RootInputBuffer::mGameModeInterface (its own same-layout record). Four 4-byte enum words:
        // EGameModeType / EGameModeState values stored as s32 so the record is 16 bytes by
        // construction on the host.
        //
        // DWARF BrnGameStateSharedIO.h:596: two State records (previous first, then current), each a mode type and a
        // mode state, reached through GetPreviousState() / GetCurrentState(); the accessors and the State setters
        // are header-inline (h:603..:637, ARTIST holds no symbol for any of them: PausedUpdate 0x82350DE0 stores
        // +8 / +0 / +0xC / +4 in place).
        struct GameModeOutputInterface
        {
            struct State
            {
                // BrnGameStateSharedIO.h:603: Construct stores -1 (E_MODE_NONE / E_GMS_INVALID) in both words;
                // RootInputBuffer::Construct (ARTIST 0x826C824C..0x826C8270) inlines it.
                void                  Construct() { meGameModeType = E_MODE_NONE; meGameModeState = E_GMS_INVALID; }
                EGameModeType         GetGameModeType() const { return meGameModeType; }
                EGameModeState        GetGameModeState() const { return meGameModeState; }
                void                  SetGameModeType(EGameModeType leGameModeType) { meGameModeType = leGameModeType; }
                void                  SetGameModeState(EGameModeState leGameModeState) { meGameModeState = leGameModeState; }

            private:
                EGameModeType         meGameModeType;     // :620
                EGameModeState        meGameModeState;    // :621
            };

            // BrnGameStateSharedIO.h:625: both records are constructed; ARTIST RootInputBuffer::Construct
            // 0x826C824C..0x826C8270 forms the member address once and stores the current state's words (+8, +0xC)
            // before the previous state's (+0, +4).
            void                      Construct() { mCurrentState.Construct(); mPreviousState.Construct(); }

            const State*              GetPreviousState() const { return &mPreviousState; }
            State*                    GetPreviousState() { return &mPreviousState; }
            const State*              GetCurrentState() const { return &mCurrentState; }
            State*                    GetCurrentState() { return &mCurrentState; }

        private:
            State                     mPreviousState;     // +0  (:640)
            State                     mCurrentState;      // +8  (:641)
        };
    }
}

#ifndef CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE
#define CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h"   // the header-inline accessors' assert path
#endif
#ifndef CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE_FULL
#define CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE_FULL "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateSharedIO.h"   // the header-inline accessors' assert path
#endif

namespace BrnGameState { namespace GameStateModuleIO {
// X360 0x82361500. Find the event with id == liEventID (linear scan of maEvents by Event::GetEventID).
// If present, return that record. Otherwise Construct a fresh Event from the supplied trigger id +
// landmark array and Append it (void, as DWARF declares it). The over-capacity guard
// (maEvents.GetLength() < maEvents.GetCapacity()) is asserted (BrnGameStateSharedIO.h:1976) before
// the push; the X360 emits the push as the generic Array<Event,175>::Append (0x8235BA28).
inline void SpecificGameModeEventInterface::AddEvent(
    s32            liEventID,
    BrnTraffic::LightTriggerId lTrafficLightTriggerId,
    LandmarkIndex* lpaLandmarkIndices,
    s32            liNumLandmarks)
{
    for (u32 luIndex = 0; luIndex < maEvents.GetLength(); ++luIndex)
    {
        if (maEvents[luIndex].GetEventID() == liEventID)
        {
            return;
        }
    }

    CGS_ASSERT_AT(maEvents.GetLength() < maEvents.GetSize(),
               "maEvents.GetLength() < maEvents.GetCapacity()", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE_FULL, 1976);

    Event lNewEvent;
    lNewEvent.Construct(liEventID, lTrafficLightTriggerId, lpaLandmarkIndices, liNumLandmarks);

    maEvents.Append(lNewEvent);
}

// X360 0x823263C8. Record one remote player's completion entry in the first free slot (free ==
// mPlayerID sentinel). All 7 full -> fire the "No room" assert (verbatim file/line) and bail.
// FAITHFUL QUIRK: the X360 body zeroes the slot's bit-array rather than copying lpCompletedChallenges
// (the source param is dead); only the player id is stored. Void; return-result dropped.
inline void FburnChallengeEveryPlayerStatusData::AddCompletionStatus(
    const CompletedFburnChallengesData::CompletedFburnChallenges* /*lpCompletedChallenges*/, BrnNetwork::NetworkPlayerID lPlayerID)
{
    // ARTIST 0x823263E0..0x82326474: the slot scan is a counted loop that leaves through the fill block (placed after the
    // fail), and the fail is the header's line 2063 (`li r5,0x80F`, relative path string 0x82002774).
    for (s32 liIndex = 0; liIndex < KI_NUM_PLAYER_SLOTS; ++liIndex)
    {
        if (maCompletedChallenges[liIndex].mPlayerID == CgsNetwork::K_INVALID_PLAYER_ID)
        {
            maCompletedChallenges[liIndex].mCompletedChallenges.UnSetAll();
            maCompletedChallenges[liIndex].mPlayerID = lPlayerID;
            return;
        }
    }

    CGS_FAIL_AT("No room for completion status data\n", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 2063);
}

// X360 0x8231BF90. Record that checkpoint liCheckpointIndex has been reached by clearing its
// remaining-bit. Guards: index in [0, KI_MAX_LANDMARKS_IN_MODE) (BrnGameStateSharedIO.h:1210/
// :1211), the bit must currently be set i.e. not already hit and in range
// (BrnGameStateSharedIO.h:1214 + the inlined IsBitSet bounds check CgsBitArray.h:203), then
// UnSetBit clears it (its inlined bounds check is CgsBitArray.h:241). The dynamic
// "invalid index : N < 16" StrStream messages are reduced to static expressions, matching the
// committed convention. (X360 returns `this`; void here.)
inline void CarCheckpointData::MarkCheckpointAsHit(s32 liCheckpointIndex)
{
    CGS_ASSERT_AT(liCheckpointIndex >= 0, "liCheckpointIndex >= 0", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 1210);
    CGS_ASSERT_AT(liCheckpointIndex < KI_MAX_LANDMARKS_IN_MODE, "liCheckpointIndex < KI_MAX_LANDMARKS_IN_MODE", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 1211);


    // ARTIST 0x8231C0DC: the streamed assert (StrStream over gpcMessageBuffer), BrnGameStateSharedIO.h:1214.
    CGS_ASSERT_STREAM_AT(mCheckpointsRemaining.IsBitSet(static_cast<u32>(liCheckpointIndex)),
                         "Checkpoint either out of range or already hit!", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 1214);


    mCheckpointsRemaining.UnSetBit(static_cast<u32>(liCheckpointIndex));
}

// X360 0x823261D0. Return the lowest-indexed remaining checkpoint, or -1 if none remain.
// The X360 prologue is a SWAR population count of the single u64 field; if it is zero the
// "No checkpoints set" assert fires (BrnGameStateSharedIO.h:1256). It then scans for the
// lowest set bit (BitArray<16>::GetFirstNonZeroBit -> the (fieldBits - clz64(field) + 63)
// idiom), clamping an out-of-range result to -1.
inline s32 CarCheckpointData::GetNextCheckpointIndex() const
{
    // ARTIST 0x823261D8..0x82326278: a SWAR population count of the field (BitArray::CountSetBits), tested
    // against 0; 0x82326280..0x823262F4 streams "No checkpoints set" (0x820253AC), file 0x82002774, line 0x4E8.
    CGS_ASSERT_STREAM_AT(mCheckpointsRemaining.CountSetBits() != 0, "No checkpoints set",
                         CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 1256);

    const s32 liNextCheckpoint = mCheckpointsRemaining.GetFirstNonZeroBit();
    if (liNextCheckpoint >= KI_MAX_LANDMARKS_IN_MODE)
    {
        return -1;
    }
    return liNextCheckpoint;
}

// X360 0x821F2A90. Indexed accessor for one of the (KI_MAX_CARS_IN_FLYBY == 3) per-rival records.
// The X360 body bounds-checks liRivalIndex with two verbatim asserts (BrnGameStateSharedIO.h
// :1110/:1111) then returns &mRivalsToShow[liRivalIndex] (this + 4 + 196 * liRivalIndex).
inline const FlybyRivalData* FlybyData::GetCarFlybyData(s32 liRivalIndex) const
{
    CGS_ASSERT_AT(liRivalIndex >= 0, "liRivalIndex >= 0", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 1110);
    CGS_ASSERT_AT(liRivalIndex < FlybyRivalData::KI_MAX_CARS_IN_FLYBY, "liRivalIndex < FlybyRivalData::KI_MAX_CARS_IN_FLYBY", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 1111);
    return &mRivalsToShow[liRivalIndex];
}

// X360 0x82361398 - linear-scan AddEventStart (DWARF BrnGameStateSharedIO.h:844, asserts :1723 /
// :1728). Its ONE caller, GameStateModule::SendSetUpAllEventStartsMessage @0x823759D0, names every
// argument at its call setup 0x82375C7C..0x82375CAC (see the EventStart banner in
// BrnGameStateSharedIO.h).
inline void
SetUpAllEventStartsInterface::AddEventStart(u32 luJunctionID, s32 luEventID, BrnTraffic::LightTriggerId lTrafficLightTriggerId,
                                            Vector3 lPosition, BrnWorld::ECounty leCounty, u16 lu16SectionIndex)
{
    // Linear scan of the live elements for a record already keyed to this junction id. ARTIST
    // re-reads the checked length on every pass (the :336 constructed-assert sits inside the loop)
    // and calls GetItem for the key test and for the event-id assert.
    u32 luEventIndex;                // DWARF BrnGameStateSharedIO.h:1355
    EventStart lNewEventStart;       // DWARF :1356
    for (luEventIndex = 0; luEventIndex < maEventStarts.GetLength(); ++luEventIndex)
    {
        if (maEventStarts.GetItem(luEventIndex).GetJunctionID() == luJunctionID)
        {
            // Found: the event id must match the one already recorded.
            CGS_ASSERT_AT(luEventID == maEventStarts.GetItem(luEventIndex).GetEventID(),
                       "luEventID == maEventStarts.GetItem( luEventIndex ).GetEventID()", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE_FULL, 1723);
            return;
        }
    }

    // Not found: assert room then build a fresh record from the caller's fields and append it.
    CGS_ASSERT_AT(maEventStarts.GetLength() < maEventStarts.GetSize(),
               "maEventStarts.GetLength() < maEventStarts.GetCapacity()", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE_FULL, 1728);

    lNewEventStart.Construct(luJunctionID, luEventID, lTrafficLightTriggerId, lPosition, leCounty, lu16SectionIndex);
    maEventStarts.Append(lNewEventStart);
}
}}


namespace BrnGameState { namespace GameStateModuleIO {
// X360 0x82326360. Initialise the freeburn "every player" completion block: zero each of the 7
// per-player slots' completion bits + invalidate its player id, then zero the local-player bits.
inline void FburnChallengeEveryPlayerStatusData::Construct()
{
    for (int32_t liIndex = 0; liIndex < KI_NUM_PLAYER_SLOTS; ++liIndex)   // DWARF h:1670 liIndex
    {
        maCompletedChallenges[liIndex].mCompletedChallenges.Construct();
        maCompletedChallenges[liIndex].mPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
    }

    mLocalChallengeCompletionData.Construct();
}

// X360 0x8231BDF8. Clear the bit set, then set the remaining-bit for each checkpoint in
// [0, liNumCheckpoints). The X360 inlines BitArray<16>::UnSetAll (the leading *this = 0 of
// the single field) and BitArray<16>::SetBit per iteration; SetBit's inlined bounds check
// fires the dynamic CgsBitArray.h:222 assert ("Index: N, Number of bits: 16"), reduced here
// to the static expression matching the committed BrnGameActions.cpp convention. (The X360
// returns `this`; that is a calling-convention artifact, dropped for this void method.)
inline void CarCheckpointData::SetupCheckpoints(s32 liNumCheckpoints)
{
    mCheckpointsRemaining.UnSetAll();

    for (s32 liIndex = 0; liIndex < liNumCheckpoints; ++liIndex)
    {

        mCheckpointsRemaining.SetBit(static_cast<u32>(liIndex));
    }
}

// X360 0x823C4D50. Walk every set bit in ascending order, writing its index into
// lpaiCheckpointIndexes, and return the count written. The X360 inlines
// BitArray<16>::GetFirstNonZeroBit for the seed and GetNextNonZeroBit for each step (the
// inner IsBitSet bounds check is the CgsBitArray.h:203 'invalid index' assert); both stop at
// -1, which ends the walk.
inline s32 CarCheckpointData::GetAllRemainingCheckpointIndexes(s32* lpaiCheckpointIndexes) const
{
    s32 liCount = 0;

    // ARTIST 0x823C4D50 steps the count and the output pointer at the loop's merge point, after the
    // inlined next-bit scan (0x823C4FAC `addi r14,r14,1`, `addi r15,r15,4`): the count is the loop
    // statement's increment, the next bit is read in the body.
    for (s32 liIndex = mCheckpointsRemaining.GetFirstNonZeroBit();
         liIndex >= 0;
         ++liCount)
    {
        lpaiCheckpointIndexes[liCount] = liIndex;
        liIndex = mCheckpointsRemaining.GetNextNonZeroBit(liIndex);
    }

    return liCount;
}
}}


namespace BrnGameState { namespace GameStateModuleIO {
// X360 0x8240E7E0. Return one of this event's landmark indices by value. Bounds-asserts the index
// in [0, miNumLandmarks) (the X360 streams the live count as "GetNumLandmarks()" into the dynamic
// assert text; reduced to the static expressions per the committed convention). The X360 reads
// maLandmarkIndices[liIndex] (lhzx, 2-byte stride from offset 0) into the returned LandmarkIndex.
inline LandmarkIndex SpecificGameModeEventInterface::Event::GetLandmark(s32 liIndex) const
{
    // Header-inline member (BrnGameStateSharedIO.h:1929 / :1930, streamed, relative header path).
    CGS_ASSERT_STREAM_AT(liIndex >= 0, "liIndex=" << liIndex,
        CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 1929);
    CGS_ASSERT_STREAM_AT(liIndex < GetNumLandmarks(),
        "liIndex=" << liIndex << " GetNumLandmarks()=" << GetNumLandmarks(),
        CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 1930);

    return maLandmarkIndices[liIndex];
}
}}
