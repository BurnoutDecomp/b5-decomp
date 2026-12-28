// BrnGuiDebugComponent.cpp
// Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   BrnGui::GuiDebugComponent::GetSingletonPtr @ 0x824ECC40
//
// Loads the static singleton pointer (X360 off_82FB5080), runs a non-fatal null guard
// (the X360 fires the "mspSingletonThis" assert when the pointer is null but returns it
// either way), and returns it. The X360-baked assert file/line are discarded per project
// convention; the stringized condition matches the X360 assert message text.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiDebugComponent.cpp"
#include "GameSource/Gui/BrnGuiDebugComponent.h"
#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "GameSource/Gui/BrnGuiRaceCarInfoEvent.h"
#include "GameSource/Gui/Flow/PostEvent/States/Online/BrnOnlineInstantResults.h"
#include "GameSource/Gui/Flow/PostEvent/States/Offline/BrnOfflineInstantResults.h"
#include <cmath>
#include <cfloat>
#include "GameSource/Gui/Events/BrnGuiEventAudioTrax.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameSource/Gui/Flow/HUD/States/BrnRaceMainHudState.h"
#define CGS_ARTIST_FILE_CGSMODULEUTILS "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleUtils.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

#include "GameShared/GameClasses/Core/CgsID.h"   // CgsIDCompress (TriggerPostEvent's unlock ids)
#include "GameSource/Gui/BrnGuiModule.h"         // GuiModule::mGuiCache (TriggerPostEvent)
#include "GameSource/Gui/BrnGuiKeyboard.h"
#include "GameSource/Gui/BrnGuiKeyboardHost.h"

#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"

#include <cstring>                               // strlen / strncpy / memset

// Original byte82FB5098 is owned by the actual Apt communicator TU.
extern bool gbLogGuiAudioTriggers;

// Existing compatibility provider; the original wrapper always disables screen checking.

namespace
{
    // ARTIST82FB5920: original file-global count, not reset by Construct.
    u32 guGuiDebugUpdateCount = 0;

    const char* const gpcRaceHudElementLabels[21] =
    {
        "GAME_ICON",
        "HUD_MESSAGES",
        "BOOST_BAR",
        "BOOST_MSGS",
        "COUNTDOWN",
        "COUNTDOWN_RENDERS",
        "EVENT_INFO",
        "DISTRICT_MARKER",
        "SAT_NAV",
        "SAT_NAV_STATIC",
        "PLAYER_POSITION_TABLE",
        "FRIENDS_LIST",
        "REPLAY_INDICATOR",
        "ABOVE_CAR_ICONS",
        "EVENT_END_TIMER",
        "ROAD_RULE_CPT",
        "PREEVENT_OVERLAY",
        "MUGSHOT_CPT",
        "PAYBACK_CPT",
        "PLAYER_STATS_CPT",
        "SHOWTIME_BAR",
    };

    // ARTIST 0x82F2759C..0x82F275BB: four mutable {event id, threshold} rows.
    struct WorstCaseHudScheduleEntry
    {
        s32 miEventId;
        f32 mfThreshold;
    };
    static WorstCaseHudScheduleEntry gaWorstCaseHudSchedule[4] =
    {
        { 6,   0.5f },
        { 333, 0.5f },
        { 343, 0.5f },
        { 335, 1.0f },
    };
    CGS_STATIC_ASSERT((sizeof(WorstCaseHudScheduleEntry) == 8), "ARTIST schedule rows are 8 bytes");

    // The posted records are the DWARF types (BrnGuiUnity CU: lGuiEventRunFsm :415 / :449 is a
    // GuiEventRunFsm, lActivateList :499 a GuiEventControllerInputPressed), both derived from
    // CgsModule::Event. The id-144 record is 24 bytes, the id-6 record 8 (ARTIST leaves its
    // miPadId at +0 unwritten).
    CGS_STATIC_ASSERT((sizeof(BrnGui::GuiEventRunFsm) == 24), "ARTIST id-144 payload is 24 bytes");
    CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventControllerInputPressed) == 8),
        "ARTIST id-6 payload is 8 bytes");
    // (Blank lines keep this file's later __LINE__-based assert at its recorded line.)










    CGS_STATIC_ASSERT((sizeof(BrnGui::GuiEventRoadRuleEnter) == 112), "ARTIST id-333 payload is 112 bytes");
}

