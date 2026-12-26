#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x824FBF18 references 0x8201AE48.
#include "GameSource/Gui/PFX/BrnGuiEffectsArbitrator.h"
#include "GameSource/Gui/Events/BrnGuiPFXEvents.h"                    // the 495..501 events
#include "GameSource/Gui/BrnGuiCache.h"                               // BrnGui::GuiCache::GetTime
#include "GameSource/Gui/BrnGuiShared.h"                              // E_GUI_RESOURCEID_PFX_*
#include "GameSource/Graphics/BrnRendererModuleIO.h"                  // RendererIO::OutputBuffer::GetFXEventsEffectsFrame
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"                // CgsGuiModuleIO::InputBuffer / OutputBuffer
#include "GameShared/GameClasses/Gui/Model/CgsModelModuleIO.h"        // ModelIO::InputBuffer / OutputBuffer
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h"  // GuiEventLoadRequest / GuiEventLoadNotification
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"  // CgsDev::DebugInterface
#include "GameShared/GameClasses/Development/Log/CgsLog.h"            // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                    // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"               // CgsCore::SPrintf
#include "SharedClasses/Graphics/BrnEffectsData.h"                    // BrnEffectsFrame
#include <cstring>                                                    // _strnicmp
#include <cfloat>                                                     // FLT_MAX
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/PFX/BrnGuiEffectsArbitrator.cpp"
// =============================================================================
// BrnGui::EffectsArbitrator -- reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct                 @0x825175A0     ResourceUpdate            @0x825177E8
//   EventUpdate               @0x825125C0     GenerateEffectFrameEvents @0x82503060
//   GetHookFromName           @0x82502C78     GetHookFromGUID           @0x82502D70
//   StartHook                 @0x8250B618     StopHook                  @0x824FB398
//   StartBackgroundHook       @0x8250B1F0     StopBackgroundHook        @0x8250B478
//   StopMenuHook              @0x824FB478     UpdateHooks               @0x82502E38
//   Acquire3dTints            @0x82512AA8     LookupColourCube          @0x824F5B98
//   Debug_Start/StopHook      @0x82512550 / @0x824FB330
//   Debug_Start/StopBackground@0x825124F8 / @0x824FB2C8
// Console asserts cite "..\\..\\..\\GameSource\\Gui/PFX/BrnGuiEffectsArbitrator.cpp".
//
// The console's "is this blender active" test is inlined at every site as the loop over the
// node faders' state words (`cmpwi 4`); it is PFXHookNodeBlender::IsActive here.
// =============================================================================
namespace BrnGui
{
    namespace
    {
        // The load-request ids this class owns are the DWARF resource ids (BrnGuiShared.h):
        // E_GUI_RESOURCEID_PFX_HOOKS (228, the boot preload's "pfxhooks" entry) and
        // E_GUI_RESOURCEID_PFX_COLOURCUBE_1..6 (229..234).
        // ARTIST's E_GUI_RESOURCETYPE_PFX_COLOURCUBE. The DecFIGS-derived enum in
        // CgsGuiResourceModuleIO.h ends one entry early (its 22 is DONE); the loader's switch in
        // CgsGuiResourceModule.cpp is keyed on the ARTIST numbering (`case 22: // pfx colour
        // cube -> the colour-cube dictionary`), which is what this request has to hit.
        const s32 KI_ARTIST_RESOURCETYPE_PFX_COLOURCUBE = 22;
        const s32 KI_LOAD_NOTIFICATION_EVENT_ID = 14;

    }

    // ------------------------------------------------------------------------------------
    // Construct @0x825175A0
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::Construct()
    {
        mpGuiCache = 0;
        mpHookInfo = CgsResource::NULLResourcePtr;
        muColourCubeCount = 0;
        mpCurrent            = &mBlender1;
        mpOutgoing           = &mBlender2;
        mpMenu               = &mMenuBlender;
        mpBackgroundCurrent  = &mBackgroundBlender1;
        mpBackgroundOutgoing = &mBackgroundBlender2;
        mpCurrent->Construct();
        mpOutgoing->Construct();
        mpMenu->Construct();
        mpBackgroundCurrent->Construct();
        mpBackgroundOutgoing->Construct();
        mfLastTime         = 0.0f;
        meHookState        = E_NORMAL;

        mbForceTime        = false;
        mfForcedTime       = 0.0f;

        mfBackgroundWeight = 0.2f;
        miPfxHookIndex     = 0;
        // As ARTIST 0x825175A0..0x8251765C and the PS3 lines cpp:42..:70, the remaining members (the state before the
        // menu, the background state, the fade clocks, the cube and hook tables) are not set here: they keep the
        // 0x7FFFFFFF fill BrnGameModule::DebugMemoryInit (0x823A8ED8) leaves.

        // The "PFX" debug-menu group, in the console's registration order.
        CgsDev::DebugInterface lDebugInterface;
        lDebugInterface.RegisterVariable(&mbForceTime, "PFX", "ForceTime");
        lDebugInterface.RegisterVariable(&mfForcedTime, "PFX", "Time");
        lDebugInterface.SetRange(&mfForcedTime, 0.0f, 100.0f);
        lDebugInterface.SetStep(&mfForcedTime, 0.0099999998f);
        lDebugInterface.RegisterVariable(&mfBackgroundWeight, "PFX", "Background Weight");
        lDebugInterface.SetRange(&mfBackgroundWeight, 0.0f, 1.0f);
        lDebugInterface.SetStep(&mfBackgroundWeight, 0.1f);
        lDebugInterface.RegisterVariable(&miPfxHookIndex, "PFX", "Hook");
        lDebugInterface.SetOptions(&miPfxHookIndex, maPfxHookList);
        lDebugInterface.SetRange(&miPfxHookIndex, 0, 0);
        lDebugInterface.RegisterFunction(&EffectsArbitrator::Debug_StartHook, this, "PFX", "Start Hook");
        lDebugInterface.RegisterFunction(&EffectsArbitrator::Debug_StopHook, this, "PFX", "Stop Hook");
        lDebugInterface.RegisterFunction(&EffectsArbitrator::Debug_StartBackgroundHook, this, "PFX", "Start As Background Hook");
        lDebugInterface.RegisterFunction(&EffectsArbitrator::Debug_StopBackgroundHook, this, "PFX", "Stop Background Hook");
    }

    void EffectsArbitrator::Destruct()
    {
    }


