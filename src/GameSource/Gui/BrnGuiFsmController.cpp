// BrnGuiFsmController.cpp
// Reconstructed from BURNOUT_X360_ARTIST.XEX.

#include "GameSource/Gui/BrnGuiFsmController.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsID.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Gui/Model/CgsModelModuleIO.h"
#include "GameShared/GameClasses/Fsm/Resources/CgsLuaCodeResource.h"
#include "GameSource/Gui/Flow/BrnBaseFlow.h"
#define CGS_ARTIST_BRNGUIFSMCONTROLLER_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiFsmController.cpp"
namespace BrnGui
{
namespace
{
    const char* const KAC_BLANK_FSM_ID = " ";

}

// @ 0x824F1940
void GuiFsmController::Construct()
{
    mpGuiModelModule = 0;
    mpFSMAllocator = 0;
    mePrepareStage = E_PREPARESTAGE_START;

    for (s32 liCounter = 0; liCounter < KU_NUM_FLOWS; ++liCounter)
    {
        mapFlows[liCounter] = 0;
        maeFlowLoadState[liCounter] = E_FLOWLOADSTAGE_UNLOADED;
        maHashToLoad[liCounter] = 0;
        mapLoadNotification[liCounter] = 0;
        mapUnloadNotification[liCounter] = 0;
        mbFsmTransitionPending[liCounter] = false;

        // ARTIST824F19A0..19B4 leaves the initial-state word untouched. The initial state
        // id and the waiting flag are written after the change request (ARTIST 0x824F19A8
        // / 0x824F19E8, the same order as the PS3 body).
        mFsmToChangeTo[liCounter].meFlowToUse = E_GUIFLOW_COUNT;
        mFsmToChangeTo[liCounter].meFsmToRun = E_GUI_HUD_NUMSFSMS;
        mInitialStateId[liCounter] = 0;
        mFsmToChangeTo[liCounter].mFsmId = CgsIDCompress(" ");
        mCurrentFsm[liCounter] = mFsmToChangeTo[liCounter];
        mbModeManagerWaitingForResponse[liCounter] = false;
    }

}

// @ 0x824F1BE8
bool GuiFsmController::Prepare(CgsGui::ModelModule* lpGuiModelModule,
                               CgsMemory::HeapMalloc* lpFSMAllocator)
{
    // ARTIST inlines this into GuiModule::Prepare at 0x8251913C..0x8251917C: a stage switch whose arms fall
    // through (0 stores the stage, 1 stores the stage and the two pointers, 2 stores the stage).
    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        mePrepareStage = E_PREPARESTAGE_START;
    case E_PREPARESTAGE_SETPOINTERS:
        mePrepareStage = E_PREPARESTAGE_SETPOINTERS;
        mpGuiModelModule = lpGuiModelModule;
        mpFSMAllocator = lpFSMAllocator;
    case E_PREPARESTAGE_DONE:
        mePrepareStage = E_PREPARESTAGE_DONE;
        break;
    }

    return true;
}

// @ 0x824F9918 (cpp:388); the stream assert is cpp:390.
void GuiFsmController::RunFsm(const GuiEventRunFsm* lpEvent)
{
    CGS_ASSERT_STREAM_AT((lpEvent->meFlowToUse >= E_GUIFLOW_FIRST) && (lpEvent->meFlowToUse < E_GUIFLOW_COUNT),
                         "Invalid FlowToUse in the event", CGS_ARTIST_BRNGUIFSMCONTROLLER_FILE, 390);

    mbFsmTransitionPending[lpEvent->meFlowToUse] = true;
    mbModeManagerWaitingForResponse[lpEvent->meFlowToUse] = true;
    mFsmToChangeTo[lpEvent->meFlowToUse] = *lpEvent;

    if (maeFlowLoadState[lpEvent->meFlowToUse] == E_FLOWLOADSTAGE_UNLOADED)
    {
        RunQueuedFsm(lpEvent->meFlowToUse);
    }
    else if (maeFlowLoadState[lpEvent->meFlowToUse] == E_FLOWLOADSTAGE_RUNNING)
    {
        maeFlowLoadState[lpEvent->meFlowToUse] = E_FLOWLOADSTAGE_FSMSHUTDOWN;
    }
}

// @ 0x824F1A00
void GuiFsmController::RunQueuedFsm(GuiFlow leFlowToUse)
{
    maHashToLoad[leFlowToUse] = mFsmToChangeTo[leFlowToUse].mFsmId;
    CgsIDConvertToString(mFsmToChangeTo[leFlowToUse].mFsmId, maacNameToLoad[leFlowToUse]);
    mInitialStateId[leFlowToUse] = mFsmToChangeTo[leFlowToUse].mInitialStateId;

    for (s32 liIndex = 0; liIndex < KI_FSM_NAME_LENGTH; ++liIndex)
    {
        if (maacNameToLoad[leFlowToUse][liIndex] == ' ')
        {
            maacNameToLoad[leFlowToUse][liIndex] = 0;
            break;
        }
    }

    maeFlowLoadState[leFlowToUse] = E_FLOWLOADSTAGE_TRIGGERLOAD;
    mbFsmTransitionPending[leFlowToUse] = false;

    mCurrentFsm[leFlowToUse] = mFsmToChangeTo[leFlowToUse];
    mFsmToChangeTo[leFlowToUse].meFlowToUse = E_GUIFLOW_COUNT;
    mFsmToChangeTo[leFlowToUse].meFsmToRun = E_GUI_HUD_NUMSFSMS;
    mFsmToChangeTo[leFlowToUse].mFsmId = CgsIDCompress(KAC_BLANK_FSM_ID);
    mFsmToChangeTo[leFlowToUse].mInitialStateId = CgsIDCompress(KAC_BLANK_FSM_ID);
}

