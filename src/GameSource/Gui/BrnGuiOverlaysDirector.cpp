#include "GameShared/GameClasses/Gui/Model/CgsModelModule.h"
#include "GameSource/Gui/BrnGuiOverlaysDirector.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiOverlaysDirector.cpp"
#include <cstring>   // std::memcpy (the buffered -> current overlay promote)
#include <cstdlib>
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"             // CgsDev::Log::gpDebugPrint / Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Development/CgsStrStream.h"           // CgsDev::StrStreamBase (operator<<)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                        // BrnGui::GuiOverlayRequest
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                  // BrnGui::GuiEventNetworkShowFreeBurnIntro (279)
#include "GameSource/Gui/BrnGuiCache.h"                                // GuiCache::GetOnlinePlayerCount / GetOnlinePlayerInfo
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h" // InGamePlayerStatusData
#include "SharedClasses/DataLists/BrnPopupController.h"                // BrnResource::PopupController::GetPopup

// BrnGui::GuiOverlaysDirector.
//
// Event ids on the module input queue (the Update dispatch):
//   64  the GuiCache-ready event (payload = GuiCache*)
//   184 an overlay request (GuiOverlayRequest)         -> HandleOverlayRequest
//   186 a full-info request                            -> HandleOverlayFullInfoRequest (187)
//   188 a wait-finish request                          -> HandleWaitFinishRequest
//   189 overlay complete (the overlay state left)      -> promote the buffered overlay
//   190 overlay showing notification                   -> HandleOverlayShowingNotification
//   279 show-freeburn-intro request                    -> HandleShowFreeBurnIntroRequest
//   322 stop mode                                      -> drop a buffered online-transition overlay
// and on the output queue: 185 = start an overlay (the popup style word), 187 = full info,
// 188 = wait finished.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/BrnGuiOverlaysDirector.cpp".

namespace BrnGui
{
namespace
{
    // How long the entering-online splash stays up (frames).
    const s32 KI_FRAMES_TO_SHOW_ENTERING_FREEBURN = 120;
}

// Inlined by the console into GuiModule::Construct. The GuiCache pointer is not set here:
// it arrives with the first event 64.
void GuiOverlaysDirector::Construct(CgsGui::ModelModule* lpModelModule)
{
    mpController     = NULL;
    mpGuiInputBuffer = NULL;

    mbInOverlay                  = false;
    mbIsWaitRequestValid         = false;
    mWaitEndRequestId            = 0;
    miFramesToShowEnteringOnline = -1;
    mpModelModule                = lpModelModule;   // ARTIST 0x82518760, after the -1 store

    mOutputQueue.Construct();
    mOutputQueue.Clear();

    mCurrentOverlay.mNameId  = 0;
    mBufferedOverlay.mNameId = 0;
}

void GuiOverlaysDirector::HandleOverlayRequest(const GuiOverlayRequest* lpEvent)
{
    // DWARF: defined at cpp:250, the assert on cpp:252 (li r5,0xFC @0x825162F0).
    CGS_ASSERT_AT(mpController != NULL,
        "mpController", CGS_ARTIST_FILE, 252 /* ARTIST 0x825162F0 */);

    if (mbInOverlay)
    {
        // Already showing one: park the request in the buffered slot (warning when that
        // overwrites an as-yet-unshown queued overlay; category bit 0 of the message filter
        // gates the debug print).
        if (mBufferedOverlay.mNameId != 0)
        {
            char lacOverlayName[13];   // DWARF cpp:260 char[13] (ARTIST stack 0x58..0x64)
            CgsIDConvertToString(lpEvent->mOverlayID, lacOverlayName);
            lacOverlayName[12] = 0;

            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << "WARNING - OVERWRITING A QUEUED OVERLAY!\n    Adding overlay named "
                    << lacOverlayName
                    << " over queued overlay "
                    << mBufferedOverlay.macName
                    << "\n\n";
            }
        }
        SetUpOverlayInfo(&mBufferedOverlay, lpEvent);
    }
    else
    {
        SetUpOverlayInfo(&mCurrentOverlay, lpEvent);
        StartCurrentOverlay();
    }
}

