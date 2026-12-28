// ============================================================================
// b5-decomp/src/GameSource/Gui/CustomRenderer/Renderers/BrnInGameMessageRenderer.cpp
//
// ⭐⭐ [tut-ticker] BrnGui::InGameMessageRenderer -- the bottom-of-screen ticker,
// reconstructed WHOLE (2026-08-24) from the X360 ARTIST set listed in the header.
// This is the consumer half of the training-ticker chain: GUI event 537
// (GuiEventTickerCustomMessage) lands in RecvEvent, queues an InGameMessage, and
// RenderComponent's state machine fades the black band in, scrolls the text with
// the ticker font, and fades out when the queue drains.
//
// SUBSTRATE (all pre-existing, the gateui waves'): CgsGraphics::TextObject +
// TextRenderer (CgsFontRenderer.cpp), the ImRenderBuffer<V> command API
// (SetTransform/SetTexture/RenderEnd), CgsUnicode's CopyN/_Print/Print<> family,
// CgsResource::Font::GetStringWidth.
//
// RODATA -- READ FROM THE IMAGE (x360 id1 reader, 2026-08-24; range-12 placement
// anchored on the recovered training string table, range-0 on the timed-tip tables):
//   flt_82054F40  K_MESSAGE_SCROLL_SPEED[8] = { -200 x5, -300 (custom), -400 (autosave), -200 }
//   flt_82F25818  the shared ticker FONT HEIGHT   (ships 24.0; wide-glyph language -> 28.0)
//   flt_82F2581C  the shared ticker TEXT Y        (ships 631.0; wide-glyph language -> 629.0)
//   flt_82F25BB0  the shared message gap          (ships 100.0; AddNewMessage recomputes it)
//   dword_82F25BB4 K_BACKGROUND_COLOURS_BLACK     (0xFF000000 -- black, alpha animated per frame)
//   dword_82F25BC0/BC4 the text colours           (0xFFFFFFFF white / 0xFF00B4FF orange, the
//                                                  wide-glyph language's variant)
// ⚠️ CORRECTED IDENTITY: the 2026-08-16 SetLanguageManager slice named flt_82F25818/1C
// "the banner X/Y position". DrawMessages stores flt_82F25818 into mTextObject.mfFontHeight
// (TO +0x08) every draw and ResetYPos stores flt_82F2581C into mfTextPosY -- they are the
// FONT HEIGHT and the TEXT Y. The wide-glyph override (28/629) is unchanged.
// ============================================================================

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameSource/Gui/CustomRenderer/Renderers/BrnInGameMessageRenderer.h"
#include "GameShared/GameClasses/Gui/View/ParticleSystem2d/CgsBillboardRenderer.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnInGameMessageRenderer.cpp"
#define CGS_ARTIST_FILE_BRNINGAMEMESSAGERENDERER_H "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnInGameMessageRenderer.h"
#include "GameSource/Gui/BrnGuiCache.h"                       // GuiCache (mode/road-rule/controller reads)
#include "GameShared/GameClasses/Language/CgsLanguageManager.h" // LanguageManager (FindString / GetDefaultFont / GetCurrentLanguage)
#include "GameShared/GameClasses/Fonts/CgsFont.h"             // CgsResource::Font (GetStringWidth family)
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderBuffer.h" // Im2dRenderBuffer (== Im2d)
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h" // ImRenderBuffer<V> command API
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"        // CgsGuiModuleIO::ImRendererSet (AptRenderHandler.h needs it complete)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h" // CgsGui::AptIm2dRenderBuffer (the view set's slot 0)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // GuiEventLoadNotification (RecvEvent case 14)
#include "GameShared/GameClasses/Containers/CgsHash.h"        // CgsHash::CalculateHash
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"    // CgsDev::Log (the console's own gxMessageFilterFlags prints)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"               // GuiAudioTriggerEvent (the CodeTicker audio pings)
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"         // GuiEventTickerCustomMessage / GuiEventTickerClearMessages (RecvEvent)
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h" // KI_MAX_CHALLENGES (RequestNewRoadRulesScore)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"       // CgsCore::SPrintf (the road-rule ticker line)
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (the streamed rule-type assert)

#include <cstring>   // strncmp/_strnicmp/strlen

namespace BrnGui
{

namespace
{
    // ---- the shared mutable ticker layout globals (one copy per build, as on console) ----
    // flt_82F25818 / flt_82F2581C / flt_82F25BB0 / dword_82F25BB4 -- see the file banner.
    f32 gfTickerFontHeight = 24.0f;      // flt_82F25818 (SetLanguageManager: 28.0 for language 16)
    f32 gfTickerTextPosY   = 631.0f;     // flt_82F2581C (SetLanguageManager: 629.0 for language 16)


    // dword_82F25BC0 / dword_82F25BC4 -- the two text colours (packed RGBA, PC byte order per
    // the lEmitVertex convention: r in the low byte). White, and the wide-glyph orange.


    // The wide-glyph language id + its layout override (SetLanguageManager @0x82443FB0).
    const s32 KI_WIDE_GLYPH_LANGUAGE      = 16;

    // The ticker's component id: GetID @0x82446F58 builds the full 64-bit CgsID
    // (lis/ori 0x7E1706CF into the high word, oris/ori 0xB9FCCCC0 into the low word).
    const CgsID KID_INGAME_MESSAGE = 0x7E1706CFB9FCCCC0ULL;
}

// The class's constants in DWARF's order (BrnInGameMessageRenderer.h:296 .. :341, cpp:41 .. :67); ARTIST holds them back to back at
// 0x82054F1C .. 0x82054F5F. K_MESSAGE_FADEIN_TIME, K_MESSAGE_LEFT and K_MESSAGE_RIGHT are read by no function; their values are
// ARTIST's words at 0x82054F20, 0x82054F30 and 0x82054F34. DWARF's K_MESSAGE_TOP (:333) has no word there. The delay's readers use the
// pooled 0.8f (0x820573F0), DrawMessages reads the height and the start position from memory (0x82455BC0, 0x82455BE0).
const f32 InGameMessageRenderer::K_MESSAGE_DELAY_TIME = 0.8f;
const f32 InGameMessageRenderer::K_MESSAGE_FADEIN_TIME = 0.3f;
const f32 InGameMessageRenderer::K_MESSAGE_FADEOUT_TIME = 0.3f;
const f32 InGameMessageRenderer::K_BACKGROUND_MAX_ALPHA = 128.0f;
const f32 InGameMessageRenderer::K_MESSAGE_MAX_ALPHA = 255.0f;
const f32 InGameMessageRenderer::K_MESSAGE_LEFT = 0.0f;
const f32 InGameMessageRenderer::K_MESSAGE_RIGHT = 1280.0f;
const f32 InGameMessageRenderer::K_MESSAGE_HEIGHT = 44.0f;
const f32 InGameMessageRenderer::K_MESSAGE_START_POS_X = 1280.0f;
const f32 InGameMessageRenderer::K_MESSAGE_SCROLL_SPEED[8] = { -200.0f, -200.0f, -200.0f, -200.0f, -200.0f, -300.0f, -400.0f, -200.0f };

// DWARF BrnInGameMessageRenderer.cpp:67 `extern const float32_t KF_DEFAULT_MESSAGE_GAP` (100.0f: ARTIST's loads of it read
// 0x820049E0) seeds the class static below (cpp:68) and is the floor AddNewMessage and DrawMessages use.
const f32 InGameMessageRenderer::KF_DEFAULT_MESSAGE_GAP = 100.0f;

// DWARF BrnInGameMessageRenderer.cpp:68 `extern float32_t mfMessageGap`, the class static AddNewMessage recomputes
// and DrawMessages reads; ARTIST holds 100.0f at 0x82F25BB0 (initialised .data, from the constant above).
f32 InGameMessageRenderer::mfMessageGap = KF_DEFAULT_MESSAGE_GAP;

// DWARF BrnInGameMessageRenderer.cpp:75 / :76 `extern RGBA K_MARKER_COLOURS_WHITE / _ORANGE` (class members, not const):
// ARTIST holds 0xFFFFFFFF at 0x82F25BC0 and 0xFF00B4FF at 0x82F25BC4 (r=FF g=B4 b=00 in rw::RGBA's ABGR word).
rw::RGBA InGameMessageRenderer::K_MARKER_COLOURS_WHITE(255, 255, 255, 255);
rw::RGBA InGameMessageRenderer::K_MARKER_COLOURS_ORANGE(255, 180, 0, 255);

// DWARF BrnInGameMessageRenderer.cpp:72 `extern RGBA K_BACKGROUND_COLOURS_BLACK` (a class member, not const):
// ARTIST holds 0xFF000000 at 0x82F25BB4 and DrawBackground copies it into its colour local.
rw::RGBA InGameMessageRenderer::K_BACKGROUND_COLOURS_BLACK(0, 0, 0, 255);

// DWARF BrnInGameMessageRenderer.cpp:83..:85 / :125: ARTIST holds the three strings back to back at 0x82054FC0 /
// 0x82054FD8 / 0x82054FE0 and the four breaking-news ids (RRULES_TKR_NFLASH, _FMFEED, _FMNEWS, _FMSERV) behind the
// pointer table at 0x82F2584C.
const char InGameMessageRenderer::KAC_LATESTRULEBREAKERS_STRINGID[24] = "RRULES_TKR_LATEST_BRKRS";
const char InGameMessageRenderer::KAC_AUTOSAVE_STRING[7] = "Saving";
const char InGameMessageRenderer::KAC_RECONNECT_CONTROLLER_STRING[24] = "CONTROLLER_DISCONNECTED";
const char InGameMessageRenderer::KAC_AUDIO_TRIGGER_LABEL[11] = "CodeTicker";   // ARTIST 0x82055008
const char* InGameMessageRenderer::KPAC_BREAKINGNEWS_MESSAGES_IDS[4] =
{
    "RRULES_TKR_NFLASH", "RRULES_TKR_FMFEED", "RRULES_TKR_FMNEWS", "RRULES_TKR_FMSERV"
};
// ARTIST 0x82F2585C: one of these every ten road rule scores.
const char* InGameMessageRenderer::KPAC_ROADRULES_INTERVAL_MESSAGES_IDS[3] =
{
    "RRULES_TKR_HTIMES", "RRULES_TKR_TSTORS", "RRULES_TKR_LSTBTK"
};
}