    // ------------------------------------------------------------------------------------
    // ResourceUpdate @0x825177E8 (BrnGuiEffectsArbitrator.cpp:171)
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::ResourceUpdate(CgsGui::ModelIO::InputBuffer* lpGuiModelInputBuffer,
                                           const CgsGui::ModelIO::OutputBuffer* lpGuiModelOutputBuffer)
    {
        CGS_ASSERT_AT(lpGuiModelInputBuffer != NULL, "lpGuiModelInputBuffer != NULL", CGS_ARTIST_FILE, 171);     // :171
        CGS_ASSERT_AT(lpGuiModelOutputBuffer != NULL, "lpGuiModelOutputBuffer != NULL", CGS_ARTIST_FILE, 172);   // :172

        // DWARF locals: lpLoadNotifications (cpp:175), lpEvent / liEventSize / liEventId
        // (cpp:179..181), lpLoadNotification (cpp:191), luIndex (cpp:213). No null guard after
        // the streamed assert (ARTIST 0x825178D8 walks the queue unconditionally).
        const CgsGui::ModelIO::OutputBuffer::GuiNotificationQueue* lpLoadNotifications =
            lpGuiModelOutputBuffer->GetLoadNotifications();
        CGS_ASSERT_STREAM_AT(lpLoadNotifications != NULL, "Invalid queue in EffectsArbitrator::Update",
                             CGS_ARTIST_FILE, 177);                                                         // :177

        const CgsModule::Event* lpEvent;
        int32_t liEventSize;
        int32_t liEventId = lpLoadNotifications->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != NULL)
        {
            if (liEventId == KI_LOAD_NOTIFICATION_EVENT_ID)
            {
                const CgsGui::GuiEventLoadNotification* lpLoadNotification =
                    static_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
                // A switch on the request id (the DWARF resource ids): the hook bundle's case
                // first (cpp:198), then the six colour-cube labels (the luIndex loop, cpp:213).
                // Both compilers lower it as a switch: ARTIST `cmplwi 228; beq` to the hook arm
                // placed last (0x82517910), then the cubes' range test (`id - 229 <= 5`,
                // 0x82517918); the PS3 build bounds the whole case set [219, 225] (0x5A0F34).
                switch (lpLoadNotification->muLoadRequestId)
                {
                case E_GUI_RESOURCEID_PFX_HOOKS:
                    // ResourcePtr::operator=(const ResourceHandle&): one CreateFromHandle
                    // straight into the member (ARTIST 0x82517980).
                    mpHookInfo = lpLoadNotification->mResourceHandle;
                    CGS_ASSERT_AT(mpHookInfo != CgsResource::NULLResourcePtr,
                               "mpHookInfo != CgsResource::NULLResourcePtr", CGS_ARTIST_FILE, 198);           // :198
                    Acquire3dTints(lpGuiModelInputBuffer);
                    break;

                case E_GUI_RESOURCEID_PFX_COLOURCUBE_1:
                case E_GUI_RESOURCEID_PFX_COLOURCUBE_2:
                case E_GUI_RESOURCEID_PFX_COLOURCUBE_3:
                case E_GUI_RESOURCEID_PFX_COLOURCUBE_4:
                case E_GUI_RESOURCEID_PFX_COLOURCUBE_5:
                case E_GUI_RESOURCEID_PFX_COLOURCUBE_6:
                    for (uint32_t luIndex = 0; luIndex < muColourCubeCount; ++luIndex)
                    {
                        if (mauColourCubeRequestIds[luIndex] == lpLoadNotification->muLoadRequestId)
                        {
                            maColourCubes[luIndex].mpColourCube = lpLoadNotification->mResourceHandle;
                            break;
                        }
                    }
                    break;
                }
            }
            liEventId = lpLoadNotifications->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // ------------------------------------------------------------------------------------
    // Acquire3dTints @0x82512AA8 (BrnGuiEffectsArbitrator.cpp:477)
    // Every group that tints in 3D names a colour cube by resource id; each id not yet in the
    // table gets a slot, a request id and a model load request. Then the debug menu's hook
    // list is (re)built from the bundle's names.
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::Acquire3dTints(CgsGui::ModelIO::InputBuffer* lpGuiModelInputBuffer)
    {
        // DWARF cpp:466 liIndex (both loops), :469 lpGroup, :485 lLoadRequest, :503 lDebugInterface. ARTIST calls
        // mpHookInfo.operator->() again for every access (0x82512AC8, 0x82512AF8, 0x82512BC4), so no bundle pointer
        // is kept.
        s32 liIndex;
        for (liIndex = 0; liIndex < mpHookInfo->miGroupCount; ++liIndex)
        {
            const PFXGroup* lpGroup = mpHookInfo->mpaGroups[liIndex];
            if (lpGroup->mbUseTint3D && LookupColourCube(lpGroup->muTint3DResourceId) == 0)
            {
                CGS_ASSERT_AT(muColourCubeCount < KU_MAX_NUM_COLOURCUBES,
                           "muColourCubeCount < KU_MAX_NUM_COLOURCUBES", CGS_ARTIST_FILE, 477);             // :477
                CgsGui::GuiEventLoadRequest lLoadRequest;
                lLoadRequest.meRequestType  = static_cast<CgsGui::ResourceRequestTypes>(KI_ARTIST_RESOURCETYPE_PFX_COLOURCUBE);
                lLoadRequest.meLoadUnload   = CgsGui::E_GUI_RESOURCEREQUEST_LOAD;
                lLoadRequest.mpacFileToLoad = 0;
                maColourCubes[muColourCubeCount].muResourceId = lpGroup->muTint3DResourceId;
                mauColourCubeRequestIds[muColourCubeCount]    = E_GUI_RESOURCEID_PFX_COLOURCUBE_1 + muColourCubeCount;
                lLoadRequest.muResourceId    = lpGroup->muTint3DResourceId;
                lLoadRequest.muLoadRequestId = mauColourCubeRequestIds[muColourCubeCount];
                lpGuiModelInputBuffer->AddResourceRequests(lLoadRequest);
                ++muColourCubeCount;
            }
        }

        // The debug menu's "Hook" option list: {index, name} per hook, built with the debug interface held (ARTIST
        // 0x82512BD4..0x82512C1C enters the debug manager before the loop and SetRange runs inside it). The list
        // is bounded only by the bundle's hook count (ARTIST 0x82512C44..0x82512C7C: cmpw r30, miHookCount; no
        // 100-slot cap, the same array size as DWARF's maPfxHookList[100]).
        CgsDev::DebugInterface lDebugInterface;
        for (liIndex = 0; liIndex < mpHookInfo->miHookCount; ++liIndex)
        {
            maPfxHookList[liIndex].miValue = liIndex;
            maPfxHookList[liIndex].mpcName = mpHookInfo->mpaHooks[liIndex]->macName;
        }
        lDebugInterface.SetRange(&miPfxHookIndex, 0, mpHookInfo->miHookCount - 1);
    }

    // ------------------------------------------------------------------------------------
    // GetHookFromName @0x82502C78 (:527) / GetHookFromGUID @0x82502D70 (:554)
    // ------------------------------------------------------------------------------------
    // DWARF locals: int32_t liIndex (cpp:530 / :556); the bundle is read through
    // ResourcePtr::operator-> at every use (ARTIST 0x82502CF8/0x82502D10/0x82502D3C/0x82502D58)
    // and the name compare is the CRT's _strnicmp (0x82502D24).
    const PFXHook* EffectsArbitrator::GetHookFromName(const char* lpcName)
    {
        CGS_ASSERT_AT(mpHookInfo != CgsResource::NULLResourcePtr,
                   "mpHookInfo != CgsResource::NULLResourcePtr", CGS_ARTIST_FILE, 527);                   // :527
        CGS_ASSERT_AT(lpcName != NULL, "lpcName != NULL", CGS_ARTIST_FILE, 528);                             // :528
        for (int32_t liIndex = 0; liIndex < mpHookInfo->miHookCount; ++liIndex)
        {
            if (_strnicmp(mpHookInfo->mpaHooks[liIndex]->macName, lpcName, KI_MAX_PFX_ID_LENGTH) == 0)
            {
                return mpHookInfo->mpaHooks[liIndex];
            }
        }
        return NULL;
    }

    const PFXHook* EffectsArbitrator::GetHookFromGUID(u32 luGuid)
    {
        CGS_ASSERT_AT(mpHookInfo != CgsResource::NULLResourcePtr,
                   "mpHookInfo != CgsResource::NULLResourcePtr", CGS_ARTIST_FILE, 554);                   // :554
        for (int32_t liIndex = 0; liIndex < mpHookInfo->miHookCount; ++liIndex)
        {
            if (mpHookInfo->mpaHooks[liIndex]->muId == luGuid)
            {
                return mpHookInfo->mpaHooks[liIndex];
            }
        }
        return NULL;
    }

    // ------------------------------------------------------------------------------------
    // StartHook @0x8250B618 (BrnGuiEffectsArbitrator.cpp:592)
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::StartHook(const GuiPFXHookEvent* lpHookStartEvent)
    {
        // ARTIST 0x8250B62C..0x8250B74C: id lookup, name lookup, then the "2dflash" fallback with the filtered log
        // line and the streamed line-596 assert (0x8250B6E0..0x8250B74C), inline in the original.
        const PFXHook* lpHook = GetHookFromGUID(lpHookStartEvent->muGuid);
        if (lpHook == 0)
        {
            lpHook = GetHookFromName(lpHookStartEvent->macName);
        }
        // Two tests in sequence and the assert after them (PS3 lines :583, :589, :596).
        if (lpHook == 0)
        {
            lpHook = GetHookFromName("2dflash");
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "EffectsArbitrator::StartHook: Effect name: \""
                                           << lpHookStartEvent->macName << "\" or ID \"" << lpHookStartEvent->muGuid
                                           << "\" not found in bundle\n";
            }
        }
        CGS_ASSERT_STREAM_AT(lpHook != 0, "2dflash effect is missing!", CGS_ARTIST_FILE, 596);   // :596

        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache != NULL", CGS_ARTIST_FILE, 598);                         // :598
        bool lbCurrentActive = mpCurrent->IsActive();   // :600

        if (lpHook->IsMenu())
        {
            mpMenu->Initialise(lpHook, maColourCubes, muColourCubeCount,
                               lpHookStartEvent->mfMaximumBloomWeight,
                               lpHookStartEvent->mfMaximumVignetteWeight,
                               lpHookStartEvent->mfMaximumBlurWeight,
                               lpHookStartEvent->mfMaximumDepthOfFieldWeight,
                               lpHookStartEvent->mfMaximum2DTintWeight,
                               lpHookStartEvent->mfMaximum3DTintWeight);
            mfMenuPhaseTimeExpired = 0.0f;
            if (lpHook->meTransitionMode == 1)
            {
                if (lpHook->mfTransitionTime < 0.01f && lpHook->mfTransitionTime > -0.01f)
                {
                    CGS_ASSERT_AT(lpHook->mpaNodes[0], "lpHook->mpaNodes[0]", CGS_ARTIST_FILE, 620);
                    CGS_ASSERT_AT(lpHook->mpaNodes[0]->mpGroup, "lpHook->mpaNodes[0]->mpGroup", CGS_ARTIST_FILE, 621);
                    mfMenuPhaseTimeToEnd = lpHook->mpaNodes[0]->mpGroup->GetFadeIn();
                }
                else
                {
                    mfMenuPhaseTimeToEnd = lpHook->mfTransitionTime;
                }
                if (meHookState != E_FADE_TO_MENU && meHookState != E_FULL_MENU && meHookState != E_FADE_FROM_MENU)
                {
                    meStateBeforeMenu = meHookState;
                }
                meHookState = E_FADE_TO_MENU;
            }
            else if (lpHook->meTransitionMode == 0)
            {
                if (meHookState != E_FADE_TO_MENU && meHookState != E_FULL_MENU && meHookState != E_FADE_FROM_MENU)
                {
                    meStateBeforeMenu = meHookState;
                }
                meHookState = E_FULL_MENU;
            }
        }
        // A running hook with a stronger (numerically lower) priority keeps the screen (:648).
        else if (!mpCurrent->IsActive() || lpHook->miPriority <= mpCurrent->GetHook()->miPriority)
        {
            PFXHookNodeBlender* lpTemp = mpOutgoing;   // :651..:653
            mpOutgoing = mpCurrent;
            mpCurrent  = lpTemp;
            if (lbCurrentActive)
            {
                if (lpHook->meTransitionMode == 1)
                {
                    mfCrossFadeTimeExpired = 0.0f;
                    mfCrossFadeTimeToEnd   = lpHook->mfTransitionTime;
                    meHookState            = E_CROSSFADE;
                }
                else if (lpHook->meTransitionMode == 0)
                {
                    meHookState = E_NORMAL;
                }
                else
                {
                    CGS_FAIL_AT("Bad transition mode in Hook", CGS_ARTIST_FILE, 669);
                }
            }
            else
            {
                meHookState = E_NORMAL;
            }
            mpCurrent->Initialise(lpHook, maColourCubes, muColourCubeCount,
                                  lpHookStartEvent->mfMaximumBloomWeight,
                                  lpHookStartEvent->mfMaximumVignetteWeight,
                                  lpHookStartEvent->mfMaximumBlurWeight,
                                  lpHookStartEvent->mfMaximumDepthOfFieldWeight,
                                  lpHookStartEvent->mfMaximum2DTintWeight,
                                  lpHookStartEvent->mfMaximum3DTintWeight);
        }
    }

