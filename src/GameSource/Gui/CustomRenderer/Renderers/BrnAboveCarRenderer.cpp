#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"   // ARTIST 0x82CD0AD0, just before K_V2D_SCREEN_SIZE
#include "BrnAboveCarRenderer.h"
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"
#include "GameSource/Director/Camera/Utils/CameraUtils.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameSource/Replays/Serialisers/BrnReplayGuiModuleSerialiser.h"
#include "GameSource/Replays/BrnReplayGuiModuleStaticLayout.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"   // CgsCore::MemCpy (XMemCpy)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::K_V2D_ZERO (RecvEvent), K_V3D_ZERO (RenderBankingScores)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h"
#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "GameShared/GameClasses/Gui/View/ParticleSystem2d/CgsBillboardRenderer.h"
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnAboveCarRenderer.cpp"
#define CGS_ARTIST_FILE_CGSARRAY_H "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsArray.h"

namespace BrnGui
{

// DWARF BrnAboveCarRenderer.cpp:32..:61: the marker colours and the pointers to them, non-const statics with constant
// initialisers (ARTIST .data 0x82F25B58..0x82F25BA0, the pointers 0x82F2578C..0x82F257AC), so no start-up code. The packed
// words are the image's: 0xFF0040FF is rw::RGBA(255, 64, 0, 255).
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_DULL_RED = rw::RGBA(255, 64, 0, 255);          // 0x82F25B58
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_PURE_RED = rw::RGBA(255, 0, 0, 255);           // 0x82F25B5C
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_BLUE = rw::RGBA(0, 64, 255, 255);              // 0x82F25B60
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_GREY = rw::RGBA(100, 100, 100, 255);           // 0x82F25B64
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_YELLOW = rw::RGBA(255, 210, 0, 255);           // 0x82F25B68
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_GREEN = rw::RGBA(64, 255, 0, 255);             // 0x82F25B6C
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ORANGE = rw::RGBA(255, 112, 48, 255);          // 0x82F25B70
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_PINK = rw::RGBA(237, 69, 237, 255);            // 0x82F25B74
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_YELLOW = rw::RGBA(255, 255, 0, 255);    // 0x82F25B78
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_RED = rw::RGBA(255, 0, 0, 255);         // 0x82F25B7C
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_BLUE = rw::RGBA(0, 108, 255, 255);      // 0x82F25B80
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_PINK = rw::RGBA(253, 117, 255, 255);    // 0x82F25B84
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_GREEN = rw::RGBA(96, 233, 36, 255);     // 0x82F25B88
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_ORANGE = rw::RGBA(244, 127, 24, 255);   // 0x82F25B8C
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_PURPLE = rw::RGBA(151, 58, 255, 255);   // 0x82F25B90
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_CYAN = rw::RGBA(27, 249, 226, 255);     // 0x82F25B94
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_WHITE = rw::RGBA(255, 255, 255, 255);   // 0x82F25B98
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_GRAY = rw::RGBA(64, 64, 64, 255);       // 0x82F25B9C
CgsGraphics::RGBA AboveCarRenderer::K_MARKER_COLOURS_ONLINE_BLACK = rw::RGBA(0, 0, 0, 255);         // 0x82F25BA0
CgsGraphics::RGBA* AboveCarRenderer::KP_MARKER_INVALID_COLOUR = &AboveCarRenderer::K_MARKER_COLOURS_BLUE;       // 0x82F2578C
CgsGraphics::RGBA* AboveCarRenderer::KP_MARKER_UNKNOWN_COLOUR = &AboveCarRenderer::K_MARKER_COLOURS_GREY;       // 0x82F25790
CgsGraphics::RGBA* AboveCarRenderer::KP_MARKER_DRIVER_COLOUR = &AboveCarRenderer::K_MARKER_COLOURS_BLUE;        // 0x82F25794
CgsGraphics::RGBA* AboveCarRenderer::KP_MARKER_RIVAL_COLOUR = &AboveCarRenderer::K_MARKER_COLOURS_ORANGE;       // 0x82F25798
CgsGraphics::RGBA* AboveCarRenderer::KP_MARKER_TARGET_COLOUR = &AboveCarRenderer::K_MARKER_COLOURS_YELLOW;      // 0x82F2579C
CgsGraphics::RGBA* AboveCarRenderer::KP_MARKER_WRECKED_COLOUR = &AboveCarRenderer::K_MARKER_COLOURS_GREEN;      // 0x82F257A0
CgsGraphics::RGBA* AboveCarRenderer::KP_MARKER_MARKED_MAN_COLOUR = &AboveCarRenderer::K_MARKER_COLOURS_PURE_RED; // 0x82F257A4
CgsGraphics::RGBA* AboveCarRenderer::KP_MARKER_BLUE_TEAM_COLOUR = &AboveCarRenderer::K_MARKER_COLOURS_BLUE;     // 0x82F257A8
CgsGraphics::RGBA* AboveCarRenderer::KP_MARKER_RED_TEAM_COLOUR = &AboveCarRenderer::K_MARKER_COLOURS_DULL_RED;  // 0x82F257AC

// DWARF class statics; ARTIST .data 0x82F257B0 / 0x82F257B4, directly after the colour pointers.
const char* AboveCarRenderer::KAC_MARKER_FONT_NAME = "B5EAConDisS";   // 0x82054B9C
const char* AboveCarRenderer::KAC_TICKER_FONT_NAME = "B5DOTMAT";      // 0x82054B90

// DWARF BrnAboveCarRenderer.cpp:66..:84: the file-scope variables of the BrnGui namespace, internal linkage (the dump prints
// no `extern`), in DWARF's order. ARTIST holds the initialised values in .data (the floats and the two ints at
// 0x82F257B8..0x82F257EC, the two colours at 0x82F25BA4 / 0x82F25BA8) and builds K_V2D_SCREEN_SIZE (0x82FB35C0, 1280 / 720)
// and KVF_DISTANCE_SQUARED_TO_MERGE_SIGN_SCORES (225.0f) in the CRT initialisers; KF_SCORE_BANKING_SHOWTIME_TARGET_X reads 0.
static f32 KF_SCORE_FONT_SIZE_3D = 0.5f;                                   // 0x82F257B8
static f32 KF_SCORE_FONT_SIZE_3D_SIGNS = 1.0f;                             // 0x82F257BC
static f32 KF_SCORE_FONT_SIZE_2D = 20.0f;                                  // 0x82F257C0
static CgsGraphics::RGBA K_SCORE_FONT_COLOUR = rw::RGBA(255, 255, 255, 255);        // 0x82F25BA4
static CgsGraphics::RGBA K_SCORE_JAPANESE_FONT_COLOUR = rw::RGBA(255, 180, 0, 255); // 0x82F25BA8
static f32 KF_SCORE_BANKING_TOLERANCE = 5.0f;                              // 0x82F257C4
static f32 KF_SCORE_BANKING_SPEED_SHOWTIME = 0.05f;                        // 0x82F257C8
static f32 KF_SCORE_BANKING_SPEED_ROAD_RAGE = 0.05f;                       // 0x82F257CC
static f32 KF_ROAD_RAGE_START_Y = 400.0f;                                  // 0x82F257D0
static f32 KF_SCORE_BANKING_SHOWTIME_TARGET_X = 0.0f;                      // 0x82FB2E60
static f32 KF_SCORE_BANKING_ROAD_RAGE_TARGET_X = -620.0f;                  // 0x82F257D4
static f32 KF_SCORE_BANKING_SHOWTIME_TARGET_Y = 140.0f;                    // 0x82F257D8
static f32 KF_SCORE_BANKING_ROAD_RAGE_TARGET_Y = 200.0f;                   // 0x82F257DC
static f32 KF_SCORE_FADE_DISTANCE = 90.0f;                                 // 0x82F257E0
static f32 KF_SCORE_RENDERING_Z_FUDGE = 1.1f;                              // 0x82F257E4
// CRT initialiser 0x82C51BB8..0x82C51BE8 builds it in 0x82FB35C0 from the literals 1280.0f (0x82054F3C) and 720.0f (0x8201A7A4).
static rw::math::vpu::Vector2 K_V2D_SCREEN_SIZE(1280.0f, 720.0f);
static s32 KI_SCORE_BONUS_FOR_COMBO_CRASH = 1000;                          // 0x82F257E8
static s32 KI_SCORE_BONUS_PER_OVERHEAD_SIGN = 10000;                       // 0x82F257EC
// CRT initialiser 0x82C51BF8..0x82C51C18 splats 225.0f (0x82018E3C) into 0x82FB34E0.
static VecFloat KVF_DISTANCE_SQUARED_TO_MERGE_SIGN_SCORES(225.0f);
// DWARF BrnAboveCarRenderer.cpp:87: twelve pointers (ARTIST .data 0x82F25BE4..0x82F25C10). Entries 1..11 are the addresses of the
// online colours and need no code; entry 0 is the value of KP_MARKER_RIVAL_COLOUR, which the CRT initialiser 0x82C51C20 copies
// (lwz 0x82F25798, stw 0x82F25BE4).
CgsGraphics::RGBA* AboveCarRenderer::KAP_ONLINE_COLOUR_LOOKUP[12] = {
    AboveCarRenderer::KP_MARKER_RIVAL_COLOUR,
    &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_YELLOW, &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_RED,
    &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_BLUE, &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_PINK,
    &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_GREEN, &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_ORANGE,
    &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_PURPLE, &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_CYAN,
    &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_WHITE, &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_GRAY,
    &AboveCarRenderer::K_MARKER_COLOURS_ONLINE_BLACK};
// DWARF BrnAboveCarRenderer.cpp:105 / :106: the two string-key pointers are extern, non-const (ARTIST .data 0x82F257F0 / 0x82F257F4,
// directly after KI_SCORE_BONUS_PER_OVERHEAD_SIGN; the words hold the addresses of "SHOWTIME_COMBO" 0x82054B80 and "TIME_EXTENSION_SECONDS" 0x82054B68).
const char* KPC_SHOWTIME_COMBO = "SHOWTIME_COMBO";
const char* KPC_TIME_EXTENSION_SECONDS = "TIME_EXTENSION_SECONDS";

namespace
{
const char* KAP_POSITION_STRINGS[8] = {
    "POSITION_FIRST_LOWERCASE", "POSITION_SECOND_LOWERCASE", "POSITION_THIRD_LOWERCASE",
    "POSITION_FOURTH_LOWERCASE", "POSITION_FIFTH_LOWERCASE", "POSITION_SIXTH_LOWERCASE",
    "POSITION_SEVENTH_LOWERCASE", "POSITION_EIGHTH_LOWERCASE"}; //82F27800
const char* KAPC_DEFAULT_POSITIONS[8] = {"$1", "$2", "$3", "$4", "$5", "$6", "$7", "$8"}; //82F257F8

// (FindOnlinePlayer was a local re-build of GuiCache::GetOnlinePlayerInfo(EActiveRaceCarIndex),
// the DWARF h:775 header-inline scan; the callers use it directly.)
}
}