namespace BrnGui
{

// X360 off_82FB5080 -- the live singleton instance, populated when the debug component
// is constructed. Defaults to null until then.
GuiDebugComponent* GuiDebugComponent::mspSingletonThis = 0;

// ARTIST827E5D38/40. No module, singleton, display, PFX, base-active or link field reset.
// GuiDebugComponent::GuiDebugComponent is implicit: DWARF BrnGuiDebugComponent.h:78 lists no declaration line.
    // the base CgsDev::DebugComponent constructor is compiler-generated (DWARF h:61)
    // Empty: mInputQueue's own constructor (BaseVariableEventQueue(), DecFIGS CgsVariableEventQueue.h:51) stores
    // the one sentinel byte ARTIST shows (0x827E5D40); the DWARF dump names no MarkUnconstructed, and an explicit
    // call here stored it a second time.

// ARTIST82505488. The original base Construct call is folded to
// the empty8284CB38 body, so it has no source operation here. In particular,
// do not replace it with the current base provider's additional field resets.
void GuiDebugComponent::Construct(GuiModule* lpGuiModule)
{
    CGS_ASSERT_STREAM_AT(lpGuiModule,
        "Invalid Gui module passed to GuiDebugComponent::Construct", CGS_ARTIST_FILE, 92);
    mspSingletonThis = this;
    // ARTIST 0x82505528 calls the empty base Construct (folded at 0x8284CB38, registered alias
    // CgsDev::DebugComponent::Construct); the PS3 table has it at :96, between :94 and :97.
    CgsDev::DebugComponent::Construct();
    mpGuiModule = lpGuiModule;
    mbSpeedoVisible = false;
    mSpeedoInfo.miPlayerMPH = 0;
    mSpeedoInfo.miPlayerRPM = 0;
    mSpeedoInfo.miPlayerGear = 0;
    mfSafePercent = 85.0f;
    mbRenderGui = true;
    mbMiniMapVisible = true;
    mbPriEventOverride = false;
    mbShow43Area = false;
    mbShowSafeArea = false;
    mfFontSpacing = 100.0f;
    mInputQueue.Construct();
    miScreenFlowStreamingMode = 1;
    maStreamingOptions[0].miValue = 0;
    maStreamingOptions[1].miValue = 1;
    miDebugPlayerRank = 0;
    miDebugFinishPos = 1;
    mbDebugFinishRankup = true;
    mPFXHookEnumeration.miHookNameCount = -1;
    maStreamingOptions[0].mpcName = "Off";
    miCurrentPFXHookIndex = -1;
    maStreamingOptions[2].miValue = 2;
    maStreamingOptions[1].mpcName = "Load current only";
    mbDebugFinishUnlockFreeCar = true;
    mbDebugFinishUnlockNormalCar = true;
    maStreamingOptions[2].mpcName = "Preload adjacent";
    mbDebugFinishUnlockRival = true;
    mbDebugOfflineInstantResults = false;
    mbDebugOnlineInstantResults = false;
    CgsCore::StrCpy(macCurrentPFXHookName, KI_PFX_HOOK_NAME_LENGTH, "Trigger PFX Hook (N/A)");
    mbWorstCaseHudActive = false;
    mbWorstCaseHudAlreadyActive = false;
    mbToggleableRaceHUDEnabled = false;
    mfWorstCaseUpdateTime = 0.0f;
    // ARTIST82505618 loads21, not the near-ancestor's22. Retain the
    // declared array shape and the target's unwritten final element.
    // DWARF BrnGuiDebugComponent.cpp:154 names the loop index `i`.
    for (s32 i = 0; i < 21; ++i)
        mabTogglableRaceHUDElementsState[i] = true;
}

// ARTIST8250C998. Preserve the read pass, then the separate write pass
// which flushes this real component queue into the supplied GUI input.
void GuiDebugComponent::Update(CgsGui::CgsGuiModuleIO::InputBuffer* lpInputBuffer)
{
    // DWARF's locals (BrnGuiDebugComponent.cpp:314..:322): lpEvent / liEventSize / liEventId are
    // not initialised (ARTIST 0x8250C9B8..C8 has no stores before GetFirstEvent).
    static s32 giDebugComponent = 0;   // DWARF :380
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId;
    const CgsGui::CgsGuiModuleIO::InputBuffer* lpConstGuiInputBuffer = lpInputBuffer;
    lpConstGuiInputBuffer->LockForRead();
    const CgsGui::CgsGuiModuleIO::InputBuffer::GuiEventInputQueue* lpEvents =
        lpConstGuiInputBuffer->GetGuiEvents();
    liEventId = lpEvents->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent)
    {
        switch (liEventId)
        {
        case 64:
        {
            const GuiCache* lpGuiCache = *reinterpret_cast<GuiCache* const*>(lpEvent);
            CGS_ASSERT_AT(lpGuiCache,
                "lpGuiCache", CGS_ARTIST_FILE, 334);
            std::memcpy(&mPFXHookEnumeration, lpGuiCache->GetPFXHookEnumeration(),
                sizeof(mPFXHookEnumeration));
            if (mPFXHookEnumeration.miHookNameCount > 0 && miCurrentPFXHookIndex == -1)
            {
                SetRange(&miCurrentPFXHookIndex, 0, mPFXHookEnumeration.miHookNameCount - 1);
                miCurrentPFXHookIndex = 0;
            }
            break;
        }
        case 147:
        {
            const GuiEventUpdateHud* lpUpdateHudEvent = reinterpret_cast<const GuiEventUpdateHud*>(lpEvent);
            mSpeedoInfo = *lpUpdateHudEvent;
            break;
        }
        }
        liEventId = lpEvents->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }
    lpConstGuiInputBuffer->UnlockForRead();
    if (miCurrentPFXHookIndex != -1)
    {
        CgsCore::SPrintf(macCurrentPFXHookName, KI_PFX_HOOK_NAME_LENGTH,
            "Trigger PFX Hook %s", mPFXHookEnumeration.mapHookNames[miCurrentPFXHookIndex]);
    }
    CGS_ASSERT_AT(lpInputBuffer,
        "lpInputBuffer", CGS_ARTIST_FILE_CGSMODULEUTILS, 238);
    lpInputBuffer->LockForWrite();
    lpInputBuffer->GetGuiEvents()->AppendGuiQueue(mInputQueue);
    CGS_ASSERT_AT(lpInputBuffer,
        "lpInputBuffer", CGS_ARTIST_FILE_CGSMODULEUTILS, 248);
    lpInputBuffer->UnlockForWrite();
    mInputQueue.Clear();
    if (++giDebugComponent == 3600)
    {
        CgsDev::DebugInterface lDebugInterface;
        lDebugInterface.GetDebugManager().ActivateComponent(this);
    }
}

// ARTIST825076D0..82507710 in the actual enclosing module Destruct.
// The base call resolves to the observed no-op8284CB38; it adds no reset.
void GuiDebugComponent::Destruct()
{
    CGS_ASSERT_AT(mpGuiModule != NULL,
        "mpGuiModule != NULL", CGS_ARTIST_FILE, 169);
    mpGuiModule = 0;
    mInputQueue.Destruct();
    // ARTIST 0x825076F8..0x82507710: the base teardown is the out-of-line empty CgsDev::DebugComponent::Destruct
    // (0x8284CB38, a bare blr; DecFIGS 0xB178D0).
    CgsDev::DebugComponent::Destruct();
}