// @ 0x825148C8 (cpp:127). TriggerLoadUnload (DWARF cpp:420) is inlined here: ARTIST has no copy of it, and the
// PS3 body (0x59FDD0) shows its UNLOAD path storing &mDummyUnloadNotification and returning, which is why the
// TRIGGERUNLOAD arm's own `mapUnloadNotification = 0` store survives in front of it. The arms sit in the code
// order of 0x82514B2C..0x82514D80: FSMSHUTDOWN, TRIGGERUNLOAD, WFUNLOAD, TRIGGERLOAD, WFLOAD, default.
void GuiFsmController::Update(CgsGui::ModelIO::InputBuffer* lpModelInputBuffer,
                              const CgsGui::ModelIO::OutputBuffer* lpModelOutputBuffer)
{
    CGS_ASSERT_STREAM_AT(mpGuiModelModule != 0, "The Model Module isn't valid yet. Call Construct() first",
                         CGS_ARTIST_BRNGUIFSMCONTROLLER_FILE, 132);

    const CgsGui::ModelIO::OutputBuffer::GuiNotificationQueue* lpLoadNotifications =
        lpModelOutputBuffer->GetLoadNotifications();
    CGS_ASSERT_STREAM_AT(lpLoadNotifications != 0, "Invalid queue in BrnGuiFsmController::Update",
                         CGS_ARTIST_BRNGUIFSMCONTROLLER_FILE, 135);

    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId = lpLoadNotifications->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent != 0)
    {
        switch (liEventId)
        {
            case 14:
            {
                const CgsGui::GuiEventLoadNotification* lpLoadNotification =
                    static_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
                switch (lpLoadNotification->muLoadRequestId)
                {
                    case 13: mapLoadNotification[E_GUIFLOW_SCREEN]  = lpLoadNotification; break;
                    case 14: mapLoadNotification[E_GUIFLOW_HUD]     = lpLoadNotification; break;
                    case 15: mapLoadNotification[E_GUIFLOW_OVERLAY] = lpLoadNotification; break;
                }
                break;
            }
            case 16:
            {
                const CgsGui::GuiEventUnloadNotification* lpUnloadNotification =
                    static_cast<const CgsGui::GuiEventUnloadNotification*>(lpEvent);
                switch (lpUnloadNotification->muLoadRequestId)
                {
                    case 13: mapUnloadNotification[E_GUIFLOW_SCREEN]  = lpUnloadNotification; break;
                    case 14: mapUnloadNotification[E_GUIFLOW_HUD]     = lpUnloadNotification; break;
                    case 15: mapUnloadNotification[E_GUIFLOW_OVERLAY] = lpUnloadNotification; break;
                }
                break;
            }
        }

        liEventId = lpLoadNotifications->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }

    for (GuiFlow leFlowIterator = E_GUIFLOW_FIRST; leFlowIterator < E_GUIFLOW_COUNT; leFlowIterator++)
    {
        if (mapFlows[leFlowIterator] == 0)
            continue;

        switch (maeFlowLoadState[leFlowIterator])
        {
            case E_FLOWLOADSTAGE_RUNNING:
            case E_FLOWLOADSTAGE_UNLOADED:
                break;

            case E_FLOWLOADSTAGE_FSMSHUTDOWN:
                if (!mapFlows[leFlowIterator]->Release())
                    break;
                maeFlowLoadState[leFlowIterator] = E_FLOWLOADSTAGE_TRIGGERUNLOAD;
                // fall through

            case E_FLOWLOADSTAGE_TRIGGERUNLOAD:
                mapUnloadNotification[leFlowIterator] = 0;
                TriggerLoadUnload(leFlowIterator, CgsGui::E_GUI_RESOURCEREQUEST_UNLOAD, lpModelInputBuffer);
                maeFlowLoadState[leFlowIterator] = E_FLOWLOADSTAGE_WFUNLOAD;
                // fall through

            case E_FLOWLOADSTAGE_WFUNLOAD:
                if (mapUnloadNotification[leFlowIterator] == 0)
                    break;
                if (mbFsmTransitionPending[leFlowIterator])
                    RunQueuedFsm(leFlowIterator);
                mapUnloadNotification[leFlowIterator] = 0;
                maeFlowLoadState[leFlowIterator] = E_FLOWLOADSTAGE_TRIGGERLOAD;
                // fall through: ARTIST 0x82514B9C runs straight into the load arm at 0x82514BA0

            case E_FLOWLOADSTAGE_TRIGGERLOAD:
                mapLoadNotification[leFlowIterator] = 0;
                TriggerLoadUnload(leFlowIterator, CgsGui::E_GUI_RESOURCEREQUEST_LOAD, lpModelInputBuffer);
                maeFlowLoadState[leFlowIterator] = E_FLOWLOADSTAGE_WFLOAD;
            // fall through

            case E_FLOWLOADSTAGE_WFLOAD:
                if (mapLoadNotification[leFlowIterator] != 0)
                {
                    if (mbFsmTransitionPending[leFlowIterator])
                    {
                        TriggerLoadUnload(leFlowIterator, CgsGui::E_GUI_RESOURCEREQUEST_UNLOAD, lpModelInputBuffer);
                        maeFlowLoadState[leFlowIterator] = E_FLOWLOADSTAGE_WFUNLOAD;
                        mapLoadNotification[leFlowIterator] = 0;
                    }
                    else
                    {
                        // DWARF cpp:336 lpLuaStateMachineData. The notification's handle is read raw, twice
                        // dereferenced with no null test (ARTIST 0x82514C98 / 0x82514CA8, PS3 :341).
                        CgsResource::LuaCodeResource* lpLuaStateMachineData =
                            static_cast<CgsResource::LuaCodeResource*>(
                                mapLoadNotification[leFlowIterator]->mResourceHandle.GetResource()->GetMemoryResource());

                        mapFlows[leFlowIterator]->PrepareLua(lpLuaStateMachineData,
                                                             mpFSMAllocator,
                                                             mInitialStateId[leFlowIterator]);
                        mapLoadNotification[leFlowIterator] = 0;
                        maeFlowLoadState[leFlowIterator] = E_FLOWLOADSTAGE_RUNNING;
                        mInitialStateId[leFlowIterator] = 0;
                    }
                }
                break;

            default:
                CGS_FAIL_STREAM_AT("Invalid case in FsmController Update for Fsm(" << leFlowIterator << ")",
                                   CGS_ARTIST_BRNGUIFSMCONTROLLER_FILE, 360);
                break;
        }
    }
}