namespace BrnGui
{

// ---------------------------------------------------------------------------
// Construct @0x82455308.
// ---------------------------------------------------------------------------
void InGameMessageRenderer::Construct()
{
    CgsGui::CustomRenderComponentInterface::Construct();

    mfTimeRemainingInState = 0.80000001f;   // +5008 = 0.8
    mePrepareStage  = E_PREPARESTAGE_START;           // +4800
    meReleaseStage  = E_RELEASESTAGE_START;           // +4812
    meUpdateStage   = E_UPDATESTAGE_NOTDISPLAYED;     // +4804
    meTickerMode    = E_TICKERMODE_NONE;              // +4808
    mpHeapAllocator = 0;                              // +4816
    mpBlendState    = 0;                              // +4868

    mTextObject.Construct(0, 0);                      // +4872

    mpTextRenderer     = 0;                           // +4996
    mpLanguageManager  = 0;                           // +5000
    mpGuiCache         = 0;                           // +5004
    mu8TextAlpha           = 0;                       // +5012
    mu8BackgroundAlpha     = 0;                       // +5013
    mfTextStartPosX        = 0.0f;                    // +4840
    mu8BackgroundAlphaPeak = 0;                       // +5014
    mfTextPosY             = gfTickerTextPosY;        // +4844 <- flt_82F2581C
    mpCurrentMessage       = 0;                       // +4796

    for (s32 li = 0; li < K_MAX_INGAME_MESSAGES; ++li)
    {
        maMessages[li].Construct();
    }
    mAutoSaveMessage.Construct();

    mRoadRulesToShow.Construct();                       // +4824 (zeroed)
    mu8NextRoadRulesMessage    = 0;                   // +5015
    mu8NextIntervalMessage     = 0;                   // +5016
    mu8NumRoadRuleScoresShown  = 0;                   // +5017
    mbEnabled                  = false;               // +5018
    mbGamePaused               = false;               // +5019
    mbGamePausedForDisconnect  = false;               // +5020
    mbShowingBreakingNews      = false;               // +5021
    mbShownStartEngineTip      = false;               // +5022
    mbShowAutoSaveMessage      = false;               // +5023
}

// ---------------------------------------------------------------------------
// SetLanguageManager @0x82443FB0 (re-homed from the 2026-08-16 minimal slice, with
// the two globals' identity CORRECTED -- see the file banner).
// ---------------------------------------------------------------------------
void InGameMessageRenderer::SetLanguageManager(CgsLanguage::LanguageManager* lpLanguageManager)
{
    CGS_ASSERT_AT(lpLanguageManager != 0, "lpLanguageManager", CGS_ARTIST_FILE_BRNINGAMEMESSAGERENDERER_H, 440);

    mpLanguageManager = lpLanguageManager;

    if (lpLanguageManager->GetCurrentLanguage() == KI_WIDE_GLYPH_LANGUAGE)
    {
        gfTickerFontHeight = 28.0f;   // flt_82F25818 <- 28.0
        gfTickerTextPosY   = 629.0f;    // flt_82F2581C <- 629.0
    }
}

// ---------------------------------------------------------------------------
// Prepare @0x82455558 -- one-stage prepare: latch the collaborators + reset the
// whole runtime state, then report DONE. (meTickerMode seeds OFFLINE.)
// ---------------------------------------------------------------------------
bool InGameMessageRenderer::Prepare(CgsGui::GuiEventQueueSmall* lpEventQueue,
                                    rw::IResourceAllocator* lpHeapAllocator,
                                    rw::IResourceAllocator* /*lpTextureAllocator*/)
{
    switch (mePrepareStage)
    {
        case E_PREPARESTAGE_START:
        {
            // Statement order follows the reference line table (cpp:239-272).
            mePrepareStage         = E_PREPARESTAGE_START;
            mpHeapAllocator        = lpHeapAllocator;         // +4816 <- a3
            meUpdateStage          = E_UPDATESTAGE_NOTDISPLAYED;
            mfTimeRemainingInState = 0.80000001f;
            meTickerMode           = E_TICKERMODE_OFFLINE;    // +4808 = 2

            CGS_ASSERT_AT(lpEventQueue != 0, "lpOutputEventQueue", CGS_ARTIST_FILE, 248);   // :248
            mpOutputEventQueue = lpEventQueue;                // +4832

            mu8TextAlpha           = 0;
            mu8BackgroundAlpha     = 0;
            mu8BackgroundAlphaPeak = 0;
            mfTextStartPosX        = K_MESSAGE_START_POS_X;  // 1280.0
            mfTextPosY             = gfTickerTextPosY;        // flt_82F2581C
            miLastRoadRuleScoreReceived = -1;                 // +4836
            mRoadRulesToShow.Prepare();
            mu8NextRoadRulesMessage   = 0;
            mu8NextIntervalMessage    = 0;
            mu8NumRoadRuleScoresShown = 0;
            mbEnabled                 = false;
            mbGamePaused              = false;
            mbGamePausedForDisconnect = false;
            mbShowingBreakingNews     = false;
            mbShownStartEngineTip     = false;
            mbShowAutoSaveMessage     = false;

            mePrepareStage = E_PREPARESTAGE_DONE;
            return true;
        }

        case E_PREPARESTAGE_DONE:
            mePrepareStage = E_PREPARESTAGE_DONE;
            return true;

        default:
            // Conditional streamed form (ARTIST calls the stream constructor and operator<< out of line).
            CGS_ASSERT_STREAM_AT(false, " unknown prepare stage in InGameMessageRenderer ", CGS_ARTIST_FILE, 285);   // :285
            return false;
    }
}

// ---------------------------------------------------------------------------
// Release @0x82455688 -- clear the road-rule mask and free the blend-state
// resource through the heap allocator when it was acquired.
// ---------------------------------------------------------------------------
bool InGameMessageRenderer::Release()
{
    switch (meReleaseStage)
    {
        case E_RELEASESTAGE_START:
            meReleaseStage   = E_RELEASESTAGE_START;
            mRoadRulesToShow.Release();
            if (mpBlendState)
                mpHeapAllocator->Free(mBlendStateResource);
            meReleaseStage = E_RELEASESTAGE_DONE;
            return true;

        case E_RELEASESTAGE_DONE:
            meReleaseStage = E_RELEASESTAGE_DONE;
            return true;

        default:
            // Conditional streamed form (ARTIST 0x824556C4 / 0x824556D4 call the stream constructor and operator<< out of line).
            CGS_ASSERT_STREAM_AT(false, " unknown release stage in InGameMessageRenderer ", CGS_ARTIST_FILE, 332);   // :332
            return false;
    }
}

// ---------------------------------------------------------------------------
// Destruct @0x82455758 -- chain the base destruct, clear the road-rule mask.
// (The Hex-Rays callee name "BaseCollisionGenerator::Destruct" is an ICF fold of
// the empty base CustomRenderComponentInterface::Destruct.)
// ---------------------------------------------------------------------------
void InGameMessageRenderer::Destruct()
{
    CgsGui::CustomRenderComponentInterface::Destruct();
    mRoadRulesToShow.Destruct();
}

// ---------------------------------------------------------------------------
// Update @0x82446F30 -- refresh the controller-disconnect latch off the cache.
// ---------------------------------------------------------------------------
void InGameMessageRenderer::Update()
{
    if (mpGuiCache != 0)
    {
        // ARTIST 0x82446F40: `li r10,-1 ; subf r11,r10,r11` (the -1 is the left operand, D18).
        mbGamePausedForDisconnect = (-1 == mpGuiCache->GetActiveControllerIndex());  // cache+19256
    }
}

// ---------------------------------------------------------------------------
// RecvEvent -- the event dispatch: the ticker family (14 font adopt /
// 64 cache / 145 enable / 505 pause / 534-537-539) and the road-rules feed (345 one
// road's score line, 346 the breaking-news mask of roads with a new ruler).
// ---------------------------------------------------------------------------
void InGameMessageRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 lEventType)
{
    CGS_ASSERT_STREAM_AT(lpEvent != 0, " null event passed ", CGS_ARTIST_FILE, 392);

    // The arms stand in the original's order (PS3 line table, :399..:735); the event ids are ARTIST's.
    switch (lEventType)
    {
    case 14:
    {
        const CgsGui::GuiEventLoadNotification* lpLoadNotification = static_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
        CGS_ASSERT_STREAM_AT(*static_cast<void* const*>(lpLoadNotification->mResourceHandle.mpResourceMemory) != 0,
                             "Invalid resource data sent InGameMessageRenderer::RecvEvent", CGS_ARTIST_FILE, 400);
        if (lpLoadNotification->meRequestType == 16)
        {
            CgsResource::SafeResourceHandle<CgsResource::Font> lpFont;
            lpFont = lpLoadNotification->mResourceHandle;
            CGS_ASSERT_AT(lpFont != CgsResource::NULLResourceHandle, "lpFont != CgsResource::NULLResourceHandle", CGS_ARTIST_FILE, 406);

            const char* lpcFontName = lpFont->macTypefaceFamilyName;
            if (mTextObject.mpFont == CgsResource::NULLResourceHandle &&
                _strnicmp(lpcFontName, mpLanguageManager->GetDefaultFont(), std::strlen(mpLanguageManager->GetDefaultFont())) == 0)
            {
                mTextObject.mpFont = lpFont;
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "InGameMessageRenderer: using default font " << mTextObject.mpFont->macTypefaceFamilyName << "/"
                                               << mTextObject.mpFont->macTypefaceStyleName << "\n";
                }
            }
            if (_strnicmp(lpcFontName, "B5DOTMAT", 8) == 0)
            {
                mTextObject.mpFont = lpFont;
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "InGameMessageRenderer: using font " << mTextObject.mpFont->macTypefaceFamilyName << "/"
                                               << mTextObject.mpFont->macTypefaceStyleName << "\n";
                }
            }
        }
        break;
    }

    case 64:
    {
        const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
        CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid GUI cache pointer", CGS_ARTIST_FILE, 433);
        mpGuiCache = lpCacheEvent->mpCachePointer;
        break;
    }

    case 145:
        mbEnabled = true;
        break;

    case 534:
    {
        mbEnabled = !mbEnabled;

        GuiEventTickerStatus lStatusMessage;
        lStatusMessage.mbActive = meUpdateStage != E_UPDATESTAGE_NOTDISPLAYED;
        mpOutputEventQueue->AddGuiEvent(lStatusMessage);
        break;
    }

    case 539:
    {
        GuiEventTickerStatus lStatusMessage;
        lStatusMessage.mbActive = meUpdateStage != E_UPDATESTAGE_NOTDISPLAYED;
        mpOutputEventQueue->AddGuiEvent(lStatusMessage);
        break;
    }

    case 535:
    {
        const GuiEventTickerSetYPos* lpSetYPosMessage = reinterpret_cast<const GuiEventTickerSetYPos*>(lpEvent);   // cpp:469
        mfTextPosY = lpSetYPosMessage->mfNewYPos;
        CGS_ASSERT_STREAM_AT(mfTextPosY >= 0.0f && mfTextPosY < 720.0f,
                             "Moving ticker off-screen to " << mfTextPosY << " - is this right?", CGS_ARTIST_FILE, 472);
        break;
    }

    case 536:
    {
        const GuiEventTickerClearMessages* lpClearMessagesEvent = static_cast<const GuiEventTickerClearMessages*>(lpEvent);
        ClearAllMessages(false, lpClearMessagesEvent->mbDeleteChallengeMessages);
        if (lpClearMessagesEvent->mbForceFadeOut)
        {
            if (!IsShowingTrainingTip())
            {
                StartFadeOutIfDisplayingAnything();
            }
        }
        break;
    }

    case 537:
    {
        const GuiEventTickerCustomMessage* lpCustomMessage = reinterpret_cast<const GuiEventTickerCustomMessage*>(lpEvent);
        const char* lpMessageText;
        s32 liStringIndex;
        s8 li8NumStrings = lpCustomMessage->GetNumStrings();
        s8 li8NumParams = li8NumStrings - 1;
        const CgsUnicode::CgsUtf8* lapMessageStrings[GuiEventTickerCustomMessage::KI_MAX_NUM_STRINGS];
        std::memset(lapMessageStrings, 0, sizeof(lapMessageStrings));   // 0x82468C8C / 0x82468C90, two doublewords

        for (liStringIndex = 0; liStringIndex < li8NumStrings; ++liStringIndex)
        {
            GuiEventTickerCustomMessage::EStringType leStringType;
            lpMessageText = lpCustomMessage->GetString(liStringIndex, &leStringType);
            switch (leStringType)
            {
            case GuiEventTickerCustomMessage::E_STRINGTYPE_TEXT:
                lapMessageStrings[liStringIndex] = reinterpret_cast<const CgsUnicode::CgsUtf8*>(lpMessageText);
                break;
            case GuiEventTickerCustomMessage::E_STRINGTYPE_STRINGID:
                lapMessageStrings[liStringIndex] = mpLanguageManager->FindString(lpMessageText);
                if (lapMessageStrings[liStringIndex] == 0)
                {
                    lapMessageStrings[liStringIndex] = reinterpret_cast<const CgsUnicode::CgsUtf8*>(lpMessageText);
                }
                break;
            default:
                CGS_FAIL_STREAM_AT("Unhandled string type " << leStringType << " handling message E_GUI_TICKER_CUSTOM_MESSAGE\n", CGS_ARTIST_FILE, 528);
                break;
            }
        }

        if (lpCustomMessage->GetTrainingMessage())
        {
            ClearAllMessages(false, false);
        }

        if (!AddNewMessage(false, false, true, lpCustomMessage->GetLoopMessage(), lpCustomMessage->GetTrainingMessage(),
                           lpCustomMessage->GetAllowDuplicates(), lpCustomMessage->GetChallengeMessage(),
                           lapMessageStrings[0], li8NumParams, lapMessageStrings[1], lapMessageStrings[2], lapMessageStrings[3]))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Unable to add a new GUI custom ticker message (too full), so dropping it.\n";
            }
            CGS_ASSERT_AT(!lpCustomMessage->GetTrainingMessage(), "Ticker is too full for a training message!\n", CGS_ARTIST_FILE, 556);
        }
        break;
    }

    case 345:
    {
        CGS_ASSERT_AT(mpLanguageManager != 0, "mpLanguageManager", CGS_ARTIST_FILE, 575);
        const GuiEventRoadRuleTickerScoreResponse* lpResponseEvent = reinterpret_cast<const GuiEventRoadRuleTickerScoreResponse*>(lpEvent);
        if (meTickerMode == E_TICKERMODE_ROADRULES)
        {
            BrnStreetData::ChallengeIndex lChallengeIndex = lpResponseEvent->mRoadChallengeIndex;
            if ((mbShowingBreakingNews && mRoadRulesToShow.IsBitSet(lChallengeIndex)) ||
                (!mbShowingBreakingNews && lChallengeIndex > miLastRoadRuleScoreReceived))
            {
                char lacRoadNameId[16];
                char lacRulerNameUtilString[32];
                char lacTempString[16];
                const CgsUnicode::CgsUtf8* lpFormatString;
                const CgsUnicode::CgsUtf8* lpRoadName;
                const CgsUnicode::CgsUtf8* lpRulerName;
                f32 lfScore;

                lpFormatString = mpLanguageManager->FindString("RRULES_TKR_123");
                CGS_ASSERT_AT(lpFormatString != 0, "lpFormatString", CGS_ARTIST_FILE, 600);

                CgsCore::SPrintf(lacRoadNameId, 15, "%llu", lpResponseEvent->mRoadID);
                lacRoadNameId[15] = 0;
                lpRoadName = mpLanguageManager->FindString(lacRoadNameId);
                if (lpRoadName == 0)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    {
                        *CgsDev::Log::gpDebugPrint << "Failed to find road name for Id " << lacRoadNameId << "\n";
                    }
                    lpRoadName = reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacRoadNameId);
                }

                if (lpResponseEvent->mbLocalPlayerRulesRoad)
                {
                    lpRulerName = mpLanguageManager->FindString(mpGuiCache->GetPlayerNameInQuotes());
                    if (lpRulerName == 0)
                    {
                        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                        {
                            *CgsDev::Log::gpDebugPrint << "Failed to find player name with string ID " << mpGuiCache->GetPlayerNameInQuotes() << "\n";
                        }
                        lpRulerName = reinterpret_cast<const CgsUnicode::CgsUtf8*>(mpGuiCache->GetPlayerNameInQuotes());
                    }
                }
                else if (lpResponseEvent->mbAIRulesRoadOnline)
                {
                    CgsCore::SPrintf(lacRulerNameUtilString, 31, "RULERQ_%llu", lpResponseEvent->mRoadID);
                    lacRulerNameUtilString[31] = 0;
                    lpRulerName = mpLanguageManager->FindString(lacRulerNameUtilString);
                    if (lpRulerName == 0)
                    {
                        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                        {
                            *CgsDev::Log::gpDebugPrint << "Failed to find a rival name for " << lacRulerNameUtilString << "\n";
                        }
                        lpRulerName = reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacRulerNameUtilString);
                    }
                }
                else
                {
                    CgsCore::SPrintf(lacRulerNameUtilString, 31, "''%s''", lpResponseEvent->mPlayerName.macName);
                    lacRulerNameUtilString[31] = 0;
                    lpRulerName = reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacRulerNameUtilString);
                }
                CGS_ASSERT_AT(lpRulerName != 0, "lpRulerName", CGS_ARTIST_FILE, 643);

                lfScore = static_cast<f32>(lpResponseEvent->miOnlineScore);
                switch (lpResponseEvent->meActiveRoadRule)
                {
                case BrnGameState::E_ACTIVE_ROAD_RULE_OFFLINE_TIME:
                case BrnGameState::E_ACTIVE_ROAD_RULE_ONLINE_TIME:
                    mpLanguageManager->FormatMinutesAndSecondsAndHundredsString(reinterpret_cast<CgsUnicode::CgsUtf8*>(lacTempString), lfScore * 0.001f, 16);
                    lacTempString[15] = 0;
                    break;
                case BrnGameState::E_ACTIVE_ROAD_RULE_OFFLINE_CRASH:
                case BrnGameState::E_ACTIVE_ROAD_RULE_ONLINE_CRASH:
                    mpLanguageManager->FormatCurrencyString(reinterpret_cast<CgsUnicode::CgsUtf8*>(lacTempString), static_cast<s32>(lfScore), 16);
                    lacTempString[15] = 0;
                    break;
                default:
                    CGS_FAIL_STREAM_AT("Unhandled road rule type " << static_cast<s32>(lpResponseEvent->meActiveRoadRule)
                                       << " in InGameMessageRenderer::RecvEvent\n", CGS_ARTIST_FILE, 668);
                    break;
                }

                if (AddNewMessage(false, true, false, false, false, false, false, lpFormatString, 3, lpRoadName, lpRulerName,
                                  reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacTempString)))
                {
                    mRoadRulesToShow.UnSetBit(lChallengeIndex);
                    miLastRoadRuleScoreReceived = lChallengeIndex;
                    ++mu8NumRoadRuleScoresShown;
                }
            }
        }
        break;
    }

    case 346:
    {
        const GuiEventRoadRuleNewRulers* lpNewRulersEvent = reinterpret_cast<const GuiEventRoadRuleNewRulers*>(lpEvent);
        if (mbShowingBreakingNews)
        {
            mRoadRulesToShow.ORArrays(&mRoadRulesToShow, &lpNewRulersEvent->mRoadRulesChangedBitArray);
        }
        else
        {
            mRoadRulesToShow = lpNewRulersEvent->mRoadRulesChangedBitArray;
            mbShowingBreakingNews = true;
        }

        if (!IsShowingTrainingTip())
        {
            StartFadeOutIfDisplayingAnything();
            ClearAllMessages(false, false);
        }
        break;
    }

    case 505:
    {
        const GuiGamePausedEvent* lpPausedEvent = reinterpret_cast<const GuiGamePausedEvent*>(lpEvent);
        CGS_ASSERT_AT(lpPausedEvent != 0, "lpPausedEvent", CGS_ARTIST_FILE, 731);
        mbGamePaused = reinterpret_cast<const bool*>(lpPausedEvent)[4];   // the record is still raw bytes in BrnGuiDemangledEventTypes.h
        mbGamePausedForDisconnect = (-1 == mpGuiCache->GetActiveControllerIndex());   // the constant stands on the left (0x82468AA4, subf r11, r10, r11)
        break;
    }
    }
}

