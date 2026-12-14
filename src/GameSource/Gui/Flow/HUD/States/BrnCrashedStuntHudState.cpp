#include "GameSource/Gui/Flow/HUD/States/BrnCrashedStuntHudState.h"
#include "GameSource/Replays/BrnReplayGuiModuleStaticLayout.h"
#include "GameSource/Replays/Serialisers/BrnReplayGuiModuleSerialiser.h"
#include "GameShared/GameClasses/Containers/CgsHash.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "rw/math/fpu/scalar_operation.h"   // fpu::Clamp / IntRound
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"   // CgsDev::Message::gxMessageFilterFlags / KX_FILTER_GLOBAL
#include "GameSource/Gui/BrnGuiShared.h"   // gGuiResourceIdentifier / EGuiResourceId
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"   // GuiEventShowHideBoostBar
#include "GameSource/Gui/Flapt/BrnFlaptManager.h"
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponentUtils.h"
#include <cstring>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <xboxmath.h>
namespace BrnGui {
namespace {
    typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;
    #define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnCrashedStuntHudState.cpp"
}
const s32 CrashedStuntHudState::maiEventToObserve[12] =
{
      5,   6,   7,  21,  64, 377, 154, 156, 148, 320, 291, 140,
};
const s32 CrashedStuntHudState::miNumEventsObserved = 12;

// =======================================================================
//  The static .rdata resource table @0x82F26488 (count @0x82F264A8)
// =======================================================================
// Read straight out of the XEX image; the four 8-byte tuples end exactly where the count word
// begins, and that word reads 4, so the table's extent is self-confirming. Each id is named via
// off_82F278E0[id] from the same image -- the name table the FBurnMainHudState 42-entry and
// RaceMainHudState 21-entry recoveries used (re-checked here against RaceMain's published names:
// 192 -> "B5RaceHud", 32 -> "Timer", 24 -> "B5CompassComponent" all reproduce).
//
// All four are type 7 == E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE. Note the first entry names this
// state's own movie, B5CrashedStuntHud -- the crash screen the stub could never load.
CgsGui::sResourceTuple       CrashedStuntHudState::maResourcesToLoad[] =
{
    { 194u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5CrashedStuntHud
    {  38u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5CrashedHudMessages
    {  63u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5HelperComponents
    {  61u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5ControllerButtons
};
u32       CrashedStuntHudState::muNumResourcesToLoad = 4;
// DWARF cpp:50: a non-const `const char *` array (ARTIST reloads each label from .data, 0x82481810 area lwzx r5,r11,r27).
const char* CrashedStuntHudState::KAPC_SCORETALLY_FRAMELABELS[4] = {"default", "transin", "tallyscore", "transout"};
// ARTIST 0x82476318.
void CrashedStuntHudState::OnEnter()
{
    meInternalState = E_CRASHINTERNALSTATE_LOADING;
    meRunningState = E_CRASHRUNNINGSTATE_NONE;
    mpCache = 0;
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);
    mpStateInterface->GetAccessPointers()->GetSerialiser()->GetStaticLayout()->EndMessage();
    CgsGui::GuiAccessPointers* lpAccess = mpStateInterface->GetAccessPointers();
    BrnFlapt::FlaptManager* lpFlapt = lpAccess->GetFlaptManager();
    BrnFlapt::FileRef lFile = lpFlapt->GetFile(BrnFlapt::E_FLAPTFILE_HUD);
    mCrashHudAnimator = lFile.GetRootMovieClip().FindChildMovieClip("CrashHUD_mc");
    mCrashHudAnimator.ResetTimeline();
    mHudMessageComponent.Construct("crashHudMessages_mc", mpStateInterface, 0);
    GuiCache* lpCache = mpStateInterface->GetAccessPointers()->GetGuiCache();
    mHudMessageComponent.SetInGameMessagesQueue(lpCache->GetInGameMessagesQueue());
    mHudMessageComponent.Prepare("crashHudMessages_mc", lFile);
    mStuntScoreAnimator.Construct("StuntScore_anim", mpStateInterface, 0);
    mStuntMultiplierAnimator.Construct("MultiplierScore_anim", mpStateInterface, 0);
    mScoreTallyAnimator.Construct("ScoreTally_cpt", mpStateInterface, 0);
    mStuntRunScoreText.Construct("StuntScore_mc", mpStateInterface, 0);
    mStuntRunScoreText.SetAutoSize(true);
    mStuntRunMultiplierText.Construct("MultiplierScore_mc", mpStateInterface, 0);
    mbHudMessages = true;
    mbBoostBar = true;
    miStartScore = 0;
    miStartMultiplier = 0;
    miFinishScore = 0;
    miFinishMultiplier = 0;
    miCurrentScore = 0;
    miCurrentMultiplier = 0;
}

// ARTIST 0x82481CF0.
void CrashedStuntHudState::Update()
{
    switch (meInternalState)
    {
    case E_CRASHINTERNALSTATE_LOADING:
        meInternalState = E_CRASHINTERNALSTATE_LOADING;
        if (!UpdateLoading()) break;
    case E_CRASHINTERNALSTATE_WF_INIT:
        meInternalState = E_CRASHINTERNALSTATE_WF_INIT;
        if (!UpdateWFInit()) break;
    case E_CRASHINTERNALSTATE_SETUPSTATE:
        meInternalState = E_CRASHINTERNALSTATE_SETUPSTATE;
        if (!UpdateSetupState()) break;
    case E_CRASHINTERNALSTATE_RUNNING:
        meInternalState = E_CRASHINTERNALSTATE_RUNNING;
        UpdateRunning();
        break;
    case E_CRASHINTERNALSTATE_IDLE:
        meInternalState = E_CRASHINTERNALSTATE_IDLE;
        break;
    default:
        CGS_FAIL_STREAM_AT("Should never call update in the following state" << meInternalState, CGS_ARTIST_FILE, 201);
        break;
    }
    UpdatePermenant();
    reinterpret_cast<StateInputQueue*>(mpInGuiEventQueue)->Clear();
}

// ARTIST 0x8247D918 / 0x82475890.
bool CrashedStuntHudState::UpdateLoading()
{
    bool lbReturnValue = false;   // DWARF local

    if (mpCache != 0)
    {
        if (mbHudMessages)
        {
            mHudMessageComponent.SetController(mpCache->GetHudMessageController());
            mHudMessageComponent.SetDirector(mpCache->GetHudMessageDirector());
            mHudMessageComponent.SetGameMode(static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(mpCache->GetGameMode()));
        }

        if (mpCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            // The movie name comes from the resource-name table (ARTIST `lwz r4, 0x308(r11)` off
            // gGuiResourceIdentifier).
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_HUD_CRASHED_STUNT], 1);
            SetExpectedAptComponentList();
            lbReturnValue = true;
        }
    }

    return lbReturnValue;
}
bool CrashedStuntHudState::UpdateWFInit()
{
    bool lbReturnValue = false;   // DWARF local

    CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 272);

    if (mpCache->AreAllAptComponentsInitialised(E_GUIFLOW_HUD))
    {
        lbReturnValue = true;
    }

    return lbReturnValue;
}

// ARTIST 0x82475910, inline helper sub_824F87C0 hashes and appends each name.
void CrashedStuntHudState::SetExpectedAptComponentList()
{
    CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 762);
    mpCache->ClearExpectedAptComponentList(E_GUIFLOW_HUD);
    const char* lapcNames[] = { mStuntScoreAnimator.GetName(), mStuntMultiplierAnimator.GetName(),
        mScoreTallyAnimator.GetName(), mStuntRunScoreText.GetName(), mStuntRunMultiplierText.GetName() };
    for (u32 luIndex = 0; luIndex < sizeof(lapcNames) / sizeof(lapcNames[0]); ++luIndex)
    {
        const char* lpcName = lapcNames[luIndex];
        const u32 luHash = CgsContainers::CgsHash::CalculateHash(const_cast<char*>(lpcName), static_cast<s32>(std::strlen(lpcName)));
        mpCache->AppendExpectedAptComponentList(E_GUIFLOW_HUD, &luHash, 1);
    }
}