// ARTIST8250CBC8. This helper has a native typed-input caller in GuiModule::Update, but that
// caller is not mounted by the selected host no-argument Update path. Keep the real provider
// and its queue/payload contract independently reviewable until that wrapper is recovered.
void GuiDebugComponent::UpdateWorstCaseHUD(CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInputBuffer)
{
    // DWARF's block-scoped records (cpp:410 .. :558), each posted through AddGuiEvent<T>.
    CGS_ASSERT_AT(lpGuiInputBuffer,
        "lpGuiInputBuffer", CGS_ARTIST_FILE, 403);

    if (!mbWorstCaseHudActive)
    {
        if (mbWorstCaseHudAlreadyActive == true)   // ARTIST 0x8250CC20 compares with 1
        {
            CgsGui::CgsGuiModuleIO::InputBuffer::GuiEventInputQueue* lpEventQueue =
                lpGuiInputBuffer->GetGuiEvents();
            CGS_ASSERT_AT(lpEventQueue != NULL,
                "lpEventQueue != NULL", CGS_ARTIST_FILE, 411);

            {
                GuiEventRunFsm lGuiEventRunFsm;
                lGuiEventRunFsm.mInitialStateId = 0;
                lGuiEventRunFsm.mFsmId = CgsIDCompress("BRNFBFSM");
                lGuiEventRunFsm.meFsmToRun = E_GUI_HUD_EVENT;
                lGuiEventRunFsm.meFlowToUse = E_GUIFLOW_HUD;
                lpEventQueue->AddGuiEvent(lGuiEventRunFsm);
            }

            GuiEventUpdateSatNav::msbForceWorstCase = false;
            GuiEventRoadRuleUpdate::msfWorstCaseTimeElapsed = 0.0f;
            GuiEventNetworkPlayerList::msbWorstCaseHudActive = false;
            GuiEventNetworkPlayerStatus::msbWorstCaseHudActive = false;
            GuiEventRoadRuleUpdate::msbWorstCaseHudActive = false;
            GuiRaceCarInfoEvent::msbForceWorstCase = false;
        }
        mbWorstCaseHudAlreadyActive = false;
    }
    else
    {
        CgsGui::CgsGuiModuleIO::InputBuffer::GuiEventInputQueue* lpEventQueue =
            lpGuiInputBuffer->GetGuiEvents();
        CGS_ASSERT_AT(lpEventQueue != NULL,
            "lpEventQueue != NULL", CGS_ARTIST_FILE, 435);

        if (!mbWorstCaseHudAlreadyActive)
        {
            mbWorstCaseHudAlreadyActive = true;
            mfWorstCaseUpdateTime = 0.0f;

            {
                GuiEventRunFsm lGuiEventRunFsm;
                lGuiEventRunFsm.mInitialStateId = 0;
                lGuiEventRunFsm.mFsmId = CgsIDCompress("BRNEVENTFSM");
                lGuiEventRunFsm.meFsmToRun = E_GUI_HUD_EVENT;
                lGuiEventRunFsm.meFlowToUse = E_GUIFLOW_HUD;
                lpEventQueue->AddGuiEvent(lGuiEventRunFsm);
            }

            {
                GuiEventPrepareForModeStart lPrepareModeStart;
                // Checkpoint arrays, road-rage threshold, and tail bytes are untouched.
                lPrepareModeStart.mfModeTimeLimit = 0.0f;
                lPrepareModeStart.mfNeedForBronze = 0.0f;
                lPrepareModeStart.mfNeedForSilver = 0.0f;
                lPrepareModeStart.mfNeedForGold = 0.0f;
                lPrepareModeStart.meGameModeType = BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY; // 15
                lPrepareModeStart.miCurrentRound = 0;
                lPrepareModeStart.mbIsOnline = 1;
                lPrepareModeStart.mu8CheckpointCount = 0;
                lPrepareModeStart.muEventJunctionID = 0;
                lPrepareModeStart.mu8CarCount = 8;
                lPrepareModeStart.muJunctionID = 0;
                lPrepareModeStart.mPursuedCarId = 0;
                lPrepareModeStart.mu8DifficultyLevel = 0;
                lPrepareModeStart.mbOnlineLobbyTransition = 0;
                lPrepareModeStart.miPursuitRivalTotalDamage = -1;
                lpEventQueue->AddGuiEvent(lPrepareModeStart);
            }

            GuiEventUpdateSatNav::msbForceWorstCase = true;
            GuiEventNetworkPlayerList::msbWorstCaseHudActive = true;
            GuiEventNetworkPlayerStatus::msbWorstCaseHudActive = true;
            GuiEventRoadRuleUpdate::msbWorstCaseHudActive = true;
            GuiRaceCarInfoEvent::msbForceWorstCase = true;
        }

        mfWorstCaseUpdateTime += mpGuiModule->mGuiCache.GetTimeStep();

        for (s32 i = 0; i < 4; ++i)
        {
            if (mfWorstCaseUpdateTime > gaWorstCaseHudSchedule[i].mfThreshold)
            {
                switch (gaWorstCaseHudSchedule[i].miEventId)
                {
                case 6:
                {
                    CgsGui::GuiEventControllerInputPressed lActivateList;
                    lActivateList.miButtonId = 40;
                    lpEventQueue->AddGuiEvent(lActivateList);
                    gaWorstCaseHudSchedule[i].mfThreshold = rw::math::fpu::MAX_FLOAT;   // 0x8206F11C
                    break;
                }
                case 343:
                {
                    GuiEventRoadRuleChangeMode lStartTimeRule;
                    lStartTimeRule.meScoreType = BrnGameState::E_ACTIVE_ROAD_RULE_OFFLINE_TIME;
                    lpEventQueue->AddGuiEvent(lStartTimeRule);
                    gaWorstCaseHudSchedule[i].mfThreshold = rw::math::fpu::MAX_FLOAT;   // 0x8206F11C
                    break;
                }
                case 333:
                {
                    PlayerName lRoadPlayer;
                    lRoadPlayer.Construct("sk8trMhole");

                    GuiEventRoadRuleEnter lSetRoadTimeBoundaries;
                    lSetRoadTimeBoundaries.maFriendLeader[0] = lRoadPlayer;
                    lSetRoadTimeBoundaries.maAILeaderId[0] = 0;
                    lSetRoadTimeBoundaries.maeRoadRuleLeaderType[0] = E_ROADRULELEADERTYPE_FRIEND;
                    lSetRoadTimeBoundaries.mabChallenge[0] = false;
                    lSetRoadTimeBoundaries.maiBestValues[0] = 0x147260;
                    lSetRoadTimeBoundaries.mRoadId = static_cast<CgsID>(0x60DA2);
                    lSetRoadTimeBoundaries.miRoadIndex = static_cast<BrnStreetData::RoadIndex>(1);
                    lpEventQueue->AddGuiEvent(lSetRoadTimeBoundaries);
                    break;
                }
                case 335:
                {
                    GuiEventRoadRuleBegin lBeginFakeRoad;
                    lBeginFakeRoad.meRuleType = BrnStreetData::E_SCORE_TYPE_TIME;
                    lpEventQueue->AddGuiEvent(lBeginFakeRoad);
                    gaWorstCaseHudSchedule[i].mfThreshold = rw::math::fpu::MAX_FLOAT;   // 0x8206F11C
                    break;
                }
                }
            }
        }

        GuiEventRoadRuleUpdate::msfWorstCaseTimeElapsed = mfWorstCaseUpdateTime;
        GuiEventNetworkPlayerStatus::msbStatusSwitch =
            !GuiEventNetworkPlayerStatus::msbStatusSwitch;

        // Posted without being filled: ARTIST 0x8250CF18..0x8250CF3C writes no field of the record.
        GuiEventRaceDistanceRemaining lUpdatePlayerTable;
        lpEventQueue->AddGuiEvent(lUpdatePlayerTable);
    }
}