    // ------------------------------------------------------------------------------------
    // StopHook @0x824FB398 (:702)
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::StopHook(const PFXHook* lpHook)
    {
        CGS_ASSERT_AT(lpHook != 0, "lpHook != NULL", CGS_ARTIST_FILE, 702 /* ARTIST 0x824FB3D0 */);                                  // :702
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache != NULL", CGS_ARTIST_FILE, 703 /* ARTIST 0x824FB3F8 */);                          // :703
        if (mpCurrent->IsActive() && mpCurrent->GetHook() == lpHook)
        {
            mpCurrent->StartFadeOut(0.0f);
        }
    }

    // ------------------------------------------------------------------------------------
    // StopMenuHook @0x824FB478 (:727)
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::StopMenuHook()
    {
        if (meHookState != E_FADE_TO_MENU && meHookState != E_FULL_MENU)
        {
            return;
        }
        CGS_ASSERT_AT(mpMenu->IsActive(), "mpMenu->IsActive()", CGS_ARTIST_FILE, 727);                       // :727
        if (mpMenu->GetHook()->meTransitionMode == 1)
        {
            mpMenu->StartFadeOut(0.0f);
            mfMenuPhaseTimeExpired = 0.0f;
            meHookState            = E_FADE_FROM_MENU;
            mfMenuPhaseTimeToEnd = mpMenu->GetHook()->mpaNodes[0]->mpGroup->GetFadeOut();
        }
        else
        {
            mpMenu->StartFadeOut(0.0f);
            meHookState = E_FULL_MENU;
        }
    }