namespace BrnGui
{

// ARTIST82454388. Member order comes from DecFIGS plus the ARTIST replay extension.
void AboveCarRenderer::Construct()
{
    CustomRenderComponentInterface::Construct();
    mePrepareStage = E_PREPARESTAGE_START;
    meReleaseStage = E_RELEASESTAGE_START;
    mpHeapAllocator = 0;
    mpBlendState = 0;
    maBankingScores.Clear(); // stw0,+4A0; Array<BankingScore,6> count
    mRecentCrashSet.UnSetAll();
    mTextObject.Construct(0, 0);
    // ARTIST 0x824543E0-0x82454400: the NULL handle's two words are copied through
    // ResourceHandle::Construct (DWARF call list; SafeResourceHandle h:368 assignment), the
    // member is not zeroed.
    mpScoreFont = CgsResource::NULLResourceHandle;
    mpTextRenderer = 0;
    mpLanguageManager = 0;
    mpGuiCache = 0;
    mpGuiModuleSerialiser = 0;
    // DWARF leActiveRaceCarIndex (cpp:163): the loop index is the enum, stepped with the
    // postfix operator++ whose range assert ARTIST expands at 0x82454454 (BurnoutConstants.h:39).
    EActiveRaceCarIndex leActiveRaceCarIndex;
    for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leActiveRaceCarIndex++)
    {
        // No reference local (DWARF lists leActiveRaceCarIndex only): each store indexes the array.
        maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mbUsed = false;
        maCachedPlayerGameTagInfos[leActiveRaceCarIndex].macRivalName[0] = 0;
        maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpRivalName = 0;
        maCachedPlayerGameTagInfos[leActiveRaceCarIndex].macPositionText[0] = 0;
        maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpPositionText = 0;
        maAboveCarObjectLayouts[leActiveRaceCarIndex].Clear();
    }
    mbTimeExtensionPending = false;
    miAboveCarRendererPM = -1;
    miAboveCarRendererPM = CgsDev::PerfMonCpu::AddMonitor("AboveCarRenderer", CgsDev::E_PMP_3, false, 2.0f, false);
    CGS_ASSERT_AT(miAboveCarRendererPM >= 0, "miAboveCarRendererPM >= 0", CGS_ARTIST_FILE, 184);
}

// ARTIST824469A8 stores r5: the first allocator, after the event-queue argument.
bool AboveCarRenderer::Prepare(CgsGui::GuiEventQueueSmall*,
                               rw::IResourceAllocator* lpHeapAllocator,
                               rw::IResourceAllocator*)
{
    // The engine's stage idiom (CgsInput::InputModule::Prepare 0x828EEFD8): a switch whose arms store their own stage
    // first and fall through. ARTIST's START arm stores 0 (li r10,0 ; stw r10,8(r11), 0x82446A28..A30) and the DONE arm
    // stores 1 (0x82446A34..A3C): the compare is `cmplwi 1 ; blt ; beq` (0x824469C0).
    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        mePrepareStage = E_PREPARESTAGE_START;
        mpHeapAllocator = lpHeapAllocator;
        // fall through
    case E_PREPARESTAGE_DONE:
        mePrepareStage = E_PREPARESTAGE_DONE;
        return true;
    default:
        // The conditional streamed form: ARTIST AboveCarRenderer::Prepare 0x824469A8 calls StrStream::StrStream and
        // operator<< out of line here, which the bare CGS_FAIL_STREAM block (both inlined) does not.
        CGS_ASSERT_STREAM_AT(false, " unknown prepare stage in AboveCarRenderer ", CGS_ARTIST_FILE, 224);
        return false;
    }
}

// ARTIST82446A58: allocator vtable+14 frees all lanes of the blend resource.
bool AboveCarRenderer::Release()
{
    // As Prepare: ARTIST 0x82446A58 stores stage 0 first (li r11,0 ; stw r11,0xc(r31), 0x82446AD8..AE4, scheduled around the
    // blend-state test), frees through the allocator's vtable slot 5, then the DONE arm stores 1 (0x82446B04..B0C).
    switch (meReleaseStage)
    {
    case E_RELEASESTAGE_START:
        meReleaseStage = E_RELEASESTAGE_START;
        if (mpBlendState)
            mpHeapAllocator->DoFree(mBlendStateResource);
        // fall through
    case E_RELEASESTAGE_DONE:
        meReleaseStage = E_RELEASESTAGE_DONE;
        return true;
    default:
        // Conditional streamed form, as in Prepare (ARTIST 0x82446A58 calls the stream constructor out of line).
        CGS_ASSERT_STREAM_AT(false, " unknown release stage in AboveCarRenderer ", CGS_ARTIST_FILE, 270);
        return false;
    }
}