// Actual native vtable820CE7E0 slots3/4, including shared ICF GetPath.
const char* GuiDebugComponent::GetName() const
{
    return "Gui Module";
}

const char* GuiDebugComponent::GetPath() const
{
    return "Gui";
}

// @ 0x824ECC40
// GetSingletonPtr is header-inline (BrnGuiDebugComponent.h).

void GuiDebugComponent::OnActivate()
{
    RegisterVariable(&mbRenderGui, "Render GUI Objects");
    RegisterVariable(&mbDebugOfflineInstantResults, "Debug Offline Results Screen");
    RegisterVariable(&mbDebugOnlineInstantResults, "Debug Online Results Screen");
    RegisterFunction(&GuiDebugComponent::EnterCarSelectCallback, this, "Trigger Car Select");
    RegisterFunction(&GuiDebugComponent::TriggerIntroCallback, this, "Trigger Intro");
    RegisterFunction(&GuiDebugComponent::TriggerPostEventCallback, this, "Trigger Offline Post Event");
    RegisterVariable(&miDebugFinishPos, "    Finish position:");
    SetRange(&miDebugFinishPos, 1, 8);
    RegisterVariable(&mbDebugFinishRankup, "    Do rank-up in post-event:");
    RegisterVariable(&miDebugPlayerRank, "    Rank at start of post-event:");
    SetRange(&miDebugPlayerRank, 0, 6);
    RegisterVariable(&mbDebugFinishUnlockNormalCar, "    Do unlock livery car (BR end):");
    RegisterVariable(&mbDebugFinishUnlockFreeCar, "    Do unlock free car (rank up):");
    RegisterVariable(&mbDebugFinishUnlockRival, "    Do unlock rival:");
    RegisterFunction(&GuiDebugComponent::OpenCrashNavCallback, this, "Trigger crash nav");
    RegisterFunction(&GuiDebugComponent::MiniMapSwitchCallback, this, "Toggle MiniMap Visibility");
    RegisterVariable(&mbMiniMapVisible, "   MiniMap Visibility: ");
    SetReadOnly(&mbMiniMapVisible, true);
    RegisterVariable(&mbSpeedoVisible, "Speedo Visibility: ");
    RegisterFunction(&GuiDebugComponent::ToggleShow43AreaCallback, this, "Show/Hide 4:3 Area");
    RegisterFunction(&GuiDebugComponent::ToggleShowSafeAreaCallback, this, "Show/Hide Safe Area");
    RegisterVariable(&mfSafePercent, "   Safe Area:");
    SetRange(&mfSafePercent, 70.0f, 100.0f);
    RegisterFunction(&GuiDebugComponent::ChangeFontSpacingCallback, this, "Change Font Spacing");
    RegisterVariable(&mfFontSpacing, "   Spacing percentage:");
    SetRange(&mfFontSpacing, 30.0f, 250.0f);
    // Actual inherited mpGuiView, then the shared View mbUpdateFlash field.
    RegisterVariable(&mpGuiModule->mpGuiView->mbUpdateFlash, "Update Flash");
    RegisterFunction(&GuiDebugComponent::BootupProfileCallback, this, "Bootup Load/Save Profile");
    RegisterFunction(&GuiDebugComponent::AutosaveProfileCallback, this, "Autosave Profile");
    RegisterFunction(&GuiDebugComponent::SaveProfileCallback, this, "Save Profile");
    RegisterFunction(&GuiDebugComponent::LoadProfileCallback, this, "Load Profile");
    RegisterFunction(&GuiDebugComponent::ShowKeyboardCallback, this, "Show Keyboard");
    RegisterVariable(&::gbLogGuiAudioTriggers, "Toggle Audio Trigger Debug Spew");
    RegisterFunction(&GuiDebugComponent::PlayMovieCallback, this, "Play/stop test movie");
    RegisterFunction(&GuiDebugComponent::RotateThroughFontsCallback, this, "Select next font as default");
    RegisterFunction(&GuiDebugComponent::RotateThroughFontEffectsCallback, this, "Select next font effect");
    RegisterFunction(&GuiDebugComponent::TriggerPFXCallback, this, macCurrentPFXHookName);
    RegisterVariable(&miCurrentPFXHookIndex, "  Current Hook");
    SetRange(&miCurrentPFXHookIndex, -1, -1);
    RegisterFunction(&GuiDebugComponent::TriggerClosePFXCallback, this, "Trigger PFX CloseMenu");
    RegisterFunction(&GuiDebugComponent::ToggleGenericHUDPriorityOverrideCallback, this,
        "Toggle Generic HUD Priority Event Overrides");
    RegisterVariable(&mbPriEventOverride, "Priority Overrides On");
    RegisterVariable(&miScreenFlowStreamingMode, "Screen Flow Streaming");
    SetOptions(&miScreenFlowStreamingMode, maStreamingOptions);
    SetRange(&miScreenFlowStreamingMode, 0, 2);
    RegisterFunction(&GuiDebugComponent::TriggerEATraxComponentCallback, this,
        "Components", "Trigger EA Trax Component");
    RegisterFunction(&GuiDebugComponent::TriggerOnlineInviteCallback, this,
        "Components", "Trigger Receive Online Invite");
    RegisterFunction(&GuiDebugComponent::TriggerPaybackComponent, this,
        "Components", "Trigger Payback Component");
    RegisterVariable(&mbWorstCaseHudActive, "Race HUD Toggling", "Enable Worst Case HUD");
    RegisterVariable(&mbToggleableRaceHUDEnabled, "Race HUD Toggling", "Enable Toggling Race HUD");
    SetChangeCallback(&mbToggleableRaceHUDEnabled,
        &GuiDebugComponent::ToggleRaceHudComponentsCallback,
        reinterpret_cast<void*>(static_cast<uintptr_t>(21)));
    for (s32 liItem = 0; liItem < 21; ++liItem)
    {
        RegisterVariable(&mabTogglableRaceHUDElementsState[liItem],
            "Race HUD Toggling", gpcRaceHudElementLabels[liItem]);
        SetChangeCallback(&mabTogglableRaceHUDElementsState[liItem],
            &GuiDebugComponent::ToggleRaceHudComponentsCallback,
            reinterpret_cast<void*>(static_cast<uintptr_t>(liItem)));
    }
    CgsGui::GuiEvent<500> lEnumerateHooks;
    mInputQueue.AddEvent(&lEnumerateHooks, 500, sizeof(lEnumerateHooks));
}