// ---------------------------------------------------------------------------
// RenderComponent @0x82469C68 -- the per-frame state machine + draw.
// ---------------------------------------------------------------------------
void InGameMessageRenderer::RenderComponent(CgsGui::ImRendererSet* lpImRenderers)
{
    if (mpGuiCache == 0 || mTextObject.mpFont == CgsResource::NULLResourceHandle)   // cpp:773
    {
        return;
    }

    BrnGameState::GameStateModuleIO::EGameModeType leGameMode = mpGuiCache->GetGameMode();   // cpp:790
    bool lbInFreeburn = leGameMode == -1 || leGameMode == 15;                                 // cpp:791
    bool lbNeedtoDisplayAutoSaveMessage = mbShowAutoSaveMessage;                              // cpp:795
    bool lbValidMode = lbInFreeburn || meUpdateStage == E_UPDATESTAGE_FADINGOUT || lbNeedtoDisplayAutoSaveMessage || mbGamePausedForDisconnect;   // cpp:803

    if ((mbEnabled && lbValidMode) || GetNumCustomMessages() > 0)   // cpp:807
    {
        UpdateTickerMode();

        f32 lfTimeStep = mpGuiCache->GetTimeStep();   // cpp:812
        mfTimeRemainingInState -= lfTimeStep;

        CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = lpImRenderers->mpIm2dRenderBuffer;   // cpp:822
        lpIm2dRenderBuffer->BeginRendering();
        lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
        lpIm2dRenderBuffer->SetTexture(CgsGraphics::ImRendererBase::GetStateLibrary().mpTexture_White);

        CgsGraphics::Im2dTransform lTransform;   // cpp:831
        lTransform.Construct(rw::math::vpu::Vector2(-1.0f, 1.0f), rw::math::vpu::Vector2(2.0f / 1280.0f, 0.0f), rw::math::vpu::Vector2(0.0f, -2.0f / 720.0f), 0.0f,
                             Vector4(0.0f, 0.0f, 0.0f, 0.0f), Vector4(1.0f, 1.0f, 1.0f, 1.0f));
        lTransform.TransformByAspectRatio();
        lpIm2dRenderBuffer->SetTransform(lTransform);

        switch (meUpdateStage)   // cpp:843
        {
        case E_UPDATESTAGE_NOTDISPLAYED:
            mu8TextAlpha = 0;
            mu8BackgroundAlpha = 0;
            mu8BackgroundAlphaPeak = 0;
            if (mfTimeRemainingInState <= 0.0f)
            {
                mu8NumRoadRuleScoresShown = 0;
                BufferMessagesForGameMode();
                if (meTickerMode == E_TICKERMODE_ROADRULES || GetNumMessages() > 0)   // cpp:869
                {
                    meUpdateStage = E_UPDATESTAGE_FADINGIN;
                    mfTimeRemainingInState = K_MESSAGE_FADEOUT_TIME;   // ARTIST 0x82469F8C reads 0x82054F24
                    ResetYPos();

                    GuiEventTickerStatus lStatusMessage;   // cpp:879
                    lStatusMessage.mbActive = true;
                    mpOutputEventQueue->AddGuiEvent(lStatusMessage);

                    GuiAudioTriggerEvent lAudioTrigger;    // cpp:883
                    lAudioTrigger.Construct(0, "", KAC_AUDIO_TRIGGER_LABEL, "");
                    mpOutputEventQueue->AddGuiEvent(lAudioTrigger);
                }
                else
                {
                    mfTimeRemainingInState = K_MESSAGE_DELAY_TIME;
                }
            }
            break;

        case E_UPDATESTAGE_FADINGIN:
        {
            f32 lfRevProgression = rw::math::fpu::Clamp<float>(1.0f - mfTimeRemainingInState / K_MESSAGE_FADEOUT_TIME, 0.0f, 1.0f);   // cpp:899
            mu8TextAlpha = 0;
            mu8BackgroundAlpha = static_cast<u8>(lfRevProgression * K_BACKGROUND_MAX_ALPHA);
            mu8BackgroundAlphaPeak = mu8BackgroundAlpha;
            DrawBackground(lpIm2dRenderBuffer);
            if (mfTimeRemainingInState <= 0.0f)
            {
                // The second test overwrites the stage the first one stores (ARTIST 0x8246A048..0x8246A078).
                if (meTickerMode == E_TICKERMODE_AUTOSAVE_MESSAGE)
                {
                    meUpdateStage = E_UPDATESTAGE_DISPLAYING_AUTOSAVE_MESSAGE;
                }
                if (meTickerMode == E_TICKERMODE_ROADRULES)
                {
                    meUpdateStage = E_UPDATESTAGE_DISPLAYING_ROADRULES;
                }
                else
                {
                    meUpdateStage = E_UPDATESTAGE_DISPLAYING_MESSAGES;
                }
                mfTimeRemainingInState = 0.0f;
                mfTextStartPosX = K_MESSAGE_START_POS_X;
            }
            break;
        }

        case E_UPDATESTAGE_DISPLAYING_MESSAGES:
            mu8TextAlpha = static_cast<u8>(K_MESSAGE_MAX_ALPHA);
            mu8BackgroundAlpha = static_cast<u8>(K_BACKGROUND_MAX_ALPHA);
            mu8BackgroundAlphaPeak = static_cast<u8>(K_BACKGROUND_MAX_ALPHA);
            mfTextStartPosX += K_MESSAGE_SCROLL_SPEED[meTickerMode] * lfTimeStep;
            DrawBackground(lpIm2dRenderBuffer);
            DrawMessages(lpIm2dRenderBuffer);
            if (mpCurrentMessage == 0)
            {
                meUpdateStage = E_UPDATESTAGE_FADINGOUT;
                mfTimeRemainingInState = K_MESSAGE_FADEOUT_TIME;

                GuiAudioTriggerEvent lAudioTrigger;   // cpp:953
                lAudioTrigger.Construct(1, "", KAC_AUDIO_TRIGGER_LABEL, "");
                mpOutputEventQueue->AddGuiEvent(lAudioTrigger);
            }
            break;

        case E_UPDATESTAGE_DISPLAYING_AUTOSAVE_MESSAGE:
        case E_UPDATESTAGE_RECONNECT_CONTROLLER_MESSAGE:
            mu8TextAlpha = static_cast<u8>(K_MESSAGE_MAX_ALPHA);
            mu8BackgroundAlpha = static_cast<u8>(K_BACKGROUND_MAX_ALPHA);
            mu8BackgroundAlphaPeak = static_cast<u8>(K_BACKGROUND_MAX_ALPHA);
            mfTextStartPosX += K_MESSAGE_SCROLL_SPEED[meTickerMode] * lfTimeStep;
            DrawBackground(lpIm2dRenderBuffer);
            DrawMessages(lpIm2dRenderBuffer);
            break;

        case E_UPDATESTAGE_DISPLAYING_ROADRULES:
        {
            mu8TextAlpha = static_cast<u8>(K_MESSAGE_MAX_ALPHA);
            mu8BackgroundAlpha = static_cast<u8>(K_BACKGROUND_MAX_ALPHA);
            mu8BackgroundAlphaPeak = static_cast<u8>(K_BACKGROUND_MAX_ALPHA);
            mfTextStartPosX += K_MESSAGE_SCROLL_SPEED[meTickerMode] * lfTimeStep;
            DrawBackground(lpIm2dRenderBuffer);
            DrawMessages(lpIm2dRenderBuffer);
            if (mu8NumRoadRuleScoresShown >= KI_NUM_ROADRULES_BETWEEN_INTERVAL_MESSAGES)   // cpp:995
            {
                const CgsUnicode::CgsUtf8* lpNextIntervalMessage =
                    mpLanguageManager->FindString(KPAC_ROADRULES_INTERVAL_MESSAGES_IDS[mu8NextIntervalMessage]);   // cpp:997
                CGS_ASSERT_STREAM_AT(lpNextIntervalMessage != 0,
                                     "Couldn't find a string for interval message ID " << KPAC_ROADRULES_INTERVAL_MESSAGES_IDS[mu8NextIntervalMessage] << ".\n",
                                     CGS_ARTIST_FILE, 997);
                if (AddNewMessage(false, true, false, false, false, true, false, lpNextIntervalMessage, 0, 0, 0, 0))
                {
                    mu8NumRoadRuleScoresShown = 0;
                    ++mu8NextIntervalMessage;
                    mu8NextIntervalMessage %= KI_NUM_ROADRULES_INTERVAL_MESSAGES;
                }
            }

            bool lbNewMessages = RequestNewRoadRulesScore();   // cpp:1012
            if (mpCurrentMessage == 0 && !lbNewMessages)
            {
                meUpdateStage = E_UPDATESTAGE_FADINGOUT;
                mfTimeRemainingInState = K_MESSAGE_FADEOUT_TIME;
                if (mbShowingBreakingNews)
                {
                    mbShowingBreakingNews = false;
                    mRoadRulesToShow.SetAll();
                }
                else
                {
                    miLastRoadRuleScoreReceived = -1;
                }
            }
            break;
        }

        case E_UPDATESTAGE_FADINGOUT:
        {
            f32 lfProgression = rw::math::fpu::Clamp<float>(mfTimeRemainingInState / K_MESSAGE_FADEOUT_TIME, 0.0f, 1.0f);   // cpp:1043
            mu8TextAlpha = 0;
            mu8BackgroundAlpha = static_cast<u8>(lfProgression * mu8BackgroundAlphaPeak);
            DrawBackground(lpIm2dRenderBuffer);
            if (mfTimeRemainingInState <= 0.0f)
            {
                meUpdateStage = E_UPDATESTAGE_NOTDISPLAYED;
                mfTimeRemainingInState = K_MESSAGE_DELAY_TIME;

                GuiEventTickerStatus lStatusMessage;   // cpp:1059
                lStatusMessage.mbActive = false;
                mpOutputEventQueue->AddGuiEvent(lStatusMessage);
            }
            break;
        }

        default:
            CGS_FAIL_AT("Unhandled state in InGameMessageRenderer::Update\n", CGS_ARTIST_FILE, 1067);
            break;
        }

        lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
        lpIm2dRenderBuffer->EndRendering();
    }
}