// ARTIST 0x8247D9E0. DWARF locals: lStrStream :292 (the streamed assert), KI_TEMP_STRING_LENGTH :294 / lacTempString :295 and
// lShowHideBoostBar :310; the stunt-run score and multiplier come through GuiCache::GetLastStuntScore / GetLastStuntMultiplier
// (DWARF h:1057 / :1061), and the hud flag through SetHudMessagingActive (h:857).
bool CrashedStuntHudState::UpdateSetupState()
{
    CGS_ASSERT_STREAM_AT(mpCache != 0, "Cache pointer should be valid by now as its used in the WFInit stage", CGS_ARTIST_FILE, 294);
    mbBoostBar = false;
    mbHudMessages = true;
    GuiEventShowHideBoostBar lShowHideBoostBar;   // :310
    lShowHideBoostBar.mbShow = false;
    mpStateInterface->OutputViewState(lShowHideBoostBar);
    miStartScore = mpCache->GetLastStuntScore();
    miStartMultiplier = mpCache->GetLastStuntMultiplier();
    miFinishScore = mpCache->GetLastStuntMultiplier() * mpCache->GetLastStuntScore();
    miFinishMultiplier = 1;   // ARTIST 0x8247DAEC: the store of 1 follows the product's loads, after the first compare's operand
    const s32 KI_TEMP_STRING_LENGTH = 16;   // :294
    char lacTempString[KI_TEMP_STRING_LENGTH];   // :295
    if (miStartScore > 0 && miFinishScore > 0)
    {
        CgsCore::SnPrintf(lacTempString, KI_TEMP_STRING_LENGTH - 1, "%d", miStartScore);
        mStuntRunScoreText.SetLocalisedText("STUNT_RUN_COMBO_SCORE", static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(9), 1, lacTempString, 11);
        if (miStartMultiplier > 1)
        {
            CgsCore::SnPrintf(lacTempString, KI_TEMP_STRING_LENGTH - 1, "%d", miCurrentMultiplier);
            mStuntRunMultiplierText.SetLocalisedText("STUNTRUN_MULT_FORMAT", static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(9), 1, lacTempString, 11);
        }
        else mStuntRunMultiplierText.SetText("");
    }
    else
    {
        mStuntRunScoreText.SetText("");
        mStuntRunMultiplierText.SetText("");
    }
    meRunningState = E_CRASHRUNNINGSTATE_TRANSIN;
    mScoreTallyAnimator.Run(KAPC_SCORETALLY_FRAMELABELS[meRunningState]);
    CGS_ASSERT_AT(mpCache != 0, "mpCache", CGS_ARTIST_FILE, 358);   // ARTIST 0x8247DBE0, li r5,0x166
    mpCache->SetHudMessagingActive(true);
    return true;
}