void GuiOverlaysDirector::HandleWaitFinishRequest(const GuiOverlayWaitFinishRequest* lpEvent)
{
    if (!mbInOverlay)
        return;

    // Cancel a matching buffered overlay outright.
    if (mBufferedOverlay.mNameId == lpEvent->mOverlayId)
        mBufferedOverlay.mNameId = 0;

    if (mCurrentOverlay.mNameId == lpEvent->mOverlayId)
    {
        if (mbIsWaitRequestValid)
        {
            if (lpEvent->mOverlayId != mWaitEndRequestId)
            {
                // ARTIST 0x824F3A3C–0x824F3A4C converts the incoming ID into
                // the stack buffer at +0x60 and the stored ID into +0x50.
                char lacOldOverlay[KI_CGSID_STRING_LEN];
                char lacNewOverlay[KI_CGSID_STRING_LEN];
                CgsIDConvertToString(lpEvent->mOverlayId, lacNewOverlay);
                CgsIDConvertToString(mWaitEndRequestId, lacOldOverlay);
                CGS_FAIL_STREAM_AT(
                    "Received a finish wait request (" << lacNewOverlay
                        << ") when one is already stored (" << lacOldOverlay << ")",
                    CGS_ARTIST_FILE, 392); // ARTIST 0x824F3A50
            }
        }
        else
        {
            mbIsWaitRequestValid = true;
            mWaitEndRequestId    = lpEvent->mOverlayId;
        }
    }
}

// Fill an overlay description from a request, then stamp the popup record over it. The
// message and button params are copied through the request's accessors straight into the
// response's GuiPopupParameter slots ({id word, 64-byte text} -- the accessors' output
// shape).
void GuiOverlaysDirector::SetUpOverlayInfo(GuiOverlayFullInfoResponse* lpOverlay,
                                           const GuiOverlayRequest* lpEvent)
{
    lpOverlay->mNameId            = lpEvent->mOverlayID;
    lpOverlay->mbButon1ParamUsed  = lpEvent->IsButton1ParamUsed();
    lpOverlay->mbButon2ParamUsed  = lpEvent->IsButton2ParamUsed();
    lpOverlay->miMessageParamsUsed = lpEvent->GetMessageParamCount();

    for (s32 liIter = 0; liIter < lpOverlay->miMessageParamsUsed; ++liIter)
    {
        lpEvent->GetMessageParam(
            &lpOverlay->maMessageParams[liIter],
            liIter);
    }

    if (lpOverlay->mbButon1ParamUsed)
        lpEvent->GetButton1Param(&lpOverlay->mButton1Param);

    if (lpOverlay->mbButon2ParamUsed)
        lpEvent->GetButton2Param(&lpOverlay->mButton2Param);

    mpController->GetPopup(lpOverlay);
}