    // ------------------------------------------------------------------------------------
    // StartBackgroundHook @0x8250B1F0 (:392) / StopBackgroundHook @0x8250B478 (:443)
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::StartBackgroundHook(const GuiPFXStartBackgroundHookEvent* lpEvent)
    {
        // ARTIST 0x8250B208..0x8250B238: id lookup, then name lookup, no fallback arm. The miss is the streamed
        // line-392 message (0x8250B23C..0x8250B318) and the body continues at 0x8250B31C with no null return.
        const PFXHook* lpHook = GetHookFromGUID(lpEvent->muGuid);
        if (lpHook == 0)
        {
            lpHook = GetHookFromName(lpEvent->macName);
        }
        CGS_ASSERT_STREAM_AT(lpHook != 0, "EffectsArbitrator::EventUpdate: Effect name: \"" << lpEvent->macName <<
            "\" or ID \"" << lpEvent->muGuid << "\" not found in bundle\n", CGS_ARTIST_FILE, 392);   // :392
        PFXHookNodeBlender*  lpCurrent = mpBackgroundCurrent;
        if (lpCurrent->IsActive())
        {
            // ARTIST 0x8250B36C..0x8250B374 swaps the two blender pointers (+0x3890 read first, then the
            // current pointer stored into +0x3890 and the old +0x3890 into +0x388C).
            // DWARF local lpTemp (BrnGuiEffectsArbitrator.cpp, StartBackgroundHook).
            PFXHookNodeBlender* lpTemp = mpBackgroundCurrent;
            mpBackgroundCurrent  = mpBackgroundOutgoing;
            mpBackgroundOutgoing = lpTemp;
            if (lpHook->meTransitionMode == 1)
            {
                f32 lfTime = lpHook->mfTransitionTime;
                if (lfTime < 0.0099999998f && lfTime > -0.0099999998f)
                {
                    CGS_ASSERT_AT(lpHook->mpaNodes[0], "lpHook->mpaNodes[0]", CGS_ARTIST_FILE, 404);     // :404 (ARTIST 0x8250B3C0 li r5,0x194)
                    CGS_ASSERT_AT(lpHook->mpaNodes[0]->mpGroup, "lpHook->mpaNodes[0]->mpGroup", CGS_ARTIST_FILE, 405);       // :405
                    lfTime = lpHook->mpaNodes[0]->mpGroup->GetFadeIn();
                }
                mfBackgroundFadeTimeToEnd = lfTime;
            }
            mfBackgroundFadeTimeExpired = 0.0f;
            meBackgroundHookState       = E_BACKGROUND_CROSSFADING;
        }
        else
        {
            meBackgroundHookState = E_BACKGROUND_RUNNING;
        }
        const f32 lfWeight = lpEvent->mfMaximumWeight;
        mpBackgroundCurrent->Initialise(lpHook, maColourCubes, muColourCubeCount,
                                        lfWeight, lfWeight, lfWeight, lfWeight, lfWeight, lfWeight);
    }

    void EffectsArbitrator::StopBackgroundHook(const GuiPFXStopBackgroundHookEvent* lpEvent)
    {
        // ARTIST 0x8250B490..0x8250B4B4: the id lookup, then the name lookup; no fallback arm (a miss is the assert).
        const PFXHook* lpHook = GetHookFromGUID(lpEvent->muGuid);
        if (lpHook == 0)
        {
            lpHook = GetHookFromName(lpEvent->macName);
        }
        // ARTIST 0x8250B4BC..0x8250B59C: a streamed message with the event's name (macName, 0x8250B4A0) and id
        // (0x8250B568) -- literals at 0x82075898, 0x8207588C and 0x82075874.
        CGS_ASSERT_STREAM_AT(lpHook != 0, "EffectsArbitrator::EventUpdate: Effect name: \"" << lpEvent->macName <<
            "\" or ID \"" << lpEvent->muGuid << "\" not found in bundle\n", CGS_ARTIST_FILE, 443);   // :443
        if (mpBackgroundCurrent->IsActive() && mpBackgroundCurrent->GetHook() == lpHook)
        {
            mpBackgroundCurrent->StartFadeOut(0.0f);
        }
    }

    // ------------------------------------------------------------------------------------
    // UpdateHooks @0x82502E38
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::UpdateHooks()
    {
        const f32 lfTimeNow = mpGuiCache->GetTime();                                 // inline: the CgsGuiEventTypeDefs.h:250 assert
        const f32 lfTimeStep = lfTimeNow - mfLastTime;
        mfLastTime = lfTimeNow;

        if (mbForceTime)
        {
            mpCurrent->ForceTime(mfForcedTime);
        }

        if (meHookState == E_NORMAL || meHookState == E_CROSSFADE)
        {
            // PS3 line table (:771..:787): the background state is a two-case switch.
            switch (meBackgroundHookState)
            {
            case E_BACKGROUND_RUNNING:
                mpBackgroundCurrent->Update(lfTimeStep);
                if (!mpBackgroundCurrent->IsActive())
                {
                    meBackgroundHookState = E_BACKGROUND_INACTIVE;
                }
                break;
            case E_BACKGROUND_CROSSFADING:
                mfBackgroundFadeTimeExpired += lfTimeStep;
                mpBackgroundCurrent->Update(lfTimeStep);
                if (mfBackgroundFadeTimeExpired >= mfBackgroundFadeTimeToEnd)
                {
                    meBackgroundHookState = E_BACKGROUND_RUNNING;
                }
                break;
            }
        }

        switch (meHookState)
        {
        case E_NORMAL:
            if (mpCurrent->IsActive())
            {
                mpCurrent->Update(lfTimeStep);
            }
            break;
        case E_CROSSFADE:
            mfCrossFadeTimeExpired += lfTimeStep;
            mpCurrent->Update(lfTimeStep);
            if (mfCrossFadeTimeExpired >= mfCrossFadeTimeToEnd)
            {
                meHookState = E_NORMAL;
            }
            break;
        case E_FADE_TO_MENU:
            mfMenuPhaseTimeExpired += lfTimeStep;
            mpMenu->Update(lfTimeStep);
            if (mfMenuPhaseTimeExpired >= mfMenuPhaseTimeToEnd)
            {
                mfMenuPhaseTimeExpired = 0.0f;
                meHookState            = E_FULL_MENU;
                mfMenuPhaseTimeToEnd   = 0.0f;
            }
            break;
        case E_FADE_FROM_MENU:
            mfMenuPhaseTimeExpired += lfTimeStep;
            // fall through -- the console's LABEL_20
        case E_FULL_MENU:
            mpMenu->Update(lfTimeStep);
            if (!mpMenu->IsActive())
            {
                meHookState = meStateBeforeMenu;
            }
            break;
        default:
            return;
        }
    }