void AboveCarRenderer::Update()
{
    if (!mpGuiModuleSerialiser) return; // ARTIST82446B40..44
    // ARTIST 0x82446B28: IsRecording() (modes 1..3, 0x82446B4C..B74), then IsPlaying() (modes 4..6, the mode word is
    // read again at 0x82446B88); each arm calls GetStaticLayout and XMemCpy (CgsCore::MemCpy: ARTIST calls XMemCpy at
    // 0x82446BCC, not the CRT memcpy).
    if (mpGuiModuleSerialiser->IsRecording())
    {
        BrnReplays::GuiModuleStaticLayout* lpLayout = mpGuiModuleSerialiser->GetStaticLayout();
        CGS_STATIC_ASSERT((sizeof(maAboveCarObjectLayouts) == sizeof(lpLayout->maCarRecordsA)),
                      "Replay copies eight complete32-byte records");
        CgsCore::MemCpy(lpLayout->maCarRecordsA, maAboveCarObjectLayouts, sizeof(maAboveCarObjectLayouts));
    }
    else if (mpGuiModuleSerialiser->IsPlaying())
    {
        BrnReplays::GuiModuleStaticLayout* lpLayout = mpGuiModuleSerialiser->GetStaticLayout();
        CgsCore::MemCpy(maAboveCarObjectLayouts, lpLayout->maCarRecordsA, sizeof(maAboveCarObjectLayouts));
    }
}

// ARTIST824544D8. Events are payloads, without a prepended GuiEvent header.
void AboveCarRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 lEventType)
{
    CGS_ASSERT_STREAM_AT(lpEvent != 0, " null event passed ", CGS_ARTIST_FILE, 338);
    switch (lEventType)
    {
    case 14:
    {
        const CgsGui::GuiEventLoadNotification* lpLoadNotification = static_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
        CGS_ASSERT_STREAM_AT(*static_cast<void* const*>(lpLoadNotification->mResourceHandle.mpResourceMemory) != 0,
                             "Invalid resource data sent AboveCarRenderer::RecvEvent", CGS_ARTIST_FILE, 346);
        if (lpLoadNotification->meRequestType == 16)
        {
            CgsResource::SafeResourceHandle<CgsResource::Font> lpFont;
            lpFont = lpLoadNotification->mResourceHandle;
            CGS_ASSERT_AT(lpFont != CgsResource::NULLResourceHandle, "lpFont != CgsResource::NULLResourceHandle", CGS_ARTIST_FILE, 352);

            if (mTextObject.mpFont == CgsResource::NULLResourceHandle &&
                _strnicmp(lpFont->macTypefaceFamilyName, mpLanguageManager->GetDefaultFont(), std::strlen(mpLanguageManager->GetDefaultFont())) == 0)
            {
                mTextObject.mpFont = lpFont;
            }
            if (_strnicmp(lpFont->macTypefaceFamilyName, KAC_MARKER_FONT_NAME, std::strlen(KAC_MARKER_FONT_NAME)) == 0)
            {
                mTextObject.mpFont = lpFont;
            }
            if (mpScoreFont == CgsResource::NULLResourceHandle &&
                _strnicmp(lpFont->macTypefaceFamilyName, mpLanguageManager->GetDefaultFont(), std::strlen(mpLanguageManager->GetDefaultFont())) == 0)
            {
                mpScoreFont = lpFont;
            }
            if (_strnicmp(lpFont->macTypefaceFamilyName, KAC_TICKER_FONT_NAME, std::strlen(KAC_TICKER_FONT_NAME)) == 0)
            {
                mpScoreFont = lpFont;
            }
        }
        break;
    }

    case 64:
    {
        const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
        CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid GUI cache pointer", CGS_ARTIST_FILE, 389);
        mpGuiCache = lpCacheEvent->mpCachePointer;
        break;
    }

    case 209:
    {
        const GuiRemovedTrafficEvent* lpRemovedTrafficEvent = reinterpret_cast<const GuiRemovedTrafficEvent*>(lpEvent);
        u32 liIndex;
        u32 liEndIndex = lpRemovedTrafficEvent->mRemovedTrafficArray.GetLength();
        u16 luTrafficCarIndex;
        for (liIndex = 0; liIndex < liEndIndex; ++liIndex)
        {
            luTrafficCarIndex = lpRemovedTrafficEvent->mRemovedTrafficArray.GetItem(liIndex);
            mRecentCrashSet.UnSetBit(luTrafficCarIndex);
        }
        break;
    }

    case 394:
    {
        const GuiHitVehicleEvent* lpHitEvent = reinterpret_cast<const GuiHitVehicleEvent*>(lpEvent);
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 416);
        if (!maBankingScores.IsFull())
        {
            u32 luEndCount = mpGuiCache->GetScoringTrafficCount();
            u32 luIndex;
            for (luIndex = 0; luIndex < luEndCount; ++luIndex)
            {
                if (mpGuiCache->GetScoringTrafficData(luIndex)->muVehicleIndex == lpHitEvent->muVehicleIndex)
                {
                    BankingScore lScore;
                    lScore.mv2ScreenSpacePosition = CgsCore::K_V2D_ZERO;
                    lScore.mv3OriginalWorldSpacePosition = mpGuiCache->GetScoringTrafficData(luIndex)->mPosition;
                    lScore.miBaseScore = static_cast<s16>(lpHitEvent->miVehicleBaseScore);
                    lScore.miComboBonus = static_cast<s16>(lpHitEvent->miVehicleChainBonus);
                    lScore.mbIsRoadRageTimeExtension = false;
                    maBankingScores.Append(lScore);
                }
            }
        }
        mRecentCrashSet.SetBit(lpHitEvent->muVehicleIndex);
        break;
    }

    case 427:
        mbTimeExtensionPending = true;
        miTimeExtension = static_cast<s16>(*reinterpret_cast<const s32*>(lpEvent));
        break;

    case 377:
    {
        const GuiPlayerCrashingStateChangeEvent* lpCrashedEvent = reinterpret_cast<const GuiPlayerCrashingStateChangeEvent*>(lpEvent);
        if (lpCrashedEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_TAKEDOWN && mbTimeExtensionPending)
        {
            if (!maBankingScores.IsFull())
            {
                BankingScore lScore;
                lScore.mv2ScreenSpacePosition.Set(0.0f, KF_ROAD_RAGE_START_Y);
                lScore.mv3OriginalWorldSpacePosition.SetZero();
                lScore.miBaseScore = miTimeExtension;
                lScore.miComboBonus = 0;
                lScore.mbIsRoadRageTimeExtension = true;
                maBankingScores.Append(lScore);
            }
            mbTimeExtensionPending = false;
        }
        break;
    }
    }
}