// GUI event 279, posted when an online free-burn mode's intro stops. With mbShow set it
// raises the enter/return overlay, worded from the host's point of view; without it, it
// waves the current overlay and the four online transition overlays through their
// wait-finish.
void GuiOverlaysDirector::HandleShowFreeBurnIntroRequest(const GuiEventNetworkShowFreeBurnIntro* lpNotification)
{
    typedef BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData InGamePlayerStatusData;

    CGS_ASSERT_AT(mpGuiCache != NULL, "mpGuiCache", CGS_ARTIST_FILE, 435);

    if (lpNotification->mbShow)
    {
        const s32 liOnlinePlayerCount = mpGuiCache->GetOnlinePlayerCount();
        const InGamePlayerStatusData* lpFirstNonHostPlayerInfo = NULL;
        const InGamePlayerStatusData* lpHostPlayerInfo         = NULL;

        for (s32 liOnlinePlayerIndex = 0; liOnlinePlayerIndex < liOnlinePlayerCount; ++liOnlinePlayerIndex)
        {
            const InGamePlayerStatusData* lpPlayerInfo = mpGuiCache->GetOnlinePlayerInfoByIndex(liOnlinePlayerIndex);
            CGS_ASSERT_AT(lpPlayerInfo != NULL, "lpPlayerInfo", CGS_ARTIST_FILE, 449);

            if (lpPlayerInfo->mbIsHost)
                lpHostPlayerInfo = lpPlayerInfo;
            else if (lpFirstNonHostPlayerInfo == NULL)
                lpFirstNonHostPlayerInfo = lpPlayerInfo;

            if (lpHostPlayerInfo != NULL && lpFirstNonHostPlayerInfo != NULL)
                break;
        }

        CGS_ASSERT_AT(lpHostPlayerInfo != NULL, "lpHostPlayerInfo", CGS_ARTIST_FILE, 466);

        GuiOverlayRequest lEnterGameOverlayRequest;
        if (lpNotification->mbFinishedOnlineEvent)
        {
            if (lpHostPlayerInfo->mbIsLocalPlayer)
            {
                lEnterGameOverlayRequest.Construct("OnHReturnOn");
            }
            else
            {
                lEnterGameOverlayRequest.Construct("OnCReturnOn");
                lEnterGameOverlayRequest.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING, lpHostPlayerInfo->mPlayerName.GetPlayerName());
            }
        }
        else if (lpHostPlayerInfo == NULL ||
                 (lpHostPlayerInfo->mbIsLocalPlayer && liOnlinePlayerCount == 1))
        {
            lEnterGameOverlayRequest.Construct("OnHEnterOn");
        }
        else if (lpHostPlayerInfo->mbIsLocalPlayer && liOnlinePlayerCount > 1)
        {
            // The local host with company: named after the first non-host player.
            CGS_ASSERT_AT(lpFirstNonHostPlayerInfo != NULL, "lpFirstNonHostPlayerInfo", CGS_ARTIST_FILE, 491);
            lEnterGameOverlayRequest.Construct("OnCEnterOn");
            lEnterGameOverlayRequest.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING, lpFirstNonHostPlayerInfo->mPlayerName.GetPlayerName());
        }
        else
        {
            lEnterGameOverlayRequest.Construct("OnCEnterOn");
            lEnterGameOverlayRequest.AddMessageParam(CgsGui::E_POPUPPARAMTYPES_STRING, lpHostPlayerInfo->mPlayerName.GetPlayerName());
        }
        HandleOverlayRequest(&lEnterGameOverlayRequest);
    }
    else if (mbInOverlay)
    {
        GuiOverlayWaitFinishRequest lOverlayFinishRequest;   // DWARF cpp:506
        lOverlayFinishRequest.mOverlayId = mCurrentOverlay.mNameId;
        // Inlined AddGuiEvent<GuiOverlayWaitFinishRequest>: the queue takes the record as the CgsModule::Event byte cursor
        // (ARTIST 0x82516718 calls AddEvent(queue, &record, 0xbc, 8)).
        mOutputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lOverlayFinishRequest),
                              lOverlayFinishRequest.GetEventType(),
                              static_cast<s32>(sizeof(lOverlayFinishRequest)));

        // ARTIST 0x825166D4..0x82516760 reuses the one local for the four online transition overlays, written out
        // (Construct + AddEvent each, names 0x8206313C / 0x82063130 / 0x82063124 / 0x82063118), not a table walk.
        lOverlayFinishRequest.Construct("OnHReturnOn");
        // Inlined AddGuiEvent<GuiOverlayWaitFinishRequest>: the queue takes the record as the CgsModule::Event byte cursor
        // (ARTIST 0x82516718 calls AddEvent(queue, &record, 0xbc, 8)).
        mOutputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lOverlayFinishRequest),
                              lOverlayFinishRequest.GetEventType(),
                              static_cast<s32>(sizeof(lOverlayFinishRequest)));
        lOverlayFinishRequest.Construct("OnCReturnOn");
        // Inlined AddGuiEvent<GuiOverlayWaitFinishRequest>: the queue takes the record as the CgsModule::Event byte cursor
        // (ARTIST 0x82516718 calls AddEvent(queue, &record, 0xbc, 8)).
        mOutputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lOverlayFinishRequest),
                              lOverlayFinishRequest.GetEventType(),
                              static_cast<s32>(sizeof(lOverlayFinishRequest)));
        lOverlayFinishRequest.Construct("OnHEnterOn");
        // Inlined AddGuiEvent<GuiOverlayWaitFinishRequest>: the queue takes the record as the CgsModule::Event byte cursor
        // (ARTIST 0x82516718 calls AddEvent(queue, &record, 0xbc, 8)).
        mOutputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lOverlayFinishRequest),
                              lOverlayFinishRequest.GetEventType(),
                              static_cast<s32>(sizeof(lOverlayFinishRequest)));
        lOverlayFinishRequest.Construct("OnCEnterOn");
        // Inlined AddGuiEvent<GuiOverlayWaitFinishRequest>: the queue takes the record as the CgsModule::Event byte cursor
        // (ARTIST 0x82516718 calls AddEvent(queue, &record, 0xbc, 8)).
        mOutputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lOverlayFinishRequest),
                              lOverlayFinishRequest.GetEventType(),
                              static_cast<s32>(sizeof(lOverlayFinishRequest)));
    }
}