// ---------------------------------------------------------------------------
// GetID @0x82446F58.
// ---------------------------------------------------------------------------
CgsID InGameMessageRenderer::GetID() const
{
    return KID_INGAME_MESSAGE;
}

// ---------------------------------------------------------------------------
// AddNewMessage @0x82455790.
// ---------------------------------------------------------------------------
bool InGameMessageRenderer::AddNewMessage(
    bool lbIsPriorityMessage, bool lbIsRoadRuleMessage, bool lbIsCustomMessage, bool lbRepeats,
    bool lbIsTrainingMessage, bool lbAllowDuplicates, bool lbIsChallengeMessage,
    const CgsUnicode::CgsUtf8* lpMessageText, s32 liNumParams,
    const CgsUnicode::CgsUtf8* lpParam1, const CgsUnicode::CgsUtf8* lpParam2,
    const CgsUnicode::CgsUtf8* lpParam3)
{
    CGS_ASSERT_AT(false == ((true == lbIsPriorityMessage) && (true == lbIsCustomMessage)),
                  "false == (( true == lbIsPriorityMessage) && ( true == lbIsCustomMessage ))", CGS_ARTIST_FILE, 1120);
    CGS_ASSERT_AT(mTextObject.mpFont != 0, "Font for the InGameMessageRenderer was not Loaded", CGS_ARTIST_FILE, 1121);

    // The gap to the next line: the screen width less where the head message's text ends, floored.
    InGameMessage* lpMessage = mpCurrentMessage;
    if (lpMessage != 0)
    {
        f32 lfThisTextStartPosX = mfTextStartPosX;
        f32 lfStringWidth = mTextObject.mpFont->GetStringWidth(lpMessage->macMessageText);
        f32 lfThisTextEndPosX = lfThisTextStartPosX + (lfStringWidth * mTextObject.mfFontHeight);
        mfMessageGap = K_MESSAGE_START_POS_X - lfThisTextEndPosX;
        if (mfMessageGap < KF_DEFAULT_MESSAGE_GAP)
        {
            mfMessageGap = KF_DEFAULT_MESSAGE_GAP;
        }
    }

    if (true == lbIsPriorityMessage)
    {
        // The auto-save record takes the head: SetupMessage(priority, repeats) then SetNext (the PS3
        // line table expands both arms of the cpp:1145 test).
        mAutoSaveMessage.SetupMessage(true, false, false, false, false, true,
                                      lpMessageText, liNumParams, lpParam1, lpParam2, lpParam3);
        if (mpCurrentMessage != 0)
        {
            mAutoSaveMessage.SetNext(mpCurrentMessage);
        }
        else
        {
            mAutoSaveMessage.SetNext(0);
        }
        mpCurrentMessage = &mAutoSaveMessage;
        return true;
    }

    for (s32 i = 0; i < K_MAX_INGAME_MESSAGES; ++i)
    {
        if (false == maMessages[i].mbInUse)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Adding ticker message : \"" << (const char*)lpMessageText
                                           << "\"\nMessage has " << liNumParams << " parameters\n";
            }
            maMessages[i].SetupMessage(lbIsPriorityMessage, lbIsRoadRuleMessage, lbIsCustomMessage,
                                       lbIsTrainingMessage, lbIsChallengeMessage, lbRepeats,
                                       lpMessageText, liNumParams, lpParam1, lpParam2, lpParam3);
            maMessages[i].SetStringWidth(
                mTextObject.mpFont->GetStringWidthIgnoringNewlines(maMessages[i].macMessageText));

            bool lbIsDuplicateToBeDeleted = false;
            if (!lbAllowDuplicates)
            {
                InGameMessage* lpMessage = mpCurrentMessage;
                while (lpMessage != 0)
                {
                    if (lpMessage->muStringHash == maMessages[i].muStringHash)
                    {
                        lbIsDuplicateToBeDeleted = true;
                        break;
                    }
                    lpMessage = lpMessage->GetNext();
                }
            }
            if (lbIsDuplicateToBeDeleted)
            {
                maMessages[i].Construct();
            }
            else
            {
                InGameMessage* lpMessage = mpCurrentMessage;
                if (lpMessage != 0)
                {
                    while (lpMessage->GetNext() != 0)
                    {
                        lpMessage = lpMessage->GetNext();
                    }
                    lpMessage->SetNext(&maMessages[i]);
                }
                else
                {
                    mpCurrentMessage = &maMessages[i];
                }
            }
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// DrawBackground @0x8245CC20 -- the black band behind the text: a 4-vertex
// triangle strip over [0..1280] x [posY-2 .. posY+fontHeight+2], black at
// mu8BackgroundAlpha. Skipped entirely at alpha 0.
// ---------------------------------------------------------------------------
void InGameMessageRenderer::DrawBackground(CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer)
{
    // DWARF BrnInGameMessageRenderer.cpp:1239 / :1247 / :1255..:1258; the statement order is the PS3
    // line table's (:1237 gate, :1247 colour, :1250..:1253 the four vertex colours, :1255..:1258 the
    // rectangle, :1266 the submit). ARTIST 0x8245CC20 submits through the buffer's own Render
    // (the Im2dRenderBuffer pointer + 4) and sets no texture.
    if (mu8BackgroundAlpha != 0)
    {
        CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];

        rw::RGBA lBackgroundColour = K_BACKGROUND_COLOURS_BLACK;   // 0x82F25BB4
        lBackgroundColour.SetAlpha(mu8BackgroundAlpha);

        lVertexList[0].mv4Colour = lBackgroundColour;
        lVertexList[1].mv4Colour = lBackgroundColour;
        lVertexList[2].mv4Colour = lBackgroundColour;
        lVertexList[3].mv4Colour = lBackgroundColour;

        // 0x82001D9C is 2.0f, 0x82F25818 is gfTickerFontHeight, 0x82054F3C is 1280.0f.
        f32 lfTop = mfTextPosY - 2.0f;
        f32 lfBottom = mfTextPosY + gfTickerFontHeight + 2.0f;
        f32 lfLeft = 0.0f;
        f32 lfRight = K_MESSAGE_START_POS_X;   // 0x82054F3C

        lVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
        lVertexList[1].mv2Tex0UV.Set(0.0f, 1.0f);
        lVertexList[2].mv2Tex0UV.Set(1.0f, 0.0f);
        lVertexList[3].mv2Tex0UV.Set(1.0f, 1.0f);
        lVertexList[0].mv2Pos.Set(lfLeft, lfTop);
        lVertexList[1].mv2Pos.Set(lfLeft, lfBottom);
        lVertexList[2].mv2Pos.Set(lfRight, lfTop);
        lVertexList[3].mv2Pos.Set(lfRight, lfBottom);

        lpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);
    }
}