// ARTIST 0x82462A38 (DWARF BrnAboveCarRenderer.cpp:503..:720; _compile/BrnGuiCustomRendererUnity.cpp:16457): one 3D batch,
// online names or replay names, then traffic and banking. Locals and call order follow DWARF; ARTIST's pseudocode gives the
// statement structure (the replay arm calls RenderReplayAboveCar out of line, the online loop is `for (leActiveRaceCarIndex ...)`
// with the out-of-line prefix operator++ of BurnoutConstants.h:39).
void AboveCarRenderer::RenderComponent(CgsGui::ImRendererSet* lpImRenderers)
{
    CGS_ASSERT_AT(mpLanguageManager, "mpLanguageManager", CGS_ARTIST_FILE, 501);
    if (mpGuiCache != NULL && !(mTextObject.mpFont == CgsResource::NULLResourceHandle) &&
        !(mpScoreFont == CgsResource::NULLResourceHandle))
    {
        if (miAboveCarRendererPM >= 0) CgsDev::PerfMonCpu::StartMonitor(miAboveCarRendererPM);
        CgsGraphics::Im3dRenderBuffer* lpIm3dRenderBuffer = lpImRenderers->mpIm3dRenderBufferRacePosition;   // :503
        CgsGraphics::Camera* lpCamera = &lpImRenderers->mCamera;                                          // :504
        lpIm3dRenderBuffer->BeginRendering();
        lpIm3dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
        lpIm3dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOn);
        if (!mpBlendState)
        {
            renderengine::BlendState::Parameters lBlendStateParams;                                           // :514
            lBlendStateParams.SetAlphaTestReference(0);
            lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
            lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVSRCALPHA);
            lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
            lBlendStateParams.SetBlendEnable(true);
            lBlendStateParams.SetAlphaTestEnable(true);
            lBlendStateParams.SetAlphaTestFunction(D3DCMP_GREATER);
            lBlendStateParams.muState4 = 7;
            mBlendStateResource = mpHeapAllocator->Allocate(renderengine::BlendState::GetResourceDescriptor(lBlendStateParams), 0);
            mpBlendState = renderengine::BlendState::Initialize(mBlendStateResource, lBlendStateParams);
        }
        lpIm3dRenderBuffer->SetState(mpBlendState);
        if (mpGuiModuleSerialiser->IsPlaying())
        {
            RenderReplayAboveCar(lpImRenderers);
        }
        else
        {
            if (mpGuiCache->IsOnline() == true)
            {
                for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                     leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leActiveRaceCarIndex)             // :535
                {
                    if (!mpGuiCache->IsActiveRaceCarIndexUsed(leActiveRaceCarIndex))
                    {
                        maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mbUsed = false;
                    }
                    else
                    {
                        if (leActiveRaceCarIndex != mpGuiCache->GetPlayerActiveRaceCarIndex() &&
                            mpGuiCache->IsRaceCarCrashing(leActiveRaceCarIndex) != true &&
                            mpGuiCache->IsActiveRaceCarConnecting(leActiveRaceCarIndex) != true &&
                            mpGuiCache->IsActiveRaceCarDisconnected(leActiveRaceCarIndex) != true &&
                            !mpGuiCache->GetOnlinePlayerInCarSelect(leActiveRaceCarIndex) &&
                            mpGuiCache->GetOnlinePlayerColourFromARCI(leActiveRaceCarIndex) != 10)
                        {
                            Vector3 lv3RivalPos = Vector3(mpGuiCache->GetRaceCarPosition(leActiveRaceCarIndex).mV) +
                                                  Vector3(0.0f, 1.0f, 0.0f);                                  // :572
                            f32 lfObjectDist = SetTransformMatrixForCar(lpImRenderers, lv3RivalPos);          // :573
                            const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerInfo =
                                mpGuiCache->GetOnlinePlayerInfo(leActiveRaceCarIndex);                         // :575
                            if (lpPlayerInfo != NULL)
                            {
                                if (!maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mbUsed ||
                                    maCachedPlayerGameTagInfos[leActiveRaceCarIndex].muRivalPosition !=
                                        mpGuiCache->GetEventPositionOfRaceCar(leActiveRaceCarIndex) ||
                                    _stricmp(lpPlayerInfo->mPlayerName.GetPlayerName(),
                                             maCachedPlayerGameTagInfos[leActiveRaceCarIndex].macRivalName) != 0)
                                {
                                    UpdateCachedInfoForRival(leActiveRaceCarIndex);
                                }
                            }
                            else
                            {
                                maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mbUsed = false;
                            }
                            if (maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mbUsed)
                            {
                                maAboveCarObjectLayouts[leActiveRaceCarIndex].mWorldPosition = lv3RivalPos;
                                // DWARF :601 / :602. ARTIST never loads 250.0 (the pooled copy is 0x820019C8, unused here): the
                                // function-local static KF_ONE_DIV_LOD_DIST is guard-initialised (bit 0 of 0x82FB37A4, value slot
                                // 0x82FB37A8, ARTIST 0x82462E6C..0x82462E98) with the folded 1 / 250.0 = the pooled 0.004 at 0x82057CD0. A
                                // static const float whose initialiser reads another const float is not a constant expression, so it
                                // is initialised on first use, exactly as the guard shows.
                                const f32 KF_LOD_DIST = 250.0f;
                                static const f32 KF_ONE_DIV_LOD_DIST = 1.0f / KF_LOD_DIST;
                                f32 lfLodProp = rw::math::vpu::Clamp(lfObjectDist * KF_ONE_DIV_LOD_DIST, 0.0f, 1.0f);   // :603
                                f32 lfFov = lpCamera->GetFovVertical();                          // :607
                                f32 lfFovFactor = rw::math::fpu::Sin(lfFov * 0.5f) / rw::math::fpu::Cos(lfFov * 0.5f);   // :608
                                if (lfLodProp < 1.0f)
                                {
                                    // 0.75 = 0x82004018 (ARTIST 0x82462F54).
                                    if (lfLodProp > 0.75f)
                                    {
                                        maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mColour.SetAlpha(
                                            // 1020.0 = 0x82057FE0 (ARTIST 0x82462F68).
                                            static_cast<u8>((1.0f - lfLodProp) * 1020.0f));
                                    }
                                    maAboveCarObjectLayouts[leActiveRaceCarIndex].mColour =
                                        maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mColour;
                                    // DWARF :643 / :644 (function-local statics). KF_MIN_FONT_SIZE is constant-initialised: ARTIST reads
                                    // 0.5 from its own .rdata word 0x82057FE4 (lvlx at 0x82462FB0). KF_MAX_FONT_SIZE is guard-initialised
                                    // (bit 1 of 0x82FB37A4, value slot 0x82FB37AC, ARTIST 0x82462F88..0x82462FA4) with the pooled 10.0
                                    // at 0x82004A20, so its initialiser is not a constant expression: PROVISIONAL spelling, `* 20.0f`
                                    // of the other static (20.0 has no load in ARTIST, the product 10.0 is the stored value); the
                                    // original expression is not recoverable (the PS3 build folds it: its body shows no guard, both
                                    // statics are plain data there). Measured against the plain literal `= 10.0f`: 65.3 and 2,152 B
                                    // against 78.8 and ARTIST
                                    static const f32 KF_MIN_FONT_SIZE = 0.5f;
                                    static const f32 KF_MAX_FONT_SIZE = KF_MIN_FONT_SIZE * 20.0f;
                                    f32 lfFontHeight = rw::math::vpu::Lerp(
                                        rw::math::vpu::VecFloat(KF_MIN_FONT_SIZE), rw::math::vpu::VecFloat(KF_MAX_FONT_SIZE),
                                        rw::math::vpu::VecFloat(rw::math::vpu::Clamp(lfFovFactor * lfLodProp, 0.0f, 1.0f)));   // :645
                                    // -0.4 = 0x82012EF8 (ARTIST 0x82462CD4); the rect is Vector4 (0, y, 0, y) with y = -0.4 and
                                    // the top shifted by the font height.
                                    Vector4 lv4RenderingRect(0.0f, -0.4f - lfFontHeight, 0.0f, -0.4f);        // :646
                                    if (mpGuiCache->GetGameMode() == 0 || mpGuiCache->GetGameMode() == 10)
                                    {
                                        // ARTIST 0x8246302C tests the position with `cmplwi 0 ; ble` (`> 0`, not `!= 0`) and 0x82463040
                                        // compares it with `cmpw` against GetOpponentsInEvent() + 1 (an int): a signed compare, so the
                                        // u32 field (DWARF :66) is read as int here.
                                        if (maCachedPlayerGameTagInfos[leActiveRaceCarIndex].muRivalPosition > 0 &&
                                            static_cast<s32>(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].muRivalPosition) <=
                                                (mpGuiCache->GetOpponentsInEvent() + 1))
                                        {
                                            maAboveCarObjectLayouts[leActiveRaceCarIndex].muRacePosition =
                                                maCachedPlayerGameTagInfos[leActiveRaceCarIndex].muRivalPosition;
                                            maAboveCarObjectLayouts[leActiveRaceCarIndex].mbVisible = true;
                                            CGS_ASSERT_AT(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpPositionText, "maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpPositionText", CGS_ARTIST_FILE, 675);
                                            mTextObject.SetText(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpPositionText);
                                            mTextObject.mfFontHeight = lfFontHeight;
                                            mTextObject.mTextColour = maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mColour;
                                            mTextObject.mv2TopLeft.Set(lv4RenderingRect[0], lv4RenderingRect[1]);
                                            mTextObject.mv2BottomRight.Set(lv4RenderingRect[2], lv4RenderingRect[3]);
                                            mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;
                                            mTextObject.SetStringWidth(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mfPositionStringWidth);
                                            mpTextRenderer->RenderString(lpIm3dRenderBuffer, mTextObject);
                                            lv4RenderingRect[1] -= lfFontHeight;
                                            lv4RenderingRect[3] -= lfFontHeight;
                                        }
                                    }
                                    if (mpTextRenderer && mpGuiCache->IsOnline() == true)
                                    {
                                        maAboveCarObjectLayouts[leActiveRaceCarIndex].mbVisible = true;
                                        CGS_ASSERT_AT(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpRivalName, "maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpRivalName", CGS_ARTIST_FILE, 709);
                                        mTextObject.SetText(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpRivalName);
                                        mTextObject.mfFontHeight = lfFontHeight;
                                        mTextObject.mTextColour = maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mColour;
                                        mTextObject.mv2TopLeft.Set(lv4RenderingRect[0], lv4RenderingRect[1]);
                                        mTextObject.mv2BottomRight.Set(lv4RenderingRect[2], lv4RenderingRect[3]);
                                        mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;
                                        mTextObject.SetStringWidth(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mfNameStringWidth);
                                        mpTextRenderer->RenderString(lpIm3dRenderBuffer, mTextObject);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            RenderTrafficCarScores(lpImRenderers);
            RenderBankingScores(lpImRenderers);
        }
        lpIm3dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
        lpIm3dRenderBuffer->EndRendering();
        if (miAboveCarRendererPM >= 0) CgsDev::PerfMonCpu::StopMonitor(miAboveCarRendererPM);
    }
}

// ARTIST8245B3A0: playback uses the previous frame's double-buffered gamertags.
void AboveCarRenderer::RenderReplayAboveCar(CgsGui::ImRendererSet* lpImRenderers)
{
    if (!mpGuiCache->GetRenderReplayPlayerNames())
    {
        return;
    }

    const BrnReplays::GuiModuleStaticLayout* lpStaticLayout = mpGuiModuleSerialiser->GetStaticLayout();
    CgsGraphics::Im3dRenderBuffer* lpIm3dRenderBuffer = lpImRenderers->mpIm3dRenderBufferRacePosition;
    CgsGraphics::Camera* lpCamera = &lpImRenderers->mCamera;

    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         ++leActiveRaceCarIndex)
    {
        if (maAboveCarObjectLayouts[leActiveRaceCarIndex].mbVisible)
        {
            f32 lfObjectDist = SetTransformMatrixForCar(lpImRenderers,
                                                        maAboveCarObjectLayouts[leActiveRaceCarIndex].mWorldPosition + Vector3(0.0f, 1.0f, 0.0f));

            const f32 KF_LOD_DIST = 250.0f;
            static const f32 KF_ONE_DIV_LOD_DIST = 1.0f / KF_LOD_DIST;   // guard 0x82FB3768 (bit 0), value 0x82FB376C
            f32 lfLodProp = rw::math::vpu::Clamp(lfObjectDist * KF_ONE_DIV_LOD_DIST, 0.0f, 1.0f);
            f32 lfFov = lpCamera->GetFovVertical();
            f32 lfFovFactor = rw::math::fpu::Sin(lfFov * 0.5f) / rw::math::fpu::Cos(lfFov * 0.5f);

            if (lfLodProp < 1.0f)
            {
                static const f32 KF_MIN_FONT_SIZE = 0.5f;                       // 0x82057C3C
                static const f32 KF_MAX_FONT_SIZE = KF_MIN_FONT_SIZE * 20.0f;   // guard bit 1, value 0x82FB3764
                f32 lfFontHeight = rw::math::vpu::Lerp(
                    rw::math::vpu::VecFloat(KF_MIN_FONT_SIZE), rw::math::vpu::VecFloat(KF_MAX_FONT_SIZE),
                    rw::math::vpu::VecFloat(rw::math::vpu::Clamp(lfFovFactor * lfLodProp, 0.0f, 1.0f)));
                Vector4 lv4RenderingRect(0.0f, -0.4f - lfFontHeight, 0.0f, -0.4f);

                if (maAboveCarObjectLayouts[leActiveRaceCarIndex].muRacePosition != 0)
                {
                    const CgsResource::CgsUtf8* lpPositionString =
                        mpLanguageManager->FindString(KAP_POSITION_STRINGS[maAboveCarObjectLayouts[leActiveRaceCarIndex].muRacePosition - 1]);
                    CGS_ASSERT_AT(lpPositionString, "lpPositionString", CGS_ARTIST_FILE, 788);
                    mTextObject.SetText(lpPositionString);
                    mTextObject.mfFontHeight = lfFontHeight;
                    mTextObject.mTextColour = maAboveCarObjectLayouts[leActiveRaceCarIndex].mColour;
                    mTextObject.mv2TopLeft.Set(lv4RenderingRect[0], lv4RenderingRect[1]);
                    mTextObject.mv2BottomRight.Set(lv4RenderingRect[2], lv4RenderingRect[3]);
                    mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;
                    mTextObject.SetStringWidth(mTextObject.mpFont->GetStringWidth(mTextObject.GetText()));
                    mpTextRenderer->RenderString(lpIm3dRenderBuffer, mTextObject);
                    lv4RenderingRect[1] -= lfFontHeight;
                    lv4RenderingRect[3] -= lfFontHeight;
                }

                CGS_ASSERT_AT(lpStaticLayout->maaGamertags[lpStaticLayout->GetGamertagBufferIndexLastFrame()][leActiveRaceCarIndex].GetPlayerName(),
                              "lpStaticLayout->maaGamertags[lpStaticLayout->GetGamertagBufferIndexLastFrame()][leActiveRaceCarIndex].GetPlayerName()",
                              CGS_ARTIST_FILE, 809);
                mTextObject.SetText(reinterpret_cast<const CgsResource::CgsUtf8*>(
                    lpStaticLayout->maaGamertags[lpStaticLayout->GetGamertagBufferIndexLastFrame()][leActiveRaceCarIndex].GetPlayerName()));
                mTextObject.mfFontHeight = lfFontHeight;
                mTextObject.mTextColour = maAboveCarObjectLayouts[leActiveRaceCarIndex].mColour;
                mTextObject.mv2TopLeft.Set(lv4RenderingRect[0], lv4RenderingRect[1]);
                mTextObject.mv2BottomRight.Set(lv4RenderingRect[2], lv4RenderingRect[3]);
                mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;
                mTextObject.SetStringWidth(mTextObject.mpFont->GetStringWidth(mTextObject.GetText()));
                mpTextRenderer->RenderString(lpIm3dRenderBuffer, mTextObject);
            }
        }
    }
}

// ARTIST82454B50.
void AboveCarRenderer::UpdateCachedInfoForRival(EActiveRaceCarIndex leActiveRaceCarIndex)
{
    maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mbUsed = true;

    char lacRivalName[KI_RIVALNAME_LENGTH] = {0};                 // DWARF :738

    u8 luRivalPosition;                                           // :740
    CgsGraphics::RGBA lColour = *KP_MARKER_RIVAL_COLOUR;          // :741, ARTIST 0x82454B98..0x82454B9C

    luRivalPosition = mpGuiCache->GetEventPositionOfRaceCar(leActiveRaceCarIndex);

    const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerInfo = mpGuiCache->GetOnlinePlayerInfo(leActiveRaceCarIndex);   // :745
    if (lpPlayerInfo)
    {
        CGS_ASSERT_STREAM_AT(static_cast<s32>(std::strlen(lpPlayerInfo->mPlayerName.GetPlayerName())) < KI_RIVALNAME_LENGTH,
                             lpPlayerInfo->mPlayerName.GetPlayerName() << " is too long for the " << KI_RIVALNAME_LENGTH << " byte buffer.",
                             CGS_ARTIST_FILE, 854);
        CgsCore::SPrintf(lacRivalName, KI_RIVALNAME_LENGTH, "%s", lpPlayerInfo->mPlayerName.GetPlayerName());
        lacRivalName[KI_RIVALNAME_LENGTH - 1] = 0;

        switch (mpGuiCache->GetGameMode())
        {
        case 10:
        case 12:
        case 14:
        case 15:
        case 17:
            lColour = *KAP_ONLINE_COLOUR_LOOKUP[mpGuiCache->GetOnlinePlayerColourFromARCI(leActiveRaceCarIndex)];   // 0x82454D34
            break;
        case 11:
        case 13:
            if (mpGuiCache->GetCurrentOnlinePlayerTeam(leActiveRaceCarIndex) == 1)
            {
                lColour = *KP_MARKER_RED_TEAM_COLOUR;             // 0x82454D54
            }
            else if (mpGuiCache->GetCurrentOnlinePlayerTeam(leActiveRaceCarIndex) == 2)
            {
                lColour = *KP_MARKER_BLUE_TEAM_COLOUR;            // 0x82454D74
            }
            break;
        default:
            lColour = *KP_MARKER_RIVAL_COLOUR;                    // 0x82454D7C
            break;
        }
    }

    CGS_ASSERT_STREAM_AT(static_cast<s32>(std::strlen(lacRivalName)) < KI_RIVALNAME_LENGTH,
                         lacRivalName << " is too long for the " << KI_RIVALNAME_LENGTH << " byte buffer.", CGS_ARTIST_FILE, 895);
    CgsCore::SPrintf(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].macRivalName, KI_RIVALNAME_LENGTH, "%s", lacRivalName);
    maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpRivalName =
        reinterpret_cast<const CgsResource::CgsUtf8*>(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].macRivalName);
    maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mfNameStringWidth =
        mTextObject.mpFont->GetStringWidth(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpRivalName);
    maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mColour = lColour;
    maCachedPlayerGameTagInfos[leActiveRaceCarIndex].muRivalPosition = 0;

    if (mpGuiCache->GetGameMode() == 10)
    {
        CGS_ASSERT_AT(luRivalPosition < 9, "luRivalPosition < 9", CGS_ARTIST_FILE, 908);
        if (luRivalPosition > 0 && luRivalPosition <= mpGuiCache->GetOpponentsInEvent() + 1)
        {
            maCachedPlayerGameTagInfos[leActiveRaceCarIndex].muRivalPosition = luRivalPosition;

            const CgsResource::CgsUtf8* lpPositionString = mpLanguageManager->FindString(KAP_POSITION_STRINGS[luRivalPosition - 1]);   // :808
            if (lpPositionString == 0)
            {
                lpPositionString = reinterpret_cast<const CgsResource::CgsUtf8*>(KAPC_DEFAULT_POSITIONS[luRivalPosition - 1]);
            }
            CGS_ASSERT_STREAM_AT(static_cast<s32>(std::strlen(reinterpret_cast<const char*>(lpPositionString))) < KI_POSITION_LENGTH,
                                 reinterpret_cast<const char*>(lpPositionString) << " is too long for the " << KI_POSITION_LENGTH << " byte buffer.",
                                 CGS_ARTIST_FILE, 924);
            maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mfPositionStringWidth = mTextObject.mpFont->GetStringWidth(lpPositionString);
            CgsCore::SPrintf(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].macPositionText, KI_POSITION_LENGTH, "%s", lpPositionString);
            maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpPositionText =
                reinterpret_cast<const CgsResource::CgsUtf8*>(maCachedPlayerGameTagInfos[leActiveRaceCarIndex].macPositionText);
        }
        else
        {
            CGS_FAIL_STREAM_AT("Invalid rival position: " << luRivalPosition << " for active race car " << leActiveRaceCarIndex, CGS_ARTIST_FILE, 933);
            maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpPositionText = reinterpret_cast<const CgsResource::CgsUtf8*>("???");
        }
    }
}

