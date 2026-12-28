#pragma once
#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"   // GameState::DirectorProfileData
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelformat.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameSource/Gui/Events/BrnGuiEventSetAvailablePresetRaces.h"
#include "GameSource/Gui/Events/BrnGuiEventPreRaceMessages.h"
#include "GameSource/Gui/Events/BrnGuiCrashEvents.h"
#include "GameSource/Gui/Events/BrnGuiEventRacePositionInfo.h"
#include "GameSource/Gui/Events/BrnGuiEventAudioVoiceOver.h"   // GuiEventAudioVoiceOver (moved out of this header: its DWARF shape)

#include <cstring>
#include "GameSource/Gui/Events/BrnGuiEventRoadRuleData.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstddef>   // offsetof -- GuiEventNetworkCustomMatchSearch derives its two record
                     // header words from the HOST layout, never from a console literal

#include "types.hpp"
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h" // image-gallery occupancy response (522)
#include "GameSource/Network/SharedIO/BrnNetworkModuleOnlineLobbyPlayerStatusInterface.h"
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"   // InGamePlayerStatusData (GuiEventNetworkPlayerStatus)
#include "GameSource/Network/SharedIO/BrnBuddyInformation.h"
#include "GameSource/Network/Managers/BrnNetworkScoreboard.h"   // BrnNetwork::Scoreboard (GuiEventScoreboardResponseTableEvent)
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"   // CgsGui::GuiEvent<N> (12-byte event header)
#include "GameShared/GameClasses/Gui/CgsImageFileInfo.h" // native-width image-load payload records
#include "GameShared/GameClasses/System/Timer/PS3/CgsDateAndTimePS3.h" // image-gallery capture date (518)
#include "GameSource/GameState/BrnGameStateSharedIO.h" // EImageGalleryType (520 / 522)
#include "SharedClasses/World/BrnWorldRegion.h" // BrnWorld::WorldRegion (518)
#include "GameSource/Network/Managers/BrnNetworkLoginManagerBase.h" // LoginManagerBase::ESignInType (GuiEventNetworkConnect)
#include "GameSource/Gui/Events/BrnGuiEventAudioTrax.h"   // GuiEventAudioTraxPreview (460)
#include "GameSource/Gui/Events/BrnGuiPFXEvents.h"   // GuiPFXHookEvent / ...StopEvent / ...Background... / GuiPFXHookEnumeration (495..501, RECOVERED 2026-09-17)
#include "GameSource/Gui/Events/BrnGuiEventSetBlackBars.h"
#include "GameShared/GameClasses/Core/CgsID.h"
#include "SharedClasses/World/BrnWorldRegion.h"   // BrnWorld::ECounty (rival response)
#include "GameSource/GameState/BrnCgsPlayerName.h"  // CgsNetwork::PlayerName (scoreboard request payloads)        // CgsID (GuiPlayerInfoResponse::mCarId)
#include "SharedClasses/Traffic/BrnTrafficVehicleType.h"  // BrnTraffic::VehicleClass / VehicleScoreCategory (GuiHitVehicleEvent)
#include "GameSource/BurnoutConstants.h"                  // EActiveRaceCarIndex (GuiShowtimeScoreUpdate)
#include "GameSource/World/EntityModules/RaceCarEntityModule/NearMisses/BrnNearMissManager.h" // BrnWorld::ENearMissType (GuiNearMissEvent)
// [pause-stats wave 2026-08-29] GuiEventStatsResponse (436) has been RECOVERED and moved to its
// own home; included here so this header's existing consumers keep resolving the NAME (there is
// exactly one type, no ODR fork). See the deleted shell's tombstone below.
#include "GameSource/Gui/Events/BrnGuiEventStatsResponse.h"
#include "GameSource/Gui/Events/BrnGuiEventReplayStatus.h"   // BrnGui::GuiReplayStatusEvent (id 524)
#include "GameSource/Gui/Events/BrnGuiMugshotControlEvent.h"
#include "GameSource/GameState/SharedIO/BrnGameActionData.h"   // PlayerInfo (GuiPlayerInfoResponse)
// [p0 map-event wave] the custom-event trio below carries a whole BrnProgression::Race by
// value (ids 172 / 174) and the race's landmark list (id 167), so both need COMPLETE types.
#include "SharedClasses/Progression/BrnRace.h"        // BrnProgression::Race
#include "GameSource/GameState/BrnGameStateTypes.h"   // BrnGameState::LandmarkIndex

// ============================================================================
// b5-decomp/src/GameSource/Gui/BrnGuiDemangledEventTypes.h
//
// Canonical homes for the BrnGui GUI-event PAYLOAD types that the 270
// CgsGui::GuiModule::AddGuiEvent<T> template instantiations queue (X360 spine).
// Each (id,size) pair is the two compile-time literals of that type's
// AddEvent(&event, id, sizeof(T)) call, read straight from the X360 ARTIST asm
// (0x823Cxxxx..0x823DAxxx) and cross-checked against gui_event_types.csv.
//
// Modelling recipe (honest placeholder per the GuiEventLoadRequest precedent in
// CgsGuiEvent.h): use a 12-byte CgsGui::GuiEvent<id> base only when the X360
// producer/consumer shows that header in the queued object. Size alone does not
// establish a header: the image-gallery responses below are flat payload records
// whose consumers read their first field at offset 0.
//
// The AddGuiEvent<T> body reads id via lpEvent->GetEventType() and size via
// sizeof(T); both fall out of the type, so one template body reproduces every
// per-T (id,size) constant pair store-for-store.
// ============================================================================

// GuiEventNetworkPlayerImage carries the transmitted photo pointer-only (the renderer's
// CopyTexture is the only consumer, and it lives in its own TU).
namespace CgsNetwork { class NetworkTexture; }
// GuiEventCamStatus names the camera status by its enum; its home is
// BrnNetworkModuleInGamePlayerStatusInterface.h (an opaque declaration keeps that network
// header out of this one).
namespace BrnNetwork { enum ECameraStatus ; struct LiveRevengeProfile; }
namespace BrnNetwork { enum EBuddyNotification ; }
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"   // BrnNetwork::NetworkPlayerID

namespace BrnReplays { class BaseSerialiser; }

namespace BrnGui
{
    // NOTE (HudMessageAnalyzer keystone, wave B): the analyzer-consumed payloads formerly
    // modelled opaquely here (GuiTakedownEvent, GuiChallengeEndEvent, the dirty-trick trio,
    // GuiEventRoadRuleFail/NewHighScore, GuiEventTrophyCarUnlock, GuiImpactEvent, the
    // took-lead/last + network-player + lobby + rivalry + showtime + stunt-performed/area
    // records, GuiPlayerCrashingStateChangeEvent, GuiGenericHUDMessage kin, ...) now live
    // with their REAL DWARF field shapes in GameSource/Gui/BrnGuiEventTypeDefs.h (one
    // definition per type; same X360 (id,size) pairs, asserted there). Do not re-add them
    // here.
    // DWARF BrnGuiEventTypeDefs.h {EActiveRaceCarIndex mRaceCarIndex; Vector2 mv2Direction;}; the X360 stores the vector first
    // (0x823EBB60: the direction at +0, the race car at +0x10) and queues 32 bytes.
    class GuiAftertouchEvent : public CgsGui::GuiEvent<403>
    {
    public:
        Vector2             mv2Direction;    // +0x00
        EActiveRaceCarIndex mRaceCarIndex;   // +0x10
    };
    CGS_STATIC_ASSERT((sizeof(GuiAftertouchEvent) == 32), "ARTIST AddGuiEvent size 32 (id 403)");
    // [E1 event-status wave 2026-08-26] GuiAttackScoreUpdate (id 428) has been RECOVERED and
    // now lives in BrnGuiEventTypeDefs.h with its real flat wire shape (the opaque
    // `GuiEvent<428> + u8[28]` shell that stood here read the 40-byte record as "12-byte
    // GuiEvent header + 28 payload"; the 40 bytes ARE the payload). Moved rather than kept
    // here because GuiCache::RecEvent -- its only consumer -- cannot include THIS header:
    // BrnGuiOptionsDataProfile.h, which BrnGuiCache.cpp needs, carries its own compile-only
    // `BrnGui::GuiEventAudioTraxUpdate` slice and the pair is a hard C2011. Deleted rather
    // than left to shadow the real home.
    // GuiAutosaveRequestEvent: homed in BrnGuiEventTypeDefs.h with its DWARF member (h:3492).
    // [gateui r3] GuiBHRCheckpointReachedEvent (id 454) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its real DWARF field set (DWARF :6153, sizeof 8).
    // The opaque placeholder that stood here was DELETED rather than left to shadow it.
    class GuiBlueTeamIsBehindYouEvent : public CgsGui::GuiEvent<447> { public: };
    class GuiBlueTeamIsEscapingEvent : public CgsGui::GuiEvent<446> { public: };
    class GuiCarSelectAbortEvent : public CgsGui::GuiEvent<84> { public: bool mbToOnlineEvent; };
    // DWARF BrnGuiEventTypeDefs.h:545: GuiEvent<82>, one f32 (h:548). The producer copies the action's first word
    // (GameBridgeGameStateToX case 82: `lfs f0,0(r31) ; stfs f0,0x148(r1)`, ARTIST 0x823EA734..0x823EA73C).
    struct GuiCarSelectOnlineTimeLeftEvent : public CgsGui::GuiEvent<82>
    {
        f32 mfTimeLeft;   // +0x00
    };  // id 82 size 4
    CGS_STATIC_ASSERT((sizeof(GuiCarSelectOnlineTimeLeftEvent) == 4), "GuiCarSelectOnlineTimeLeftEvent is one f32");
    class GuiCarSelectReadyToExitEvent : public CgsGui::GuiEvent<564> { public: };
    class GuiCarSelectStartEvent : public CgsGui::GuiEvent<81> { public: BrnGameState::GameStateModuleIO::ECarSelectType meCarSelectType; };
    class GuiCarSelectionChangedDropIn : public CgsGui::GuiEvent<565> { public: CgsID mCarId; };
    class GuiCarSelectionChangedOnline : public CgsGui::GuiEvent<566> { public: CgsID mCarId; };
    // X360 id 412 is the raw 1072-byte Array/BitArray record; its canonical type is in
    // BrnGuiEventTypeDefs.h. Do not restore the old GuiEvent<412> + opaque-blob shell.
    // GuiCarUnlockEvent (76) and GuiCarUnlockNewCarEvent (73) are homed in BrnGuiEventTypeDefs.h with their DWARF CgsID
    // member (h:4684 / h:503), as CarSelectUnlock::UpdateRunning's typed locals.
    class GuiCarUnlockStartEvent : public CgsGui::GuiEvent<75> { public: };
    // DWARF BrnGuiEventTypeDefs.h:4659: GuiCarUnlockedLiveryEvent : GuiEvent<408 on PS3> { Array<CgsID,8u> maCars; }.
    // X360 id 413, size 72 (AddGuiEvent<GuiCarUnlockedLiveryEvent> 0x823D48E0): the eight ids at +0x00 and the count
    // word at +0x40, which CarSelectLivery::HandleUnlockedLiveryResponseEvent 0x824BBA80 reads through GetLength / GetItem.
    class GuiCarUnlockedLiveryEvent : public CgsGui::GuiEvent<413> { public: CgsContainers::Array<CgsID, 8u> maCars; };
    CGS_STATIC_ASSERT((sizeof(GuiCarUnlockedLiveryEvent) == 72), "GuiCarUnlockedLiveryEvent posts 72 bytes (id 413)");
    // The events without data are typedefs (DWARF BrnGuiEventTypeDefs.h line per name; the X360 ids).
    // DWARF BrnGuiEventTypeDefs.h:2132..2846: the bare tags, with the X360 ids AddGuiEvent<GuiEvent<N>> queues in
    // TranslateGameActionsToGuiEvents 0x823E9CE0.
    typedef CgsGui::GuiEvent<85> GuiPausedInCarSelectEvent;
    typedef CgsGui::GuiEvent<83> GuiCarSelectOnlineEndEvent;
    typedef CgsGui::GuiEvent<164> GuiEventPreraceIntroDone;
    typedef CgsGui::GuiEvent<183> GuiPaybackOverEvent;
    typedef CgsGui::GuiEvent<312> GuiEventAllJunctionsDiscovered;
    typedef CgsGui::GuiEvent<315> GuiEventAllDriveThrusDiscovered;
    typedef CgsGui::GuiEvent<134> GuiEventWaitForStreaming;
    typedef CgsGui::GuiEvent<136> GuiEventShowLoadingScreen;
    typedef CgsGui::GuiEvent<137> GuiEventHideLoadingScreen;
    typedef CgsGui::GuiEvent<129> GuiEventUpdateForInvite;
    typedef CgsGui::GuiEvent<131> GuiEventPerformInvite;
    typedef CgsGui::GuiEvent<104> GuiOnlineReshowShortcutsEvent;
    typedef CgsGui::GuiEvent<579> GuiChallengeResultsFinishedEvent;
    typedef CgsGui::GuiEvent<584> GuiChallengeNotActiveEndEvent;
    typedef CgsGui::GuiEvent<153> GuiEventWrongWay;
    typedef CgsGui::GuiEvent<152> GuiEventCarJoiningPresentationEnd;
    typedef CgsGui::GuiEvent<178> GuiPaybackLostEvent;
    typedef CgsGui::GuiEvent<180> GuiDirtyVictimLeftGameEvent;
    typedef CgsGui::GuiEvent<74> GuiCarUnlockEndEvent;
    typedef CgsGui::GuiEvent<523> GuiImageGalleryLoadCompleteEvent;
    typedef CgsGui::GuiEvent<95> GuiFriendListWaitEndEvent;   // h:561
    typedef CgsGui::GuiEvent<103> GuiEventOnlineFriendListChanged;   // h:625
    typedef CgsGui::GuiEvent<109> GuiOnlineStartGameDueToPlayerJoinEvent;   // h:654
    typedef CgsGui::GuiEvent<271> GuiEventNetworkShowSignInGui;   // h:2909
    typedef CgsGui::GuiEvent<280> GuiEventNetworkShowLoadingScreen;   // h:2910
    typedef CgsGui::GuiEvent<285> GuiEventInstantFreeburnSearchFailed;   // h:5511
    typedef CgsGui::GuiEvent<571> GuiEventNoPhotoBoothGamerPic;   // h:6534
    typedef CgsGui::GuiEvent<127> GuiEventOnlineAccountUpdateComplete;   // h:6536
    // DWARF BrnGuiEventTypeDefs.h:5545; ARTIST puts the challenge id first (0x823E17D8) and queues 40 bytes.
    struct GuiChallengeNotActiveStartEvent : public CgsGui::GuiEvent<583>
    {
        CgsID               mChallengeID;                   // +0x00
        EActiveRaceCarIndex maePlayersInChallengeARCI[7];   // +0x08
        s32                 miNumPlayersInChallenge;        // +0x24
    };
    CGS_STATIC_ASSERT(sizeof(GuiChallengeNotActiveStartEvent) == 40, "ARTIST AddGuiEvent size 40 (id 583)");
    // The GUI requests BridgeGuiToGameState translates (ARTIST 0x823DDB78; DWARF BrnGuiEventTypeDefs.h line per member).
    struct GuiRequestCarUnlockEvent : public CgsGui::GuiEvent<78> { CgsID mCarModelId; };               // h:511
    struct GuiEventRequestDistrict : public CgsGui::GuiEvent<195> { Vector3 mv3WorldPos; };              // h:1422
    struct GuiEventRequestLandmarkRaceData : public CgsGui::GuiEvent<197> { BrnGameState::LandmarkIndex mLandmarkIndex; };   // h:1436
    struct GuiCarUnlockedLiveryRequest : public CgsGui::GuiEvent<410> { CgsID mCgsID; };                 // h:4635
    struct GuiChangePlayerCarColourEvent : public CgsGui::GuiEvent<416> { u32 muPaletteIndex; u32 muColourIndex; };   // h:4697
    struct GuiEventRivalInfoRequest : public CgsGui::GuiEvent<443> { CgsID mRivalID; };                  // h:5177
    struct GuiEventCarbonCarSequence : public CgsGui::GuiEvent<470> { bool mbEntered; };                 // h:4183