    // ------------------------------------------------------------------------------------
    // EventUpdate @0x825125C0 (:256)
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::EventUpdate(BrnUpdateSet leUpdateSet,
                                        const CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInputBuffer,
                                        CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer)
    {
        CGS_ASSERT_AT(lpGuiInputBuffer != 0, "lpGuiInputBuffer != NULL", CGS_ARTIST_FILE, 256);              // :256
        CGS_ASSERT_AT(lpGuiOutputBuffer != 0, "lpGuiOutputBuffer != NULL", CGS_ARTIST_FILE, 257);                // :257

        const CgsGui::CgsGuiModuleIO::InputBuffer::GuiEventInputQueue* lpEventQueue = lpGuiInputBuffer->GetGuiEvents();
        CGS_ASSERT_AT(lpEventQueue != 0, "lpEventQueue != NULL", CGS_ARTIST_FILE, 265);                      // :265

        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = lpEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case 64:
                // GuiEventCache: the GuiCache pointer, latched once.
                if (mpGuiCache == 0)
                {
                    mpGuiCache = *reinterpret_cast<GuiCache* const*>(lpEvent);
                    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 280);                      // :280
                }
                break;
            case 495:
                CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid hook event message", CGS_ARTIST_FILE, 288);             // :288
                StartHook(static_cast<const GuiPFXHookEvent*>(lpEvent));
                break;
            case 496:
            {
                CGS_ASSERT_AT(lpEvent != 0, "lpGuiPFXHookEvent != NULL", CGS_ARTIST_FILE, 297);              // :297
                // DWARF cpp:296 lpGuiPFXHookEvent / :298 lpHook. ARTIST 0x8251272C..0x82512810: id lookup, name
                // lookup, "2dflash" fallback with the filtered log line and the streamed line-313 assert, inline.
                const GuiPFXHookStopEvent* lpGuiPFXHookEvent = static_cast<const GuiPFXHookStopEvent*>(lpEvent);
                const PFXHook* lpHook = GetHookFromGUID(lpGuiPFXHookEvent->muGuid);
                if (lpHook == 0)
                {
                    lpHook = GetHookFromName(lpGuiPFXHookEvent->macName);
                    if (lpHook == 0)
                    {
                        lpHook = GetHookFromName("2dflash");
                        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                        {
                            *CgsDev::Log::gpDebugPrint << "EffectsArbitrator::EventUpdate: Effect name: \""
                                                       << lpGuiPFXHookEvent->macName << "\" or ID \""
                                                       << lpGuiPFXHookEvent->muGuid << "\" not found in bundle\n";
                        }
                        CGS_ASSERT_STREAM_AT(lpHook != 0, "2dflash effect is missing!", CGS_ARTIST_FILE, 313);   // :313
                    }
                }
                // ARTIST 0x82512810..0x8251283C: a menu hook runs StopMenuHook here and falls into the shared
                // StopMenuHook of case 497 (0x82512824); any other hook is StopHook then StopMenuHook.
                if (lpHook->IsMenu())
                {
                    StopMenuHook();
                }
                else
                {
                    StopHook(lpHook);
                }
            }
            // fall through: both arms end in the case 497 StopMenuHook (ARTIST 0x82512824, the 497 dispatch target).
            case 497:
                StopMenuHook();
                break;
            case 498:
                CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid start background hook event.", CGS_ARTIST_FILE, 334);   // :334
                StartBackgroundHook(static_cast<const GuiPFXStartBackgroundHookEvent*>(lpEvent));
                break;
            case 499:
                CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid stop background hook event.", CGS_ARTIST_FILE, 343);    // :343
                StopBackgroundHook(static_cast<const GuiPFXStopBackgroundHookEvent*>(lpEvent));
                break;
            case 500:
            {
                // DWARF cpp:351 lPFXEnumeration / :357 liIndex. ARTIST 0x82512904..0x82512970 calls
                // ResourcePtr<PFXHookBundle>::operator-> for every use (no cached bundle pointer).
                GuiPFXHookEnumeration lPFXEnumeration;
                lPFXEnumeration.miHookNameCount = -1;
                if (mpHookInfo != CgsResource::NULLResourcePtr)
                {
                    lPFXEnumeration.miHookNameCount = mpHookInfo->miHookCount;
                    for (s32 liIndex = 0; liIndex < mpHookInfo->miHookCount && liIndex < 100; ++liIndex)
                    {
                        lPFXEnumeration.mapHookNames[liIndex] = mpHookInfo->mpaHooks[liIndex]->macName;
                    }
                }
                lpGuiOutputBuffer->AddGuiOutEvent(lPFXEnumeration);   // AddGuiOutEvent<GuiPFXHookEnumeration>
                break;
            }
            default:
                break;
            }
            liEventId = lpEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        if (mpGuiCache != 0 && (leUpdateSet & 8) != 0)
        {
            UpdateHooks();
        }
    }

    // ------------------------------------------------------------------------------------
    // LookupColourCube @0x824F5B98 (:1214)
    // ------------------------------------------------------------------------------------
    ColourCubeInfo* EffectsArbitrator::LookupColourCube(u64 luResourceId)
    {
        CGS_ASSERT_AT(muColourCubeCount <= KU_MAX_NUM_COLOURCUBES,
            "muColourCubeCount <= KU_MAX_NUM_COLOURCUBES",
                CGS_ARTIST_FILE, 1214 /* ARTIST 0x824F5BC8 */);   // :1214

        for (u32 luIndex = 0; luIndex < muColourCubeCount; ++luIndex)
        {
            if (maColourCubes[luIndex].muResourceId == luResourceId)
            {
                return &maColourCubes[luIndex];
            }
        }
        return 0;
    }

    // ------------------------------------------------------------------------------------
    // GenerateEffectFrameEvents @0x82503060 (:857)
    //
    // Frame 1 carries the current hook, crossfaded against the outgoing one; frame 2 carries the
    // menu hook while a menu phase runs, else the background hook (crossfaded against the
    // outgoing background one), weighted by what frame 1 left over. The 3D tint is a pointer, not
    // a blend: its two "used" flags clear the slots left unwritten at the end.
    // Statements, locals and callees: DWARF cpp:862..:1161 and the PS3 line table.
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::GenerateEffectFrameEvents(RendererIO::OutputBuffer* lpRenderOutput)
    {
        CGS_ASSERT_AT(lpRenderOutput != 0, "lpRenderOutput != NULL", CGS_ARTIST_FILE, 860);                  // :860
        BrnEffectsFrame* lpEffectsFrame1 = lpRenderOutput->GetFXEventsEffectsFrame(0);
        BrnEffectsFrame* lpEffectsFrame2 = lpRenderOutput->GetFXEventsEffectsFrame(1);

        PfxContainer<BrnEffects::BloomData>        lFinalBloomData;        lFinalBloomData.Construct();
        PfxContainer<BrnEffects::VignetteData>     lFinalVignetteData;     lFinalVignetteData.Construct();
        PfxContainer<BrnEffects::BlurData>         lFinalBlurData;         lFinalBlurData.Construct();
        PfxContainer<BrnEffects::DepthOfFieldData> lFinalDepthOfFieldData; lFinalDepthOfFieldData.Construct();
        PfxContainer<BrnEffects::TintData2d>       lFinal2DTintData;       lFinal2DTintData.Construct();
        PfxContainer<BrnEffects::TintData>         lDefault3DTintData;     lDefault3DTintData.Construct();

        bool lbUsed3DTint1 = false;
        bool lbUsed3DTint2 = false;

        f32 lfFrame1Weight = 0.0f;
        f32 lfFrame2Weight = 0.0f;
        switch (meHookState)
        {
        case E_NORMAL:
        case E_CROSSFADE:
            lfFrame1Weight = 1.0f;
            lfFrame2Weight = 0.0f;
            break;
        case E_FADE_TO_MENU:
            lfFrame2Weight = mfMenuPhaseTimeExpired / mfMenuPhaseTimeToEnd;
            lfFrame1Weight = 1.0f - lfFrame2Weight;
            break;
        case E_FULL_MENU:
            lfFrame1Weight = 0.0f;
            lfFrame2Weight = 1.0f;
            break;
        case E_FADE_FROM_MENU:
            lfFrame1Weight = mfMenuPhaseTimeExpired / mfMenuPhaseTimeToEnd;
            lfFrame2Weight = 1.0f - lfFrame1Weight;
            break;
        case E_PAUSED:
            lfFrame1Weight = 0.0f;
            lfFrame2Weight = 0.0f;
            break;
        }

        f32 lfFrame1BloomWeight;
        f32 lfFrame1VignetteWeight;
        f32 lfFrame1BlurWeight;
        f32 lfFrame1DepthOfFieldWeight;
        f32 lfFrame1Tint2DWeight;
        f32 lfFrame1Tint3DWeight = 0.0f;

        if (meHookState != E_FULL_MENU && mpCurrent->IsActive())
        {
            if (mpCurrent->HasActiveBloom())
            {
                if (meHookState == E_CROSSFADE && mpOutgoing->HasActiveBloom())
                {
                    lFinalBloomData.Add(&mpCurrent->GetBloom().GetData(),
                        (mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpCurrent->GetBloom().GetWeight());
                    lFinalBloomData.Add(&mpOutgoing->GetBloom().GetData(),
                        (1.0f - mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpOutgoing->GetBloom().GetWeight());
                }
                else
                {
                    lFinalBloomData.Add(&mpCurrent->GetBloom().GetData(), mpCurrent->GetBloom().GetWeight());
                }
            }
            if (mpCurrent->HasActiveVignette())
            {
                if (meHookState == E_CROSSFADE && mpOutgoing->HasActiveVignette())
                {
                    lFinalVignetteData.Add(&mpCurrent->GetVignette().GetData(),
                        (mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpCurrent->GetVignette().GetWeight());
                    lFinalVignetteData.Add(&mpOutgoing->GetVignette().GetData(),
                        (1.0f - mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpOutgoing->GetVignette().GetWeight());
                }
                else
                {
                    lFinalVignetteData.Add(&mpCurrent->GetVignette().GetData(), mpCurrent->GetVignette().GetWeight());
                }
            }
            if (mpCurrent->HasActiveBlur())
            {
                if (meHookState == E_CROSSFADE && mpOutgoing->HasActiveBlur())
                {
                    lFinalBlurData.Add(&mpCurrent->GetBlur().GetData(),
                        (mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpCurrent->GetBlur().GetWeight());
                    lFinalBlurData.Add(&mpOutgoing->GetBlur().GetData(),
                        (1.0f - mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpOutgoing->GetBlur().GetWeight());
                }
                else
                {
                    lFinalBlurData.Add(&mpCurrent->GetBlur().GetData(), mpCurrent->GetBlur().GetWeight());
                }
            }
            if (mpCurrent->HasActiveDepthOfField())
            {
                if (meHookState == E_CROSSFADE && mpOutgoing->HasActiveDepthOfField())
                {
                    lFinalDepthOfFieldData.Add(&mpCurrent->GetDepthOfField().GetData(),
                        (mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpCurrent->GetDepthOfField().GetWeight());
                    lFinalDepthOfFieldData.Add(&mpOutgoing->GetDepthOfField().GetData(),
                        (1.0f - mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpOutgoing->GetDepthOfField().GetWeight());
                }
                else
                {
                    lFinalDepthOfFieldData.Add(&mpCurrent->GetDepthOfField().GetData(), mpCurrent->GetDepthOfField().GetWeight());
                }
            }
            if (mpCurrent->HasActive2DTint())
            {
                if (meHookState == E_CROSSFADE && mpOutgoing->HasActive2DTint())
                {
                    lFinal2DTintData.Add(&mpCurrent->Get2DTint().GetData(),
                        (mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpCurrent->Get2DTint().GetWeight());
                    lFinal2DTintData.Add(&mpOutgoing->Get2DTint().GetData(),
                        (1.0f - mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpOutgoing->Get2DTint().GetWeight());
                }
                else
                {
                    lFinal2DTintData.Add(&mpCurrent->Get2DTint().GetData(), mpCurrent->Get2DTint().GetWeight());
                }
            }
            if (mpCurrent->HasActive3DTint())
            {
                if (meHookState == E_CROSSFADE && mpOutgoing->HasActive3DTint())
                {
                    lbUsed3DTint1 = true;
                    // ARTIST multiplies twice, for the local (f22) and for the frame (f12): 0x82503668, 0x82503670.
                    lfFrame1Tint3DWeight = (mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpCurrent->Get3DTint().GetWeight();
                    lpEffectsFrame1->SetTintData(mpCurrent->Get3DTint().GetData(), (mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpCurrent->Get3DTint().GetWeight());
                    lpEffectsFrame2->SetTintData(mpOutgoing->Get3DTint().GetData(),
                        (1.0f - mfCrossFadeTimeExpired / mfCrossFadeTimeToEnd) * mpOutgoing->Get3DTint().GetWeight());
                    lbUsed3DTint2 = true;
                }
                else
                {
                    lbUsed3DTint1 = true;
                    lfFrame1Tint3DWeight = mpCurrent->Get3DTint().GetWeight();
                    lpEffectsFrame1->SetTintData(mpCurrent->Get3DTint().GetData(), mpCurrent->Get3DTint().GetWeight());
                }
            }
        }

        lfFrame1BloomWeight = lFinalBloomData.GetWeight() * lfFrame1Weight;
        lfFrame1VignetteWeight = lFinalVignetteData.GetWeight() * lfFrame1Weight;
        lfFrame1BlurWeight = lFinalBlurData.GetWeight() * lfFrame1Weight;
        lfFrame1DepthOfFieldWeight = lFinalDepthOfFieldData.GetWeight() * lfFrame1Weight;
        lfFrame1Tint2DWeight = lFinal2DTintData.GetWeight() * lfFrame1Weight;

        lpEffectsFrame1->SetBloomData(lFinalBloomData.GetData(), lfFrame1BloomWeight);
        lpEffectsFrame1->SetVignetteData(lFinalVignetteData.GetData(), lfFrame1VignetteWeight);
        lpEffectsFrame1->SetBlurData(lFinalBlurData.GetData(), lfFrame1BlurWeight);
        lpEffectsFrame1->SetDepthOfFieldData(lFinalDepthOfFieldData.GetData(), lfFrame1DepthOfFieldWeight);
        lpEffectsFrame1->SetTintData2d(lFinal2DTintData.GetData(), lfFrame1Tint2DWeight);

        bool lbInMenu = (meHookState == E_FADE_TO_MENU || meHookState == E_FULL_MENU || meHookState == E_FADE_FROM_MENU);

        if (lbInMenu && mpMenu->HasActiveBloom())
        {
            lpEffectsFrame2->SetBloomData(mpMenu->GetBloom().GetData(), mpMenu->GetBloom().GetWeight() * lfFrame2Weight);
        }
        else if (meBackgroundHookState != E_BACKGROUND_INACTIVE && mpBackgroundCurrent->HasActiveBloom())
        {
            if (meBackgroundHookState == E_BACKGROUND_CROSSFADING && mpBackgroundOutgoing->HasActiveBloom())
            {
                PfxContainer<BrnEffects::BloomData> lBloom;   // DWARF cpp:1034
                lBloom.Construct();
                lBloom.Add(&mpBackgroundCurrent->GetBloom().GetData(),
                    (mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundCurrent->GetBloom().GetWeight());
                lBloom.Add(&mpBackgroundOutgoing->GetBloom().GetData(),
                    (1.0f - mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundOutgoing->GetBloom().GetWeight());
                lpEffectsFrame2->SetBloomData(lBloom.GetData(), (1.0f - lfFrame1BloomWeight) * lBloom.GetWeight());
            }
            else
            {
                lpEffectsFrame2->SetBloomData(mpBackgroundCurrent->GetBloom().GetData(),
                    (1.0f - lfFrame1BloomWeight) * mpBackgroundCurrent->GetBloom().GetWeight());
            }
        }
        else
        {
            BrnEffects::BloomData lDefault;
            lDefault.Construct();
            lpEffectsFrame2->SetBloomData(lDefault, 0.0f);
        }

        if (lbInMenu && mpMenu->HasActiveVignette())
        {
            lpEffectsFrame2->SetVignetteData(mpMenu->GetVignette().GetData(), mpMenu->GetVignette().GetWeight() * lfFrame2Weight);
        }
        else if (meBackgroundHookState != E_BACKGROUND_INACTIVE && mpBackgroundCurrent->HasActiveVignette())
        {
            if (meBackgroundHookState == E_BACKGROUND_CROSSFADING && mpBackgroundOutgoing->HasActiveVignette())
            {
                PfxContainer<BrnEffects::VignetteData> lVignette;   // DWARF cpp:1062
                lVignette.Construct();
                lVignette.Add(&mpBackgroundCurrent->GetVignette().GetData(),
                    (mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundCurrent->GetVignette().GetWeight());
                lVignette.Add(&mpBackgroundOutgoing->GetVignette().GetData(),
                    (1.0f - mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundOutgoing->GetVignette().GetWeight());
                lpEffectsFrame2->SetVignetteData(lVignette.GetData(), (1.0f - lfFrame1VignetteWeight) * lVignette.GetWeight());
            }
            else
            {
                lpEffectsFrame2->SetVignetteData(mpBackgroundCurrent->GetVignette().GetData(),
                    (1.0f - lfFrame1VignetteWeight) * mpBackgroundCurrent->GetVignette().GetWeight());
            }
        }
        else
        {
            BrnEffects::VignetteData lDefault;
            lDefault.Construct();
            lpEffectsFrame2->SetVignetteData(lDefault, 0.0f);
        }

        if (lbInMenu && mpMenu->HasActiveBlur())
        {
            lpEffectsFrame2->SetBlurData(mpMenu->GetBlur().GetData(), mpMenu->GetBlur().GetWeight() * lfFrame2Weight);
        }
        else if (meBackgroundHookState != E_BACKGROUND_INACTIVE && mpBackgroundCurrent->HasActiveBlur())
        {
            if (meBackgroundHookState == E_BACKGROUND_CROSSFADING && mpBackgroundOutgoing->HasActiveBlur())
            {
                PfxContainer<BrnEffects::BlurData> lBlur;   // DWARF cpp:1090
                lBlur.Construct();
                lBlur.Add(&mpBackgroundCurrent->GetBlur().GetData(),
                    (mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundCurrent->GetBlur().GetWeight());
                lBlur.Add(&mpBackgroundOutgoing->GetBlur().GetData(),
                    (1.0f - mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundOutgoing->GetBlur().GetWeight());
                lpEffectsFrame2->SetBlurData(lBlur.GetData(), (1.0f - lfFrame1BlurWeight) * lBlur.GetWeight());
            }
            else
            {
                lpEffectsFrame2->SetBlurData(mpBackgroundCurrent->GetBlur().GetData(),
                    (1.0f - lfFrame1BlurWeight) * mpBackgroundCurrent->GetBlur().GetWeight());
            }
        }
        else
        {
            BrnEffects::BlurData lDefault;
            lDefault.Construct();
            lpEffectsFrame2->SetBlurData(lDefault, 0.0f);
        }

        if (lbInMenu && mpMenu->HasActiveDepthOfField())
        {
            lpEffectsFrame2->SetDepthOfFieldData(mpMenu->GetDepthOfField().GetData(), mpMenu->GetDepthOfField().GetWeight() * lfFrame2Weight);
        }
        else if (meBackgroundHookState != E_BACKGROUND_INACTIVE && mpBackgroundCurrent->HasActiveDepthOfField())
        {
            if (meBackgroundHookState == E_BACKGROUND_CROSSFADING && mpBackgroundOutgoing->HasActiveDepthOfField())
            {
                PfxContainer<BrnEffects::DepthOfFieldData> lDepthOfField;   // DWARF cpp:1118
                lDepthOfField.Construct();
                lDepthOfField.Add(&mpBackgroundCurrent->GetDepthOfField().GetData(),
                    (mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundCurrent->GetDepthOfField().GetWeight());
                lDepthOfField.Add(&mpBackgroundOutgoing->GetDepthOfField().GetData(),
                    (1.0f - mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundOutgoing->GetDepthOfField().GetWeight());
                lpEffectsFrame2->SetDepthOfFieldData(lDepthOfField.GetData(), (1.0f - lfFrame1DepthOfFieldWeight) * lDepthOfField.GetWeight());
            }
            else
            {
                lpEffectsFrame2->SetDepthOfFieldData(mpBackgroundCurrent->GetDepthOfField().GetData(),
                    (1.0f - lfFrame1DepthOfFieldWeight) * mpBackgroundCurrent->GetDepthOfField().GetWeight());
            }
        }
        else
        {
            BrnEffects::DepthOfFieldData lDefault;
            lDefault.Construct();
            lpEffectsFrame2->SetDepthOfFieldData(lDefault, 0.0f);
        }

        if (lbInMenu && mpMenu->HasActive2DTint())
        {
            CGS_ASSERT_AT(mpMenu->Get2DTint().GetWeight() <= 1.0f, "mpMenu->Get2DTint().GetWeight() <= 1.0f", CGS_ARTIST_FILE, 1138);   // :1138
            CGS_ASSERT_AT(lfFrame2Weight <= 1.0f, "lfFrame2Weight <= 1.0f", CGS_ARTIST_FILE, 1139);                                      // :1139
            lpEffectsFrame2->SetTintData2d(mpMenu->Get2DTint().GetData(), mpMenu->Get2DTint().GetWeight() * lfFrame2Weight);
        }
        else if (meBackgroundHookState != E_BACKGROUND_INACTIVE && mpBackgroundCurrent->HasActive2DTint())
        {
            if (meBackgroundHookState == E_BACKGROUND_CROSSFADING && mpBackgroundOutgoing->HasActive2DTint())
            {
                PfxContainer<BrnEffects::TintData2d> l2DTint;   // DWARF cpp:1148
                l2DTint.Construct();
                l2DTint.Add(&mpBackgroundCurrent->Get2DTint().GetData(),
                    (mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundCurrent->Get2DTint().GetWeight());
                l2DTint.Add(&mpBackgroundOutgoing->Get2DTint().GetData(),
                    (1.0f - mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundOutgoing->Get2DTint().GetWeight());
                lpEffectsFrame2->SetTintData2d(l2DTint.GetData(), (1.0f - lfFrame1Tint2DWeight) * l2DTint.GetWeight());
            }
            else
            {
                lpEffectsFrame2->SetTintData2d(mpBackgroundCurrent->Get2DTint().GetData(),
                    (1.0f - lfFrame1Tint2DWeight) * mpBackgroundCurrent->Get2DTint().GetWeight());
            }
        }
        else
        {
            BrnEffects::TintData2d lDefault;
            lDefault.Construct();
            lpEffectsFrame2->SetTintData2d(lDefault, 0.0f);
        }

        if (lbInMenu && mpMenu->HasActive3DTint())
        {
            lpEffectsFrame2->SetTintData(mpMenu->Get3DTint().GetData(), mpMenu->Get3DTint().GetWeight() * lfFrame2Weight);
            lbUsed3DTint2 = true;
        }
        else if (meBackgroundHookState != E_BACKGROUND_INACTIVE && mpBackgroundCurrent->HasActive3DTint())
        {
            // The outgoing background cube rides frame 1's tint slot when that is free.
            if (meBackgroundHookState == E_BACKGROUND_CROSSFADING && mpBackgroundOutgoing->HasActive3DTint() && !lbUsed3DTint1)
            {
                lbUsed3DTint1 = true;
                lpEffectsFrame1->SetTintData(mpBackgroundOutgoing->Get3DTint().GetData(),
                    (1.0f - mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundOutgoing->Get3DTint().GetWeight());
                lpEffectsFrame2->SetTintData(mpBackgroundCurrent->Get3DTint().GetData(),
                    (mfBackgroundFadeTimeExpired / mfBackgroundFadeTimeToEnd) * mpBackgroundCurrent->Get3DTint().GetWeight());
                lbUsed3DTint2 = true;
            }
            else
            {
                lpEffectsFrame2->SetTintData(mpBackgroundCurrent->Get3DTint().GetData(),
                    (1.0f - lfFrame1Tint3DWeight) * mpBackgroundCurrent->Get3DTint().GetWeight());
                lbUsed3DTint2 = true;
            }
        }

        if (!lbUsed3DTint1)
        {
            lpEffectsFrame1->SetTintData(lDefault3DTintData.GetData(), 0.0f);
        }
        if (!lbUsed3DTint2)
        {
            lpEffectsFrame2->SetTintData(lDefault3DTintData.GetData(), 0.0f);
        }
    }

    // ------------------------------------------------------------------------------------
    // The debug-menu callbacks: the selected list entry's name into a synthetic event, every
    // maximum at the "Background Weight" slider, then the real entry points.
    // ------------------------------------------------------------------------------------
    void EffectsArbitrator::Debug_StartHook(void* lpThis)
    {
        // DWARF cpp:117/119: lpEffectsArbitrator, lEvent. The selected name is the format
        // string itself, bounded by KI_MAX_PFX_ID_LENGTH, and the guid is left unset (ARTIST
        // 0x82512564 li r4,0x20 with no format and no guid store; PS3 0x5A4270 the same).
        EffectsArbitrator* lpEffectsArbitrator = static_cast<EffectsArbitrator*>(lpThis);
        GuiPFXHookEvent lEvent;
        CgsCore::SPrintf(lEvent.macName, KI_MAX_PFX_ID_LENGTH,
                         lpEffectsArbitrator->maPfxHookList[lpEffectsArbitrator->miPfxHookIndex].mpcName);
        lEvent.mfMaximum2DTintWeight       = lpEffectsArbitrator->mfBackgroundWeight;
        lEvent.mfMaximum3DTintWeight       = lpEffectsArbitrator->mfBackgroundWeight;
        lEvent.mfMaximumBloomWeight        = lpEffectsArbitrator->mfBackgroundWeight;
        lEvent.mfMaximumBlurWeight         = lpEffectsArbitrator->mfBackgroundWeight;
        lEvent.mfMaximumDepthOfFieldWeight = lpEffectsArbitrator->mfBackgroundWeight;
        lEvent.mfMaximumVignetteWeight     = lpEffectsArbitrator->mfBackgroundWeight;
        lpEffectsArbitrator->StartHook(&lEvent);
    }

    void EffectsArbitrator::Debug_StartBackgroundHook(void* lpThis)
    {
        // DWARF cpp:94/96; the same name-as-format SPrintf (ARTIST 0x8251250C).
        EffectsArbitrator* lpEffectsArbitrator = static_cast<EffectsArbitrator*>(lpThis);
        GuiPFXStartBackgroundHookEvent lEvent;
        CgsCore::SPrintf(lEvent.macName, KI_MAX_PFX_ID_LENGTH,
                         lpEffectsArbitrator->maPfxHookList[lpEffectsArbitrator->miPfxHookIndex].mpcName);
        lEvent.mfMaximumWeight = lpEffectsArbitrator->mfBackgroundWeight;
        lpEffectsArbitrator->StartBackgroundHook(&lEvent);
    }

    void EffectsArbitrator::Debug_StopHook(void* lpThis)
    {
        EffectsArbitrator* lpEffectsArbitrator = static_cast<EffectsArbitrator*>(lpThis);
        if (lpEffectsArbitrator->mpCurrent->IsActive())
        {
            lpEffectsArbitrator->mpCurrent->StartFadeOut(0.0f);
        }
    }

    void EffectsArbitrator::Debug_StopBackgroundHook(void* lpThis)
    {
        EffectsArbitrator* lpEffectsArbitrator = static_cast<EffectsArbitrator*>(lpThis);
        if (lpEffectsArbitrator->mpBackgroundCurrent->IsActive())
        {
            lpEffectsArbitrator->mpBackgroundCurrent->StartFadeOut(0.0f);
        }
    }
}

#undef CGS_ARTIST_FILE