// ARTIST 0x8245B860 (DWARF BrnAboveCarRenderer.cpp:848..:985; _compile/BrnGuiCustomRendererUnity.cpp:8070): world-space
// score labels and the grouped overhead-sign bonuses.
void AboveCarRenderer::RenderTrafficCarScores(CgsGui::ImRendererSet* lpImRenderers)
{
    if (!BrnGameState::GameStateModuleIO::IsShowtimeGameMode(mpGuiCache->GetGameMode()))
    {
        mRecentCrashSet.UnSetAll();
        return;
    }

    CgsGraphics::Im3dRenderBuffer* lpIm3dRenderBuffer = lpImRenderers->mpIm3dRenderBufferRacePosition;   // :857
    CgsUnicode::CgsUtf8 lacBuffer[32];                                                                      // :858
    CgsResource::SafeResourceHandle<CgsResource::Font> lpOldFont = mTextObject.mpFont;                      // :861

    mTextObject.mpFont = mpScoreFont;
    mTextObject.mbDropShadow = true;
    mTextObject.mfFontHeight = KF_SCORE_FONT_SIZE_3D;
    if (mpLanguageManager->GetCurrentLanguage() == CgsLanguage::E_LANGUAGE_JAPANESE)
        mTextObject.mTextColour = K_SCORE_JAPANESE_FONT_COLOUR;
    else
        mTextObject.mTextColour = K_SCORE_FONT_COLOUR;
    mTextObject.mv2TopLeft.Set(-K_V2D_SCREEN_SIZE.X().GetFloat(), -KF_SCORE_FONT_SIZE_3D);
    mTextObject.mv2BottomRight.Set(K_V2D_SCREEN_SIZE.X().GetFloat(), K_V2D_SCREEN_SIZE.Y().GetFloat());
    mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;

    float lfNearClipPlane = lpImRenderers->mCamera.GetNearClipPlane();                                      // :881
    lpImRenderers->mCamera.SetNearClipPlane(KF_SCORE_RENDERING_Z_FUDGE * lfNearClipPlane);

    uint32_t liIndex = 0;                                                                                   // :885
    uint32_t liEndIndex = mpGuiCache->GetScoringTrafficCount();                                             // :886
    for (liIndex = 0; liIndex < liEndIndex; ++liIndex)
    {
        const BrnTraffic::BrnTrafficIO::VehicleScoreData* lpScoreData = mpGuiCache->GetScoringTrafficData(liIndex);   // :889
        if (!mRecentCrashSet.IsBitSet(lpScoreData->muVehicleIndex))
        {
            SetTransformMatrixForCar(lpImRenderers, lpScoreData->mPosition);
            // The conversion: DWARF :858 types lacBuffer as UnicodeBuffer::CgsUtf8[32] while FormatText / SnPrintf take char*
            // (CgsLanguageManager.h:264); ARTIST passes the one buffer to both and to SetText (0x8245BBBC, 0x8245BC38).
            mpLanguageManager->FormatText(reinterpret_cast<char*>(lacBuffer), 31, lpScoreData->miScore,
                CgsLanguage::LanguageManager::E_FORMAT_MONEY);
            mTextObject.SetText(lacBuffer);
            mTextObject.SetStringWidth(mTextObject.mpFont->GetStringWidth(mTextObject.GetText()));
            mpTextRenderer->RenderString(lpIm3dRenderBuffer, mTextObject);
            if (lpScoreData->miMultiplier > 0)
            {
                // Same char* view of lacBuffer as above (the call at 0x8245BC3C passes the same stack buffer, r3 = r1 + 0x80).
                CgsCore::SnPrintf(reinterpret_cast<char*>(lacBuffer), 31, "+%d", lpScoreData->miMultiplier);
                CgsGraphics::Basic2dColouredVertex::Vector2 lfOldTopLeft = mTextObject.mv2TopLeft;           // :912
                float lfMultiplierFontHeight = KF_SCORE_FONT_SIZE_3D + KF_SCORE_FONT_SIZE_3D;               // :914
                mTextObject.mv2TopLeft.Y() -= lfMultiplierFontHeight;
                mTextObject.mfFontHeight = lfMultiplierFontHeight;
                mTextObject.SetStringWidth(mTextObject.mpFont->GetStringWidth(mTextObject.GetText()));
                mpTextRenderer->RenderString(lpIm3dRenderBuffer, mTextObject);
                mTextObject.mv2TopLeft = lfOldTopLeft;
                mTextObject.mfFontHeight = KF_SCORE_FONT_SIZE_3D;
            }
        }
    }

    Vector3 lWorkingSignPositionArray[32];                                                                  // :927
    Vector3 lMergedSignPositionArray[32];                                                                   // :928
    VecFloat lvfSignMergeCount[32];                                                                         // :929
    uint32_t liMergedSignCount = 0;                                                                         // :930
    liEndIndex = mpGuiCache->GetVisibleOverheadSignArray()->GetLength();
    for (liIndex = 0; liIndex < liEndIndex; ++liIndex)
    {
        const OverheadSignScore* lpSignData = &mpGuiCache->GetVisibleOverheadSignArray()->GetItem(liIndex);  // :935
        uint32_t lI;                                                                                        // :938
        for (lI = 0; lI < liMergedSignCount; ++lI)
        {
            Vector3 lDiff = lpSignData->mWorldSpacePosition - lMergedSignPositionArray[lI];                 // :941
            lDiff.SetY(rw::math::vpu::GetVecFloat_Zero());
            VecFloat lvfDistSq = rw::math::vpu::MagnitudeSquared(lDiff);                                    // :943
            if (lvfDistSq < KVF_DISTANCE_SQUARED_TO_MERGE_SIGN_SCORES)
            {
                lWorkingSignPositionArray[lI] += lpSignData->mWorldSpacePosition;
                lvfSignMergeCount[lI] += rw::math::vpu::GetVecFloat_One();
                lMergedSignPositionArray[lI] = lWorkingSignPositionArray[lI] / lvfSignMergeCount[lI];
                break;
            }
        }
        if (lI >= liMergedSignCount && liMergedSignCount < 32)
        {
            lvfSignMergeCount[liMergedSignCount] = rw::math::vpu::GetVecFloat_One();
            lWorkingSignPositionArray[liMergedSignCount] = lpSignData->mWorldSpacePosition;
            lMergedSignPositionArray[liMergedSignCount] = lpSignData->mWorldSpacePosition;
            ++liMergedSignCount;
        }
    }

    // Same char* view of lacBuffer (FormatText at 0x8245BE5C, r4 = r1 + 0x80).
    mpLanguageManager->FormatText(reinterpret_cast<char*>(lacBuffer), 31, KI_SCORE_BONUS_PER_OVERHEAD_SIGN,
        CgsLanguage::LanguageManager::E_FORMAT_MONEY);
    mTextObject.SetText(lacBuffer);
    mTextObject.mfFontHeight = KF_SCORE_FONT_SIZE_3D_SIGNS;
    mTextObject.SetStringWidth(mTextObject.mpFont->GetStringWidth(mTextObject.GetText()));
    for (liIndex = 0; liIndex < liMergedSignCount; ++liIndex)
    {
        SetTransformMatrixForCar(lpImRenderers, lMergedSignPositionArray[liIndex]);
        mpTextRenderer->RenderString(lpIm3dRenderBuffer, mTextObject);
    }

    mTextObject.mpFont = lpOldFont;
    mTextObject.mbDropShadow = false;
    lpImRenderers->mCamera.SetNearClipPlane(lfNearClipPlane);
}