    // DWARF BrnGuiEventTypeDefs.h: GuiChangeCarEvent : GuiEvent<410 on PS3> { CgsID mCarId; }. X360 id 415 (0x19F):
    // ARTIST OutputGuiEvent<GuiChangeCarEvent> 0x82493B98 copies it with one ld/std at wrapper +0x10, size 0x18.
    class GuiChangeCarEvent : public CgsGui::GuiEvent<415> { public: CgsID mCarId; };
    // [boost-msg wave 2026-08-26] RECOVERED (was the opaque GuiEvent<390>+u8[20] shell).
    // DWARF BrnGuiEventTypeDefs.h:4414 (PS3 :4416..:4425) supplies the field NAMES; the X360
    // wire shape is raw -- no 12-byte GuiEvent base -- pinned by three witnesses:
    //   AddGuiEvent<GuiCompletedStuntEvent> @0x823D2888 -> AddEvent(q, ev, 390, 32);
    //   BoostMessageManager::HandleOnCompletedStunt @0x82411CC8 reads muStuntActionComplete
    //   at +0x00, mfCompletedBarrelRollAngle at +0x04 and miCompletedBarrelRolls at +0x18.
    // The PS3 DWARF derives this class from GuiEvent<385> AND lists mbSuccessfulLanding
    // before miCompletedBarrelRolls; the X360 record's size (32) and the handler's own
    // reads place the count at +0x18 with the bool trailing -- binary wins.
    class GuiCompletedStuntEvent
    {
    public:
        u32     muStuntActionComplete;             // +0x00 (bit0 barrel roll, bit3 clean landing, bit4 successful)
        f32     mfCompletedBarrelRollAngle;        // +0x04
        f32     mfCompletedAirSpinAngle;           // +0x08
        f32     mfCompletedHandbreakTurnAngle;     // +0x0C
        f32     mfCompletedDriftTime;              // +0x10
        f32     mfCompletedDriftDistance;          // +0x14
        s32     miCompletedBarrelRolls;            // +0x18 (handler read @0x82411CE8)
        bool    mbSuccessfulLanding;               // +0x1C
        u8      maPad1D[3];                        // +0x1D..+0x1F