// ARTIST 0x82481650.
bool CrashedStuntHudState::UpdateRunning()
{
    bool lbReturnValue = false;   // DWARF lbReturnValue
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent != 0)
    {
        switch (liEventId)
        {
        case 21:
        {
            const CgsGui::GuiEventAptTriggerPayload* lpAptTrigger =
                reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);   // DWARF lpAptTrigger
            // ARTIST 0x824816E0.. tests 1 (nothing), then 4, with the filtered print laid out first: a switch on the
            // trigger type whose default is the "Unexpected Apt Trigger" message.
            switch (lpAptTrigger->meEventType)
            {
            case 1:
                break;

            case 4:
                if (mbHudMessages)
                {
                    if (std::strcmp(lpAptTrigger->mpacComponentName, "ScoreTally_cpt") == 0)
                    {
                        if (miStartScore > 0 && miFinishScore > 0)
                        {
                            // ARTIST 0x824817C4 calls the header-inline postfix operator++ (0x82473918).
                            meRunningState++;
                            if (meRunningState == E_CRASHRUNNINGSTATE_COUNT)
                            {
                                lbReturnValue = true;
                                meRunningState = E_CRASHRUNNINGSTATE_NONE;
                            }
                            else
                            {
                                mScoreTallyAnimator.AddOutputAptViewState("apt_Transition", KAPC_SCORETALLY_FRAMELABELS[meRunningState], false);
                                if (meRunningState == E_CRASHRUNNINGSTATE_TALLYSCORE)
                                    mfTallyScoreStartTime = mpCache->GetTime();
                            }
                        }
                    }
                    else if (std::strcmp(lpAptTrigger->mpacComponentName, "crashHudMessages_mc") == 0)
                        mHudMessageComponent.EndTransition();
                }
                break;

            default:
                if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "Unexpected Apt Trigger in CrashedStuntHudState::UpdateRunning\n";
                }
                break;
            }
            break;
        }

        case 154:
        {
            // ARTIST 0x824816F0..0x82481704 builds the full 64-bit Drive Away message ID.
            if (mbHudMessages && *reinterpret_cast<const CgsID*>(lpEvent) !=
                ((static_cast<u64>(0x5BBA2B74u) << 32) | 0x4F8C0000u))
                mHudMessageComponent.AddMessage(lpEvent);
            break;
        }

        case 156:
            if (mbHudMessages)
                mHudMessageComponent.TerminateMessages();
            break;

        default:
            break;
        }

        liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }
    if (mbHudMessages) mHudMessageComponent.Update();
    UpdateCrashRunningState();
    return lbReturnValue;
}