// ARTIST8250CFE0..CFF0: original empty tag, one unwritten byte.
void GuiDebugComponent::TriggerIntro()
{
    CgsGui::GuiEvent<288> lTriggerIntroEvent;
    mInputQueue.AddEvent(&lTriggerIntroEvent, 288, sizeof(lTriggerIntroEvent));
}

// ARTIST8250D140..D150: original empty tag, one unwritten byte.
void GuiDebugComponent::RotateThroughFonts()
{
    CgsGui::GuiEvent<226> lMessage;
    mInputQueue.AddEvent(&lMessage, 226, sizeof(lMessage));
}

// ARTIST8250D090..D0A0: original empty tag, one unwritten byte.
void GuiDebugComponent::RotateThroughFontEffects()
{
    CgsGui::GuiEvent<227> lMessage;
    mInputQueue.AddEvent(&lMessage, 227, sizeof(lMessage));
}

// ARTIST8250D578..D588: original empty tag, one unwritten byte.
void GuiDebugComponent::PlayMovie()
{
    CgsGui::GuiEvent<511> lGoToVideoEvent;
    mInputQueue.AddEvent(&lGoToVideoEvent, 511, sizeof(lGoToVideoEvent));
}

// ARTIST8250D628..D638: original empty tag, one unwritten byte.
void GuiDebugComponent::OpenCrashNav()
{
    CgsGui::GuiEvent<228> lMessage;
    mInputQueue.AddEvent(&lMessage, 228, sizeof(lMessage));
}

// ARTIST8250D6D8..D6E8: original empty tag, one unwritten byte.
void GuiDebugComponent::OpenCarSelect()
{
    CgsGui::GuiEvent<229> lMessage;
    mInputQueue.AddEvent(&lMessage, 229, sizeof(lMessage));
}

// ARTIST8250D828..D838: original empty tag, one unwritten byte.
void GuiDebugComponent::TriggerClosePFX()
{
    CgsGui::GuiEvent<497> lEvent;
    mInputQueue.AddEvent(&lEvent, 497, sizeof(lEvent));
}

// ARTIST8250D1F0..D214 stores the actual f32 payload, with no event prefix.
void GuiDebugComponent::ChangeFontSpacing()
{
    const f32 lfSpacing = mfFontSpacing * 0.01f;
    mInputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lfSpacing),
        62, sizeof(lfSpacing));
}

// ARTIST8250D2B0..D2D0 toggles the actual flag but does not fill the tag byte.
void GuiDebugComponent::ToggleGenericHUDPriorityOverride()
{
    mbPriEventOverride = !mbPriEventOverride;
    CgsGui::GuiEvent<230> lMessage;
    mInputQueue.AddEvent(&lMessage, 230, sizeof(lMessage));
}

// ARTIST8250D4B8..D4DC publishes the same bool stored in the actual member.
void GuiDebugComponent::MiniMapSwitch()
{
    const bool lbVisible = !mbMiniMapVisible;
    mbMiniMapVisible = lbVisible;
    mInputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lbVisible),
        205, sizeof(lbVisible));
}

// ARTIST824ED1C8..D4 /824ED270..27C inline the two original simple toggles.
void GuiDebugComponent::ToggleShow43Area()
{
    mbShow43Area = !mbShow43Area;
}

void GuiDebugComponent::ToggleShowSafeArea()
{
    mbShowSafeArea = !mbShowSafeArea;
}

// ARTIST8250D648; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::EnterCarSelectCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "EnterCarSelectCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1101);
    static_cast<GuiDebugComponent*>(lpUserData)->OpenCarSelect();
}

// ARTIST8250CF50; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::TriggerIntroCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "Invalid data pointer sent to GuiDebugComponent::TriggerIntro", CGS_ARTIST_FILE, 753);
    static_cast<GuiDebugComponent*>(lpUserData)->TriggerIntro();
}

// ARTIST82513140; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::TriggerPostEventCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "Invalid data pointer sent to GuiDebugComponent::TriggerPostEventCallback", CGS_ARTIST_FILE, 766);
    static_cast<GuiDebugComponent*>(lpUserData)->TriggerPostEvent();
}

// ARTIST8250D598; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::OpenCrashNavCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "OpenCrashNavCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1075);
    static_cast<GuiDebugComponent*>(lpUserData)->OpenCrashNav();
}

// ARTIST8250D428; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::MiniMapSwitchCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "MiniMapSwitchCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1008);
    static_cast<GuiDebugComponent*>(lpUserData)->MiniMapSwitch();
}

// ARTIST824ED138; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::ToggleShow43AreaCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "ToggleShow43AreaCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1036);
    static_cast<GuiDebugComponent*>(lpUserData)->ToggleShow43Area();
}

// ARTIST824ED1E0; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::ToggleShowSafeAreaCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "ToggleShowSafeAreaCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1049);
    static_cast<GuiDebugComponent*>(lpUserData)->ToggleShowSafeArea();
}

// ARTIST8250D160; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::ChangeFontSpacingCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "Invalid data in the callback", CGS_ARTIST_FILE, 887);
    static_cast<GuiDebugComponent*>(lpUserData)->ChangeFontSpacing();
}

// ARTIST8250D4E8; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::PlayMovieCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "PlayMovieCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1022);
    static_cast<GuiDebugComponent*>(lpUserData)->PlayMovie();
}

// ARTIST8250D0B0; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::RotateThroughFontsCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "Invalid data in the callback", CGS_ARTIST_FILE, 873);
    static_cast<GuiDebugComponent*>(lpUserData)->RotateThroughFonts();
}

// ARTIST8250D000; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::RotateThroughFontEffectsCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "Invalid data in the callback", CGS_ARTIST_FILE, 859);
    static_cast<GuiDebugComponent*>(lpUserData)->RotateThroughFontEffects();
}

// ARTIST8250D6F8; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::TriggerPFXCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "TriggerPFXCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1179);
    static_cast<GuiDebugComponent*>(lpUserData)->TriggerPFX();
}

// ARTIST8250D798; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::TriggerClosePFXCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "TriggerPFXCloseCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1192);
    static_cast<GuiDebugComponent*>(lpUserData)->TriggerClosePFX();
}