// ---------------------------------------------------------------------------
// DrawMessages @0x82455B10 -- lay each queued line into mTextObject and RenderString
// it, walking the scroll position; a repeated head wraps to the tail, a finished
// non-repeating head is retired.
// ---------------------------------------------------------------------------
void InGameMessageRenderer::DrawMessages(CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer)
{
    InGameMessage* lpMessage = mpCurrentMessage;
    f32 lfThisTextStartPosX = mfTextStartPosX;
    f32 lfThisTextEndPosX;
    bool lbLoopedMessages = false;
    rw::RGBA lTextColour;
    // ARTIST 0x82455B48..0x82455B60: the language compare reads the manager in place (no null test).
    if (mpLanguageManager->GetCurrentLanguage() == KI_WIDE_GLYPH_LANGUAGE)
    {
        lTextColour = K_MARKER_COLOURS_ORANGE;
    }
    else
    {
        lTextColour = K_MARKER_COLOURS_WHITE;
    }

    if (lpMessage != 0)
    {
        if (true == lpMessage->mbIsPriorityMessage)
        {
            mTextObject.SetText(lpMessage->macMessageText);
            mTextObject.mfFontHeight = gfTickerFontHeight;                 // 0x82F25818
            mTextObject.mTextColour = lTextColour;
            mTextObject.mTextColour.SetAlpha(mu8TextAlpha);
            mTextObject.mv2TopLeft.Set(lfThisTextStartPosX, mfTextPosY);
            mTextObject.mv2BottomRight.Set(K_MESSAGE_START_POS_X, mfTextPosY + K_MESSAGE_HEIGHT);
            mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_LEFT;

            f32 lfStringWidth = mTextObject.mpFont->GetStringWidth(mTextObject.GetText());
            mTextObject.SetStringWidth(lfStringWidth);
            lfStringWidth = mTextObject.mfFontHeight * lfStringWidth;
            mpTextRenderer->RenderString(lpIm2dRenderBuffer, mTextObject);
            lfThisTextEndPosX = lfStringWidth + lfThisTextStartPosX;
            // 0x82001CC0 holds 0.0f
            if (lfThisTextEndPosX <= 0.0f)
            {
                mfTextStartPosX = K_MESSAGE_START_POS_X;
            }
        }
        else
        {
            while (lpMessage != 0 && lfThisTextStartPosX < K_MESSAGE_START_POS_X)
            {
                mTextObject.SetText(lpMessage->macMessageText);
                mTextObject.mfFontHeight = gfTickerFontHeight;                 // 0x82F25818
                mTextObject.mTextColour = lTextColour;
                mTextObject.mTextColour.SetAlpha(mu8TextAlpha);
                mTextObject.mv2TopLeft.Set(lfThisTextStartPosX, mfTextPosY);
                mTextObject.mv2BottomRight.Set(K_MESSAGE_START_POS_X, mfTextPosY + K_MESSAGE_HEIGHT);
                mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_LEFT;

                f32 lfStringWidth = lpMessage->GetStringWidth();
                mTextObject.SetStringWidth(lfStringWidth);
                lfStringWidth = mTextObject.mfFontHeight * lfStringWidth;
                mpTextRenderer->RenderString(lpIm2dRenderBuffer, mTextObject);
                lfThisTextEndPosX = lfStringWidth + lfThisTextStartPosX;
                // 0x82F25BB0 is mfMessageGap
                if (mpCurrentMessage->mbRepeats)
                {
                    lfThisTextStartPosX = lfThisTextEndPosX + KF_DEFAULT_MESSAGE_GAP;
                }
                else
                {
                    lfThisTextStartPosX = mfMessageGap + lfThisTextEndPosX;
                }

                if (lpMessage == mpCurrentMessage && lfThisTextEndPosX <= 0.0f)
                {
                    if (mpCurrentMessage->mbRepeats)
                    {
                        InGameMessage* lpThisMessage = mpCurrentMessage;
                        InGameMessage* lpLastMessage = mpCurrentMessage;
                        lpMessage = lpMessage->GetNext();
                        if (lpMessage != 0)
                        {
                            while (lpLastMessage->GetNext() != 0)
                            {
                                lpLastMessage = lpLastMessage->GetNext();
                            }
                            lpLastMessage->SetNext(lpThisMessage);
                            mpCurrentMessage = mpCurrentMessage->GetNext();
                            lpThisMessage->SetNext(0);
                            lpMessage = mpCurrentMessage;
                        }
                        mfTextStartPosX = lfThisTextStartPosX;
                        if (lpMessage == 0)
                        {
                            lpMessage = mpCurrentMessage;
                            lbLoopedMessages = true;
                            if (lpMessage == 0)
                            {
                                return;
                            }
                        }
                        while (lpMessage != 0 && !lpMessage->mbRepeats && lbLoopedMessages)
                        {
                            lpMessage = lpMessage->GetNext();
                        }
                    }
                    else
                    {
                        mpCurrentMessage->SetInUse(false);
                        mpCurrentMessage = mpCurrentMessage->GetNext();
                        mfTextStartPosX = lfThisTextStartPosX;
                        lpMessage = mpCurrentMessage;
                    }
                }
                else
                {
                    lpMessage = lpMessage->GetNext();
                    if (lpMessage == 0)
                    {
                        lpMessage = mpCurrentMessage;
                        lbLoopedMessages = true;
                        if (lpMessage == 0)
                        {
                            return;
                        }
                    }
                    while (lpMessage != 0 && !lpMessage->mbRepeats && lbLoopedMessages)
                    {
                        lpMessage = lpMessage->GetNext();
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// ClearAllMessages @0x8244B4E0 -- unlink every queued message, KEEPING challenge
// messages unless lbClearChallenge and training messages unless lbClearTraining.
// ---------------------------------------------------------------------------
void InGameMessageRenderer::ClearAllMessages(bool lbClearTrainingMessage, bool lbClearChallengeMessages)
{
    InGameMessage* lpMessage = mpCurrentMessage;
    InGameMessage* lpPrevMessage = 0;   // the last message that survived (list splice anchor)

    while (lpMessage != 0)
    {
        if (!lpMessage->mbIsChallengeMessage || lbClearChallengeMessages)      // +521
        {
            if (!lpMessage->mbIsTrainingMessage || lbClearTrainingMessage)    // +520
            {
                lpMessage->SetInUse(false);
                if (mpCurrentMessage == lpMessage)
                {
                    mpCurrentMessage = lpMessage->GetNext();
                }
                if (lpPrevMessage != 0)
                {
                    lpPrevMessage->SetNext(lpMessage->GetNext());
                }
            }
            else
            {
                lpPrevMessage = lpMessage;
            }
        }
        else
        {
            lpPrevMessage = lpMessage;
        }

        lpMessage = lpMessage->GetNext();
    }
}

// ---------------------------------------------------------------------------
// GetNumMessages / GetNumRoadRuleMessages / GetNumCustomMessages / IsShowingTrainingTip: DWARF
// BrnInGameMessageRenderer.cpp:1513 / :1536 / :1562 / :1587. Bodies from the PS3 line table
// (:1516..:1524 and the three siblings); the locals are DWARF's liNum... and lpMessage.
// ---------------------------------------------------------------------------
s32 InGameMessageRenderer::GetNumMessages() const
{
    s32 liNumMessages = 0;
    InGameMessage* lpMessage = mpCurrentMessage;
    while (lpMessage != 0)
    {
        ++liNumMessages;
        lpMessage = lpMessage->GetNext();
    }
    return liNumMessages;
}

s32 InGameMessageRenderer::GetNumRoadRuleMessages() const
{
    s32 liNumRoadRuleMessages = 0;
    InGameMessage* lpMessage = mpCurrentMessage;
    while (lpMessage != 0)
    {
        if (lpMessage->GetIsRoadRuleMessage())
        {
            ++liNumRoadRuleMessages;
        }
        lpMessage = lpMessage->GetNext();
    }
    return liNumRoadRuleMessages;
}

s32 InGameMessageRenderer::GetNumCustomMessages() const
{
    s32 liNumCustomMessages = 0;
    InGameMessage* lpMessage = mpCurrentMessage;
    while (lpMessage != 0)
    {
        if (lpMessage->GetIsCustomMessage())
        {
            ++liNumCustomMessages;
        }
        lpMessage = lpMessage->GetNext();
    }
    return liNumCustomMessages;
}

bool InGameMessageRenderer::IsShowingTrainingTip() const
{
    InGameMessage* lpMessage = mpCurrentMessage;
    while (lpMessage != 0)
    {
        if (lpMessage->GetIsTrainingMessage())
        {
            return true;
        }
        lpMessage = lpMessage->GetNext();
    }
    return false;
}

// ---------------------------------------------------------------------------
// BufferMessagesForGameMode @0x82455E98 -- refill the queue for the current mode.
// [FLAG PARTIAL, named]: mode 4 (ROADRULES -- the breaking-news id table
// off_82F2584C + the RRULES clock format) is un-transcribed; it is unreachable on
// this build (no active road rule -- see UpdateTickerMode). Modes 6/7 are whole.
// Modes 1/2/3 (start-engine / offline / signed-in ambient strings) fall through
// with no messages, exactly as the console's switch does (no case for them here).
// ---------------------------------------------------------------------------
void InGameMessageRenderer::BufferMessagesForGameMode()
{
    switch (meTickerMode)
    {
        case E_TICKERMODE_ROADRULES:
        {
            CgsSystem::DateAndTime lDateAndTime;
            const CgsUnicode::CgsUtf8* lpFormatString;
            char lacHoursString[16];
            char lacMinutesString[16];
            if (mbShowingBreakingNews)
            {
                lpFormatString = mpLanguageManager->FindString(KPAC_BREAKINGNEWS_MESSAGES_IDS[mu8NextRoadRulesMessage]);
                CGS_ASSERT_STREAM_AT(lpFormatString != 0,
                                     "Couldn't find a string for breaking news message "
                                         << KPAC_BREAKINGNEWS_MESSAGES_IDS[mu8NextRoadRulesMessage] << ".\n",
                                     CGS_ARTIST_FILE, 1668);
                ++mu8NextRoadRulesMessage;
                mu8NextRoadRulesMessage %= KI_NUM_BREAKINGNEWS_MESSAGES;
            }
            else
            {
                lpFormatString = mpLanguageManager->FindString(KAC_LATESTRULEBREAKERS_STRINGID);
                CGS_ASSERT_AT(lpFormatString != 0, "lpFormatString", CGS_ARTIST_FILE, 1677);
            }
            lDateAndTime.SetLocal(true);
            lDateAndTime.Update();
            CgsCore::SPrintf(lacHoursString, 15, "%02d", lDateAndTime.GetHour());
            CgsCore::SPrintf(lacMinutesString, 15, "%02d", lDateAndTime.GetMinute());
            lacHoursString[15] = 0;
            lacMinutesString[15] = 0;
            AddNewMessage(false, true, false, false, false, false, false, lpFormatString, 2,
                          // DWARF declares lacHoursString / lacMinutesString char[16] (cpp:1660 / :1661) and
                          // AddNewMessage's lpParam1 / lpParam2 const CgsUtf8*: the arrays are passed through that cast.
                          reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacHoursString),
                          reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacMinutesString), 0);
            break;
        }

        case E_TICKERMODE_AUTOSAVE_MESSAGE:
        {
            // DWARF cpp:84 declares KAC_AUTOSAVE_STRING const char[7] and AddNewMessage takes const CgsUtf8*, so the
            // text is cast (ARTIST 0x82456098 passes the string's address).
            AddNewMessage(true, false, false, true, false, true, false,
                          reinterpret_cast<const CgsUnicode::CgsUtf8*>(KAC_AUTOSAVE_STRING), 0, 0, 0, 0);
            break;
        }

        case E_TICKERMODE_RECONNECT_CONTROLLER_MESSAGE:
        {
            // ARTIST 0x824560E4..0x824560F8: the language manager is read in place (no null test), and a
            // missed lookup falls back to the key itself.
            const CgsUnicode::CgsUtf8* lpString = mpLanguageManager->FindString(KAC_RECONNECT_CONTROLLER_STRING);
            if (lpString == 0)
            {
                // DWARF cpp:85 declares KAC_RECONNECT_CONTROLLER_STRING const char[24], lpString (cpp:1711) is const CgsUtf8*.
                lpString = reinterpret_cast<const CgsUnicode::CgsUtf8*>(KAC_RECONNECT_CONTROLLER_STRING);
            }
            AddNewMessage(true, false, false, true, false, false, false, lpString, 0, 0, 0, 0);
            break;
        }

        case E_TICKERMODE_NONE:
        case E_TICKERMODE_NUM:
            CGS_FAIL_AT(
                       "Unhandled ticker mode in InGameMessageRenderer::BufferMessagesForGameMode", CGS_ARTIST_FILE, 1726); // :1726
            break;

        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// RequestNewRoadRulesScore -- the road-rules feed's score-request pump.
// Returns false (nothing requested) when the message list is full, or when there is
// no next road: in breaking-news mode the lowest road still set in mRoadRulesToShow,
// otherwise the road after the last score received (the last road is 63). Else it
// posts GuiEventRoadRuleTickerScoreRequest (329, 4 bytes: the road's challenge index)
// on the output queue and returns true. Neither path consumes the index here (no
// store to the mask or to miLastRoadRuleScoreReceived). The bit-array walk's own
// "bit off the end" assert is the inlined BitArray accessor's, unreachable for 64 bits.
// ---------------------------------------------------------------------------
bool InGameMessageRenderer::RequestNewRoadRulesScore()
{
    // The message count is DWARF's GetNumMessages() (cpp:1513); ARTIST expands its loop here.
    if (GetNumMessages() == K_MAX_INGAME_MESSAGES)
    {
        return false;
    }

    s32 liRoadIndex;
    if (mbShowingBreakingNews)
    {
        if (mRoadRulesToShow.IsZero())
        {
            return false;
        }
        liRoadIndex = mRoadRulesToShow.GetFirstNonZeroBit();
    }
    else
    {
        if (miLastRoadRuleScoreReceived == BrnGameState::KI_MAX_CHALLENGES - 1)
        {
            return false;
        }
        liRoadIndex = miLastRoadRuleScoreReceived + 1;
    }

    CGS_ASSERT_AT(liRoadIndex >= 0, "liRoadIndex >= 0", CGS_ARTIST_FILE, 1776);
    CGS_ASSERT_AT(liRoadIndex < BrnGameState::KI_MAX_CHALLENGES,
               "liRoadIndex < BrnGameState::KI_MAX_CHALLENGES", CGS_ARTIST_FILE, 1777);

    // DWARF lScoreRequest (cpp:1781): the request record is filled AFTER the asserts (ARTIST
    // 0x82469020 stores the index into the stack record just before AddEvent, 0x82469028).
    GuiEventRoadRuleTickerScoreRequest lScoreRequest;
    lScoreRequest.mRoadChallengeIndex = liRoadIndex;
    mpOutputEventQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lScoreRequest), 329, 4);
    return true;
}

// ---------------------------------------------------------------------------
// UpdateTickerMode @0x8244B570 -- pick the mode for this frame, and on a change
// reset/fade the presentation.
// ---------------------------------------------------------------------------
void InGameMessageRenderer::UpdateTickerMode()
{
    // DWARF BrnInGameMessageRenderer.cpp:1803 `ETickerMode leTickerMode` is the only local; the order
    // is the PS3 line table's (:1801 assert, :1815 / :1819 / :1824 / :1829 / :1836 the mode choice,
    // :1848 the change test, :1851..:1857 the mode store, :1860..:1881 the two arms).
    ETickerMode leTickerMode;

    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1800);   // ARTIST 0x8244B590

    // ARTIST compares each flag with 1 (`cmplwi r11,1`): the original wrote `== true`.
    if (mbGamePausedForDisconnect == true)
    {
        leTickerMode = E_TICKERMODE_RECONNECT_CONTROLLER_MESSAGE;
    }
    else if (mbShowAutoSaveMessage == true)
    {
        leTickerMode = E_TICKERMODE_AUTOSAVE_MESSAGE;
    }
    else if (GetNumCustomMessages() > 0)
    {
        leTickerMode = E_TICKERMODE_CUSTOMMESSAGES;
    }
    else if (mpGuiCache->GetActiveRoadRule() != 0 && (!mRoadRulesToShow.IsZero() || GetNumRoadRuleMessages() > 0))
    {
        leTickerMode = E_TICKERMODE_ROADRULES;
    }
    else
    {
        leTickerMode = mpGuiCache->AreRoadRuleFriendScoresAvailable() ? E_TICKERMODE_SIGNEDIN
                                                                       : E_TICKERMODE_OFFLINE;
    }

    if (meTickerMode != leTickerMode)
    {
        if (meTickerMode == E_TICKERMODE_STARTENGINE)
        {
            mbShownStartEngineTip = true;        // +5022
        }
        meTickerMode = leTickerMode;

        if (leTickerMode == E_TICKERMODE_AUTOSAVE_MESSAGE ||
            leTickerMode == E_TICKERMODE_CUSTOMMESSAGES ||
            leTickerMode == E_TICKERMODE_RECONNECT_CONTROLLER_MESSAGE)
        {
            meUpdateStage = E_UPDATESTAGE_NOTDISPLAYED;
            mfTimeRemainingInState = 0.0f;
            // Drop a leading PRIORITY autosave message so the new mode starts clean.
            if (mpCurrentMessage != 0 && mpCurrentMessage->GetIsPriorityMessage() && mpCurrentMessage == &mAutoSaveMessage)
            {
                mpCurrentMessage->SetInUse(false);
                mpCurrentMessage = mpCurrentMessage->GetNext();
            }
        }
        else
        {
            StartFadeOutIfDisplayingAnything();
            ClearAllMessages(true, false);
        }
    }
}

// ---------------------------------------------------------------------------
// ResetYPos @0x82446F70 -- re-seat the text Y for the mode (mode 5, custom
// messages, keeps whatever event 535 set).
// ---------------------------------------------------------------------------
void InGameMessageRenderer::ResetYPos()
{
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1898);   // :1898

    switch (meTickerMode)
    {
        case E_TICKERMODE_STARTENGINE:
        case E_TICKERMODE_OFFLINE:
        case E_TICKERMODE_SIGNEDIN:
        case E_TICKERMODE_ROADRULES:
        case E_TICKERMODE_AUTOSAVE_MESSAGE:
        case E_TICKERMODE_RECONNECT_CONTROLLER_MESSAGE:
            mfTextPosY = gfTickerTextPosY;   // flt_82F2581C
            break;

        case E_TICKERMODE_CUSTOMMESSAGES:
            break;

        default:
            CGS_FAIL_STREAM_AT("Invalid ticker mode " << meTickerMode << " in InGameMessageRenderer::ResetYPos\n", CGS_ARTIST_FILE, 1925);  // :1925
            break;
    }
}

// ---------------------------------------------------------------------------
// InGameMessage::Construct -- the per-record zero-seed the owner Construct inlines
// (next, text[0], inUse, roadRule, custom, training, priority, repeats and the hash; the
// store set of ARTIST 0x8245539C-0x824553C4 for the first record, in the reference line
// order cpp:1945-1953; the challenge flag and the width are not part of it).
// ---------------------------------------------------------------------------
void InGameMessageRenderer::InGameMessage::Construct()
{
    mpNextMessage        = 0;
    macMessageText[0]    = 0;
    mbInUse              = false;
    mbIsRoadRuleMessage  = false;
    mbIsCustomMessage    = false;
    mbIsTrainingMessage  = false;
    mbIsPriorityMessage  = false;
    mbRepeats            = false;
    muStringHash         = 0;
}

// ---------------------------------------------------------------------------
// InGameMessage::SetupMessage @0x8244B7A0 -- format the text (0..3 positional params
// through the CgsUnicode print family), hash it, latch the flags. Store map:
// +517 priority, +518 roadRule, +519 custom, +520 training, +521 challenge, +522 repeats.
// ---------------------------------------------------------------------------
void InGameMessageRenderer::InGameMessage::SetupMessage(
    bool lbPriority, bool lbRoadRule, bool lbCustom, bool lbTraining, bool lbChallenge,
    bool lbRepeats, const CgsUnicode::CgsUtf8* lpMessageText, s32 liNumParams,
    const CgsUnicode::CgsUtf8* lpParam1, const CgsUnicode::CgsUtf8* lpParam2,
    const CgsUnicode::CgsUtf8* lpParam3)
{
    // ARTIST 0x8244B7DC..0x8244B7F4: the assert falls through to the switch (no early return).
    CGS_ASSERT_AT(lpMessageText != 0, "lpMessageText", CGS_ARTIST_FILE, 1978);

    switch (liNumParams)
    {
        case 0:
            CgsUnicode::CopyN(macMessageText, lpMessageText, 512);
            break;

        case 1:
            CGS_ASSERT_AT(lpParam1 != 0, "lpParam1", CGS_ARTIST_FILE, 1995);
            // ARTIST 0x8244B870 / 0x8244B890: the one-argument Print<> wrapper, inlined (UnicodeBuffer::Convert
            // then _Print).
            CgsUnicode::Print(lpMessageText, macMessageText, 512, lpParam1);
            break;

        case 2:
            CGS_ASSERT_AT(lpParam1 != 0, "lpParam1", CGS_ARTIST_FILE, 2007);
            CGS_ASSERT_AT(lpParam2 != 0, "lpParam2", CGS_ARTIST_FILE, 2008);
            // ARTIST 0x8244B8FC calls Print<const CgsUtf8*, const CgsUtf8*> out of line.
            CgsUnicode::Print(lpMessageText, macMessageText, 512, lpParam1, lpParam2);
            break;

        case 3:
            CGS_ASSERT_AT(lpParam1 != 0, "lpParam1", CGS_ARTIST_FILE, 2021);
            CGS_ASSERT_AT(lpParam2 != 0, "lpParam2", CGS_ARTIST_FILE, 2022);
            CGS_ASSERT_AT(lpParam3 != 0, "lpParam3", CGS_ARTIST_FILE, 2023);
            // ARTIST 0x8244B994 calls the three-argument Print<> out of line.
            CgsUnicode::Print(lpMessageText, macMessageText, 512, lpParam1, lpParam2, lpParam3);
            break;

        default:
            CGS_FAIL_AT(
                       "Unhandled number of params in InGameMessageRenderer::InGameMessage::SetupMessage\n", CGS_ARTIST_FILE, 2036);
            break;
    }

    muStringHash = CgsContainers::CgsHash::CalculateHash(
        reinterpret_cast<char*>(macMessageText),
        static_cast<int>(std::strlen(reinterpret_cast<const char*>(macMessageText))));

    mbIsRoadRuleMessage  = lbRoadRule;    // +518
    mbIsCustomMessage    = lbCustom;      // +519
    mbIsTrainingMessage  = lbTraining;    // +520
    mpNextMessage        = 0;             // +512
    mbInUse              = true;          // +516
    mbIsPriorityMessage  = lbPriority;    // +517
    mbIsChallengeMessage = lbChallenge;   // +521
    mbRepeats            = lbRepeats;     // +522
}

// InGameMessage::SetNext: DWARF defines it in this file (cpp:2070), not in the header; ARTIST keeps no out-of-line
// copy (the universe has no function of the name) and expands it at every caller of the unity.
void InGameMessageRenderer::InGameMessage::SetNext(InGameMessage* lpNextMessage)
{
    mpNextMessage = lpNextMessage;
}
}

#undef CGS_ARTIST_FILE_BRNINGAMEMESSAGERENDERER_H