// ARTIST 0x8247DC10: two-second score/multiplier tally. The jump table (0x8247DC50) sends NONE / TRANSIN / TRANSOUT to
// the shared tail and TALLYSCORE to the tally; any other state is the streamed assert (DWARF lStrStream :697).
void CrashedStuntHudState::UpdateCrashRunningState()
{
    switch (meRunningState)
    {
    case E_CRASHRUNNINGSTATE_NONE:
    case E_CRASHRUNNINGSTATE_TRANSIN:
    case E_CRASHRUNNINGSTATE_TRANSOUT:
        break;

    case E_CRASHRUNNINGSTATE_TALLYSCORE:
        if (miStartScore > 0 && miFinishScore > 0)
        {
            const int32_t KI_TEMP_STRING_LENGTH = 32;   // DWARF :634
            char lacTempString[KI_TEMP_STRING_LENGTH];   // :635

            // :638..:653. The clamp is rw::math::fpu::Clamp<float> (0x82001CC0 0.0f, 0x82001C98 1.0f), the rounding
            // IntRound<float> (the floor sequence at 0x8247DD2C..0x8247DD88); the lerps are the fused fmadds.
            f32 lfProgression = rw::math::fpu::Clamp<f32>((mpCache->GetTime() - mfTallyScoreStartTime) * 0.5f, 0.0f, 1.0f);
            f32 lfNewScore = static_cast<f32>(miStartScore) + (static_cast<f32>(miFinishScore) - static_cast<f32>(miStartScore)) * lfProgression;
            s32 liNewScore = rw::math::fpu::IntRound<f32>(lfNewScore);
            f32 lfNewMultiplier = static_cast<f32>(miStartMultiplier) + (static_cast<f32>(miFinishMultiplier) - static_cast<f32>(miStartMultiplier)) * lfProgression;
            s32 liNewMultiplier = rw::math::fpu::IntRound<f32>(lfNewMultiplier);

            if (miCurrentScore != liNewScore)
            {
                miCurrentScore = liNewScore;
                CgsCore::SnPrintf(lacTempString, KI_TEMP_STRING_LENGTH - 1, "%d", miCurrentScore);
                mStuntRunScoreText.SetLocalisedText("STUNT_RUN_COMBO_SCORE", static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(9), 1, lacTempString, 11);
            }
            if (miCurrentMultiplier != liNewMultiplier)
            {
                miCurrentMultiplier = liNewMultiplier;
                if (miCurrentMultiplier > 1)
                {
                    CgsCore::SnPrintf(lacTempString, KI_TEMP_STRING_LENGTH - 1, "%d", miCurrentMultiplier);
                    mStuntRunMultiplierText.SetLocalisedText("STUNTRUN_MULT_FORMAT", static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(9), 1, lacTempString, 11);
                    mStuntMultiplierAnimator.AddOutputAptViewState("apt_Transition", "bounce", false);
                }
                else
                {
                    mStuntRunMultiplierText.SetText("");
                    mStuntMultiplierAnimator.AddOutputAptViewState("apt_Transition", "default", false);
                }
            }
        }
        break;

    default:
        CGS_FAIL_STREAM_AT("Unhandled CrashRunning state " << meRunningState << " in CrashedStuntHudState::UpdateCrashRunningState()\n", CGS_ARTIST_FILE, 710);
        break;
    }

    GuiAudioEventResults lAudioEventResults;   // DWARF :702
    lAudioEventResults.Construct(miCurrentScore, 0.0f);
    mpStateInterface->OutputGuiEvent(lAudioEventResults);
}