// ARTIST8250D220; plain void(void*) callback, original assert-and-continue.
void GuiDebugComponent::ToggleGenericHUDPriorityOverrideCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "Invalid data in the callback", CGS_ARTIST_FILE, 900);
    static_cast<GuiDebugComponent*>(lpUserData)->ToggleGenericHUDPriorityOverride();
}

// ARTIST824F7CF0. Decode the actual VMADD fields as VA*VC+VB;
// their last two printed IDA operands are in physical-field order.
void GuiDebugComponent::DrawDebugFrame1280(CgsDev::Debug2DImmediateRender* lpDisplay,
    Vector4 lv4Rect, CgsDev::RGBA lColour, f32 lfBorderSize)
{
    // DWARF cpp:780 lv2DebugScreen / :782 lfX1 / :783 lfY1 / :784 lfX2 / :785 lfY2: the 1280x720 rectangle scaled
    // to the virtual screen, one unit inside it. The SDK's operator / multiplies by the reciprocal (0x8203A46C is
    // 1 / 1280, 0x82057DD0 is 1 / 720).
    Vector2 lv2DebugScreen = lpDisplay->GetVirtualScreenSize();

    float lfX1 = lv4Rect[0] / 1280.0f * lv2DebugScreen.X() + 1.0f;
    float lfY1 = lv4Rect[1] / 720.0f * lv2DebugScreen.Y() + 1.0f;
    float lfX2 = lv4Rect[2] / 1280.0f * lv2DebugScreen.X() - 1.0f;
    float lfY2 = lv4Rect[3] / 720.0f * lv2DebugScreen.Y() - 1.0f;

    lpDisplay->DrawFrame(lfX1, lfY1, lfX2, lfY2, lColour, lfBorderSize);
}

// ARTIST824FD010. Function-local rectangle constants are native1280x720 coordinates.
void GuiDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    static const Vector4 sv4RectWidescreen(0.0f, 0.0f, 1280.0f, 720.0f);
    static const Vector4 sv4Rect43(160.0f, 0.0f, 1120.0f, 720.0f);

    if (mbShow43Area)
    {
        DrawDebugFrame1280(lpDisplay, sv4Rect43, rw::RGBA(0, 255, 0, 255), 1.0f);
    }

    if (mbShowSafeArea)
    {
        // DWARF cpp:582 lv4ScreenRect / :585 lv4Offset / :588 lv4SafeRect: the rectangle shrunk about the centre of
        // the full screen (ARTIST 0x824FD17C..0x824FD258 takes the half sizes from sv4RectWidescreen in both cases).
        Vector4 lv4ScreenRect = mbShow43Area ? sv4Rect43 : sv4RectWidescreen;
        Vector4 lv4Offset((sv4RectWidescreen[2] - sv4RectWidescreen[0]) * 0.5f,
                          (sv4RectWidescreen[3] - sv4RectWidescreen[1]) * 0.5f,
                          (sv4RectWidescreen[2] - sv4RectWidescreen[0]) * 0.5f,
                          (sv4RectWidescreen[3] - sv4RectWidescreen[1]) * 0.5f);
        Vector4 lv4SafeRect = (lv4ScreenRect - lv4Offset) * (mfSafePercent * 0.01f) + lv4Offset;
        DrawDebugFrame1280(lpDisplay, lv4SafeRect, rw::RGBA(255, 0, 0, 255), 1.0f);
    }

    if (mpGuiModule->mScreenFlow.mpStateOnlineInstantResults && mbDebugOnlineInstantResults)
        mpGuiModule->mScreenFlow.mpStateOnlineInstantResults->RenderDebug(lpDisplay);
    if (mpGuiModule->mScreenFlow.mpStateOfflineInstantResults && mbDebugOfflineInstantResults)
        mpGuiModule->mScreenFlow.mpStateOfflineInstantResults->RenderDebug(lpDisplay);
    if (mbSpeedoVisible)
    {
        const f32 KF_SPEEDO_X_POS = 50.0f;           // 0x820138DC
        const f32 KF_SPEEDO_Y_POS_SPEED = 50.0f;     // 0x820138DC
        const f32 KF_SPEEDO_Y_POS_RPM = 80.0f;       // 0x82004A18
        const f32 KF_SPEEDO_Y_POS_GEAR = 110.0f;     // 0x820199F8
        const f32 KF_SPEEDO_TEXT_SIZE = 30.0f;       // 0x82004F5C

        char lacBuffer[1024];
        CgsDev::StrStream lStrStream(lacBuffer, sizeof(lacBuffer));
        lStrStream << "SPEED : " << mSpeedoInfo.miPlayerMPH << "mph \n";
        lpDisplay->DrawText(lStrStream.GetBuffer(), KF_SPEEDO_X_POS, KF_SPEEDO_Y_POS_SPEED, KF_SPEEDO_TEXT_SIZE, rw::RGBA(200, 255, 255, 255));
        lStrStream.Reset();
        lStrStream << "RPM : " << mSpeedoInfo.miPlayerRPM << " \n";
        lpDisplay->DrawText(lStrStream.GetBuffer(), KF_SPEEDO_X_POS, KF_SPEEDO_Y_POS_RPM, KF_SPEEDO_TEXT_SIZE, rw::RGBA(200, 255, 255, 255));
        lStrStream.Reset();
        lStrStream << "GEAR : " << mSpeedoInfo.miPlayerGear << " \n";
        lpDisplay->DrawText(lStrStream.GetBuffer(), KF_SPEEDO_X_POS, KF_SPEEDO_Y_POS_GEAR, KF_SPEEDO_TEXT_SIZE, rw::RGBA(200, 255, 255, 255));
        lStrStream.Reset();
    }
}

// ARTIST824ED288. lpUserData is an integer menu index, not a component pointer.
void GuiDebugComponent::ToggleRaceHudComponentsCallback(void* lpValue, void* lpData)
{
    (void)lpValue;
    // DWARF cpp:1284 / :1285. ARTIST 0x824ED2E0..0x824ED304: the id 21 (the master toggle) tests the flag and
    // falls to either ForceReenter call; any other id returns unless the flag is set.
    int32_t liComponentEnum = static_cast<int32_t>(reinterpret_cast<uintptr_t>(lpData));
    RaceMainHudState* lpRaceMainHUD = GetSingletonPtr()->mpGuiModule->mHudFlow.mpRaceMainHudState;

    if (liComponentEnum == 21)
    {
        if (GetSingletonPtr()->mbToggleableRaceHUDEnabled)
            lpRaceMainHUD->ForceReenter(true, GetSingletonPtr()->mabTogglableRaceHUDElementsState);
        else
            lpRaceMainHUD->ForceReenter(false, 0);
    }
    else if (GetSingletonPtr()->mbToggleableRaceHUDEnabled)
    {
        lpRaceMainHUD->ForceReenter(true, GetSingletonPtr()->mabTogglableRaceHUDElementsState);
    }
}