// DWARF cpp:420. LOAD builds the request record `lRequest` (cpp:423) for the flow's FSM bundle and posts it; the
// request id is the flow's own (13 / 14 / 15), the stream assert for any other flow is cpp:488. UNLOAD only
// points the flow at the dummy notification (PS3 0x59FDD0): the record is not posted.
void GuiFsmController::TriggerLoadUnload(GuiFlow leCurrentFlow, CgsGui::ResourceRequestLoadUnload lLoadUnload,
                                         CgsGui::ModelIO::InputBuffer* lpInput)
{
    CgsGui::GuiEventLoadRequest lRequest;
    if (lLoadUnload == CgsGui::E_GUI_RESOURCEREQUEST_LOAD)
    {
        lRequest.meLoadUnload = lLoadUnload;
        lRequest.meRequestType = CgsGui::E_GUI_RESOURCETYPE_PFX_BUNDLE;
        lRequest.mpacFileToLoad = maacNameToLoad[leCurrentFlow];
    }
    else if (lLoadUnload == CgsGui::E_GUI_RESOURCEREQUEST_UNLOAD)
    {
        mapUnloadNotification[leCurrentFlow] = &mDummyUnloadNotification;
        return;
    }

    switch (leCurrentFlow)
    {
        case E_GUIFLOW_SCREEN:  lRequest.muLoadRequestId = 13; break;
        case E_GUIFLOW_HUD:     lRequest.muLoadRequestId = 14; break;
        case E_GUIFLOW_OVERLAY: lRequest.muLoadRequestId = 15; break;
        default:
            CGS_FAIL_STREAM_AT("Invalid GuiFlow (" << leCurrentFlow << ") in GuiFsmController::TriggerLoad",
                               CGS_ARTIST_BRNGUIFSMCONTROLLER_FILE, 488);
            break;
    }
    lpInput->AddResourceRequests(lRequest);
}

// @ 0x824F1B08
bool GuiFsmController::HandleHudStateLoadComplete()
{
    bool lbTransitionPending = false;
    bool lbModeManagerWaitingForResponse = false;

    for (GuiFlow leFlowIterator = E_GUIFLOW_FIRST; leFlowIterator < E_GUIFLOW_COUNT; leFlowIterator++)
    {
        if (mbFsmTransitionPending[leFlowIterator])
        {
            lbTransitionPending = true;
            maeFlowLoadState[leFlowIterator] = E_FLOWLOADSTAGE_FSMSHUTDOWN;
        }
        else if (mbModeManagerWaitingForResponse[leFlowIterator])
        {
            lbModeManagerWaitingForResponse = true;
            mbModeManagerWaitingForResponse[leFlowIterator] = false;
        }
    }

    if (lbTransitionPending)
    {
        return false;
    }
    return lbModeManagerWaitingForResponse;
}

} // namespace BrnGui