        s32 GetEventType() const { return 390; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiCompletedStuntEvent) == 32), "X360 AddGuiEvent size 32 (id 390)");
    CGS_STATIC_ASSERT((offsetof(GuiCompletedStuntEvent, muStuntActionComplete) == 0x00 &&
                  offsetof(GuiCompletedStuntEvent, mfCompletedBarrelRollAngle) == 0x04 &&
                  offsetof(GuiCompletedStuntEvent, miCompletedBarrelRolls) == 0x18),
                  "X360 handler reads @0x82411CC8");
    class GuiCrashComboEvent : public CgsGui::GuiEvent<347> { public: s32 meEntryType; f32 mfValue; };
    // [showtime score wave 2026-08-29] GuiCrashScoreUpdate (id 434) has been RECOVERED and now
    // lives in BrnGuiEventTypeDefs.h as the real 16-byte RAW record (miCarsCrashed /
    // miComboMultiplier / miScoreMultiplier / mfDistanceTravelled). The opaque
    // `GuiEvent<434> { u8 maPayload[4]; }` shell that stood here mis-modelled the wire as a
    // 12-byte GuiEvent header plus 4 payload bytes; it was DELETED rather than left to shadow
    // the real home, exactly as GuiAttackScoreUpdate above. Moved rather than kept here for
    // the same reason that one was: GuiCache::RecEvent, its only consumer, cannot include THIS
    // header (the BrnGuiOptionsDataProfile.h C2011 recorded on GuiAttackScoreUpdate). Both
    // sizeof (16) and GetEventType (434) are unchanged, and the one TU that instantiates
    // AddGuiEvent<T> (CgsGuiModule_AddGuiEvent_Inst.cpp:77) includes BOTH headers, so that
    // instantiation is unaffected.
    // GuiDeveloperChallengesCompleted (id 596) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h as a real FastBitArray<15> payload. The opaque u8[8]
    // placeholder that stood here was deleted rather than left to shadow it -- this
    // header includes BrnGuiEventTypeDefs.h, so every includer still sees the type.
    // [boost-msg wave] RECOVERED: DWARF BrnGuiEventTypeDefs.h:4404 {f32 mfDistance}; raw 4-byte
    // wire record (BoostMessageManager::RecvEvent case 385 loads the float at +0, @0x8242095C).
    class GuiDriftingEvent { public: f32 mfDistance; s32 GetEventType() const { return 385; } };  // id 385 size 4
    // [gateui r3] GuiDriveThroughEvent (id 366) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its real DWARF field set (DWARF :5097 + the nested DriveThroughType enum, sizeof 8).
    // The opaque placeholder that stood here was DELETED rather than left to shadow it.
    class GuiEnteredJunkyard : public CgsGui::GuiEvent<79> { public: bool mbIsInJunkyard; };
    class GuiEventAllJunctionsDiscoveredOfType : public CgsGui::GuiEvent<313> { public: BrnGameState::GameStateModuleIO::EGameModeType leGameEventType; };
    class GuiEventAllOfRivalsShutdown : public CgsGui::GuiEvent<306> { public: };
    class GuiEventAllOfTypeComplete : public CgsGui::GuiEvent<305> { public: BrnGameState::GameStateModuleIO::EGameModeType leGameEventType; };
    // [gateui] GuiEventBoostBarStuntInfo (id 218) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its real DWARF fields ({current, total, StuntType},
    // DWARF BrnGuiEventTypeDefs.h:4502). The opaque GuiEvent<218> shell that stood here
    // read the 12-byte record as "header only, no payload" -- the 12 bytes ARE the
    // payload. Deleted rather than left to shadow it.
    // [gateui r3] GuiEventBoostInfo (id 206) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its real DWARF field set (DWARF :4566 in the X360 field order, sizeof 28).
    // The opaque placeholder that stood here was DELETED rather than left to shadow it.
    // ARTIST82513228 and823E0C38..64: flat24-byte notification/count/name payload.
    // The target orders the two words before PlayerName; the near-ancestor lists count last.
    class GuiEventBuddyNotification
    {
    public:
        BrnNetwork::EBuddyNotification meBuddyNotification;
        s32 miNumBuddies;
        CgsNetwork::PlayerName mBuddyName;
        s32 GetEventType() const { return 105; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventBuddyNotification) == 24), "ARTIST tag105 payload is24 bytes");
    CGS_STATIC_ASSERT((offsetof(GuiEventBuddyNotification, meBuddyNotification) == 0 &&
        offsetof(GuiEventBuddyNotification, miNumBuddies) == 4 &&
        offsetof(GuiEventBuddyNotification, mBuddyName) == 8), "ARTIST tag105 field order");
    // The compressed still is ready (network -> GUI). AddGuiEvent posts the object itself; the
    // pixel pointer is a 4-byte slot on the console and native width here.
    class GuiEventCamPicCompressed
    {
    public:
        s32                       miCompressedPixelSize;   // +0x00
        renderengine::PixelFormat meCompressedFormat;      // +0x04
        char*                     mpcCompressedPixels;     // +0x08
        s32 GetEventType() const { return 569; }
    };  // id 569 size 12 on the console
    class GuiEventCanSkipCrash : public CgsGui::GuiEvent<547> { public: };
    class GuiEventCantPaintCar : public CgsGui::GuiEvent<551> { public: };
    // id 332 size 32. Producer GameBridgeGameStateToX (ARTIST 0x823EC84C..0x823EC89C) fills
    // {event id, score, player name[16]}; the CrashNavMap consumer (0x824DDA48..0x824DDA6C)
    // reads the id with ld/cmpld, the +0x08 word and sixteen bytes at +0x0C. The last four
    // bytes are the u64's alignment padding, never written.
    class GuiEventChallengedEventDataResponse : public CgsGui::GuiEvent<332>
    {
    public:
        u64 mu64EventID;        // +0x00
        s32 miScore;            // +0x08
        CgsNetwork::PlayerName mPlayerName;   // +0x0C..+0x1B
    };
    // [H1 wave 2026-08-25] GuiEventChangeDistrict (id 169) has been RECOVERED and now lives
    // in BrnGuiEventTypeDefs.h with its real flat wire shape (the demangled `GuiEvent<169> {}`
    // placeholder here did not match the wire -- the record is three words at offset +0 with
    // no GuiEvent header). The opaque placeholder was DELETED rather than left to shadow it.
    // [E1 event-status wave 2026-08-26] GuiEventCurrentStatus (id 492) has been RECOVERED and
    // now lives in BrnGuiEventTypeDefs.h with its real flat wire shape. Same reason for the
    // move as GuiAttackScoreUpdate above (the GuiEventAudioTraxUpdate C2011 pair keeps
    // BrnGuiCache.cpp from including this header). Deleted rather than left to shadow it.
    class GuiEventDirectorSettings { public: BrnDirector::GameState::DirectorProfileData mDirectorProfileData;   /* DWARF h:4251 */ s32 GetEventType() const { return 475; } };  // id 475 size 4 (raw; size not GuiEvent-shaped)
    // id 314 size 12. X360 BrnGui::OdometerComponent::HandleDriveThruDiscovered (@0x8242C000)
    // proves the 12-byte record is three s32 words: the drive-thru type (switch selector, 5
    // cases 0..4), the total-of-type count, and the discovered-of-type count (read at +0/+4/+8).
    // Modelled as the raw-struct form (the payload does not carry a GuiEvent header -- its own
    // GetEventType() returns the id), per this header's modelling recipe; sizeof stays 12 and
    // GetEventType() stays 314, so the AddGuiEvent<T> instantiation is unaffected.
    class GuiEventDriveThruDiscovered
    {
    public:
        s32 meDriveThruType;    // +0x00 (switch selector: 0 junk yard, 1 gas, 2 body, 3 paint, 4 car park)
        s32 miNumTotal;         // +0x04
        s32 miNumDiscovered;    // +0x08
        s32 GetEventType() const { return 314; }
    };
    class GuiEventEnterEventStartLocation : public CgsGui::GuiEvent<166> { public: enum EEnterLeave { E_ENTERLEAVE_ENTER = 0, E_ENTERLEAVE_LEAVE = 1 }; EEnterLeave meEnterLeave; BrnGameState::LandmarkIndex mLandmarkIndex; };
    class GuiEventEnterLandmarkArea : public CgsGui::GuiEvent<165> { public: BrnGameState::LandmarkIndex mLandmarkIndex; };
    // GuiEventEventStateResponse (id 556) is owned by BrnGuiEventTypeDefs.h (DWARF Array<ProfileEvent,175> maEvents).
    class GuiEventFburnChallengeEveryPlayerStatus : public CgsGui::GuiEvent<581> { public: BrnGameState::GameStateModuleIO::FburnChallengeEveryPlayerStatusData mStatus; };  // id 581 size 2104 (opaque payload)
    class GuiEventFinishedModeResults : public CgsGui::GuiEvent<321> { public: };
    // DWARF BrnGuiEventTypeDefs.h:2470 `struct GuiEventGameCompleted : GuiEvent<307>` with the two bools of :2472 / :2473
    // (X360 id 309: CrashedHudState::UpdatePermenant 0x824812A0 tests byte 0 == 1 and byte 1 == 0 of the 2-byte record).
    struct GuiEventGameCompleted : public CgsGui::GuiEvent<309>
    {
        bool mbComplete;                  // h:2472
        bool mbCompletionSequenceShown;   // h:2473
    };
    class GuiEventGameCompletedOnline : public CgsGui::GuiEvent<310> { public: bool mbOneHundredPercentComplete; bool mbCompletionSequenceShown; };
    class GuiEventInviteComplete : public CgsGui::GuiEvent<132> { public: bool mbSuccess; };
    class GuiEventInviteFailed { public: union { u8 maData[4]; s32 meInviteFailedReason; }; s32 GetEventType() const { return 133; } };  // id 133 size 4; DWARF BrnGuiEventTypeDefs.h:5584 meInviteFailedReason (EInviteFailReason); BrnGuiModule reads maData
    class GuiEventJumpStarted : public CgsGui::GuiEvent<216> { public: CgsID mJumpId; };
    // The loaded live-revenge profile, by pointer (network -> GUI). The console record is the
    // one 4-byte pointer; it is native width here.
    class GuiEventLiveRevengeProfileData
    {
    public:
        BrnNetwork::LiveRevengeProfile* mpLiveRevengeProfile;   // +0x00
        s32 GetEventType() const { return 351; }
    };  // id 351 size 4 on the console
    // ARTIST posts the three ImageFileInfo records directly; the DecFIGS GuiEvent<354> base
    // has no data members. Keep the X360 id (359) and widen the record pointers on the host.
    class GuiEventLoadImageFiles : public CgsModule::Event
    {
    public:
        CgsGui::ImageFileInfo maImageFileInfo[3];
        s32 GetEventType() const { return 359; }
    };
    class GuiEventMedalUpdate : public CgsGui::GuiEvent<307> { public: u16 mu16NumGoldMedals; u16 mu16NumSilverMedals; u16 mu16NumBronzeMedals; u16 mu16NumGoldsToNextReward; };
    class GuiEventMiniMapSwitch : public CgsGui::GuiEvent<205> { public: bool mbVisible; };  // id 205 size 1; DWARF BrnGuiEventTypeDefs.h:2135 mbVisible
    class GuiEventMustFixCarFirst : public CgsGui::GuiEvent<552> { public: };
    // DWARF BrnGuiEventTypeDefs.h:2929; id 273 size 8.
    struct GuiEventNetworkLeftGame : public CgsGui::GuiEvent<273>
    {
        s32 meLeftGameReason;   // +0x00 (h:2932, BrnNetwork::ELeftGameReason)
        s32 meKickReason;       // +0x04 (h:2933, CgsNetwork::EKickReason)
    };
    // ARTIST 0x823CF4C8 queues the eight rows and live player count as one 456-byte payload.
    class GuiEventNetworkLobbyPlayerList : public CgsGui::GuiEvent<244>
    {
    public:
        BrnNetwork::BrnNetworkModuleIO::LobbyPlayerStatusData maPlayerLobbyInfo[8];
        s32 miNumberOfPlayers;
    };
    CGS_STATIC_ASSERT(offsetof(GuiEventNetworkLobbyPlayerList, miNumberOfPlayers) == 0x1C0,
                      "ARTIST lobby player count offset");
    CGS_STATIC_ASSERT(sizeof(GuiEventNetworkLobbyPlayerList) == 0x1C8,
                      "ARTIST lobby player list size");
    // ⭐ 2026-08-29 (map-world wave): TYPED, and the fork retired. This used to be an opaque
    // `u8 maData[8]` here AND a second, incompatible namespace-scope definition in
    // BrnNetworkPlayerImageRenderer.h:75 -- the pre-existing ODR fork three TUs record
    // (GameBridgeGameStateToX.cpp:56, GameBridgeGameStateToX_EventFlowGuiEvents.cpp:81,
    // BrnCrashNavIconRenderer_wK_01.cpp:83), and the reason no TU could include both that
    // renderer header and this one. The two leading fields are the ones the X360
    // NetworkPlayerImageRenderer::CopyTexture reads (+0x00 the transmitted NetworkTexture,
    // +0x04 the destination display slot); the console record is 8 bytes with 4-byte
    // pointers, and is native-width here, exactly like the producers'
    // GuiEventNetworkPlayerImageRecord in BrnLicenseComponent.cpp / BrnPhotoBoothComponent.cpp.
    class GuiEventNetworkPlayerImage
    {
    public:
        const CgsNetwork::NetworkTexture* mpTexture; // +0x00
        s32                         miTextureIndex; // +0x04
        s32 GetEventType() const { return 258; }
    };  // id 258 size 8 on X360 (4-byte pointer); native-width here
    // The two roster records carry the debug worst-case-HUD switches as static members; only
    // GuiDebugComponent::UpdateWorstCaseHUD writes them and the network bridge reads them.
    // DWARF BrnGuiEventTypeDefs.h:3036 (PlayerNameInfo h:3039, maPlayerNameInfo h:3045,
    // miNumPlayers h:3046). ARTIST's BridgeNetworkToGui (0x823E9518) stores a second count,
    // the interface's miTotalNumberPlayers, at +0xA4 and queues 168 bytes.
    class GuiEventNetworkPlayerList : public CgsGui::GuiEvent<243>
    {
    public:
        struct PlayerNameInfo
        {
            BrnNetwork::NetworkPlayerID mNetworkPlayerID;   // +0x00
            CgsNetwork::PlayerName      mPlayerName;        // +0x04
        };

        PlayerNameInfo maPlayerNameInfo[8];     // +0x00
        s32            miNumPlayers;            // +0xA0
        s32            miTotalNumberPlayers;    // +0xA4 (X360 only)
        static bool msbWorstCaseHudActive;
    };
    CGS_STATIC_ASSERT(sizeof(GuiEventNetworkPlayerList) == 168, "ARTIST AddGuiEvent size 168 (id 243)");
    // DWARF BrnGuiEventTypeDefs.h:3062. ARTIST keeps the count before the game name: Clear
    // (h:7518..7524, inlined at 0x823E9768..0x823E9790) zeroes +0x9C4, +0x9E8 and +0x9C0.
    class GuiEventNetworkPlayerStatus : public CgsGui::GuiEvent<245>
    {
    public:
        BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData maPlayerInfo[8];   // +0x000
        s32  miNumPlayers;           // +0x9C0
        char macGameName[36];        // +0x9C4
        bool mbLocalPlayerIsHost;    // +0x9E8
        static bool msbWorstCaseHudActive;
        static bool msbStatusSwitch;

        void Clear()
        {
            macGameName[0] = 0;
            mbLocalPlayerIsHost = false;
            miNumPlayers = 0;
            for (s32 liIndex = 0; liIndex < 8; ++liIndex)
            {
                maPlayerInfo[liIndex].Clear();
            }
        }
    };
    CGS_STATIC_ASSERT(sizeof(GuiEventNetworkPlayerStatus) == 2544, "ARTIST AddGuiEvent size 2544 (id 245)");
    // The roster row the player highlighted (GUI -> network). The network state manager reads
    // the player id at +0 and outputs that player's stats.
    struct GuiEventNetworkHighlightedPlayer
    {
        BrnNetwork::NetworkPlayerID mPlayerID;   // +0x00
        s32 GetEventType() const { return 247; }
    };
    // DWARF BrnGuiEventTypeDefs.h:2937; id 274 size 1.
    struct GuiEventNetworkPostGameProcessingFinished : public CgsGui::GuiEvent<274>
    {
        bool mbIsStillInGame;   // +0x00 (h:2940)
    };
    // id 279 size 2 (raw; size not GuiEvent-shaped). The two bytes GuiOverlaysDirector::
    // HandleShowFreeBurnIntroRequest reads: +0x00 the finished-online-event byte (return vs
    // enter wording), +0x01 the show byte (show an overlay vs wave the four online
    // transition overlays through their wait-finish).
    class GuiEventNetworkShowFreeBurnIntro
    {
    public:
        bool mbFinishedOnlineEvent;   // +0x00
        bool mbShow;                  // +0x01
        s32 GetEventType() const { return 279; }
    };
    // The online splash screen's state. The network state manager acts on FINISHED (2).
    class GuiEventNetworkSplashEvent
    {
    public:
        enum ESplashState
        {
            E_SPLASH_STATE_SHOW     = 0,
            E_SPLASH_STATE_STOP     = 1,
            E_SPLASH_STATE_FINISHED = 2,
            E_SPLASH_STATE_COUNT    = 3,
        };
        ESplashState meSplashState;   // +0x00
        s32 GetEventType() const { return 269; }
    };  // id 269 size 4
    // GuiEventOfflinePostEvent (id 289, size 192) MOVED to
    // GameSource/Gui/BrnGuiEventTypeDefs.h with its real nested OfflinePostEventData
    // shape. ⚠️ SAME AUTO-DERIVATION ERROR AS GuiEventPrepareForModeStart ABOVE: the
    // shell that stood here read the 192-byte record as "12-byte GuiEvent<289> header +
    // 180 payload". The 192 bytes ARE the payload. Two independent measurements say so
    // -- InstantResultsState::HandleIncomingEvents @0x824DBAD8 case 64 memcpys exactly
    // 192 bytes into its mResults member, and that member ends exactly where the next
    // one (mpcAnimatingComponentName @+0x2338) begins, 192 bytes after its own +0x2278.
    // Deleted rather than left to shadow the real home.
    // DWARF BrnGuiEventTypeDefs.h:6462 (GuiEvent<123> on the PS3; +2 here): the three answers the account service stored
    // (h:6464..:6466). CrashNavAccountManagement::HandleAccountSettings (ARTIST 0x824CE340) copies them to the row bools.
    struct GuiEventOnlineAccountSettings : public CgsGui::GuiEvent<125>
    {
        bool mbAgreeToShareInfoEA;          // +0x00
        bool mbAgreeToShareInfoPartners;    // +0x01
        bool mbTelemetryEnable;             // +0x02
    };  // id 125 size 3
    CGS_STATIC_ASSERT((sizeof(GuiEventOnlineAccountSettings) == 3), "GuiEventOnlineAccountSettings is three bytes");
    class GuiEventOnlineNumFriendsCount { public: union { u8 maData[4]; s32 miFriendCount; }; s32 GetEventType() const { return 101; } };  // id 101 size 4; DWARF BrnGuiEventTypeDefs.h:610 miFriendCount
    // DWARF BrnGuiEventTypeDefs.h:2355 (OnlineScalp h:2357..2360, maOnlineScalps h:2363, miNumScalpsWon h:2364); id 319 size 68.
    class GuiEventOnlinePostEventScalps : public CgsGui::GuiEvent<319>
    {
    public:
        struct OnlineScalp
        {
            EActiveRaceCarIndex meAggressorActiveRaceCarIndex;   // +0x00
            EActiveRaceCarIndex meVictimActiveRaceCarIndex;      // +0x04
        };

        OnlineScalp maOnlineScalps[8];   // +0x00
        s32         miNumScalpsWon;      // +0x40
    };
    // ARTIST 0x823CF9D0: raw 672-byte payload. DecFIGS supplies member names.
    class GuiEventOnlineReceiveFriendInfo
    {
    public:
        BrnNetwork::BrnNetworkModuleIO::BuddyInformation mBuddyInformation[5];
        s32 miNumberOfBuddiesInEvent;
        s32 miIndexOfFirstBuddyInFullBuddyList;
        bool mbConnected;
        s32 GetEventType() const { return 102; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventOnlineReceiveFriendInfo) == 672), "friend batch payload");
    class GuiEventOnlineTimeout : public CgsGui::GuiEvent<108> { public: f32 mfTimeLeft; };  // id 108 size 4; DWARF BrnGuiEventTypeDefs.h:649 mfTimeLeft
    class GuiEventPlayerReachedRoadRageTarget : public CgsGui::GuiEvent<168> { public: };
    // GuiEventPreRaceMessages159 is the canonical1744-byte raw payload above.
    class GuiEventPrepareForInvite : public CgsGui::GuiEvent<128> { public: bool mbIsLocalUserChangeNeeded; };
    // [A9 mode-type arm 2026-08-27] GuiEventPrepareForModeStart (id 93) has been RECOVERED and
    // now lives in BrnGuiEventTypeDefs.h with its real flat wire shape (the opaque
    // `GuiEvent<93> + u8[140]` shell that stood here read the 152-byte record as "12-byte
    // GuiEvent header + 140 payload"; the 152 bytes ARE the payload -- GuiCache::RecEvent's
    // case-93 arm @0x8250E7E0 reads the 8-byte pursued-car id straight off `ld 0(payload)`).
    // Same reason for the move as GuiAttackScoreUpdate / GuiEventCurrentStatus above:
    // GuiCache::RecEvent, its consumer, cannot include THIS header (the
    // GuiEventAudioTraxUpdate C2011 pair). Deleted rather than left to shadow the real home.
    class GuiEventPreraceTrigger { public: f32 mfMessageDuration;   /* DWARF h:1643 */ s32 GetEventType() const { return 160; } };  // id 160 size 4 (raw; size not GuiEvent-shaped)
    // GuiEventProgressionProfileData (id 350, size 12) MOVED to
    // GameSource/Gui/BrnGuiEventTypeDefs.h with its real field shape
    // { BrnProgression::Profile*, const BrnProgression::ProgressionData*, bool } --
    // the auto-derived shell here read the attested record size 12 as "GuiEvent<350>
    // header, no payload", but the X360 producer (GameBridgeGameStateToX case 193
    // @0x823EBBA4) fills all 12 bytes with payload. Do not re-add it here.
    // Race-distance records are owned by BrnGuiEventTypeDefs.h.

    // Collision-world event493 is owned by BrnGuiEventTypeDefs.h.
    class GuiEventReturnDistrict : public CgsGui::GuiEvent<196> { public: BrnWorld::ECounty meCounty; BrnWorld::EDistrict meDistrict; };

    // Rivalry response records are plain X360 wire records, not 12-byte CgsGui::GuiEvent headers.
    // ARTIST case 189 writes the first CgsID at byte 0 and AddGuiEvent<GuiEventRivalInfoResponse>
    // posts the whole 32-byte record as (GUI id 444, size 32).
    class GuiEventRivalInfoResponse : public CgsModule::Event
    {
    public:
        CgsID             mRivalId;          // +0x00 (`ld` from action +0x00)
        CgsID             mCarId;            // +0x08 (`ld` from action +0x08)
        BrnWorld::ECounty meCountyIndex;     // +0x10 (`lwz` from action +0x10)
        s32               miRaceWins;        // +0x14 (`lwz` from action +0x14)
        s8                miProgressStatus;  // +0x18 (`lbz` from action +0x18)

        s32 GetEventType() const { return 444; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventRivalInfoResponse) == 32), "ARTIST AddGuiEvent id 444 size 32");
    CGS_STATIC_ASSERT((offsetof(GuiEventRivalInfoResponse, mRivalId) == 0x00), "id 444 rival id @+0x00");
    CGS_STATIC_ASSERT((offsetof(GuiEventRivalInfoResponse, mCarId) == 0x08), "id 444 car id @+0x08");
    CGS_STATIC_ASSERT((offsetof(GuiEventRivalInfoResponse, meCountyIndex) == 0x10), "id 444 county @+0x10");
    CGS_STATIC_ASSERT((offsetof(GuiEventRivalInfoResponse, miRaceWins) == 0x14), "id 444 race wins @+0x14");
    CGS_STATIC_ASSERT((offsetof(GuiEventRivalInfoResponse, miProgressStatus) == 0x18), "id 444 progress @+0x18");

    // ARTIST case 188 sets this cap with the count assert and then still loops the supplied count.
    // DecFIGS names KI_MAX_NUM_RIVALS_IN_EVENT; the X360 writes pin the wire offsets and types.
    class GuiEventRivalryFullInfoResponse : public CgsModule::Event
    {
    public:
        static const s32 KI_MAX_NUM_RIVALS_IN_EVENT = 34;

        CgsID maRivalIds[KI_MAX_NUM_RIVALS_IN_EVENT];          // +0x000, 34 x 8
        CgsID maRivalCarIds[KI_MAX_NUM_RIVALS_IN_EVENT];       // +0x110, 34 x 8
        s32   miRivalsReturned;                                // +0x220
        s32   maRivalryStatus[KI_MAX_NUM_RIVALS_IN_EVENT];     // +0x224, 34 x 4

        s32 GetEventType() const { return 442; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventRivalryFullInfoResponse) == 688), "ARTIST AddGuiEvent id 442 size 688");
    CGS_STATIC_ASSERT((offsetof(GuiEventRivalryFullInfoResponse, maRivalIds) == 0x000), "id 442 rival ids @+0x000");
    CGS_STATIC_ASSERT((offsetof(GuiEventRivalryFullInfoResponse, maRivalCarIds) == 0x110), "id 442 car ids @+0x110");
    CGS_STATIC_ASSERT((offsetof(GuiEventRivalryFullInfoResponse, miRivalsReturned) == 0x220), "id 442 count @+0x220");
    CGS_STATIC_ASSERT((offsetof(GuiEventRivalryFullInfoResponse, maRivalryStatus) == 0x224), "id 442 statuses @+0x224");
    class GuiEventRoadRagePlayerDamage : public CgsGui::GuiEvent<348> { public: f32 mfHowCloseToTotalled; bool mbOneMoreCrashToTotalled; bool mbPlayerTotalled; };
    class GuiEventRoadRageTimeExtended : public CgsGui::GuiEvent<427> { public: u32 muExtensiontime; };
    // [road-rules GUI wave 2026-09-25] GuiEventRoadRuleBatchDataResponse (344),
    // GuiEventRoadRuleBegin (335), GuiEventRoadRuleChangeMode (343), GuiEventRoadRuleNewRulers
    // (346), GuiEventRoadRuleTickerScoreResponse (345), GuiEventRoadRuleUpdate (338) and
    // GuiEventSetRoadRuleScoreMode (330) have been RECOVERED and now live, flat and with their
    // debug-information member names, in BrnGuiEventTypeDefs.h beside the rest of the road-rule
    // family (GuiCache::RecEvent consumes three of them and cannot include this header). The
    // opaque placeholders that stood here were DELETED rather than left to shadow them.

    // GuiEventRoadRuleEnd (id 336): NO placeholder here -- UPGRADED to the real
    // hand-reconstructed home in BrnGuiEventTypeDefs.h (HUD H2 2026-08-25; named
    // fields, X360-attested). A placeholder must never shadow a real home (C2011).
    class GuiEventRoadRuleLeave : public CgsGui::GuiEvent<340> { public: CgsID mRoadId; bool mbChallenge; u8 maPad[7]; };  // id 340 size 16; DWARF BrnGuiEventTypeDefs.h:1209 mRoadId / :1210 mbChallenge (the record is 16 bytes: ARTIST 0x8247F610 reads the id as one `ld`)
    // GuiEventRoadRuleUpdateTargetScores (id 339): NO placeholder here -- UPGRADED to
    // the real hand-reconstructed home in BrnGuiEventTypeDefs.h (HUD H2 2026-08-25).
    // GuiEventRunFsm: NO placeholder here -- the real hand-reconstructed home is
    // BrnGuiEventTypeDefs.h (named fields, derives from CgsModule::Event). A placeholder
    // must never shadow a real home; defining both made every TU that includes both
    // headers a hard C2011 (it already broke two committed files before wave I hit it).
    // ARTIST action294 routes to GUI358; AddGuiEvent @0x823D80F0 posts 358/16 on X360.
    // GuiModule::Update forwards the direct image-file record to AutosaveProfile, whose
    // ImageFileInfo consumer reads the trailing word as its corrupt flag.
    class GuiEventSaveImageFileAndAutosave
    {
    public:
        CgsGui::ImageFileInfo mImageFileInfo;
        s32 GetEventType() const { return 358; }
    };
    // [E1 event-status wave 2026-08-26] GuiEventScoreUpdate (id 424) has been RECOVERED and
    // now lives in BrnGuiEventTypeDefs.h with its real flat wire shape. Same reason for the
    // move as GuiAttackScoreUpdate above. Deleted rather than left to shadow it.
    class GuiEventScoreboardDownloadedChallengeable : public CgsGui::GuiEvent<123> { public: CgsNetwork::PlayerName mPlayerName; };  // id 123 size 16 (opaque payload)
    // DWARF BrnGuiEventTypeDefs.h:690. ARTIST keeps the count first (0x823E11C4) and room for 15 names (0x823E11C0).
    class GuiEventScoreboardResponseCategoryEvent : public CgsGui::GuiEvent<116>
    {
    public:
        static const s32 KI_MAX_CATEGORIES             = 15;
        static const s32 KI_SINGLE_CATEGORY_MAX_LENGTH = 31;

        s32  miNumberOfCategories;                                               // +0x000
        char maacCategories[KI_MAX_CATEGORIES][KI_SINGLE_CATEGORY_MAX_LENGTH];   // +0x004
    };
    CGS_STATIC_ASSERT(sizeof(GuiEventScoreboardResponseCategoryEvent) == 472, "ARTIST AddGuiEvent size 472 (id 116)");
    class GuiEventScoreboardResponseEvScoreTarget : public CgsGui::GuiEvent<122> { public: CgsNetwork::PlayerName mPlayerName; bool mbRemoved; };  // id 122 size 17 (raw; size not GuiEvent-shaped)
    // DWARF BrnGuiEventTypeDefs.h:703; the count first (0x823E1098).
    class GuiEventScoreboardResponseIndexEvent : public CgsGui::GuiEvent<117>
    {
    public:
        static const s32 KI_MAX_INDEXES             = 10;
        static const s32 KI_SINGLE_INDEX_MAX_LENGTH = 31;

        s32  miNumberOfIndexes;                                         // +0x000
        char maacIndexes[KI_MAX_INDEXES][KI_SINGLE_INDEX_MAX_LENGTH];   // +0x004
    };
    CGS_STATIC_ASSERT(sizeof(GuiEventScoreboardResponseIndexEvent) == 316, "ARTIST AddGuiEvent size 316 (id 117)");
    // DWARF BrnGuiEventTypeDefs.h:730; id 119 size 2924.
    struct GuiEventScoreboardResponseTableEvent : public CgsGui::GuiEvent<119>
    {
        BrnNetwork::Scoreboard mScoreboard;   // +0x000 (h:733)
    };
    CGS_STATIC_ASSERT(sizeof(GuiEventScoreboardResponseTableEvent) == 2924, "ARTIST AddGuiEvent size 2924 (id 119)");
    // DWARF BrnGuiEventTypeDefs.h:716; the count first (0x823E0F5C), and a second byte after mbPerRoadLeaderboard that
    // the network bridge copies from the heading list's +0x807 (0x823E1080..0x823E1084).
    class GuiEventScoreboardResponseVariationEvent : public CgsGui::GuiEvent<118>
    {
    public:
        static const s32 KI_MAX_VARIATIONS             = 66;
        static const s32 KI_SINGLE_VARIATION_MAX_LENGTH = 31;

        s32  miNumberOfVariations;                                               // +0x000
        char maacVariations[KI_MAX_VARIATIONS][KI_SINGLE_VARIATION_MAX_LENGTH];   // +0x004
        bool mbPerRoadLeaderboard;                                               // +0x802
        bool mb803;                                                              // +0x803 (X360 only; unnamed)
    };
    CGS_STATIC_ASSERT(sizeof(GuiEventScoreboardResponseVariationEvent) == 2052, "ARTIST AddGuiEvent size 2052 (id 118)");
    class GuiEventShowFreeburnChallenge { public: CgsID mChallengeID; s32 GetEventType() const { return 582; } };  // id 582 size 8; DWARF BrnGuiEventTypeDefs.h:5560 mChallengeID
    // DWARF BrnGuiEventTypeDefs.h:1528..1530: GuiEvent<146> on PS3; id 148 on the X360
    // (OutputInternalState<GuiEventShowHideHud> @0x82493C98 `li r11, 0x94`).
    struct GuiEventShowHideHud : public CgsGui::GuiEvent<148>
    {
        bool mbShow;   // h:1530
    };
    // GuiEventSpecificPresetRaces is owned by BrnGuiEventTypeDefs.h.
    // ⭐⭐⭐ [pause-stats wave 2026-08-29] GuiEventStatsResponse (id 436, 432 bytes) has been
    // RECOVERED and now lives in GameSource/Gui/Events/BrnGuiEventStatsResponse.h with its real
    // DWARF member names (BrnGuiEventTypeDefs.h:4950..:5056). The opaque
    // `GuiEvent<436> + u8[420]` shell that stood here was DELETED rather than left to shadow the
    // real home -- the GuiEventUpdateEventStarts / GuiEventUpdateHud precedent below. Its
    // 12-byte-header assumption was harmless only because both consumers read the record through
    // a byte cursor off the object base; a named field would have been 12 bytes out.
    // This header now #includes that home (see the top), so every existing consumer of the NAME
    // keeps compiling unchanged.
    // id 322 size 12 (AddGuiEvent 0x823D2380 `li r6,0xC`); members DWARF BrnGuiEventTypeDefs.h:1023..1026
    // (PS3 numbers it GuiEvent<320>). GuiCache::RecEvent 322 reads the +0x04 word.
    class GuiEventStopMode : public CgsGui::GuiEvent<322>
    {
    public:
        s32  meStoppedGameModeType;    // +0x00 (GameStateModuleIO::EGameModeType)
        s32  miNumConsecutiveLosses;   // +0x04
        bool mbHasAborted;             // +0x08
        bool mbIsLastRound;            // +0x09
        bool mbAbortDueToDisconnects;  // +0x0A (DWARF BrnGuiEventTypeDefs.h:1027)
    };
    // [gateui] GuiEventStuntAllComplete (id 220) and GuiEventStuntInfo (id 217) have been
    // RECOVERED and now live in BrnGuiEventTypeDefs.h with their real DWARF fields
    // (:4538 / :4515). Their consumers -- HandleStuntsComplete @0x8251F7E8 and
    // HandleStuntInfo @0x8251F650 -- read named words straight off the queued record.
    class GuiEventSuperJumpFailed : public CgsGui::GuiEvent<549> { public: };
    // DWARF BrnGuiEventTypeDefs.h:299..302: GuiEvent<521> on PS3; id 536 on the X360
    // (AddGuiEvent<GuiEventTickerClearMessages> @0x823D2718).
    // DWARF BrnGuiEventTypeDefs.h:292..294: GuiEvent<520> on PS3; id 535 on the X360 (0x82468B78 reads the one float).
    struct GuiEventTickerSetYPos : public CgsGui::GuiEvent<535>
    {
        f32 mfNewYPos;   // h:294
    };
    struct GuiEventTickerClearMessages : public CgsGui::GuiEvent<536>
    {
        bool mbForceFadeOut;              // h:301
        bool mbDeleteChallengeMessages;   // h:302
    };
    // ARTIST 0x823A6940 / 0x82436C40: raw 2072-byte payload, types precede strings.
    // DecFIGS names the fields; ARTIST doubles the old 256-byte strings to 512.
    class GuiEventTickerCustomMessage
    {
    public:
        // DWARF BrnGuiEventTypeDefs.h:313.
        enum EStringType
        {
            E_STRINGTYPE_NONE     = 0,
            E_STRINGTYPE_TEXT     = 1,
            E_STRINGTYPE_STRINGID = 2,
            E_STRINGTYPE_NUM      = 3,
        };

        // DWARF BrnGuiEventTypeDefs.h:310 (the string count); :311 KI_MAX_CUSTOMMESSAGE_LENGTH is 256
        // in the PS3 dump and 512 in ARTIST (0x823A6990 cmpwi 4; slwi 9 at 0x823A69E8).
        static const s32 KI_MAX_NUM_STRINGS = 4;
        static const s32 KI_MAX_CUSTOMMESSAGE_LENGTH = 512;

        s32 maeStringTypes[4];
        char macMessageStrings[4][512];
        s8 mi8NumStrings;
        bool mbLoopMessage, mbTrainingMessage, mbAllowDuplicates, mbIsChallengeMessage;
        s32 GetEventType() const { return 537; }
        // The stores follow ARTIST's order (QuickCustomCreate::UpdateGetCache 0x824A16FC..0x824A1720): the count and the
        // four flags first, then the 2048-byte string block cleared (memset), then the 16-byte type array.
        void Construct(bool loop, bool training, bool duplicates, bool challenge)
        {
            mbLoopMessage = loop; mbTrainingMessage = training;
            mbAllowDuplicates = duplicates; mbIsChallengeMessage = challenge;
            mi8NumStrings = 0;
            std::memset(macMessageStrings, 0, sizeof(macMessageStrings));
            std::memset(maeStringTypes, 0, sizeof(maeStringTypes));
        }
        void AddString(const char* text, s32 type)
        {
            // ARTIST 0x823A6940: three separate asserts at the header's lines 390 / 391 / 392
            // (li r5, 0x186 / 0x187 / 0x188; path 0x82035748), the count tested as a signed byte.
            CGS_ASSERT_AT(mi8NumStrings >= 0, "mi8NumStrings >= 0", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 390);
            CGS_ASSERT_AT(mi8NumStrings < KI_MAX_NUM_STRINGS, "mi8NumStrings < KI_MAX_NUM_STRINGS",
                          CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 391);
            CGS_ASSERT_AT(text != 0, "lpString", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 392);
            std::strncpy(macMessageStrings[mi8NumStrings], text, 512);
            maeStringTypes[mi8NumStrings++] = type;
        }
        // DWARF BrnGuiEventTypeDefs.h:335..352 (PS3 returns the string on :412). RecvEvent's arm 0x82468C7C expands them all.
        s8 GetNumStrings() const { return mi8NumStrings; }
        const char* GetString(s32 liIndex, EStringType* lpeStringType) const
        {
            *lpeStringType = static_cast<EStringType>(maeStringTypes[liIndex]);
            return macMessageStrings[liIndex];
        }
        bool GetLoopMessage() const { return mbLoopMessage; }
        bool GetTrainingMessage() const { return mbTrainingMessage; }
        bool GetChallengeMessage() const { return mbIsChallengeMessage; }
        bool GetAllowDuplicates() const { return mbAllowDuplicates; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventTickerCustomMessage) == 2072), "ARTIST ticker payload");
    class GuiEventTimeUp : public CgsGui::GuiEvent<550> { public: bool mbIsPositive; };
    class GuiEventToggleChangeCarMessage { public: u8 maData[1]; s32 GetEventType() const { return 540; } };  // id 540 size 1 (raw; size not GuiEvent-shaped)
    class GuiEventTogglePictureParadise { public: union { u8 maData[1]; bool mbShow; }; s32 GetEventType() const { return 222; } };  // id 222 size 1; DWARF BrnGuiEventTypeDefs.h:2113 mbShow (maData stays for the producers)
    class GuiEventTriggerOnlinePostEvent : public CgsGui::GuiEvent<320> { public: bool mbTimedOut; };
    class GuiEventUpdateEventCountdown : public CgsGui::GuiEvent<234> { public: enum ECountdownProgress { E_GUI_EVENT_COUNTDOWN_ZERO = 0, E_GUI_EVENT_COUNTDOWN_ONE = 1, E_GUI_EVENT_COUNTDOWN_TWO = 2, E_GUI_EVENT_COUNTDOWN_THREE = 3, E_GUI_EVENT_COUNTDOWN_FOUR = 4, E_GUI_EVENT_COUNTDOWN_FIVE = 5, E_GUI_EVENT_COUNTDOWN_SIX = 6, E_GUI_EVENT_COUNTDOWN_SEVEN = 7, E_GUI_EVENT_COUNTDOWN_EIGHT = 8, E_GUI_EVENT_COUNTDOWN_NINE = 9 }; ECountdownProgress meEventCountdownStage; };
    // [event-starts producer wave 2026-08-27] GuiEventUpdateEventStarts (id 203) has been
    // RECOVERED and now lives in BrnGuiEventTypeDefs.h as the real record -- the queued 8416
    // bytes ARE a BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface, with NO
    // GuiEvent header in front of them (the producer memcpys the interface onto a bare local
    // and AddGuiEvent queues it from offset 0; see that header for the asm). The opaque
    // `GuiEvent<203> + u8[8404]` shell that stood here was DELETED rather than left to shadow
    // the real home -- its 12-byte-header assumption would have put the array 12 bytes out
    // while still matching the size literal. Moved for the same include reason as
    // GuiAttackScoreUpdate above: the consumer is GuiCache::RecEvent.
    // [hud H3b tracking slice 2026-08-25] GuiEventUpdateHud (147) has been RECOVERED and
    // now lives in BrnGuiEventTypeDefs.h with its real X360 record shape (the raw
    // {speed, rpm, gear} words). The opaque GuiEvent<147> shell that stood here was
    // DELETED rather than left to shadow it (the GuiPowerParkResult precedent below).
    // [FX-FLOW 2026-09-24] GuiFinishRaceEvent (372) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its DWARF fields (:3892 {meActiveRaceCarIndex, meFinishType},
    // 8 bytes). The opaque u8[8] placeholder that stood here was DELETED rather than left to
    // shadow it.
    class GuiGameModeStarted : public CgsGui::GuiEvent<237> { public: CgsID mDestinationLandmarkID; BrnGameState::GameStateModuleIO::EGameModeType meGameMode; };  // the X360 stores the landmark first (0x823EBD48)
    class GuiGamePausedEvent : public CgsGui::GuiEvent<505> { public: s32 mbpad; bool mbGamePaused; };
    // [gateui r3] GuiHUDMessageBHRRunnerCrashed (id 455) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its real DWARF field set (DWARF :6218, sizeof 8).
    // The opaque placeholder that stood here was DELETED rather than left to shadow it.
    // [gateui] GuiHUDMessageComboPerformed (430), GuiHUDMessageCrushCombo (401),
    // GuiHUDMessageShowtimeMultiplier (399) and GuiHUDMessageSignSmashed (400) have been
    // RECOVERED and now live in BrnGuiEventTypeDefs.h with their real DWARF fields
    // (:6170 / :6199 / :5343 / :6194). Their four handlers read named words off the record.
    class GuiHUDMessageStuntTimeUp : public CgsGui::GuiEvent<431> { public: };
    // [boost-msg wave] RECOVERED (was the opaque GuiEvent<394>+u8[12] shell). DWARF
    // BrnGuiEventTypeDefs.h:4563 (:4565..:4570) names the fields; the wire is RAW -- pinned by
    // AddGuiEvent<GuiHitVehicleEvent> @0x823D9680 -> AddEvent(q, ev, 394, 24) and
    // BoostMessageManager::RecvEvent case 394 (@0x82420C34: category at +0x08, the score the
    // +0x0C base + +0x10 chain-bonus sum).
    class GuiHitVehicleEvent
    {
    public:
        BrnTraffic::VehicleClass          meVehicleClass;         // +0x00
        s32                               miVehicleClassTotalHit; // +0x04
        BrnTraffic::VehicleScoreCategory  meVehicleScoreCategory; // +0x08
        s32                               miVehicleBaseScore;     // +0x0C
        s32                               miVehicleChainBonus;    // +0x10
        u16                               muVehicleIndex;         // +0x14
        u16                               maPad16;                // +0x16 trailing pad to 24

        s32 GetEventType() const { return 394; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiHitVehicleEvent) == 24), "X360 AddGuiEvent size 24 (id 394)");
    // ImageGalleryState::UpdateRunning reads ids 518/520/522 as payloads from offset 0.
    // ARTIST 0x823E9CE0 copies the action fields into the same byte offsets before posting:
    // action 290 -> 518 (48 bytes), 291 -> 520 (8 bytes), and 292 -> 522 (16 bytes).
    // This X360 evidence overrides the older DecFIGS GuiEvent<N> base spelling for 518/522.
    class GuiImageGalleryCollectedCountEvent : public CgsModule::Event
    {
    public:
        BrnGameState::GameStateModuleIO::EImageGalleryType meImageGalleryImageType; // +0x00
        s32                                                 miCollectedCount;        // +0x04
        s32 GetEventType() const { return 520; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiImageGalleryCollectedCountEvent) == 8), "id 520 is an 8-byte flat payload");

    class GuiImageGalleryCollectedDataEvent : public CgsModule::Event
    {
    public:
        BrnGameState::GameStateModuleIO::EImageGalleryType meImageGalleryImageType; // +0x00
        // DWARF h:6239 declares FastBitArray<30> (PS3); ARTIST's inlined IsBitSet in HandleCollectedDataEvent streams
        // "max bits: 20" (0x8248B900 li r5,0x14) and its loop runs to 20.
        CgsContainers::FastBitArray<20>                    mActiveBitArray;          // +0x08
        s32 GetEventType() const { return 522; }
    };
    CGS_STATIC_ASSERT((offsetof(GuiImageGalleryCollectedDataEvent, mActiveBitArray) == 8),
                  "id 522 bit array starts at +0x08");
    CGS_STATIC_ASSERT((sizeof(GuiImageGalleryCollectedDataEvent) == 16), "id 522 is a 16-byte flat payload");

    class GuiImageGalleryImageInfoEvent : public CgsModule::Event
    {
    public:
        CgsSystem::DateAndTime mCaptureDate;    // +0x00 (12)
        BrnWorld::WorldRegion  mWorldRegion;    // +0x0C (8)
        s32                    miNumCaptures;   // +0x14
        s32                    miSlotIndex;     // +0x18
        CgsNetwork::PlayerName mPlayerName;     // +0x1C (16)
        bool                   mbLocked;        // +0x2C
        bool                   mbHasDeleted;    // +0x2D
        s32 GetEventType() const { return 518; }
    };
    CGS_STATIC_ASSERT((offsetof(GuiImageGalleryImageInfoEvent, mCaptureDate) == 0x00), "id 518 date@0x00");
    CGS_STATIC_ASSERT((offsetof(GuiImageGalleryImageInfoEvent, mWorldRegion) == 0x0C), "id 518 region@0x0C");
    CGS_STATIC_ASSERT((offsetof(GuiImageGalleryImageInfoEvent, miNumCaptures) == 0x14), "id 518 count@0x14");
    CGS_STATIC_ASSERT((offsetof(GuiImageGalleryImageInfoEvent, miSlotIndex) == 0x18), "id 518 slot@0x18");
    CGS_STATIC_ASSERT((offsetof(GuiImageGalleryImageInfoEvent, mPlayerName) == 0x1C), "id 518 player@0x1C");
    CGS_STATIC_ASSERT((offsetof(GuiImageGalleryImageInfoEvent, mbLocked) == 0x2C), "id 518 locked@0x2C");
    CGS_STATIC_ASSERT((offsetof(GuiImageGalleryImageInfoEvent, mbHasDeleted) == 0x2D), "id 518 deleted@0x2D");
    CGS_STATIC_ASSERT((sizeof(GuiImageGalleryImageInfoEvent) == 0x30), "id 518 is a 48-byte flat payload");
    // [boost-msg wave] RECOVERED: DWARF BrnGuiEventTypeDefs.h:4460 {mfCumulativeAirTime,
    // mfCurrentJumpAirTime}; the manager's RecvEvent case 387 latches the CURRENT jump time
    // from +0x04 (@0x82420BB8).
    class GuiInAirEvent
    {
    public:
        f32 mfCumulativeAirTime;   // +0x00
        f32 mfCurrentJumpAirTime;  // +0x04

        s32 GetEventType() const { return 387; }
    };  // id 387 size 8
    // [gateui r3] GuiInEventFinisher (id 423) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its real DWARF field set (DWARF :5651, sizeof 8).
    // The opaque placeholder that stood here was DELETED rather than left to shadow it.
    // [gateui r3] GuiInEventLeaderSplit (id 420) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its real DWARF field set (DWARF :5618, sizeof 24).
    // The opaque placeholder that stood here was DELETED rather than left to shadow it.
    class GuiInEventNeckAndNeck : public CgsGui::GuiEvent<421> { public: };
    // [FX-FLOW 2026-09-24] GuiInEventRivalProgress (id 422) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its DWARF fields (:4788 {mRivalID, mLandmarkID,
    // meRivalActiveRaceCarIndex}, 24 bytes, flat). The GuiEvent<422> + u8[12] shell that stood
    // here was DELETED rather than left to shadow it.
    // [boost-msg wave] RECOVERED (was the opaque GuiEvent<391>+u8[12] shell). DWARF
    // BrnGuiEventTypeDefs.h:4433 (:4435..:4441); RAW wire pinned by AddGuiEvent @0x823D2940
    // -> AddEvent(q, ev, 391, 24) and HandleOnInProgressStunt @0x82411C70 reading the mask at
    // +0x00, the air-spin angle at +0x08 and the handbrake angle at +0x0C.
    class GuiInProgressStuntEvent
    {
    public:
        u32 muStuntActionInProgress;            // +0x00 (bit1 air spin, bit2 handbrake turn)
        f32 mfInProgressBarrelRollAngle;        // +0x04
        f32 mfInProgressAirSpinAngle;           // +0x08 (radians; the handler converts x57.29578)
        f32 mfInProgressHandbreakTurnAngle;     // +0x0C (degrees)
        f32 mfInProgressDriftTime;              // +0x10
        f32 mfInProgressDriftDistance;          // +0x14

        s32 GetEventType() const { return 391; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiInProgressStuntEvent) == 24), "X360 AddGuiEvent size 24 (id 391)");
    class GuiLastBlueTeamMemberEvent : public CgsGui::GuiEvent<452> { public: };
    // [gateui] GuiLeaderPassedKMBoundaryEvent (449) and GuiLeaderPassedMileBoundaryEvent
    // (448) have been RECOVERED and now live in BrnGuiEventTypeDefs.h as
    // { EActiveRaceCarIndex, f32 metres } (DWARF :6136 / :6126).
    class GuiLeaptVehicleEvent { public: u8 maData[1]; s32 GetEventType() const { return 393; } };  // id 393 size 1 (raw; size not GuiEvent-shaped)
    class GuiLocalPlayerEliminatedEvent : public CgsGui::GuiEvent<451> { public: };
    // [boost-msg wave] RECOVERED: DWARF BrnGuiEventTypeDefs.h:4392 {miCount,
    // meNearMissType}. The manager's RecvEvent case 384 reads both words and treats
    // NEAR_MISS_TYPE 2/3 (the two crash-escape flavours) as "crash escape" (@0x82420BF0).
    class GuiNearMissEvent
    {
    public:
        s32                    miCount;         // +0x00 running near-miss chain count
        BrnWorld::ENearMissType meNearMissType;  // +0x04 (2/3 = crash-escape variants)

        s32 GetEventType() const { return 384; }
    };  // id 384 size 8
    class GuiNetworkLastStunRunEvent : public CgsGui::GuiEvent<490> { public: };  // id 490 size 1 (unwritten marker)
    // ARTIST cases 266..268 write these exact 10 payload bytes at +0/+4/+8/+9; the final two
    // bytes are in the 12-byte AddEvent record but are not written. These fields match the
    // existing HudMessageAnalyzer receiver structs in BrnGuiEventTypeDefs.h.
    class GuiNetworkStuntRunEliminationEvent
    {
    public:
        s32 mbIsLocalPlayer;
        s32 mPlayerId;
        bool mbIsTeammate;
        bool mbIsLastPlayer;
        u8 mau8UnwrittenTail[2];
        s32 GetEventType() const { return 487; }
    };
    class GuiNetworkStuntRunLeadingEvent
    {
    public:
        s32 mbIsLocalPlayer;
        s32 mPlayerId;
        bool mbIsTeammate;
        bool mbIsLastPlayer;
        u8 mau8UnwrittenTail[2];
        s32 GetEventType() const { return 488; }
    };
    class GuiNetworkStuntRunVictoryEvent
    {
    public:
        s32 mbIsLocalPlayer;
        s32 mPlayerId;
        bool mbIsTeammate;
        bool mbIsLastPlayer;
        u8 mau8UnwrittenTail[2];
        s32 GetEventType() const { return 489; }
    };
    // Cases 270/271 write the score/time message triple; the action-270 score and action-271
    // 30-second time threshold become {player id, message kind, integer value} for GUI 491.
    class GuiNetworkSuntRunInfoMessageEvent
    {
    public:
        s32 mPlayerId;
        s32 meMessageType;
        s32 miValue;
        s32 GetEventType() const { return 491; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiNetworkStuntRunEliminationEvent) == 12 &&
                  sizeof(GuiNetworkStuntRunLeadingEvent) == 12 &&
                  sizeof(GuiNetworkStuntRunVictoryEvent) == 12),
                  "ARTIST GUI 487..489 records are 12 bytes with two unwritten tail bytes");
    CGS_STATIC_ASSERT((sizeof(GuiNetworkSuntRunInfoMessageEvent) == 12),
                  "ARTIST GUI 491 message record is three words");
    // [boost-msg wave] RECOVERED: DWARF BrnGuiEventTypeDefs.h:4472 {f32 mfDistance};
    // RecvEvent case 388 latches it with a single float load (@0x82420B38).
    class GuiOncomingEvent { public: f32 mfDistance; s32 GetEventType() const { return 388; } };  // id 388 size 4
    // DWARF BrnGuiEventTypeDefs.h:5911; id 563 size 8.
    struct GuiOnlineCarStatusEvent : public CgsGui::GuiEvent<563>
    {
        EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00 (h:5913)
        bool                mbInCarSelect;          // +0x04 (h:5914)
    };
    // [FX-FLOW 2026-09-24] GuiOvertakeEvent (371) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its DWARF fields (:3875 {meActiveRaceCarIndex, muNewPosition},
    // 8 bytes). The opaque u8[8] placeholder that stood here was DELETED rather than left to
    // shadow it.
    // [boost-msg wave] NEW HOME (no committed record existed). DWARF
    // BrnGuiEventTypeDefs.h:4369 {CgsID mShortcutId}; PS3 GuiEvent<377>, X360 id 382.
    // BoostMessageManager::RecvEvent case 382 latches the qword at +0x00 into mShortcutId
    // (@0x82420928 `ld/std`). No AddGuiEvent<T> instantiation was located for this id, so
    // the size is pinned by the consumer load (offsetof 0x00, 8-byte width), not a literal.
    struct GuiOffenceShortcutEvent
    {
        CgsID mShortcutId;   // +0x00

        s32 GetEventType() const { return 382; }
    };  // id 382 size 8 (consumer-pinned)
    class GuiPaybackReceivedEvent : public CgsGui::GuiEvent<182> { public: BrnNetwork::EPaybackType meTrickType; };  // id 182 size 4; DWARF BrnGuiEventTypeDefs.h:3862 meTrickType
    class GuiPlayerCarColourResponse : public CgsGui::GuiEvent<414> { public: u32 muPaletteIndex; u32 muColourIndex; };
    class GuiPlayerEliminatedEvent : public CgsGui::GuiEvent<450> { public: EActiveRaceCarIndex meActiveRaceCarIndex; };
    // GuiPlayerEngineEvent (id 379 size 4) MOVED OUT 2026-08-25 (hud reveal gate) to
    // GameSource/Gui/BrnGuiEventTypeDefs.h, per this header's own migration rule at the top:
    // it now carries a recovered ENUM (the console's own E_ENGINE_OFF/E_ENGINE_ON, lifted from
    // a baked assert string) rather than an opaque byte blob, and it sits there beside
    // GuiPlayerCrashingStateChangeEvent -- which is literally its neighbour in the producer,
    // BridgeWorldVehicleDataToGui. Do not re-add it here.
    class GuiPlayerInShortcutEvent : public CgsGui::GuiEvent<380> { public: bool mbPlayerInShortcut; };
    // id 406 size 64 (the payload alone; GuiEvent<406> is empty). PARTIAL LAYOUT RECOVERY
    // (BrnCarSelectMain wave G): the CarSelectMain event-406 consumer @0x824D7A24 reads the
    // responding player's car id as the qword at event+0x20 (ld r11, 0x20(event)) -- named
    // mCarId here; the surrounding payload bytes stay opaque.

    // DWARF BrnGuiEventTypeDefs.h `struct GuiPlayerInfoRequest : public GuiEvent<400> {}` (PS3 id;
    // this range sits 5 higher on the X360: GuiPlayerInfoResponse 401 -> 406, GuiPowerParkResult
    // 399 -> 404). CarSelectMain::OnEnter posts it as {1, 405, 12} (ARTIST 0x824C8A0C).
    struct GuiPlayerInfoRequest : public CgsGui::GuiEvent<405>
    {
    };

    // DWARF BrnGuiEventTypeDefs.h:1512 `typedef GuiEvent<289> GuiEventTriggerOfflinePostEvent` (PS3 id); GuiDebugComponent::
    // TriggerPostEvent posts it as the empty record under id 291 (ARTIST 0x82512F98: li r5,0x123, size 1).
    typedef CgsGui::GuiEvent<291> GuiEventTriggerOfflinePostEvent;

    // DWARF BrnGuiEventTypeDefs.h:6452 `typedef GuiEvent<122> GuiEventOnlineRequestAccountSettings` (PS3
    // id); CrashNavAccountManagement::OnEnter posts it as the empty {1, 124, 12} record (ARTIST
    // 0x824CE20C).
    typedef CgsGui::GuiEvent<124> GuiEventOnlineRequestAccountSettings;

    // DWARF BrnGuiEventTypeDefs.h:570/574 `typedef GuiEvent<98> GuiEventOnlineGetBuddyCount`,
    // `typedef GuiEvent<99> GuiEventOnlineGetBuddies` (PS3 ids); one lower on the X360:
    // FriendsListComponent::RequestRefreshedData posts {1, 97, 12} (ARTIST 0x8243929C) and
    // SetTotalFriends {1, 98, 12} (0x82439328).
    typedef CgsGui::GuiEvent<97> GuiEventOnlineGetBuddyCount;
    typedef CgsGui::GuiEvent<98> GuiEventOnlineGetBuddies;

    // DWARF CgsGuiEvent.h dump: `typedef GuiEvent<290> GuiEventLeavePostEvent` (PS3 id); 292 on
    // the X360 (ShowtimeInstantResultsState::TriggerExitResults posts {1, 292, 12} @0x824C6474,
    // the DWARF local lGuiEventLeavePostEvent at BrnShowtimeInstantResults.cpp:937).
    typedef CgsGui::GuiEvent<292> GuiEventLeavePostEvent;

    // DWARF CgsGuiEvent.h dump: `typedef GuiEvent<259> GuiEventNetworkReadyToJoinGameSession` and
    // `typedef GuiEvent<143> GuiEventStartedGame` (PS3 ids); 261 and 145 on the X360 (InGame::OnEnter
    // posts {1, 261, 12} @0x824D05B0 and {1, 145, 12} @0x824D05D8; DWARF locals cpp:164 / cpp:167).
    typedef CgsGui::GuiEvent<261> GuiEventNetworkReadyToJoinGameSession;
    typedef CgsGui::GuiEvent<145> GuiEventStartedGame;

    // DWARF CgsGuiEvent.h:8523 `typedef GuiEvent<257> GuiEventNetworkLocalPlayerStatsRequest` (PS3 id);
    // 259 on the X360 (OnlinePlay::ShowMainMenuOptions posts {1, 0x103, 12} @0x8249C058; DWARF local
    // lLocalPlayerStatsRequest at BrnOnlinePlay.cpp:689).
    typedef CgsGui::GuiEvent<259> GuiEventNetworkLocalPlayerStatsRequest;

    // DWARF BrnGuiEventTypeDefs.h `struct GuiNetworkPrepareGameEvent : public GuiEvent<266> {}` (PS3
    // id); 268 on the X360 (InGame::SelectOnlineMenuOption posts {1, 268, 12} @0x824D0C80).
    struct GuiNetworkPrepareGameEvent : public CgsGui::GuiEvent<268>
    {
    };

    // DWARF CgsGuiEvent.h dump: `typedef GuiEvent<306> GuiEventGameCompleteRequest` (PS3 id); 308
    // on the X360 (FBurnMainHudState::OnEnter posts {1, 308, 12} @0x8247B640; DWARF local
    // lIsGameComplete, BrnFBurnMainHudState.cpp:479).
    typedef CgsGui::GuiEvent<308> GuiEventGameCompleteRequest;

    class GuiPlayerInfoResponse : public CgsGui::GuiEvent<406>
    {
    public:
        BrnGameState::GameStateModuleIO::PlayerInfo mPlayerInfo;   // +0x00 (the car id at +0x20)
        bool mbIsCarDamaged;                                       // +0x38
    };
    // [hud H3b tracking slice 2026-08-25] GuiPlayerRaceCarIdEvent (376) has been
    // RECOVERED and now lives in BrnGuiEventTypeDefs.h with its real X360 field pair.
    // The opaque shell that stood here was DELETED rather than left to shadow it.
    // [gateui r3] GuiPowerParkResult (id 404) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its real DWARF field set (DWARF :5467, sizeof 8).
    // The opaque placeholder that stood here was DELETED rather than left to shadow it.
    // GuiPursuitScoreUpdate is owned by BrnGuiEventTypeDefs.h.
    // [gateui r3] GuiRaceCheckpointReached (id 425) has been RECOVERED and now lives in
    // BrnGuiEventTypeDefs.h with its real DWARF field set (DWARF :5690, sizeof 12).
    // The opaque placeholder that stood here was DELETED rather than left to shadow it.
    // [ODR wave] GuiReplayStatusEvent (id 524) has been RECOVERED and now lives in
    // GameSource/Gui/Events/BrnGuiEventReplayStatus.h as the real 1560-byte record (the replay
    // StatusInterface at +0x00). That home is included at the top of this header, so every
    // consumer of this header still resolves the NAME; the opaque shell that stood here was
    // DELETED rather than left to shadow it.
    // [road-rage wave 2026-09-02] GuiRoadRageScoreUpdate (id 426) has been RECOVERED and now
    // lives in BrnGuiEventTypeDefs.h as the real 8-byte RAW record (miCurrentTakedowns /
    // miTargetTakedowns, DWARF :4862-4863). The opaque `u8 maData[8]` shell that stood here was
    // DELETED rather than left to shadow it, for the same reason as GuiCrashScoreUpdate above:
    // GuiCache::RecEvent (its only consumer) cannot include THIS header. sizeof (8) and
    // GetEventType (426) are unchanged, so CgsGuiModule_AddGuiEvent_Inst.cpp:263 is unaffected.
    struct GuiSetEasyDriveNotAllowedEvent : CgsGui::GuiEvent<96> { bool mbAllowed; };
    // [showtime-score wave 2026-08-29] RECOVERED (was `u8 maData[2]`). DWARF
    // BrnGuiEventTypeDefs.h:4519/:4520 (PS3 GuiEvent<397>; X360 id 402, record 2 bytes --
    // AddGuiEvent @0x823D98A8). The producer is TranslateShowtimeActionToGuiEvent's case 144,
    // which fills the two bytes from JustBouncedAction +0x21 / +0x22 with two `lbz`/`stb`
    // pairs (@0x823E1BBC..0x823E1BD8).
    // ⚠️ Hex-Rays renders those two byte stores as `HIWORD(v9) = *(a3 + 33)` -- a 16-bit
    // big-endian artefact. The asm is two independent bytes; the little-endian host must not
    // reproduce the HIWORD spelling.
    class GuiShowtimeJustBounced
    {
    public:
        bool mbOnCar;           // +0x00 (DWARF :4519)
        bool mbBoostedBounce;   // +0x01 (DWARF :4520)

        s32 GetEventType() const { return 402; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiShowtimeJustBounced) == 2), "X360 AddGuiEvent size 2 (id 402)");

    // [showtime-score wave 2026-08-29] RECOVERED (was the bare `GuiEvent<396>` shell, whose
    // three inherited words are the queue header -- NOT this record's payload). DWARF
    // BrnGuiEventTypeDefs.h:6378-6380 (PS3 GuiEvent<391>; X360 id 396, record 12 bytes --
    // AddGuiEvent @0x823D9458). THE SHOWTIME SCORE ITSELF: the only producer is
    // TranslateShowtimeActionToGuiEvent's case 142 (@0x823E1A4C..0x823E1A74), which copies
    // ShowtimeUpdateAction's three words straight across -- so the wire is RAW, three data
    // words at +0x00/+0x04/+0x08, and the shell's header words were never on it.
    class GuiShowtimeScoreUpdate
    {
    public:
        s32                 mNetworkPlayerID;       // +0x00 (DWARF :6378)
        EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x04 (DWARF :6379)
        s32                 miShowtimeScore;        // +0x08 (DWARF :6380)

        s32 GetEventType() const { return 396; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiShowtimeScoreUpdate) == 12), "X360 AddGuiEvent size 12 (id 396)");
    class GuiShowtimeTriggered : public CgsGui::GuiEvent<392> { public: bool mbShowtimeEntered; };
    // [boost-msg wave] NEW HOME (no committed record existed). DWARF
    // BrnGuiEventTypeDefs.h:3694 {s32 miChainCount}; PS3 GuiEvent<362>, X360 id 367.
    // BoostMessageManager::RecvEvent case 367 latches word0 into miStuntChain and raises
    // mbStuntDone (@0x824208BC). No AddGuiEvent<T> instantiation located -- size pinned by
    // the consumer read, not a literal.
    struct GuiStuntEvent
    {
        s32 miChainCount;   // +0x00

        s32 GetEventType() const { return 367; }
    };  // id 367 size 4 (consumer-pinned)
    class GuiShutdownEvent : public CgsGui::GuiEvent<373> { public: CgsID mVictimCarID; };
    class GuiShutdownFinishedEvent : public CgsGui::GuiEvent<374> { public: };
    // [boost-msg wave 2026-08-26] RETIRED -- GuiSoftTakedownEvent now lives as a real raw
    // 32-byte record in BrnGuiEventTypeDefs.h next to its GuiTakedownEvent sibling (this
    // header includes that one). This retires GameBridgeGameStateToX.cpp's parked soft arm too.
    // [boost-msg wave] RECOVERED: DWARF BrnGuiEventTypeDefs.h:4449 {f32 mfSpinAngle};
    // RecvEvent case 386 asserts it >= 0 and latches it (@0x824209C0).
    class GuiSpinningEvent { public: f32 mfSpinAngle; s32 GetEventType() const { return 386; } };  // id 386 size 4
    // [boost-msg wave] RECOVERED: DWARF BrnGuiEventTypeDefs.h:4483 {f32 mfDistance};
    // RecvEvent case 389 latches it (@0x82420BC8).
    class GuiTailgatingEvent { public: f32 mfDistance; s32 GetEventType() const { return 389; } };  // id 389 size 4
    // [boost-msg wave] RECOVERED: DWARF BrnGuiEventTypeDefs.h:4381 {s32 miCount};
    // RecvEvent case 383 latches the count and raises mbChecking (@0x82420BD8).
    class GuiTrafficCheckEvent { public: s32 miCount; s32 GetEventType() const { return 383; } };  // id 383 size 4

    // ============================================================================
    // OUTPUT-FAMILY GUI-event PAYLOAD homes (ADDITIVE GROW -- output GUI event wave).
    // Canonical homes for the BrnGui payload types queued by CgsGui::StateInterface::
    // OutputGuiEvent<T> (channel 40), BrnNetwork::BrnNetworkModule::AddOutputGuiEvent<T>
    // (VEQ<4096,16>) and CgsGui::CgsGuiModuleIO::OutputBuffer::AddGuiOutEvent<T> (VEQ<18432,16>)
    // and not previously homed. Same honest-placeholder recipe as the block above: the (id,size)
    // pair is the two compile-time literals read straight from each instance's X360 AddEvent asm.
    //   * size >= 12 and 4-aligned: CgsGui::GuiEvent<id> (12B header carrying GetEventType()==id)
    //     + u8 maPayload[size-12].
    //   * otherwise: a raw byte struct of the attested size with its own GetEventType()==id.
    // `alignas(8)` is added where the OutputGuiEvent<T> asm writes offset 16 for the payload
    // (i.e. the X360 type is 8-aligned): it forces alignof==8 so the wrapper's miOutEventOffset /
    // record size match the asm, while preserving the X360 sizeof (all such sizes are 8-multiples).
    // ============================================================================
    // CalculateRoute (GUI out 494, 80 bytes): a two-point route question from the sat-nav
    // tracker. RECOVERED LAYOUT from its one producer pair, GuiTracker::Update (the two
    // 16-byte position lanes at +0x00/+0x10, the u16 leg number at +0x44) and
    // GuiTracker::ContructRouteNodeFromTrackedItem (end type `stwx` at +0x30 + 4i, junction id
    // at +0x38 + 4i, landmark CgsID `stdx` at +0x20 + 8i), and cross-checked against its
    // consumer, BrnGameModule::BridgeGuiToGameState case 494, which reads the same offsets and
    // repacks them into game event 84 (LandmarkRouteRequestEvent). maSectionIndices is never
    // written by the producer. There is NO GuiEvent header inside the record: the producer
    // writes the first position lane at +0x00. The member ORDER is the console's (landmark
    // ids before the end types), not the declaration order of the older game-side twin.
    struct CGS_ALIGN(16) CalculateRoute
    {
        enum ERouteEndPointType
        {
            E_ROUTE_END_POINT_TYPE_LANDMARK  = 0,
            E_ROUTE_END_POINT_TYPE_JUNCTION  = 1,
            E_ROUTE_END_POINT_TYPE_PLAYERPOS = 2,
            E_ROUTE_END_POINT_TYPE_COUNT     = 3
        };

        static const s32 KI_MAX_POINTS = 2;

        Vector3            maPositions[KI_MAX_POINTS];      // +0x00
        CgsID              maLandmarkIDs[KI_MAX_POINTS];    // +0x20
        ERouteEndPointType mePointTypes[KI_MAX_POINTS];     // +0x30
        u32                muJunctionIDs[KI_MAX_POINTS];    // +0x38
        u16                maSectionIndices[KI_MAX_POINTS]; // +0x40
        u16                mu16EventID;                     // +0x44

        s32 GetEventType() const { return 494; }
    };
    CGS_STATIC_ASSERT((sizeof(CalculateRoute) == 0x50), "CalculateRoute is the 80-byte record GuiTracker::Update publishes");
    CGS_STATIC_ASSERT((offsetof(CalculateRoute, maLandmarkIDs)    == 0x20), "landmark ids at +0x20 (stdx, 8-byte stride)");
    CGS_STATIC_ASSERT((offsetof(CalculateRoute, mePointTypes)     == 0x30), "end types at +0x30 (stwx, 4-byte stride)");
    CGS_STATIC_ASSERT((offsetof(CalculateRoute, muJunctionIDs)    == 0x38), "junction ids at +0x38");
    CGS_STATIC_ASSERT((offsetof(CalculateRoute, maSectionIndices) == 0x40), "section indices at +0x40");
    CGS_STATIC_ASSERT((offsetof(CalculateRoute, mu16EventID)      == 0x44), "leg number at +0x44 (sth)");
    // GuiAudioEvent: homed in BrnGuiEventTypeDefs.h with its DWARF members (BrnGuiAudioEvent.h:102).
    // GuiAudioTriggerEvent: NO placeholder here -- the real hand-reconstructed home is
    // BrnGuiEventTypeDefs.h (macComponent/meAction/macLabel/macMovie, id 201, sizeof 112).
    // FLAG / OPEN: this catalogue read the id as 457 size 100 from the AddGuiEvent<T>
    // spine, which does NOT match the real home's id 201 size 112. Two different events
    // are sharing one name; one of them is misnamed. Unresolved -- needs asm arbitration.
    // X360-RECOVERED LAYOUT (no longer an opaque placeholder). The inner field breakdown IS
    // recovered from three attesting producers -- BrnGui::ChallengeSelector::Hide (@0x82436F70),
    // BrnGui::FriendsListComponent::Close (@0x824397E8) and ::SelectPrevious (@0x82441988), which
    // stack-build this 16-byte record and post it through
    // StateInterface::OutputGuiEvent<GuiChallengeSelectedEvent> (@0x82436778, channel 40) -- and
    // cross-checked against the consumer GameBridgeGUIToX case 573, which reads mChallengeID
    // (u64 @0x00), meAction (s32 @0x08) and meFreeburnChallengeStyle (s32 @0x0C). So it is modelled with
    // real fields rather than a GuiEvent<573> header + opaque maPayload (the producers write a raw
    // CgsID at offset 0, i.e. there is NO GuiEvent header inside the payload). sizeof == 16, align 8
    // and GetEventType() == 573 are preserved, so the AddGuiEvent<T> / OutputGuiEvent<T> template
    // instantiations are unaffected.
    struct CGS_ALIGN(8) GuiChallengeSelectedEvent
    {
        // DWARF BrnGuiEventTypeDefs.h:6542.
        enum EFreeburnChallengeAction
        {
            E_ACTION_CHOSEN   = 0,
            E_ACTION_CANCELED = 1,
            E_ACTION_SHOWN    = 2,
            E_ACTION_HIDDEN   = 3,
        };

        CgsID mChallengeID;    // +0x00  highlighted challenge id (DWARF BrnGuiEventTypeDefs.h:6550 `CgsID mChallengeID`)
        s32 meAction;  // +0x08  selector/action code (Hide posts 3; Close posts 3 then 1; SelectPrevious posts 2)
        s32 meFreeburnChallengeStyle;           // +0x0C  the challenge STYLE: all three producers fill it from
                               //        BrnResource::ChallengeListEntry::GetChallengeStyle()
                               //        @0x823542A0 (1=NORMAL, 2=ROAD_RULES_TIME, 3=ROAD_RULES_CRASH).
                               //        FLAG consumer-named: the field name `meFreeburnChallengeStyle` was taken from
                               //        the IDB's 41-char-TRUNCATED symbol "…ChallengeListEntry::GetChall";
                               //        there is no such method (see ChallengeListEntry.h).
        s32 GetEventType() const { return 573; }
    };  // id 573 size 16 [8-aligned: OGE off16]
    struct GuiEvent100PerCentComplete { bool mbEntered;   /* DWARF BrnGuiEventTypeDefs.h:4170 */ s32 GetEventType() const { return 469; } };  // id 469 size 1
    // DecFIGS BrnGuiEventTypeDefs.h:991–995, ARTIST Update at 0x824DFCD0 and 0x824DCBF0.
    struct GuiEventActivateCarSelect : public CgsGui::GuiEvent<192>
    {
        BrnGameState::GameStateModuleIO::ECarSelectState meState;
        BrnGameState::GameStateModuleIO::ECarSelectType meCarSelectType;
    };
    // GuiEventAudioGenericSequence (468) / GuiEventPostEventFreeCarSequenceStart (302): DWARF mStreamName / mVoiceOver,
    // homed in BrnGuiEventTypeDefs.h.
    // BrnGui::GuiEventAudioSettings -- genuinely un-homed here (the same-named type in
    // BrnMixerControl.h is BrnSound::Logic::GuiEventAudioSettings, a different type). id 463 size 8,
    // OutputGuiEvent offset 12 (payload 4-aligned per @0x82493728).
    struct GuiEventAudioSettings : public CgsGui::GuiEvent<463>
    {
        s32 miMusicVolume;
        s32 miSfxVolume;
    };
    // [EA Trax wave 2026-09-16] GuiEventAudioTraxUpdate (id 458) has been RECOVERED and now
    // lives in GameSource/Gui/Events/BrnGuiEventAudioTrax.h with its real 32-byte field set
    // (two FastBitArray<128>, no GuiEvent header -- OutputGuiEvent<T> @0x824C30A0 copies four
    // 8-byte words from the object's offset 0 and posts { 32, 458, 16 } as 48 bytes). The
    // opaque `GuiEvent<458> + u8[20]` mirror that stood here had the WRONG shape and was a
    // hard C2011 against the profile header's slice, so it is DELETED rather than left to
    // shadow the real home -- the same move GuiAutosaveRequestEvent got above.
    class CGS_ALIGN(8) GuiEventAudioTraxLastPlayedIndexes : public CgsGui::GuiEvent<459>   // class key: ARTIST `V` (0x826DF2B0); id 459, 24 bytes
    {
    public:
        CgsContainers::FastBitArray<128> mRemainingSongs;   // BrnGuiEventTypeDefs.h:4037
        s32 miLastSongIndex;                                // :4038
        s32 miLastPictureParadiseIndex;                     // :4039
    };
    // GuiEventAudioTraxPreview (id 460) lives in Events/BrnGuiEventAudioTrax.h in its DWARF shape.
    // GuiEventAudioVoiceOver (id 466) lives in Events/BrnGuiEventAudioVoiceOver.h in its DWARF shape.
    // The local camera's status (network -> GUI). The network module posts the object itself.
    struct GuiEventCamStatus
    {
        BrnNetwork::ECameraStatus meCamStatus;   // +0x00
        s32 GetEventType() const { return 570; }
    };  // id 570 size 4
    struct CGS_ALIGN(8) GuiEventChallengedEventDataRequest { u8 maData[8]; s32 GetEventType() const { return 331; } };  // id 331 size 8 [8-aligned: OGE off16]
    // GuiEventControllerSettings (472): homed in BrnGuiEventTypeDefs.h with its DWARF bool members.
    // =============================================================================
    // [p0 map-event wave, 2026-09-08] THE CUSTOM-EVENT TRIO, RECOVERED.
    // All three are the same wire shape -- ONE whole BrnProgression::Race, nothing else --
    // and none of them carries a GuiEvent<N> header. Measured, not inferred:
    //   * The console's OutputGuiEvent<GuiEventCustomeEventCreate> instantiation copies
    //     exactly 120 bytes out of its argument and publishes { size 120, id 172, offset
    //     16 } + that copy at 136 bytes on channel 40. Its caller,
    //     CrashNavMapEvent::Update, fills the argument with a straight 120-byte copy of
    //     mCreatedRace -- so the argument IS the race, and a 12-byte event header in
    //     front of it could not fit the 120-byte size literal.
    //   * The delete twin is inlined in the same body: a 120-byte copy of the preset race
    //     into the record's payload under { size 120, id 174, offset 16 }, 136 bytes,
    //     channel 40. The recovered outline names the local `GuiEventCustomeEventDelete`.
    //   * The accept-start record is inlined in CrashNavMapEvent::SetEventData:
    //     { size 80, id 167, offset 16 } + 80 bytes, 96 total, channel 40. Its four
    //     fields are copied out of a preset race, and its two asserts name it
    //     "lAcceptEventStart.muNumLandmarks".
    // The catalogue's old shell for 172 (`GuiEvent<172> + u8 maPayload[108]`) had the right
    // SIZE and the wrong SHAPE; reshaped in place rather than forked, because
    // CgsGuiStateInterface_OutputGuiEvent_Inst.cpp already instantiates the template on it.
    // =============================================================================
    struct CGS_ALIGN(8) GuiEventCustomeEventCreate                        // id 172 size 120
    {
        BrnProgression::Race mRace;   // +0x00 -- the authored race, name and all
        s32 GetEventType() const { return 172; }
    };

    struct CGS_ALIGN(8) GuiEventCustomeEventDelete                        // id 174 size 120
    {
        BrnProgression::Race mRace;   // +0x00 -- the preset race being retired
        s32 GetEventType() const { return 174; }
    };

    // id 167. The route the player just accepted, flattened out of the preset race: the
    // race id, the ordered landmark list, the matching AI-section list and the live count.
    struct CGS_ALIGN(8) GuiEventAcceptEventStart                          // id 167 size 80
    {
        CgsID                       mId;                    // +0x00  from BaseRace::mId
        BrnGameState::LandmarkIndex maLandmarkIndices[16];   // +0x08  Race::maLandmarkIndices
        u16                         mauAiSectionIndices[16]; // +0x28  Race::mauAiSectionIndices
        u8                          muNumLandmarks;         // +0x48  Race::muNumLandmarks
        u8                          maPad_49[7];            // +0x49..+0x4F (the 80-byte size)

        s32 GetEventType() const { return 167; }
    };

    CGS_STATIC_ASSERT((sizeof(GuiEventCustomeEventCreate) == 120), "id 172 publishes 120 bytes");
    CGS_STATIC_ASSERT((sizeof(GuiEventCustomeEventDelete) == 120), "id 174 publishes 120 bytes");
    CGS_STATIC_ASSERT((sizeof(GuiEventAcceptEventStart)   == 80),  "id 167 publishes 80 bytes");

    // GuiEventKeyboardResponse is recovered in BrnGuiEventTypeDefs.h (native pointer payload).
    // id 272. The payload word is the sign-in flavour the producer asks for (0 = full
    // sign-in, 2 = no-title); the producer-side enum name is unrecovered.
    // Shaped as a GuiEvent<272> subclass, NOT as an opaque POD, because the X360 posts it
    // through StateInterface::OutputGuiEvent -- CgsGuiStateInterface_OutputGuiEvent_Inst.cpp
    // carries the explicit instantiation for this exact type at 0x824C2E98 (inside
    // CrashNavEnterOnlineBase::OnEnter), and that template requires a CgsModule::Event.
    // FLAG: this catalogue's original entry read "size 4", which cannot be right for an
    // OutputGuiEvent payload (the GuiEvent header alone is 12) -- the 4 is the payload word
    // only. The posted size is the HOST sizeof, never a console immediate.
    struct GuiEventNetworkConnect : public CgsGui::GuiEvent<272>
    {
        // DWARF BrnGuiEventTypeDefs.h:2925 (payload +0x00; no constructor: OutputGuiEvent boxes a copy).
        BrnNetwork::LoginManagerBase::ESignInType meSignInType;
    };
    // DWARF `struct GuiEventNetworkCustomMatchJoin : public GuiEvent<253>` (PS3 id) with `int32_t miGameIndex`; id 255 on the
    // X360 (ARTIST OutputGuiEvent<> 0x82493C48, size 4).
    struct GuiEventNetworkCustomMatchJoin : public CgsGui::GuiEvent<255>
    {
        s32 miGameIndex;
    };
    // id 254, record 604 bytes -- HEADERLESS, and deliberately so. MEASURED: the only
    // producer, BrnNetwork::BrnNetworkModule::AddOutputGuiEvent<T> @0x82565E88, calls
    // AddEvent(queue, &event, 254, 604) with the CALLER'S OBJECT POINTER -- it does not
    // stack-build a { payload size, id, payload offset } header the way OutputGuiEvent<T>
    // does (contrast GuiEventNetworkCustomMatchSearch below). So the console record IS the
    // 604-byte payload, and the host type must be 604 bytes carrying its own
    // GetEventType() == 254 (this header's raw-struct form). The previous
    // GuiEvent<254> + u8[592] shape had the right TOTAL size but pushed all 604 bytes of
    // real data 12 bytes down behind a header the producer never writes.
    //
    // Field names and the three constants are DWARF-attested (DecFIGS
    // BrnGuiEventTypeDefs.h:3180; KI_* :3183/:3184/:3186, members :3188-:3196).
    // MEMBER ORDER IS THE X360's, NOT the DWARF's: DecFIGS declares maacGameNames first,
    // but the ARTIST asm puts the six 10-element arrays first and the names last.
    // OnlineCustomMatch::FillInTable @0x8248BA90 reads the member (this+57332) at +0
    // (maiNumPlayers, the "%d" first arg), +40 (maiMaxNumPlayers), +80 (maiGameFlags,
    // tested &2 then &4), +160 (maeGameMode, indexes the string table as [mode-10]),
    // +200 (maePreviousGameMode) and +240 (miNumGames), and the names at +244 with
    // stride 36; HandleControllerInputSelectGame @0x82497570 reads +120
    // (maiFoundGameIndex). Rung 1 arbitrates placement, and 244 + 10*36 == 604 closes the
    // record exactly.
    // FLAG (id delta): DecFIGS derives this type from GuiEvent<252>; the X360 id is 254 --
    // the same uniform +2 shift as the rest of this cluster (see GuiEventShowHideSatNav).
    struct GuiEventNetworkCustomMatchResults
    {
        static const s32 KI_HAS_FRIENDS   = 2;    // DWARF :3183 -- maiGameFlags mask -> the "Friends" icon
        static const s32 KI_HAS_RIVALS    = 4;    // DWARF :3184 -- maiGameFlags mask -> the "Rivals" icon
        static const s32 KI_MAX_NUM_GAMES = 10;   // DWARF :3186

        s32  maiNumPlayers[KI_MAX_NUM_GAMES];        // payload +0x000
        s32  maiMaxNumPlayers[KI_MAX_NUM_GAMES];     // payload +0x028
        s32  maiGameFlags[KI_MAX_NUM_GAMES];         // payload +0x050 (KI_HAS_FRIENDS / KI_HAS_RIVALS)
        s32  maiFoundGameIndex[KI_MAX_NUM_GAMES];    // payload +0x078 (the word the CustomMatchJoin payload carries)
        s32  maeGameMode[KI_MAX_NUM_GAMES];          // payload +0x0A0 -- DWARF type
                                                     //   BrnGameState::GameStateModuleIO::EGameModeType; carried as
                                                     //   s32 because that enum's home does not include cleanly here
                                                     //   (see the GuiEventAudioTraxUpdate note above). X360 values 10..17.
        s32  maePreviousGameMode[KI_MAX_NUM_GAMES];  // payload +0x0C8 -- same enum; outside 10..17 means "no previous mode"
        s32  miNumGames;                             // payload +0x0F0
        char maacGameNames[KI_MAX_NUM_GAMES][36];    // payload +0x0F4 .. +0x25C

        s32 GetEventType() const { return 254; }
    };  // id 254, record 604 bytes (headerless -- AddOutputGuiEvent posts the object itself)
    // The record size IS the X360 AddEvent literal, and the whole record is a pointer-free
    // scalar run, so it is host-stable and worth pinning.
    CGS_STATIC_ASSERT((sizeof(GuiEventNetworkCustomMatchResults) == 604),
                  "GuiEventNetworkCustomMatchResults is the 604-byte AddOutputGuiEvent record");
    // id 252, record 24 bytes: { 12, 252, 12 } + a 12-byte payload. MEASURED at
    // OutputGuiEvent<GuiEventNetworkCustomMatchSearch> @0x82493BE8, which stack-builds
    // v4 = { 12, 252, 12 }, copies THREE words out of the caller's object into v4[3..5] and
    // calls AddEvent(queue, v4, 40, 24). The old bare GuiEvent<252> posted an EMPTY payload
    // where the console copies 12 bytes.
    // Field names and types are DWARF-attested (DecFIGS BrnGuiEventTypeDefs.h:3164,
    // members :3165-:3168).
    // FLAG (id delta): DecFIGS derives this type from GuiEvent<250>; the X360 id is 252.
    // The payload is 12 bytes; OutputGuiEvent's GuiEventOut<T> adds the {12, 252, 12} words.
    // OnlineCustomMatch::mLastSearchParams IS this type.
    struct GuiEventNetworkCustomMatchSearch : public CgsGui::GuiEvent<252>
    {
        s32  meGameMode;              // payload +0x00 -- DWARF type BrnNetwork::ESearchGameModes,
                                      //   which has no committed home; carried as s32 exactly as
                                      //   BrnOnlineCustomMatch.h's StringGameModeMapping does.
                                      //   X360 producer values: 0 any, 1 race, 4 freeburn lobby.
        s32  meSearchOpponentTypes;   // payload +0x04 -- DWARF type BrnNetwork::ESearchOpponentTypes
                                      //   (same no-home treatment); widened from the toggle row's
                                      //   SIGNED s8 highlight index, so -1 is reachable.
        bool mbRanked;                // payload +0x08
        bool mbFreeburn;              // payload +0x09 (then two bytes of tail padding)
        // DWARF BrnGuiEventTypeDefs.h:3163-3168 declares no constructor: OnlineCustomMatch's
        // implicit constructor (ARTIST 0x82508C20) leaves its mLastSearchParams member unwritten.
    };  // id 252, payload 12 bytes, record 24
    CGS_STATIC_ASSERT((sizeof(GuiEventNetworkCustomMatchSearch) == 12),
                  "GuiEventNetworkCustomMatchSearch is the 12-byte OutputGuiEvent payload");
    struct GuiEventNetworkLeavingGameFailed { u8 maData[1]; s32 GetEventType() const { return 275; } };  // id 275 size 1
    // News / terms-of-service download requests and results. The network state manager
    // starts the news (0) or TOS (1) download and releases both on RELEASE (6).
    struct GuiEventNetworkNewsAndTOS
    {
        enum EEventType
        {
            E_EVENT_TYPE_REQUEST_NEWS   = 0,
            E_EVENT_TYPE_REQUEST_TOS    = 1,
            E_EVENT_TYPE_RETRIEVED_NEWS = 2,
            E_EVENT_TYPE_RETRIEVED_TOS  = 3,
            E_EVENT_TYPE_FAILED_NEWS    = 4,
            E_EVENT_TYPE_FAILED_TOS     = 5,
            E_EVENT_TYPE_RELEASE        = 6,
            E_EVENT_TYPE_COUNT          = 7,
        };
        EEventType meEventType;   // +0x00
        s32 GetEventType() const { return 266; }
    };  // id 266 size 4
    // Which player's picture the camera path should output. The network state manager stores
    // the mode (+0) and player (+4); OFF (0) disables the game camera.
    struct GuiEventNetworkOutputPlayerTexture
    {
        enum EOutput
        {
            E_OUTPUT_OFF              = 0,
            E_OUTPUT_PLAYER_IMAGE     = 1,
            E_OUTPUT_SCALP_IMAGE      = 2,
            E_OUTPUT_WINNER_IMAGE     = 3,
            E_OUTPUT_GAMERPIC         = 4,
            E_OUTPUT_GAMERPIC_LICENCE = 5,
            E_OUTPUT_NUM              = 6,
        };
        EOutput                     meOutput;            // +0x00
        BrnNetwork::NetworkPlayerID mPlayerIDToOutput;   // +0x04
        s32 GetEventType() const { return 264; }
    };  // id 264 size 8
    // Quick match request: MatchMakingManager::QuickJoinGame(+0, +1).
    struct GuiEventNetworkQuickMatch
    {
        bool mbRanked;     // +0x00
        bool mbFreeburn;   // +0x01
        s32 GetEventType() const { return 251; }
    };  // id 251 size 2
    // An option picked on a game-room player. The network state manager switches on the option
    // (KICK_PLAYER kicks the player id at +4).
    struct GuiEventNetworkSelectedPlayerOption
    {
        enum EOptionSelected
        {
            E_OPTION_SELECTED_MARK_PLAYER    = 0,
            E_OPTION_SELECTED_VIEW_GAMERCARD = 1,
            E_OPTION_SELECTED_SUBMIT_REVIEW  = 2,
            E_OPTION_SELECTED_KICK_PLAYER    = 3,
            E_OPTION_SELECTED_COUNT          = 4,
        };
        EOptionSelected             meOptionSelected;    // +0x00
        BrnNetwork::NetworkPlayerID mSelectedPlayerID;   // +0x04
        s32 GetEventType() const { return 246; }
    };  // id 246 size 8
    struct GuiEventOnlineInviteEvent : public CgsGui::GuiEvent<100>
    {
        // DWARF BrnGuiEventTypeDefs.h:588.
        enum EInviteRequestedAction
        {
            E_INVITEACTION_SEND = 0,
            E_INVITEACTION_REVOKE = 1,
            E_INVITEACTION_ACCEPT = 2,
            E_INVITEACTION_DECLINE = 3,
            E_INVITEACTION_JOIN = 4,
            E_INVITEACTION_SIGN_IN = 5,
            E_INVITEACTION_INSTANT_FREEBURN = 6,
            E_INVITEACTION_COUNT = 7
        };
        EInviteRequestedAction meRequestedAction;
        CgsNetwork::PlayerName mFriendToAddress;
        bool mbHasOnlineGameBeenStarted;
    }; // ARTIST 0x824369C0: 24-byte payload

    struct GuiEventOnlineShowProfile : public CgsGui::GuiEvent<99>
    {
        CgsNetwork::PlayerName mFriendToView;
    }; // ARTIST 0x82436B30: 16-byte payload

    // GuiEventPostEventRankUpSequenceStart (303): DWARF miPlayerNewRank / mbIsOneHundredPercentComplete, homed in
    // BrnGuiEventTypeDefs.h.
    // Ask the network camera for a compressed still. OutputGuiEvent wraps it as
    // { 12, 568, 12 } + three payload words; the third is a pointer (4-byte slot on the
    // console, native width here).
    struct GuiEventRequestCompressedCamPic : public CgsGui::GuiEvent<568>
    {
        s32                         miQualitySetting;            // payload +0x00
        renderengine::PixelFormat   meCompressedFormat;          // payload +0x04
        CgsNetwork::NetworkTexture* mpTextureToCompressedInto;   // payload +0x08
    };  // id 568
    // DWARF BrnGuiEventTypeDefs.h:1448: GuiEvent<191> on the PS3 (+2 on the X360, the same shift as the
    // rest of this cluster); the payload is the required game mode (h:1450).
    struct GuiEventRequestSpecificPreSetRaces : public CgsGui::GuiEvent<193>
    {
        BrnGameState::GameStateModuleIO::EGameModeType meRequiredGameMode;   // +0x00
    };  // id 193 size 4
    // id 572 size 4 -- UPGRADED from the opaque u8[4] 2026-08-25 (HUD H2): DWARF home
    // BrnGuiEventTypeDefs.h:6556 `GuiEventRequestTraining : GuiEvent<557>` with the one
    // member meTrainingType (BrnProgression::ETrainingType; PS3 id 557 -> X360 572, the
    // same +15 drift the sibling GuiChallengeEndEvent 563 -> 578 carries). Producer
    // witness: RoadRuleComponent::SetUpcomingRoadAnimation @0x82438650 stack-builds
    // { 4, 572, 12, 9 } -- the suggested-road transin fires training message 9.
    struct GuiEventRequestTraining { s32 meTrainingType; s32 GetEventType() const { return 572; } };  // id 572 size 4
    struct CGS_ALIGN(8) GuiEventRoadRuleDataRequest { u8 maData[8]; s32 GetEventType() const { return 327; } };  // id 327 size 8 [8-aligned: OGE off16]
    // GuiEventRoadRuleModeRequest (id 326) is owned by BrnGuiEventTypeDefs.h (DWARF mbRoadRulesOn / meNewMode).
    // X360 instantiation @0x82493F88: record { 36, 121, 12, score, category, index,
    // variation, name[16], isCurrentTarget, pad[3] }, ch40, 48 bytes (GameBridgeGUIToX
    // case 121 "36-byte record": words 0..3, name @+16, byte @+32).
    struct GuiEventScoreboardRequestEvScoreTarget : public CgsGui::GuiEvent<121>
    {
        s32  miScore;             // +0x0C
        s32  miCategory;          // +0x10
        s32  miIndex;             // +0x14
        s32  miVariation;         // +0x18
        CgsNetwork::PlayerName mPlayerName;   // +0x1C (16 bytes; the named home of the same char[16])
        bool mbIsCurrentTarget;   // +0x2C  FLAG consumer-named (the producer compares the
                                  //         highlighted gamertag against the current target)
        u8   maPad[3];            // +0x2D..0x2F
        // No constructor (DWARF declares none): the one producer assigns every field.
    };
    // X360 instantiation @0x82493D38: record { 16, 120, 12, name[16] }, ch40, 28 bytes
    // (GameBridgeGUIToX case 120 memcpy's 16 -- the old maPayload[4] under-copied).
    struct GuiEventScoreboardRequestGamercardEvent : public CgsGui::GuiEvent<120>
    {
        CgsNetwork::PlayerName mPlayerName;   // +0x0C (16 bytes; the named home of the same char[16])
        // DWARF BrnGuiEventTypeDefs.h:740 declares no constructor: every producer fills mPlayerName
        // (PlayerName::Construct, or the table's GetHighlightedGamertag) before posting it.
    };
    // X360 instantiation @0x82493FF8: record { 4, 111, 12, <category> }, ch40, 16 bytes
    // (GameBridgeGUIToX reads the payload word).
    struct GuiEventScoreboardRequestIndexEvent : public CgsGui::GuiEvent<111>
    {
        s32 miCategory;   // payload +0x00
    };
    // X360 instantiation @0x82494098: record { 4, 113, 12, <variation/road> }, ch40, 16 bytes.
    struct GuiEventScoreboardRequestTableEvent : public CgsGui::GuiEvent<113>
    {
        s32 miVariation;   // payload +0x00
    };
    // X360 instantiation @0x82494048: record { 4, 112, 12, <index> }, ch40, 16 bytes.
    struct GuiEventScoreboardRequestVariationEvent : public CgsGui::GuiEvent<112>
    {
        s32 miIndex;   // payload +0x00
    };
    // DWARF BrnGuiEventTypeDefs.h:817 `struct GuiEventSetPlayer0ControllerPort : public GuiEvent<141>` (PS3 id) with h:819
    // `uint32_t miPort`; id 143 on the X360 (ARTIST OutputGuiEvent<> 0x82476D88, size 4).
    struct GuiEventSetPlayer0ControllerPort : public CgsGui::GuiEvent<143>
    {
        u32 miPort;
    };
    struct GuiEventVoipSettings : public CgsGui::GuiEvent<474>
    {
        s32 miVoipVolume;
    };
    // DWARF BrnGuiEventTypeDefs.h:6190 / :6221 (ids 519 / 521 on the X360).
    struct GuiImageGalleryRequestCollectedCountEvent : public CgsGui::GuiEvent<519> { BrnGameState::GameStateModuleIO::EImageGalleryType meImageGalleryImageType; };
    struct GuiImageGalleryRequestCollectedDataEvent : public CgsGui::GuiEvent<521> { BrnGameState::GameStateModuleIO::EImageGalleryType meImageGalleryImageType; };
    // DWARF BrnGuiEventTypeDefs.h: four word members; ARTIST OutputGuiEvent<GuiImageGalleryRequestEvent> 0x82493AD8
    // copies them as four lwz/stw pairs (id 0x205, size 16).
    struct GuiImageGalleryRequestEvent : public CgsGui::GuiEvent<517>
    {
        s32 miImageIndex;
        s32 miSlotIndex;
        BrnGameState::GameStateModuleIO::EImageGalleryRequest meImageGalleryRequest;
        BrnGameState::GameStateModuleIO::EImageGalleryType meImageGalleryImageType;
    };
    struct GuiMuteDac { u8 maData[1]; s32 GetEventType() const { return 88; } };  // id 88 size 1
    // DWARF BrnGuiEventTypeDefs.h:5887; id 286 size 8.
    struct GuiNetworkCustomRouteCreated : public CgsGui::GuiEvent<286>
    {
        s32 miNumberCheckpoints;   // +0x00 (h:5889)
        s32 miRoundNumber;         // +0x04 (h:5890)
    };
    // DWARF BrnGuiEventTypeDefs.h:2987 (id 278 on the X360).
    struct GuiEventNetworkSettingsUpdate : public CgsGui::GuiEvent<278>
    {
        s32 meCameraFeedSetting;   // +0x00 (h:2989, BrnNetworkModuleIO::ECameraUserOptions)
    };
    class GuiReplayDeleteReelEvent : public CgsGui::GuiEvent<527>
    {
    public:
        s32 miReel;
    };
    // DWARF BrnGuiEventTypeDefs.h:6317..6319: GuiEvent<518> on PS3 with an int32_t
    // miDummyPadding; the X360 (id 528) posts it with a payload size of 1 and stores no
    // payload (ReplayOutro::OnLeave @0x824D4FE0), so the X360 event is empty.
    class GuiReplayStopPlayingReelEvent : public CgsGui::GuiEvent<528>
    {
    };
    // ARTIST82518E7C..82518E8C and8252A0D0..8252A0DC publish the
    // contained GUI serialiser; BridgeGuiToReplay_PostSim823CCEB8 reads that
    // same pointer and registers it through the actual replay request owner.
    struct GuiReplayRegisterSerialiser : public CgsGui::GuiEvent<595>
    {
        BrnReplays::BaseSerialiser* mpSerialiser;
    };
    CGS_STATIC_ASSERT((sizeof(GuiReplayRegisterSerialiser) == sizeof(BrnReplays::BaseSerialiser*)),
                  "GUI replay registration carries one full native pointer");
    class GuiReplaySetModeEvent : public CgsGui::GuiEvent<525>
    {
    public:
        s32 miMode;
    };
    // DWARF BrnGuiEventTypeDefs.h:831..833 (GuiEvent<65>, the same id on the X360).
    struct GuiRequestCarControlChangeEvent : public CgsGui::GuiEvent<65>
    {
        bool mbPlayerShouldHaveControl;   // h:833
    };
    // ARTIST825293D8..82529584: preserve the request word and write the
    // formatted local date/time into32 bytes; there is no in-payload header.
    struct GuiResponseTimeDateString
    {
        u32 muRequestId;
        char macTimeDate[32];
        s32 GetEventType() const { return 594; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiResponseTimeDateString) == 36), "ARTIST GUI594 raw reply");
    struct GuiSaveLoadImageExportRequested   // id 361 size 17; fields: DWARF BrnGuiEventTypeDefs.h:3543 / 3544
    {
        bool                   mbVignette;
        CgsNetwork::PlayerName mPlayerName;
        s32 GetEventType() const { return 361; }
    };
    // X360 instantiation @0x824940E8: record { 20, 323, 12, type, params[16] }, ch40,
    // 32 bytes (GameBridgeGUIToX case 323 memcpy's 20 -- the old maPayload[8] was short).
    // FLAG: field names consumer-derived (the type word + the SPrintf'd parameter string
    // BrnNetwork::BrnNetworkModuleIO::TelemetryData::AddParameter appends).
    struct GuiTelemetryEvent : public CgsGui::GuiEvent<323>
    {
        BrnNetwork::BrnNetworkModuleIO::TelemetryData mEventData;   // +0x00 (DWARF BrnGuiEventTypeDefs.h:6063)
    };

    // ============================================================================
    // VIEW / INTERNAL-STATE GUI-event PAYLOAD homes (ADDITIVE GROW -- output view/internal-state
    // wave). Canonical homes for the BrnGui payload types queued by CgsGui::StateInterface::
    // OutputViewState<T> (channel 41) and OutputInternalState<T> (channel 42) and not previously
    // homed. Same honest-placeholder recipe as the blocks above: the (id,size) pair is the two
    // compile-time literals read straight from each instance's X360 AddEvent asm (offset word 12
    // = 4-aligned payload, 16 = 8-aligned payload -> alignas(8)).
    // (GuiEventShowHideHud id 148 / GuiEventNetworkPlayerImage id 258 are already homed above and
    // reused; GuiEventRenderMainMap has its real field-layout home in BrnMainMap.h and is NOT
    // duplicated here.)
    // ============================================================================
    // GuiEventPerformOnlineMainMenuOption (id 284) and GuiEventPerformOnlinePauseOption (id 283) are owned by
    // BrnGuiEventTypeDefs.h (DWARF meMainMenuOption / mePauseOption).
    // GuiEventFilterEventIcons (557) / GuiEventSetInspectedEventIcon (558): DWARF BrnGuiEventTypeDefs.h:2795 / :2809,
    // homed in BrnGuiEventTypeDefs.h.
    // DWARF BrnGuiEventTypeDefs.h:2049..2051: GuiEvent<212> on PS3, id 214 on the X360.
    struct GuiEventShowHideBoostBar : public CgsGui::GuiEvent<214>
    {
        bool mbShow;   // h:2051
    };
    // DWARF: a typedef of the empty GuiEvent<133> (PS3); id 135 on the X360
    // (ScreenLoading::OnEnter @0x824D0CDC `li r11, 0x87`).
    typedef CgsGui::GuiEvent<135> GuiEventStreamingComplete;
    // DWARF: a typedef of the empty GuiEvent<251> (PS3); id 253 on the X360
    // (OnlineCustomMatch::OnLeave @0x82497168 `li r11, 0xfd`, no payload store).
    typedef CgsGui::GuiEvent<253> GuiEventNetworkCancelSearch;
    // DWARF: a typedef of the empty GuiEvent<248> (PS3); id 250 on the X360
    // (OnlinePause::HandleOverlayComplete @0x8249BAxx, no payload store).
    typedef CgsGui::GuiEvent<250> GuiEventNetworkQuitPlaying;
    // DWARF BrnGuiEventTypeDefs.h:2056..2058: GuiEvent<213> on PS3, id 215 on the X360.
    struct GuiEventShowHideAboveCar : public CgsGui::GuiEvent<215>
    {
        bool mbShow;   // h:2058
    };
    // id 213, PAYLOAD 12 bytes -- and it stays a raw 12-byte payload, with no
    // CgsGui::GuiEvent<213> base, because this type only ever travels the WRAPPED channels.
    // MEASURED: OutputViewState<GuiEventShowHideSatNav> @0x82476DD8 and
    // OutputInternalState<...> @0x82476E38 stack-build v4 = { 12, 213, 12 }, copy THREE words
    // out of the caller's object (loaded from 0/4/8 of the passed event) into v4[3..5] and
    // call AddEvent(queue, v4, 41 | 42, 24) -- so the three header words are NOT part of this
    // type and sizeof(T) is the 12 in the record's first word. PreRaceFlyByState::OnLeave
    // @0x824C68F0 shows the same record inlined (`li r30,0xC` / `li r26,0xD5` / three payload
    // stores / `li r6,0x18` / `li r5,0x29` then `li r5,0x2A`: one record, both channels).
    // Consumers must therefore go through StateInterface::OutputViewState / OutputInternalState
    // (CgsGuiStateInterface.h builds the GuiEventWrapper<T,41|42>); posting this struct
    // directly on the out-queue would ship a headerless 12-byte record.
    // The previous placeholder was a bare GuiEvent<213>, i.e. a header with NO payload where
    // the console copies 12 bytes of real data.
    // The three fields are DWARF-ATTESTED, not consumer-named: DecFIGS BrnGuiEventTypeDefs.h
    // declares meMapType/mfFadeTime/mbShow private at :2042-:2044, Construct(MapType, bool,
    // float32_t) at :2015, the accessors at :2023/:2029/:2035, the nested MapType at :2005.
    // FLAG (id delta): DecFIGS derives this type from GuiEvent<211>, the X360 id is 213. The
    // whole cluster is shifted by +2 between the PS3 (Dec-2007) and X360 (Jan-2008) builds --
    // ShowHideBoostBar 212->214, CustomMatchSearch 250->252, CustomMatchResults 252->254,
    // CustomMatchJoin 253->255, every one matching this header's committed X360 ids -- so this
    // is the same type renumbered. The X360 id wins.
    // DWARF BrnGuiEventTypeDefs.h:2004 derives it from the empty GuiEvent<N> (X360 id 213): the base adds no bytes (the
    // static assert below holds sizeof at 12) and is what lets the HUD states hand `&lShowHideSatNav` straight to
    // SatNavComponent::RecvEvent(const CgsModule::Event*, int) with no cast (ARTIST 0x8247EE24).
    struct GuiEventShowHideSatNav : public CgsGui::GuiEvent<213>
    {
        enum MapType { E_MAPTYPE_MAIN = 0, E_MAPTYPE_GPS = 1 };   // DWARF :2005

        // DWARF declares no constructor for this record (BrnGuiEventTypeDefs.h:2042..:2044 are bare members, :2015 is
        // Construct): ARTIST's locals of this type are written only by Construct (0x8247EE04..0x8247EE0C), never by a
        // default-initialising constructor.

        // DWARF :2015 -- the parameter order is (map type, show, fade time) while the payload
        // order is (map type, fade time, show). Keep the DWARF order: call sites read as
        // Construct(E_MAPTYPE_MAIN, false, 0.0f) == "hide the main map, no fade". The stores follow the
        // parameter order too: ARTIST writes the show byte before the fade float (OnlineSelectRoute::
        // CheckForCompletedLoads 0x8249DE80: `li r11,1 ; stb r11,0x58(r1)` ahead of the `lfs`/`stfs`).
        void Construct(MapType leMapType, bool lbShow, f32 lfFadeTime)
        {
            meMapType  = leMapType;
            mbShow     = lbShow;
            mfFadeTime = lfFadeTime;
        }

        MapType GetMapType()  const { return meMapType; }    // DWARF :2023
        bool    GetShow()     const { return mbShow; }       // DWARF :2029
        f32     GetFadeTime() const { return mfFadeTime; }   // DWARF :2035

        s32 GetEventType() const { return 213; }

    private:
        MapType meMapType;    // payload +0x00 (DWARF :2042)
        f32     mfFadeTime;   // payload +0x04 (DWARF :2043)
        bool    mbShow;       // payload +0x08 (DWARF :2044; pads out to the attested 12)
    };  // id 213, payload 12 bytes -> wrapped record 24 on channel 41 / 42
    CGS_STATIC_ASSERT((sizeof(GuiEventShowHideSatNav) == 12),
                  "GuiEventShowHideSatNav is the 12-byte OutputViewState/InternalState payload");
    // ===============================================================================
    // id 559 -- the hovered crash-nav icon. CORRECTED 2026-08-29 (mainmenu wave): this
    // entry used to be `: public CgsGui::GuiEvent<559> { u8 maPayload[12]; }`, i.e. a
    // 12-byte GuiEvent header followed by twelve opaque bytes. Both halves were wrong and
    // the two ends of the wire prove it:
    //   PRODUCER  CrashNavMap::UpdateIconManager @0x824CBB5C / @0x824CC094 fill the record
    //             at +0x00 / +0x08 / +0x10 / +0x14 -- the FIRST field is at +0x00, so
    //             there is no header in front of it.
    //   CONSUMER  CrashNavIconRenderer::RecvEvent case 559 @0x8245656C reads doublewords
    //             at +0x00 and +0x08 and a word at +0x10 for its "cannot hover over two
    //             icon types at once" guard (BrnCrashNavIconRenderer.cpp:451), then copies
    //             three doublewords (24 bytes) into mHoveredEventIcon.
    //   SIZE      OutputViewState<GuiEventSetHoveredEventIcon> @0x824C2EE8: payload 24,
    //             record offset word 16 -> the payload is 8-ALIGNED and 24 bytes on the
    //             console. Twelve header bytes + twelve payload bytes cannot produce that
    //             field placement.
    // Written base-less with its own GetEventType(), exactly like GuiEventSetInspectedEventIcon
    // above. This retires the "kept file-local here rather than widening a shared catalogue
    // entry on one consumer's evidence" FLAG in BrnCrashNavMap_wJ_08.cpp (which now has BOTH
    // ends' evidence); that TU's file-local twin is left untouched and still agrees field
    // for field. DWARF (BrnGuiEventTypeDefs.h:2823) supplies the names.
    //
    // HOST WIDTH: mpcHoveredRoadName is 4 bytes on the X360 (payload 24, record 40) and 8
    // on the x64 host (payload 32, record 48). Never write those console numbers as
    // literals -- every poster takes sizeof().
    // ===============================================================================
    struct CGS_ALIGN(8) GuiEventSetHoveredEventIcon
    {
        CgsID       mHoveredDriveThroughID;  // +0x00 (DWARF :2826)
        CgsID       mHoveredPlayerID;        // +0x08 (DWARF :2827; the producer's rival id)
        u32         muHoveredEventID;        // +0x10 (DWARF :2825)
        const char* mpcHoveredRoadName;      // +0x14 on X360, +0x18 here (DWARF :2828)

        s32 GetEventType() const { return 559; }
    };  // id 559, X360 payload 24 -> wrapped record 40 on channel 41
}

namespace BrnGui
{
    struct GuiEventFriendListShowing : CgsGui::GuiEvent<94> { bool mbNowShowing; };
    typedef CgsGui::GuiEvent<580> GuiEventFreeburnChallengeRequestEveryPlayerStatus;
}