// ARTIST825131E0: zero exactly the two bit words and song index, then set preview.
// The record's three trailing padding bytes remain unwritten.
void GuiDebugComponent::TriggerEATraxComponent()
{
    GuiEATraxNewTrackEvent lTraxEvent;
    lTraxEvent.mRemainingSongs.Construct();
    lTraxEvent.miSongIndex = 0;
    lTraxEvent.mbPreview = 1;
    mInputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lTraxEvent),
        502, sizeof(lTraxEvent));
}

// ARTIST82513228: original buddy-notification order is notification/count/name.
void GuiDebugComponent::TriggerOnlineInviteComponent()
{
    GuiEventBuddyNotification lBuddyNotificationEvent;
    lBuddyNotificationEvent.mBuddyName.Construct("Linus T");
    lBuddyNotificationEvent.meBuddyNotification = static_cast<BrnNetwork::EBuddyNotification>(0);
    lBuddyNotificationEvent.miNumBuddies = 0;
    mInputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lBuddyNotificationEvent),
        105, sizeof(lBuddyNotificationEvent));
}

// These two original callbacks contain no null diagnostic or additional guard.
void GuiDebugComponent::TriggerEATraxComponentCallback(void* lpUserData)
{
    static_cast<GuiDebugComponent*>(lpUserData)->TriggerEATraxComponent();
}

void GuiDebugComponent::TriggerOnlineInviteCallback(void* lpUserData)
{
    static_cast<GuiDebugComponent*>(lpUserData)->TriggerOnlineInviteComponent();
}

// ARTIST8250D848 ignores its registered user-data and uses the real singleton/cache.
void GuiDebugComponent::TriggerPaybackComponent(void* lpUserData)
{
    (void)lpUserData;
    // DWARF cpp:1265 lNewPaybackAvailable. The player index goes to the victim first and the
    // aggressor copies it (ARTIST 0x8250D8B4/B8 stw +4 then +0; PS3 0x... v3 then v2 = v3).
    GuiDirtyTrickNewEvent lNewPaybackAvailable;
    lNewPaybackAvailable.meTrickType = static_cast<BrnNetwork::EPaybackType>(0);
    lNewPaybackAvailable.meAggressorActiveRaceCarIndex =
        lNewPaybackAvailable.meVictimActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(
            GetSingletonPtr()->mpGuiModule->mGuiCache.GetPlayerActiveRaceCarIndex());
    // AddEvent takes the queue's untyped record pointer (ARTIST 0x8237FA20: r4 = &lNewPaybackAvailable,
    // r5 = 177, r6 = 0xC; DWARF AddGuiEvent<GuiDirtyTrickNewEvent>): the typed payload goes in by address.
    GetSingletonPtr()->mInputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lNewPaybackAvailable),
        177, sizeof(lNewPaybackAvailable));
}

// Original command is gated only by the actual SystemUserProfile state word.
void GuiDebugComponent::BootupProfile()
{
    if (mpGuiModule->mSystemUserProfile.miState == 1)
        mpGuiModule->mProfileHost.Bootup();
}

// Original command is gated only by the actual SystemUserProfile state word.
void GuiDebugComponent::SaveProfile()
{
    if (mpGuiModule->mSystemUserProfile.miState == 1)
        mpGuiModule->mProfileHost.Save();
}

// Original command is gated only by the actual SystemUserProfile state word.
void GuiDebugComponent::LoadProfile()
{
    if (mpGuiModule->mSystemUserProfile.miState == 1)
        mpGuiModule->mProfileHost.Load();
}

// ARTIST825238E0: same original manager/handler and autosave latch/time owners.
void GuiDebugComponent::AutosaveProfile()
{
    mpGuiModule->AutosaveProfile(0);   // PS3 cpp:957; ARTIST expands it (0x825238F0..0x82523958)
}

// ARTIST82523970; original assertion and continuation into the real command.
void GuiDebugComponent::BootupProfileCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "BootupProfileCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1114);
    static_cast<GuiDebugComponent*>(lpUserData)->BootupProfile();
}

// ARTIST82523A30; original assertion and continuation into the real command.
void GuiDebugComponent::AutosaveProfileCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "AutosaveProfileCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1127);
    static_cast<GuiDebugComponent*>(lpUserData)->AutosaveProfile();
}

// ARTIST82523AD0; original assertion and continuation into the real command.
void GuiDebugComponent::SaveProfileCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "SaveProfileCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1140);
    static_cast<GuiDebugComponent*>(lpUserData)->SaveProfile();
}

// ARTIST82527998; original assertion and continuation into the real command.
void GuiDebugComponent::LoadProfileCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "LoadProfileCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1153);
    static_cast<GuiDebugComponent*>(lpUserData)->LoadProfile();
}

// DecFIGS BrnGuiUnity.cpp attributes this forwarding call to GuiModule::ShowKeyboard.
inline void GuiDebugComponent::ShowKeyboard()
{
    mpGuiModule->ShowKeyboard();
}

// ARTIST824FD478. The native callback asserts on null userdata, then continues.
void GuiDebugComponent::ShowKeyboardCallback(void* lpUserData)
{
    CGS_ASSERT_STREAM_AT(lpUserData,
        "ShowKeyboardCallback: Invalid data in the callback", CGS_ARTIST_FILE, 1166);

    static_cast<GuiDebugComponent*>(lpUserData)->ShowKeyboard();
}