// DWARF cpp:70. ARTIST 0x82520668..0x82520C3C is one function: the event switch (arms 64 / 184 / 186 / 188 / 189 /
// 190 / 279 / 322) sits inside the queue loop, no separate dispatcher.
void GuiOverlaysDirector::Update(CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInputBuffer)
{
    // The whole update is gated on a bound controller.
    if (mpController == NULL)
        return;

    CGS_ASSERT_STREAM_AT(lpGuiInputBuffer != NULL,
               "Input buffer is not valid. Is it definately locked for reading?", CGS_ARTIST_FILE, 78);
    mpGuiInputBuffer = lpGuiInputBuffer;

    const CgsGui::CgsGuiModuleIO::InputBuffer::GuiEventInputQueue* lpEventQueue =
        lpGuiInputBuffer->GetGuiEvents();
    CGS_ASSERT_AT(lpEventQueue != NULL, "lpEventQueue != NULL", CGS_ARTIST_FILE, 82);

    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventType = lpEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent != NULL)
    {
        switch (liEventType)
        {
        case 64:   // the GuiCache is ready (payload = GuiCache*)
        {
            const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
            CGS_ASSERT_AT(lpCacheEvent != NULL, "lpCacheEvent", CGS_ARTIST_FILE, 95);
            mpGuiCache = lpCacheEvent->mpCachePointer;
            break;
        }

        case 184:
            HandleOverlayRequest(reinterpret_cast<const GuiOverlayRequest*>(lpEvent));
            break;

        case 188:
            HandleWaitFinishRequest(reinterpret_cast<const GuiOverlayWaitFinishRequest*>(lpEvent));
            break;

        case 186:
            HandleOverlayFullInfoRequest();
            break;

        case 189:  // the overlay state left: the record leads with the overlay id
        {
            const GuiOverlayHiddenNotification* lpCompleteEvent =
                reinterpret_cast<const GuiOverlayHiddenNotification*>(lpEvent);
            if (lpCompleteEvent->mOverlayId == mCurrentOverlay.mNameId)
            {
                mbInOverlay          = false;
                mbIsWaitRequestValid = false;

                if (mBufferedOverlay.mNameId != 0)
                {
                    // Promote the buffered overlay; an online transition overlay also arms
                    // the entering-online splash countdown.
                    if (mBufferedOverlay.mNameId == CgsIDCompress("OnHReturnOn") ||
                        mBufferedOverlay.mNameId == CgsIDCompress("OnCReturnOn") ||
                        mBufferedOverlay.mNameId == CgsIDCompress("OnHEnterOn") ||
                        mBufferedOverlay.mNameId == CgsIDCompress("OnCEnterOn"))
                        miFramesToShowEnteringOnline = KI_FRAMES_TO_SHOW_ENTERING_FREEBURN;

                    std::memcpy(&mCurrentOverlay, &mBufferedOverlay,
                                sizeof(GuiOverlayFullInfoResponse));
                    mBufferedOverlay.mNameId = 0;
                    StartCurrentOverlay();
                }
            }
            break;
        }

        case 190:
            HandleOverlayShowingNotification(
                reinterpret_cast<const GuiOverlayShowingNotification*>(lpEvent));
            break;

        case 279:
            HandleShowFreeBurnIntroRequest(
                reinterpret_cast<const GuiEventNetworkShowFreeBurnIntro*>(lpEvent));
            break;

        case 322:  // a mode stopped: drop a buffered online-transition overlay
            if (mBufferedOverlay.mNameId != 0 &&
                (mBufferedOverlay.mNameId == CgsIDCompress("OnHReturnOn") ||
                 mBufferedOverlay.mNameId == CgsIDCompress("OnCReturnOn") ||
                 mBufferedOverlay.mNameId == CgsIDCompress("OnHEnterOn") ||
                 mBufferedOverlay.mNameId == CgsIDCompress("OnCEnterOn")))
            {
                mBufferedOverlay.mNameId = 0;
            }
            break;

        default:
            break;
        }

        liEventType = lpEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }

    // The entering-online splash countdown: on expiry, wave all four online transition
    // overlays through their wait-finish.
    if (miFramesToShowEnteringOnline >= 0)
    {
        if (--miFramesToShowEnteringOnline < 0)
        {
            miFramesToShowEnteringOnline = -1;

            // DWARF cpp:192 lOverlayFinishRequest: one local, the four names written out (as HandleWaitFinishRequest).
            GuiOverlayWaitFinishRequest lOverlayFinishRequest;
            lOverlayFinishRequest.Construct("OnHReturnOn");
            mOutputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lOverlayFinishRequest),
                                  lOverlayFinishRequest.GetEventType(),
                                  static_cast<s32>(sizeof(lOverlayFinishRequest)));
            lOverlayFinishRequest.Construct("OnCReturnOn");
            mOutputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lOverlayFinishRequest),
                                  lOverlayFinishRequest.GetEventType(),
                                  static_cast<s32>(sizeof(lOverlayFinishRequest)));
            lOverlayFinishRequest.Construct("OnHEnterOn");
            mOutputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lOverlayFinishRequest),
                                  lOverlayFinishRequest.GetEventType(),
                                  static_cast<s32>(sizeof(lOverlayFinishRequest)));
            lOverlayFinishRequest.Construct("OnCEnterOn");
            mOutputQueue.AddEvent(reinterpret_cast<const CgsModule::Event*>(&lOverlayFinishRequest),
                                  lOverlayFinishRequest.GetEventType(),
                                  static_cast<s32>(sizeof(lOverlayFinishRequest)));
        }
    }

    mpGuiInputBuffer = NULL;
}

// ARTIST825011C0: publish through the real bound Model, then clear.
void GuiOverlaysDirector::BridgeOutEvents(CgsGui::ModelIO::InputBuffer* lpGuiModelInput)
{
    if (mOutputQueue.GetLength() == 0)
        return;

    CGS_ASSERT_AT(lpGuiModelInput != NULL,
        "lpGuiModelInput", CGS_ARTIST_FILE, 229 /* ARTIST 0x82501200 */);

    CGS_ASSERT_AT(mpModelModule != NULL,
        "mpModelModule", CGS_ARTIST_FILE, 230 /* ARTIST 0x82501228 */);

    lpGuiModelInput->LockForWrite();
    mpModelModule->AddGuiEvents(&mOutputQueue, lpGuiModelInput);
    lpGuiModelInput->UnlockForWrite();

    mOutputQueue.Clear();
}
}