// ARTIST 0x8245BF28 (DWARF BrnAboveCarRenderer.cpp:997..:1176; _compile/BrnGuiCustomRendererUnity.cpp): the score banking
// labels that fly to their HUD target. Locals and statement order follow DWARF; ARTIST's pseudocode and the PS3 line sequence
// give the shape (the showtime / time-extension test first, the else arm last, one inlined Im2dTransform::Construct).
void AboveCarRenderer::RenderBankingScores(CgsGui::ImRendererSet* lpImRenderers)
{
    if (BrnGameState::GameStateModuleIO::IsShowtimeGameMode(mpGuiCache->GetGameMode()) || mpGuiCache->GetGameMode() == 3)
    {
        CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = lpImRenderers->mpIm2dRenderBuffer;             // :1008
        const CgsGraphics::Camera* lpCamera = &lpImRenderers->mCamera;                                     // :1009
        CgsUnicode::CgsUtf8 lacBuffer[32];                                                                   // :1011
        CgsResource::SafeResourceHandle<CgsResource::Font> lpOldFont = mTextObject.mpFont;                  // :1014
        mTextObject.mpFont = mpScoreFont;
        mTextObject.mfFontHeight = KF_SCORE_FONT_SIZE_3D;
        mTextObject.mbDropShadow = true;
        if (mpLanguageManager->GetCurrentLanguage() == CgsLanguage::E_LANGUAGE_JAPANESE)
            mTextObject.mTextColour = K_SCORE_JAPANESE_FONT_COLOUR;
        else
            mTextObject.mTextColour = K_SCORE_FONT_COLOUR;
        mTextObject.mv2TopLeft.Set(-K_V2D_SCREEN_SIZE.X().GetFloat(), -KF_SCORE_FONT_SIZE_3D);
        mTextObject.mv2BottomRight.Set(K_V2D_SCREEN_SIZE.X().GetFloat(), K_V2D_SCREEN_SIZE.Y().GetFloat());
        mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;

        float lfNearClipPlane = lpImRenderers->mCamera.GetNearClipPlane();                                   // :1033
        lpImRenderers->mCamera.SetNearClipPlane(KF_SCORE_RENDERING_Z_FUDGE * lfNearClipPlane);

        uint32_t liIndex = 0;                                                                                // :1036
        uint32_t liEndIndex = maBankingScores.GetLength();                                                   // :1037
        if (maBankingScores.GetLength() != 0)
        {
            lpIm2dRenderBuffer->BeginRendering();
            lpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
            lpIm2dRenderBuffer->SetState(mpBlendState);
            lpIm2dRenderBuffer->SetTexture(CgsGraphics::ImRendererBase::GetStateLibrary().mpTexture_White);

            CgsGraphics::Im2dTransform lTransform;                                                           // :1050
            lTransform.Construct(rw::math::vpu::Vector2(-1.0f, 1.0f),
                                 rw::math::vpu::Vector2(2.0f / K_V2D_SCREEN_SIZE.X().GetFloat(), 0.0f),
                                 rw::math::vpu::Vector2(0.0f, -2.0f / K_V2D_SCREEN_SIZE.Y().GetFloat()),
                                 0.0f,
                                 rw::math::vpu::Vector4(0.0f, 0.0f, 0.0f, 0.0f),
                                 rw::math::vpu::Vector4(1.0f, 1.0f, 1.0f, 1.0f));
            lpIm2dRenderBuffer->SetTransform(lTransform);

            mTextObject.mfFontHeight = KF_SCORE_FONT_SIZE_2D;
            mTextObject.mv2BottomRight.Set(K_V2D_SCREEN_SIZE.X().GetFloat(), K_V2D_SCREEN_SIZE.Y().GetFloat());
            mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;

            for (liIndex = 0; liIndex < liEndIndex; ++liIndex)
            {
                BankingScore* lpScore = &maBankingScores.GetItem(liIndex);                                   // :1067
                float lfTargetX;                                                                             // :1068
                float lfTargetY;                                                                             // :1069
                float lfBankingSpeed;                                                                        // :1070
                if (lpScore->mbIsRoadRageTimeExtension)
                {
                    lfTargetX = KF_SCORE_BANKING_ROAD_RAGE_TARGET_X;
                    lfTargetY = KF_SCORE_BANKING_ROAD_RAGE_TARGET_Y;
                    lfBankingSpeed = KF_SCORE_BANKING_SPEED_ROAD_RAGE;
                }
                else
                {
                    lfTargetX = KF_SCORE_BANKING_SHOWTIME_TARGET_X;
                    lfTargetY = KF_SCORE_BANKING_SHOWTIME_TARGET_Y;
                    lfBankingSpeed = KF_SCORE_BANKING_SPEED_SHOWTIME;
                }

                if (!rw::math::vpu::IsZero(lpScore->mv3OriginalWorldSpacePosition))
                {
                    bool lbInFrontOfCamera = BrnDirector::Camera::Utils::ProjectWorldSpacePointToScreen(      // :1088
                        lpCamera->GetViewProjectionMatrix(), lpScore->mv3OriginalWorldSpacePosition,
                        lpScore->mv2ScreenSpacePosition);
                    if (lbInFrontOfCamera &&
                        // The bounds: -0.9f 0x8200D5A4, 0.9f 0x82005450, -1.0f 0x820037C8, 1.0f 0x82001C98 (ARTIST 0x8245C27C..0x8245C114).
                        lpScore->mv2ScreenSpacePosition.X() >= -0.9f && lpScore->mv2ScreenSpacePosition.X() <= 0.9f &&
                        lpScore->mv2ScreenSpacePosition.Y() >= -1.0f && lpScore->mv2ScreenSpacePosition.Y() <= 1.0f)
                    {
                        lpScore->mv2ScreenSpacePosition.X() *= K_V2D_SCREEN_SIZE.X();
                        lpScore->mv2ScreenSpacePosition.Y() = ((lpScore->mv2ScreenSpacePosition.Y() + 1.0f) * 0.5f) * K_V2D_SCREEN_SIZE.Y();
                        lpScore->mv2ScreenSpacePosition.Y() -= 10.0f;   // 0x82004A20 (ARTIST 0x8245C268)
                    }
                    else
                    {
                        lpScore->mv2ScreenSpacePosition.X() = lfTargetX;
                        lpScore->mv2ScreenSpacePosition.Y() = lfTargetY;
                    }
                    lpScore->mv3OriginalWorldSpacePosition = CgsCore::K_V3D_ZERO;
                }

                if (lpScore->miComboBonus > 0)
                {
                    mTextObject.mbMultiLine = true;
                    CgsUnicode::CgsUtf8 laScoreString[32];                                                   // :1117
                    mpLanguageManager->FormatCurrencyString(laScoreString, lpScore->miBaseScore + lpScore->miComboBonus, 32);
                    char lacComboBonus[32];                                                                  // :1120
                    CgsCore::SnPrintf(lacComboBonus, 32, "%d", lpScore->miComboBonus / KI_SCORE_BONUS_FOR_COMBO_CRASH);
                    lacComboBonus[31] = 0;                                                                   // ARTIST 0x8245C570: stb 0, 0x7f(r1)
                    const CgsUnicode::CgsUtf8* lpComboString = mpLanguageManager->FindString(KPC_SHOWTIME_COMBO);   // :1124
                    CgsUnicode::UnicodeBuffer lCombo;
                    CgsUnicode::UnicodeBuffer lAmount;
                    // DWARF types lacComboBonus char[32] (:1120) while UnicodeBuffer::Convert takes the UTF-8 type; ARTIST 0x8245C584 passes the one buffer.
                    lCombo.Convert(reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacComboBonus));
                    lAmount.Convert(laScoreString);
                    const CgsUnicode::CgsUtf8* lapArgs[2] = {lCombo.GetBuffer(), lAmount.GetBuffer()};
                    CgsUnicode::_Print(lacBuffer, lpComboString, 32, lapArgs, 2);
                }
                else if (lpScore->mbIsRoadRageTimeExtension)
                {
                    char lacScore[32];                                                                       // :1131
                    CgsCore::SnPrintf(lacScore, 32, "%d", lpScore->miBaseScore);
                    lacScore[31] = 0;                                                                        // ARTIST 0x8245C5EC: stb 0, 0x7f(r1)
                    const CgsUnicode::CgsUtf8* lpSecondsString = mpLanguageManager->FindString(KPC_TIME_EXTENSION_SECONDS);   // :1135
                    CgsUnicode::UnicodeBuffer lSeconds;
                    // DWARF types lacScore char[32] (:1131); the same char buffer view as lacComboBonus above (ARTIST 0x8245C600).
                    lSeconds.Convert(reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacScore));
                    const CgsUnicode::CgsUtf8* lapArgs[1] = {lSeconds.GetBuffer()};
                    CgsUnicode::_Print(lacBuffer, lpSecondsString, 32, lapArgs, 1);
                }
                else
                {
                    mpLanguageManager->FormatCurrencyString(lacBuffer, lpScore->miBaseScore, 32);
                }

                float lfDiffX = lfTargetX - lpScore->mv2ScreenSpacePosition.X();                           // :1145
                float lfDiffY = lfTargetY - lpScore->mv2ScreenSpacePosition.Y();                           // :1146
                float lfDistanceSq = lfDiffX * lfDiffX + lfDiffY * lfDiffY;                                // :1147
                float lfAlpha = rw::math::fpu::Clamp(lfDistanceSq / (KF_SCORE_FADE_DISTANCE * KF_SCORE_FADE_DISTANCE), 0.0f, 1.0f);   // :1148
                // 255.0f is 0x82010C20 (ARTIST 0x8245C258).
                uint8_t lu8Alpha = static_cast<uint8_t>(lfAlpha * 255.0f);                                // :1149

                mTextObject.SetText(lacBuffer);
                mTextObject.mv2TopLeft.Set(lpScore->mv2ScreenSpacePosition.X(), lpScore->mv2ScreenSpacePosition.Y());
                mTextObject.SetStringWidth(mTextObject.mpFont->GetStringWidth(mTextObject.GetText()));
                mTextObject.mTextColour.SetAlpha(lu8Alpha);
                mpTextRenderer->RenderString(lpIm2dRenderBuffer, mTextObject);
                mTextObject.mbMultiLine = false;

                if (rw::math::fpu::Abs(lfDiffX) > KF_SCORE_BANKING_TOLERANCE || rw::math::fpu::Abs(lfDiffY) > KF_SCORE_BANKING_TOLERANCE)
                {
                    lpScore->mv2ScreenSpacePosition.X() += lfDiffX * lfBankingSpeed;
                    lpScore->mv2ScreenSpacePosition.Y() += lfDiffY * lfBankingSpeed;
                }
                else
                {
                    maBankingScores.EraseFast(liIndex--);
                    --liEndIndex;
                }
            }
            lpIm2dRenderBuffer->EndRendering();
        }

        mTextObject.mpFont = lpOldFont;
        mTextObject.mbDropShadow = false;
        lpImRenderers->mCamera.SetNearClipPlane(lfNearClipPlane);
    }
    else
    {
        maBankingScores.Clear();
        mbTimeExtensionPending = false;
    }
}