// ARTIST 0x8247DF68.
void CrashedStuntHudState::OnLeave()
{
    // DWARF (_compile/BrnGuiHUDUnity.cpp): MovieClipRef::ResetTimeline and
    // InGameMessagesQueue::ClearPending inlined.
    mCrashHudAnimator.ResetTimeline();
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
    mpStateInterface->PlayAptMovie("", 1);
    if (mpCache)
    {
        mpCache->GetInGameMessagesQueue()->ClearPending();
    }
}

    void CrashedStuntHudState::UpdatePermenant()
    {
        const CgsModule::Event* lpEvent;   // DWARF cpp:544
        s32 liEventSize;                   // :545
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);   // :546
        while (lpEvent != 0)
        {
            // Case-group order follows DWARF's local declaration lines (:557 cache, :565 crashing state, :577 hide HUD),
            // which is the source order the switch's hoisted string loads depend on.
            switch (liEventId)
            {
            case 64:
                {
                    // The queued record is a GuiEventCache (BrnGuiEventTypeDefs.h:824); ARTIST 0x82476AC4 / 0x82476B24
                    // reads its cache pointer at +0 of the event twice (assert, then the store). The message names the
                    // sibling class: it is the console's own text.
                    const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);   // :557
                    CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in CrashedHudState::Update", CGS_ARTIST_FILE, 571);
                    mpCache = lpCacheEvent->mpCachePointer;
                }
                break;

            case 377:
                {
                    // ARTIST 0x82476B40: GuiPlayerCrashingStateChangeEvent's state word, 1 (LEAVE_CRASHED) or 3
                    // (LEAVE_TAKEDOWN) sends END_CSTNT; the starts are no-ops here.
                    const GuiPlayerCrashingStateChangeEvent* lpPlayerCrashingStateChangeEvent =
                        reinterpret_cast<const GuiPlayerCrashingStateChangeEvent*>(lpEvent);   // :565
                    if (lpPlayerCrashingStateChangeEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_CRASHED ||
                        lpPlayerCrashingStateChangeEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_TAKEDOWN)
                    {
                        SendStateEvent("END_CSTNT");
                    }
                }
                break;

            case 148:
                {
                    // The queued record is a GuiEventShowHideHud (BrnGuiDemangledEventTypes.h); ARTIST 0x82476A84 reads
                    // its flag as a byte at +0 of the event.
                    const GuiEventShowHideHud* lpHideHudMsg = reinterpret_cast<const GuiEventShowHideHud*>(lpEvent);   // :577
                    if (!lpHideHudMsg->mbShow)
                        SendStateEvent("PAUSE");
                }
                break;

            case 320:
            case 291:
                SendStateEvent("PAUSE");
                break;

            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }
}