// Post event 495 for the hook picked in the debug menu: every maximum weight 1.0 and the hook's
// name (asserted to fit the event's 32-character name field, then strncpy'd). Nothing is posted
// while no hook is selected (index -1). The console never writes the GUID word (ARTIST 0x8250D2FC..0x8250D324
// stores only the six weights), so it stays unwritten here too.
void GuiDebugComponent::TriggerPFX()
{
    if (miCurrentPFXHookIndex == -1)
        return;

    GuiPFXHookEvent lEvent;
    lEvent.mfMaximumBloomWeight        = 1.0f;
    lEvent.mfMaximumVignetteWeight     = 1.0f;
    lEvent.mfMaximumBlurWeight         = 1.0f;
    lEvent.mfMaximumDepthOfFieldWeight = 1.0f;
    lEvent.mfMaximum2DTintWeight       = 1.0f;
    lEvent.mfMaximum3DTintWeight       = 1.0f;

    // DWARF calls: CgsCore::StrnCpy (its "String too long: " assert is inlined, ARTIST 0x8250D354..0x8250D3F4)
    // and AddGuiEvent<GuiPFXHookEvent>.
    CgsCore::StrnCpy(lEvent.macName, mPFXHookEnumeration.mapHookNames[miCurrentPFXHookIndex], KI_MAX_PFX_ID_LENGTH);

    // ARTIST8250D408..18 posts this complete64-byte payload.
    CGS_STATIC_ASSERT((sizeof(GuiPFXHookEvent) == 64), "event495 payload is64 bytes");
    mInputQueue.AddGuiEvent(lEvent);
}

// Post the payload-less event 291, then a made-up offline post-event result (event 289) to the
// GUI and record the same result in the GUI cache. The result carries the current game mode (0
// when none), score 5318008, time 69.42, the debug finish position and rank settings, and -- for
// a first place only -- the car / free car / rival unlocks and the rank-up flag the debug menu
// selected. DWARF BrnGuiDebugComponent.cpp:650..:654 lists the locals lTriggerOfflinePostEvent and
// lOfflinePostEvent; the statement order follows the PS3 line table (:656 .. :741).
void GuiDebugComponent::TriggerPostEvent()
{
    GuiEventTriggerOfflinePostEvent lTriggerOfflinePostEvent;
    mInputQueue.AddGuiEvent(lTriggerOfflinePostEvent);

    GuiEventOfflinePostEvent lOfflinePostEvent;
    lOfflinePostEvent.mPostEventData.meFinishedGameModeType = mpGuiModule->mGuiCache.GetGameMode();
    if (lOfflinePostEvent.mPostEventData.meFinishedGameModeType == -1)
        lOfflinePostEvent.mPostEventData.meFinishedGameModeType = 0;

    lOfflinePostEvent.mPostEventData.mBeatenRival            = 0x52D41;
    lOfflinePostEvent.mPostEventData.miModeScore             = 5318008;
    // 69.42f is the .rdata literal at 0x82076A98 (ARTIST 0x82513020 lfs).
    lOfflinePostEvent.mPostEventData.mfTime                  = 69.42f;
    lOfflinePostEvent.mPostEventData.miPlayerFinishPosition  = static_cast<s8>(miDebugFinishPos);
    lOfflinePostEvent.mPostEventData.mbCrashedOut            = false;
    lOfflinePostEvent.mPostEventData.mbTimedOut              = false;
    lOfflinePostEvent.mPostEventData.mbEliminated            = false;
    lOfflinePostEvent.mPostEventData.maCarsToUnlockFromSpecialEvent.Clear();
    lOfflinePostEvent.mPostEventData.mbHasUnlockedFreeCar    = false;
    lOfflinePostEvent.mPostEventData.mNewlyUnlockedFreeCarID = 0;
    lOfflinePostEvent.mPostEventData.mNewlyUnlockedRivalID   = 0;

    if (miDebugFinishPos == 1)
    {
        lOfflinePostEvent.mPostEventData.maCarsToUnlockFromSpecialEvent.Clear();
        if (mbDebugFinishUnlockNormalCar)
        {
            lOfflinePostEvent.mPostEventData.maCarsToUnlockFromSpecialEvent.Append(CgsIDCompress("PUSMC01"));
            lOfflinePostEvent.mPostEventData.maCarsToUnlockFromSpecialEvent.Append(CgsIDCompress("XUSM1B1"));
        }
        if (mbDebugFinishUnlockFreeCar)
        {
            lOfflinePostEvent.mPostEventData.mbHasUnlockedFreeCar    = true;
            lOfflinePostEvent.mPostEventData.mNewlyUnlockedFreeCarID = CgsIDCompress("PASBCC01");
        }
        lOfflinePostEvent.mPostEventData.mbHasRankedUp = mbDebugFinishRankup;
        if (mbDebugFinishUnlockRival)
            lOfflinePostEvent.mPostEventData.mNewlyUnlockedRivalID = CgsIDCompress("PUSCC01");
    }

    // PS3 :702 / :704..:707 (the first arm, ranks 0..4: old = rank, new = rank + 1, not completed) and
    // :711..:723 (rank 5 completes the last rank with old = rank; any higher rank has neither).
    if (miDebugPlayerRank <= 4)
    {
        lOfflinePostEvent.mPostEventData.miPlayerOldRank     = miDebugPlayerRank;
        lOfflinePostEvent.mPostEventData.miPlayerNewRank     = miDebugPlayerRank + 1;
        lOfflinePostEvent.mPostEventData.mbCompletedLastRank = false;
    }
    else if (miDebugPlayerRank == 5)
    {
        lOfflinePostEvent.mPostEventData.miPlayerOldRank     = miDebugPlayerRank;
        lOfflinePostEvent.mPostEventData.miPlayerNewRank     = -1;
        lOfflinePostEvent.mPostEventData.mbCompletedLastRank = true;
    }
    else
    {
        lOfflinePostEvent.mPostEventData.miPlayerOldRank     = -1;
        lOfflinePostEvent.mPostEventData.miPlayerNewRank     = -1;
        lOfflinePostEvent.mPostEventData.mbCompletedLastRank = true;
    }
    lOfflinePostEvent.mPostEventData.mbCountsTowardsProgression = true;

    mInputQueue.AddGuiEvent(lOfflinePostEvent);
    // Cast evidence: ARTIST 0x82513120..0x82513130 passes the record's address as the Event* argument of
    // GuiCache::RecEvent (r4 = r1+0x60, id 0x121, size 0xC0); the tree's GuiEventOfflinePostEvent is a flat
    // 192-byte record (BrnGuiEventTypeDefs.h) with no Event base, as CgsGuiEvent.h:380's AddGuiEvent also converts.
    mpGuiModule->mGuiCache.RecEvent(reinterpret_cast<const CgsModule::Event*>(&lOfflinePostEvent),
        lOfflinePostEvent.GetEventType(), static_cast<s32>(sizeof(lOfflinePostEvent)));
}

} // namespace BrnGui

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_CGSMODULEUTILS