// ARTIST 0x82455068 (DWARF BrnAboveCarRenderer.cpp:1201..:1232; _compile/BrnGuiCustomRendererUnity.cpp:7856): the billboard
// transform of one car, on DWARF's locals. ARTIST inlines the general affine Inverse, Magnitude (with its zero guard),
// Normalize and Cross, then calls the paired Im3dRenderBuffer::SetTransform out of line (0x8244FC48).
f32 AboveCarRenderer::SetTransformMatrixForCar(CgsGui::ImRendererSet* lpImRenderers,
                                               const Vector3 lv3CarPos)
{
    CgsGraphics::Im3dRenderBuffer* lpIm3dRenderBuffer = lpImRenderers->mpIm3dRenderBufferRacePosition;   // :1205
    CgsGraphics::Camera* lpCamera = &lpImRenderers->mCamera;                                              // :1206
    Matrix44 lm44ViewProjectionMatrix = lpCamera->GetViewProjectionMatrix();                        // :1208
    Matrix44Affine lm44CameraMatrix = rw::math::vpu::Inverse(lpCamera->GetViewMatrix());            // :1210
    Vector3 lv3CameraPos = lm44CameraMatrix.wAxis;                                                  // :1211
    Vector3 lv3CameraUp = lm44CameraMatrix.yAxis;                                                   // :1212
    Vector3 lv3CameraDir = lm44CameraMatrix.zAxis;                                                  // :1213
    Vector3 lv3ObjectPos = lv3CarPos;                                                               // :1215
    Vector3 lv3ObjectToCamera = lv3CameraPos - lv3ObjectPos;                                        // :1216
    f32 lfObjectDist = rw::math::vpu::Magnitude(lv3ObjectToCamera);                                 // :1217
    Vector3 lv3ObjectDir = rw::math::vpu::Normalize(-lv3ObjectToCamera);                            // :1218
    Vector3 lv3ObjectRight = rw::math::vpu::Normalize(rw::math::vpu::Cross(lv3ObjectDir, lv3CameraUp));   // :1220
    Vector3 lv3ObjectUp = rw::math::vpu::Cross(lv3ObjectRight, lv3ObjectDir);                       // :1221
    Matrix44 lm44WorldMatrix(Vector4(lv3ObjectRight, 0.0f), Vector4(-lv3ObjectUp, 0.0f),
                                   Vector4(lv3ObjectDir, 0.0f), Vector4(lv3ObjectPos, 1.0f));              // :1224
    lpIm3dRenderBuffer->SetTransform(lm44WorldMatrix, lm44ViewProjectionMatrix);
    return lfObjectDist;
}

CgsID AboveCarRenderer::GetID() const
{
    return 0x4DCEFF7CA8C29C00ULL; // ARTIST82446BE8 includes both halves.
}
}

#undef CGS_ARTIST_FILE_CGSARRAY_H
