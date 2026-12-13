#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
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

namespace
{
const char* const KAP_POSITION_STRINGS[8] = {
    "POSITION_FIRST_LOWERCASE", "POSITION_SECOND_LOWERCASE", "POSITION_THIRD_LOWERCASE",
    "POSITION_FOURTH_LOWERCASE", "POSITION_FIFTH_LOWERCASE", "POSITION_SIXTH_LOWERCASE",
    "POSITION_SEVENTH_LOWERCASE", "POSITION_EIGHTH_LOWERCASE"}; //82F27800
const char* const KAP_POSITION_FALLBACK[8] = {"$1", "$2", "$3", "$4", "$5", "$6", "$7", "$8"}; //82F257F8
const CgsGraphics::RGBA KAU_ONLINE_COLOURS[12] = {
    rw::RGBA(255, 112, 48, 255), rw::RGBA(255, 255, 0, 255), rw::RGBA(255, 0, 0, 255), rw::RGBA(0, 108, 255, 255),
    rw::RGBA(253, 117, 255, 255), rw::RGBA(96, 233, 36, 255), rw::RGBA(244, 127, 24, 255), rw::RGBA(151, 58, 255, 255),
    rw::RGBA(27, 249, 226, 255), rw::RGBA(255, 255, 255, 255), rw::RGBA(64, 64, 64, 255), rw::RGBA(0, 0, 0, 255)}; //82F25BE4; entry0 fixed by CRT82C51C20

// (FindOnlinePlayer was a local re-build of GuiCache::GetOnlinePlayerInfo(EActiveRaceCarIndex),
// the DWARF h:775 header-inline scan; the callers use it directly.)










f32 ClampAboveCarUnit(f32 lfValue)
{
    return lfValue < 0.0f ? 0.0f : (lfValue > 1.0f ? 1.0f : lfValue);
}

f32 AboveCarFontHeight(f32 lfFov, f32 lfDistanceFraction)
{
    const f32 lfHalfAngle = lfFov * 0.5f;
    const f32 lfSin = static_cast<f32>(std::sin(static_cast<f64>(lfHalfAngle)));
    const f32 lfCos = static_cast<f32>(std::cos(static_cast<f64>(lfHalfAngle)));
    const Vector4 a(9.5f, 9.5f, 9.5f, 9.5f);
    const f32 f = ClampAboveCarUnit((lfSin / lfCos) * lfDistanceFraction);
    const Vector4 b(f, f, f, f), c(0.5f, 0.5f, 0.5f, 0.5f);
    return Vector4(__vmaddfp(a.mV, b.mV, c.mV)).GetX().GetFloat();
}

void SetAboveCarText(CgsGraphics::TextObject& lrText, const CgsResource::CgsUtf8* lpString,
                    f32 lfHeight, f32 lfBottom, CgsGraphics::RGBA luColour, f32 lfWidth)
{
    lrText.mpUtf8String = lpString;
    if (lrText.mbAutosize) lrText.CalculateAutosizing();
    lrText.mfFontHeight = lfHeight;
    lrText.mTextColour = luColour;
    lrText.mv2TopLeft.x = 0.0f; lrText.mv2TopLeft.y = lfBottom - lfHeight;
    lrText.mv2BottomRight.x = 0.0f; lrText.mv2BottomRight.y = lfBottom;
    lrText.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;
    lrText.mfStringWidth = lfWidth;
    if (lrText.mbAutosize) lrText.CalculateAutosizing();
}
}

// ARTIST82454B50.
void AboveCarRenderer::UpdateCachedInfoForRival(EActiveRaceCarIndex leIndex)
{
    PlayerGamerTagAboveCarInfo& lrInfo = maCachedPlayerGameTagInfos[leIndex];
    lrInfo.mbUsed = true;
    char lacName[KI_RIVALNAME_LENGTH] = {0};
    CgsGraphics::RGBA luColour = rw::RGBA(255, 112, 48, 255);
    const u32 luPosition = mpGuiCache->GetEventPositionOfRaceCar(leIndex);
    const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayer = mpGuiCache->GetOnlinePlayerInfo(leIndex);
    if (lpPlayer)
    {
        const char* lpcName = lpPlayer->mPlayerName.GetPlayerName();
        CGS_ASSERT_AT(std::strlen(lpcName) < KI_RIVALNAME_LENGTH, "Name is too long for the64 byte buffer", CGS_ARTIST_FILE, 854);
        CgsCore::SPrintf(lacName, KI_RIVALNAME_LENGTH, "%s", lpcName);
        lacName[KI_RIVALNAME_LENGTH-1] = 0;
        switch (mpGuiCache->GetGameMode())
        {
        case 10: case 12: case 14: case 15: case 17:
            luColour = KAU_ONLINE_COLOURS[mpGuiCache->GetOnlinePlayerColourFromARCI(leIndex)];
            break;
        case 11: case 13:
            if (mpGuiCache->GetCurrentOnlinePlayerTeam(leIndex) == 1) luColour = rw::RGBA(255, 64, 0, 255);
            else if (mpGuiCache->GetCurrentOnlinePlayerTeam(leIndex) == 2) luColour = rw::RGBA(0, 64, 255, 255);
            break;
        default: break;
        }
    }
    CGS_ASSERT_AT(std::strlen(lacName) < KI_RIVALNAME_LENGTH, "Name is too long for the64 byte buffer", CGS_ARTIST_FILE, 895);
    CgsCore::SPrintf(lrInfo.macRivalName, KI_RIVALNAME_LENGTH, "%s", lacName);
    lrInfo.mpRivalName = reinterpret_cast<const CgsResource::CgsUtf8*>(lrInfo.macRivalName);
    lrInfo.mfNameStringWidth = mTextObject.mpFont->GetStringWidth(lrInfo.mpRivalName);
    lrInfo.mColour = luColour;
    lrInfo.muRivalPosition = 0;
    if (mpGuiCache->GetGameMode() == 10)
    {
        CGS_ASSERT_AT(luPosition < 9, "luRivalPosition < 9", CGS_ARTIST_FILE, 908);
        if (luPosition && luPosition <= mpGuiCache->GetOpponentsInEvent()+1)
        {
            lrInfo.muRivalPosition = luPosition;
            const CgsResource::CgsUtf8* lpText = mpLanguageManager->FindString(KAP_POSITION_STRINGS[luPosition-1]);
            if (!lpText) lpText = reinterpret_cast<const CgsResource::CgsUtf8*>(KAP_POSITION_FALLBACK[luPosition-1]);
            const char* lpcText = reinterpret_cast<const char*>(lpText);
            CGS_ASSERT_AT(std::strlen(lpcText) < KI_POSITION_LENGTH, "Position is too long for the16 byte buffer", CGS_ARTIST_FILE, 924);
            lrInfo.mfPositionStringWidth = mTextObject.mpFont->GetStringWidth(lpText);
            CgsCore::SPrintf(lrInfo.macPositionText, KI_POSITION_LENGTH, "%s", lpcText);
            lrInfo.mpPositionText = reinterpret_cast<const CgsResource::CgsUtf8*>(lrInfo.macPositionText);
        }
        else
        {
            CGS_FAIL_AT("Invalid rival position for active race car", CGS_ARTIST_FILE, 933);
            lrInfo.mpPositionText = reinterpret_cast<const CgsResource::CgsUtf8*>("???");
        }
    }
}

// ARTIST82455068 inlines general affine inverse, then a camera-facing basis.
// The billboard's Y axis points down, matching the text renderer's glyph coordinates.
f32 AboveCarRenderer::SetTransformMatrixForCar(CgsGui::ImRendererSet* lpRendererSet,
                                               Vector3 lvPosition)
{
    const rw::math::vpu::Matrix44Affine lm44CameraMatrix = rw::math::vpu::Inverse(lpRendererSet->mCamera.mView);
    const Vector3 lvDirection(lvPosition.mV.x - lm44CameraMatrix.wAxis.mV.x,
        lvPosition.mV.y - lm44CameraMatrix.wAxis.mV.y, lvPosition.mV.z - lm44CameraMatrix.wAxis.mV.z);
    const f32 lfDistance = std::sqrt(rw::math::vpu::Dot(lvDirection, lvDirection));
    const Vector3 lvForward(lvDirection.mV.x / lfDistance, lvDirection.mV.y / lfDistance,
                            lvDirection.mV.z / lfDistance);
    const Vector3 lvCross = rw::math::vpu::Cross(lvForward, lm44CameraMatrix.yAxis);
    const f32 lfCrossLength = std::sqrt(rw::math::vpu::Dot(lvCross, lvCross));
    const Vector3 lvRight(lvCross.mV.x / lfCrossLength, lvCross.mV.y / lfCrossLength,
                          lvCross.mV.z / lfCrossLength);
    const Vector3 lvUp = rw::math::vpu::Cross(lvRight, lvForward);
    const Matrix44 lModel(Vector4(lvRight.mV.x, lvRight.mV.y, lvRight.mV.z, 0.0f),
        Vector4(-lvUp.mV.x, -lvUp.mV.y, -lvUp.mV.z, 0.0f),
        Vector4(lvForward.mV.x, lvForward.mV.y, lvForward.mV.z, 0.0f),
        Vector4(lvPosition.mV.x, lvPosition.mV.y, lvPosition.mV.z, 1.0f));
    lpRendererSet->mpIm3dRenderBufferRacePosition->SetTransform(
        lModel, lpRendererSet->mCamera.mViewProjection);
    return lfDistance;
}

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

CgsID AboveCarRenderer::GetID() const
{
    return 0x4DCEFF7CA8C29C00ULL; // ARTIST82446BE8 includes both halves.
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
void AboveCarRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 liEventType)
{
    CGS_ASSERT_STREAM_AT(lpEvent, " null event passed ", CGS_ARTIST_FILE, 338);
    switch (liEventType)
    {
    case 14:
    {
        const CgsGui::GuiEventLoadNotification* lpNotification = static_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
        CgsResource::SafeResourceHandle<CgsResource::Font> lFont;
        lFont.mpResourceMemory = lpNotification->mResourceHandle.mpResourceMemory;
        lFont.mpSourceEntry = lpNotification->mResourceHandle.mpSourceEntry;
        CGS_ASSERT(lFont.mpResourceMemory && *static_cast<void**>(lFont.mpResourceMemory),
                   "Invalid resource data sent AboveCarRenderer::RecvEvent");
        if (lpNotification->meRequestType == 16)
        {
            CGS_ASSERT_AT(!lFont.IsNull(), "lpFont != CgsResource::NULLResourceHandle", CGS_ARTIST_FILE, 352);
            const char* lpcFamily = lFont->macTypefaceFamilyName;
            if (mTextObject.mpFont.IsNull())
            {
                const char* lpcDefault = mpLanguageManager->GetDefaultFont();
                if (_strnicmp(lpcFamily, lpcDefault, std::strlen(lpcDefault)) == 0)
                    mTextObject.mpFont = lFont;
            }
            if (_strnicmp(lpcFamily, "B5EAConDisS", 11) == 0)
                mTextObject.mpFont = lFont;
            if (mpScoreFont.IsNull())
            {
                const char* lpcDefault = mpLanguageManager->GetDefaultFont();
                if (_strnicmp(lpcFamily, lpcDefault, std::strlen(lpcDefault)) == 0)
                    mpScoreFont = lFont;
            }
            if (_strnicmp(lpcFamily, "B5DOTMAT", 8) == 0)
                mpScoreFont = lFont;
        }
        break;
    }
    case 64:
        mpGuiCache = *reinterpret_cast<GuiCache* const*>(lpEvent);
        CGS_ASSERT(mpGuiCache, "Invalid GUI cache pointer");
        break;
    case 209:
    {
        const CgsContainers::Array<u16, 25>& lrRemoved = reinterpret_cast<const GuiRemovedTrafficEvent*>(lpEvent)->mRemovedTrafficArray;
        for (u32 luIndex = 0; luIndex < lrRemoved.GetLength(); ++luIndex)
        {
            const u16 luVehicle = lrRemoved.GetItem(luIndex);
            mRecentCrashSet.UnSetBit(luVehicle);
        }
        break;
    }
    case 377:
        if (reinterpret_cast<const GuiPlayerCrashingStateChangeEvent*>(lpEvent)->meCurrentState ==
            GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_TAKEDOWN &&
            mbTimeExtensionPending)
        {
            if (!maBankingScores.IsFull())
            {
                BankingScore lScore;
                lScore.mv2ScreenSpacePosition = Vector2(0.0f, 400.0f);
                lScore.mv3OriginalWorldSpacePosition.SetZero();
                lScore.miBaseScore = miTimeExtension;
                lScore.miComboBonus = 0;
                lScore.mbIsRoadRageTimeExtension = true;
                maBankingScores.Append(lScore);
            }
            mbTimeExtensionPending = false;
        }
        break;
    case 394:
    {
        const GuiHitVehicleEvent* lpHit = reinterpret_cast<const GuiHitVehicleEvent*>(lpEvent);
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 416);
        if (!maBankingScores.IsFull())
        {
            const u32 luCount = mpGuiCache->GetScoringTrafficCount();
            for (u32 luIndex = 0; luIndex < luCount; ++luIndex)
            {
                const BrnTraffic::BrnTrafficIO::VehicleScoreData* lpCar = mpGuiCache->GetScoringTrafficData(luIndex);
                if (lpCar->muVehicleIndex == lpHit->muVehicleIndex)
                {
                    BankingScore lScore;
                    lScore.mv2ScreenSpacePosition.SetZero();
                    lScore.mv3OriginalWorldSpacePosition = lpCar->mPosition;
                    lScore.miBaseScore = static_cast<s16>(lpHit->miVehicleBaseScore);
                    lScore.miComboBonus = static_cast<s16>(lpHit->miVehicleChainBonus);
                    lScore.mbIsRoadRageTimeExtension = false;
                    maBankingScores.Append(lScore);
                }
            }
        }
        mRecentCrashSet.SetBit(lpHit->muVehicleIndex);
        break;
    }
    case 427:
        mbTimeExtensionPending = true;
        miTimeExtension = static_cast<s16>(*reinterpret_cast<const u32*>(lpEvent));
        break;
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

// ARTIST8245B3A0: playback uses the previous frame's double-buffered gamertags.
void AboveCarRenderer::RenderReplayAboveCar(CgsGui::ImRendererSet* lpRendererSet)
{
    if (!mpGuiCache->GetRenderReplayPlayerNames())
        return;
    const BrnReplays::GuiModuleStaticLayout* lpLayout = mpGuiModuleSerialiser->GetStaticLayout();
    for (s32 liIndex = 0; liIndex < 8; ++liIndex)
    {
        const BrnReplays::GuiModuleAboveCarObjectLayout& lrRecord = maAboveCarObjectLayouts[liIndex];
        if (!lrRecord.mbVisible) continue;
        Vector3 lvPosition = lrRecord.mWorldPosition;
        lvPosition.mV.y += 1.0f;
        const f32 lfDistance = SetTransformMatrixForCar(lpRendererSet, lvPosition);
        const f32 lfFraction = ClampAboveCarUnit(lfDistance * 0.004f);
        if (lfFraction >= 1.0f) continue;
        const f32 lfHeight = AboveCarFontHeight(lpRendererSet->mCamera.m_fovVertical, lfFraction);
        f32 lfBottom = -0.4f;
        CgsGraphics::Im3dRenderBuffer* lpBuffer = lpRendererSet->mpIm3dRenderBufferRacePosition;
        if (lrRecord.muRacePosition)
        {
            const CgsResource::CgsUtf8* lpText = mpLanguageManager->FindString(KAP_POSITION_STRINGS[lrRecord.muRacePosition-1]);
            CGS_ASSERT_AT(lpText, "lpPositionString", CGS_ARTIST_FILE, 788);
            SetAboveCarText(mTextObject, lpText, lfHeight, lfBottom, lrRecord.mColour,
                mTextObject.mpFont->GetStringWidth(lpText));
            mpTextRenderer->RenderString(lpBuffer, mTextObject);
            lfBottom -= lfHeight;
        }
        const u8 (*lpNames)[16] = lpLayout->mbFrameParity ? lpLayout->maCarFlagsBuffer0 : lpLayout->maCarFlagsBuffer1;
        const CgsResource::CgsUtf8* lpName = reinterpret_cast<const CgsResource::CgsUtf8*>(lpNames[liIndex]);
        CGS_ASSERT_AT(lpName, "lpStaticLayout->maaGamertags[lpStaticLayout->GetGamertagBufferIndexLastFrame()][leActiveRaceCarIndex].GetPlayerName()", CGS_ARTIST_FILE, 809);
        SetAboveCarText(mTextObject, lpName, lfHeight, lfBottom, lrRecord.mColour,
            mTextObject.mpFont->GetStringWidth(lpName));
        mpTextRenderer->RenderString(lpBuffer, mTextObject);
    }
}

// ARTIST82462A38: one 3D batch, online names or replay names, then traffic and banking.
void AboveCarRenderer::RenderComponent(CgsGui::ImRendererSet* lpRendererSet)
{
    CGS_ASSERT_AT(mpLanguageManager, "mpLanguageManager", CGS_ARTIST_FILE, 501);
    if (!mpGuiCache || mTextObject.mpFont.IsNull() || mpScoreFont.IsNull())
        return;
    if (miAboveCarRendererPM >= 0) CgsDev::PerfMonCpu::StartMonitor(miAboveCarRendererPM);
    CgsGraphics::Im3dRenderBuffer* lpBuffer = lpRendererSet->mpIm3dRenderBufferRacePosition;
    lpBuffer->BeginRendering();
    lpBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
    lpBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOn);
    if (!mpBlendState)
    {
        renderengine::BlendStateParameters lParams;
        for (u32 i = 0; i != 4; ++i) lParams.maBlendFactor[i] = 0x07060706u;
        lParams.muState15 = 4;
        lParams.muState4 = 7;
        lParams.muState5 = lParams.muState6 = lParams.muState7 = 15;
        lParams.muState8 = 135;
        lParams.muState9 = 0xFFFFFFFFu;
        lParams.mbHasCustomBlendFactors = 1;
        lParams.mbState16 = 1;
        const rw::ResourceDescriptor lDescriptor = renderengine::BlendState::GetResourceDescriptor(lParams);
        mBlendStateResource = mpHeapAllocator->DoAllocate(lDescriptor, 0);
        mpBlendState = renderengine::BlendState::Initialize(mBlendStateResource, lParams);
    }
    lpBuffer->SetState(reinterpret_cast<const renderengine::BlendState*>(mpBlendState));
    const BrnReplays::BaseSerialiser::EMode leReplayMode = mpGuiModuleSerialiser->GetMode();
    if (leReplayMode == BrnReplays::BaseSerialiser::E_MODE_PLAYING_PREPARING ||
        leReplayMode == BrnReplays::BaseSerialiser::E_MODE_PLAYING ||
        leReplayMode == BrnReplays::BaseSerialiser::E_MODE_PLAYING_STALLED)
        RenderReplayAboveCar(lpRendererSet);
    else
    {
        if (mpGuiCache->IsOnline())
        {
            for (s32 liIndex = 0; liIndex < 8; ++liIndex)
            {
                const EActiveRaceCarIndex leCar = static_cast<EActiveRaceCarIndex>(liIndex);
                PlayerGamerTagAboveCarInfo& lrInfo = maCachedPlayerGameTagInfos[liIndex];
                if (!mpGuiCache->IsActiveRaceCarIndexUsed(leCar))
                {
                    lrInfo.mbUsed = false;
                    continue;
                }
                if (liIndex == mpGuiCache->GetPlayerActiveRaceCarIndex() ||
                    mpGuiCache->IsRaceCarCrashing(leCar) || mpGuiCache->IsActiveRaceCarConnecting(leCar) ||
                    mpGuiCache->IsActiveRaceCarDisconnected(leCar) || mpGuiCache->GetOnlinePlayerInCarSelect(leCar) ||
                    mpGuiCache->GetOnlinePlayerColourFromARCI(leCar) == 10)
                    continue;
                const Vector4& lrPosition = mpGuiCache->GetRaceCarPosition(leCar);
                Vector3 lvPosition(lrPosition.mV); lvPosition.mV.y += 1.0f;
                const f32 lfDistance = SetTransformMatrixForCar(lpRendererSet, lvPosition);
                const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayer = mpGuiCache->GetOnlinePlayerInfo(leCar);
                if (!lpPlayer) lrInfo.mbUsed = false;
                else if (!lrInfo.mbUsed || lrInfo.muRivalPosition != mpGuiCache->GetEventPositionOfRaceCar(leCar) ||
                         _stricmp(lpPlayer->mPlayerName.GetPlayerName(), lrInfo.macRivalName))
                    UpdateCachedInfoForRival(leCar);
                if (!lrInfo.mbUsed) continue;
                BrnReplays::GuiModuleAboveCarObjectLayout& lrRecord = maAboveCarObjectLayouts[liIndex];
                lrRecord.mWorldPosition = Vector3(lrPosition.mV);
                const f32 lfFraction = ClampAboveCarUnit(lfDistance * 0.004f);
                if (lfFraction >= 1.0f) continue;
                if (lfFraction > 0.75f)
                {
                    const u32 luAlpha = static_cast<u8>((1.0f - lfFraction) * 1020.0f);
                    lrInfo.mColour.SetAlpha(static_cast<u8>(luAlpha));
                }
                lrRecord.mColour = lrInfo.mColour;
                const f32 lfFontHeight = AboveCarFontHeight(lpRendererSet->mCamera.m_fovVertical, lfFraction);   // DWARF :645
                f32 lfBottom = -0.4f;
                const s32 liMode = mpGuiCache->GetGameMode();
                if ((liMode == 0 || liMode == 10) && lrInfo.muRivalPosition &&
                    lrInfo.muRivalPosition <= mpGuiCache->GetOpponentsInEvent() + 1)
                {
                    lrRecord.muRacePosition = lrInfo.muRivalPosition;
                    lrRecord.mbVisible = true;
                    CGS_ASSERT_AT(lrInfo.mpPositionText, "maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpPositionText", CGS_ARTIST_FILE, 675);
                    SetAboveCarText(mTextObject, lrInfo.mpPositionText, lfFontHeight, lfBottom,
                                    lrInfo.mColour, lrInfo.mfPositionStringWidth);
                    mpTextRenderer->RenderString(lpBuffer, mTextObject);
                    lfBottom -= lfFontHeight;
                }
                if (mpTextRenderer && mpGuiCache->IsOnline())
                {
                    lrRecord.mbVisible = true;
                    CGS_ASSERT_AT(lrInfo.mpRivalName, "maCachedPlayerGameTagInfos[leActiveRaceCarIndex].mpRivalName", CGS_ARTIST_FILE, 709);
                    SetAboveCarText(mTextObject, lrInfo.mpRivalName, lfFontHeight, lfBottom,
                                    lrInfo.mColour, lrInfo.mfNameStringWidth);
                    mpTextRenderer->RenderString(lpBuffer, mTextObject);
                }
            }
        }
        RenderTrafficCarScores(lpRendererSet);
        RenderBankingScores(lpRendererSet);
    }
    lpBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    lpBuffer->EndRendering();
    if (miAboveCarRendererPM >= 0) CgsDev::PerfMonCpu::StopMonitor(miAboveCarRendererPM);
}
// ARTIST8245BF28; DecFIGS BrnAboveCarRenderer.{h,cpp} and BrnGuiUnity locals.
// Required canonical declarations are listed in BankingScores.review.md.
void AboveCarRenderer::RenderBankingScores(CgsGui::ImRendererSet* lpImRenderers)
{
    const s32 liMode = mpGuiCache->GetGameMode();
    if (liMode != 2 && liMode != 16 && liMode != 3)
    {
        maBankingScores.Clear();
        mbTimeExtensionPending = false;
        return;
    }

    const CgsResource::SafeResourceHandle<CgsResource::Font> lpSavedFont = mTextObject.mpFont;
    mTextObject.mpFont = mpScoreFont;
    mTextObject.mfFontHeight = 0.5f; //82F257B8 KF_SCORE_FONT_SIZE_3D
    mTextObject.mbDropShadow = true;
    mTextObject.mTextColour = mpLanguageManager->GetCurrentLanguage() == 16
        ? rw::RGBA(255, 180, 0, 255) : rw::RGBA(255, 255, 255, 255); //82F25BA8/82F25BA4
    mTextObject.mv2TopLeft.x = -1280.0f; mTextObject.mv2TopLeft.y = -0.5f;
    mTextObject.mv2BottomRight.x = 1280.0f; mTextObject.mv2BottomRight.y = 720.0f; //82FB35C0, CRT82C51BE4
    mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;

    CgsGraphics::Camera& lrCamera = lpImRenderers->mCamera;
    const f32 lfNearClipPlane = lrCamera.GetNearClipPlane(); //ARTIST camera+15C (DWARF BrnAboveCarRenderer.cpp:1033)
    lrCamera.SetNearClipPlane(lfNearClipPlane * 1.1f); // 0x82F257E4
    CGS_ASSERT_AT((maBankingScores.GetCount() != CgsContainers::Array<BankingScore,6>::KI_UNCONSTRUCTED),
               "Array used before Construct/Clear was called", CGS_ARTIST_FILE_CGSARRAY_H, 336);
    u32 luCount = maBankingScores.GetLength();
    if (luCount)
    {
        CgsGraphics::Im2dRenderBuffer* lpIm2d = lpImRenderers->mpIm2dRenderBuffer;
        lpIm2d->BeginRendering();
        lpIm2d->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone); //83010F3C
        lpIm2d->SetState(reinterpret_cast<const renderengine::BlendState*>(mpBlendState));
        lpIm2d->SetTexture(CgsGraphics::ImRendererBase::GetStateLibrary().mpTexture_White); //83010F58, real shared white raster
        CgsGraphics::Im2dTransform lTransform;
        lTransform.mOriginXYZ.Set(-1.0f, 1.0f, 0.0f, 0.0f);
        lTransform.mRightUp.Set(2.0f/1280.0f, 0.0f, 0.0f, -2.0f/720.0f);
        lTransform.mColourShift.Set(0.0f, 0.0f, 0.0f, 0.0f);
        lTransform.mColourScale.Set(1.0f, 1.0f, 1.0f, 1.0f);
        lpIm2d->SetTransform(lTransform); //raw VMX oracle pins all16 lanes
        mTextObject.mfFontHeight = 20.0f; //82F257C0 KF_SCORE_FONT_SIZE_2D
        mTextObject.mv2BottomRight.x = 1280.0f; mTextObject.mv2BottomRight.y = 720.0f;
        mTextObject.meAlignment = CgsGraphics::TextObject::E_ALIGNMENT_CENTER;

        for (u32 luIndex = 0; luIndex < luCount; ++luIndex)
        {
            BankingScore& lrScore = maBankingScores.GetItem(luIndex);
            const f32 lfTargetX = lrScore.mbIsRoadRageTimeExtension
                ? -620.0f : KF_SCORE_BANKING_SHOWTIME_TARGET_X; //82F257D4/82FB2E60
            const f32 lfTargetY = lrScore.mbIsRoadRageTimeExtension
                ? 200.0f : 140.0f; //82F257DC/82F257D8
            const f32 lfSpeed = lrScore.mbIsRoadRageTimeExtension
                ? 0.05f : 0.05f; //82F257CC/82F257C8; separate original constants
            const Vector3 lvWorld = lrScore.mv3OriginalWorldSpacePosition;
            // ARTIST compares abs XYZ with FLT_EPSILON; w is replaced with x.
            if (std::fabs(lvWorld.mV.x) > 1.1920928955078125e-7f ||
                std::fabs(lvWorld.mV.y) > 1.1920928955078125e-7f ||
                std::fabs(lvWorld.mV.z) > 1.1920928955078125e-7f)
            {
                Vector2& lvScreen = lrScore.mv2ScreenSpacePosition;
                if (BrnDirector::Camera::Utils::ProjectWorldSpacePointToScreen(
                        lrCamera.GetViewProjectionMatrix(), lvWorld, lvScreen) &&
                    lvScreen.mV.x >= -0.9f && lvScreen.mV.x <= 0.9f &&
                    lvScreen.mV.y >= -1.0f && lvScreen.mV.y <= 1.0f)
                {
                    lvScreen.mV.x *= 1280.0f;
                    // Separate vector operations in ARTIST: add, mul, mul, sub.
                    lvScreen.mV.y = ((lvScreen.mV.y + 1.0f) * 0.5f) * 720.0f - 10.0f;
                }
                else
                {
                    lvScreen.mV.x = lfTargetX;
                    lvScreen.mV.y = lfTargetY;
                }
                lrScore.mv3OriginalWorldSpacePosition.SetZero(); //83018100
            }

            CgsResource::CgsUtf8 lauText[32];
            if (lrScore.miComboBonus > 0)
            {
                mTextObject.mbMultiLine = 1;
                char lacAmount[32];
                char lacCombo[32];
                mpLanguageManager->FormatCurrencyString(
                    reinterpret_cast<CgsUnicode::CgsUtf8*>(lacAmount), lrScore.miBaseScore + lrScore.miComboBonus, 32);
                CgsCore::SnPrintf(lacCombo, 32, "%d", lrScore.miComboBonus / 1000); //82F257E8
                lacCombo[31] = 0;
                const CgsResource::CgsUtf8* lpFormat = mpLanguageManager->FindString("SHOWTIME_COMBO"); //82F257F0
                CgsUnicode::UnicodeBuffer lCombo;
                CgsUnicode::UnicodeBuffer lAmount;
                lCombo.Convert(reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacCombo));
                lAmount.Convert(reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacAmount));
                const CgsUnicode::CgsUtf8* lapArgs[2] = {lCombo.GetBuffer(), lAmount.GetBuffer()};
                CgsUnicode::_Print(lauText, lpFormat, 32, lapArgs, 2);
            }
            else if (lrScore.mbIsRoadRageTimeExtension)
            {
                char lacSeconds[32];
                CgsCore::SnPrintf(lacSeconds, 32, "%d", lrScore.miBaseScore);
                lacSeconds[31] = 0;
                const CgsResource::CgsUtf8* lpFormat = mpLanguageManager->FindString("TIME_EXTENSION_SECONDS"); //82F257F4
                CgsUnicode::UnicodeBuffer lSeconds;
                lSeconds.Convert(reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacSeconds));
                const CgsUnicode::CgsUtf8* lapArgs[1] = {lSeconds.GetBuffer()};
                CgsUnicode::_Print(lauText, lpFormat, 32, lapArgs, 1);
            }
            else
            {
                mpLanguageManager->FormatCurrencyString(
                    lauText, lrScore.miBaseScore, 32);
            }

            const f32 lfDeltaX = lfTargetX - lrScore.mv2ScreenSpacePosition.mV.x;
            const f32 lfDeltaY = lfTargetY - lrScore.mv2ScreenSpacePosition.mV.y;
            mTextObject.mpUtf8String = lauText;
            // fmuls x*x then fmadds y*y+x*x; fsel clamps include unordered FP.
            const Vector4 y(lfDeltaY, lfDeltaY, lfDeltaY, lfDeltaY);
            const f32 xx = lfDeltaX * lfDeltaX;
            const Vector4 x2(xx, xx, xx, xx);
            const f32 lfDistanceSquared = Vector4(__vmaddfp(y.mV, y.mV, x2.mV)).GetX().GetFloat();
            f32 lfFade = lfDistanceSquared / (90.0f*90.0f); //82F257E0
            lfFade = -lfFade >= 0.0f ? 0.0f : lfFade;
            lfFade = 1.0f-lfFade >= 0.0f ? lfFade : 1.0f;
            const u8 luAlpha = static_cast<u8>(lfFade * 255.0f); //82010C20, fctidz
            if (mTextObject.mbAutosize) mTextObject.CalculateAutosizing();
            mTextObject.mv2TopLeft.x = lrScore.mv2ScreenSpacePosition.mV.x; mTextObject.mv2TopLeft.y = lrScore.mv2ScreenSpacePosition.mV.y;
            mTextObject.mfStringWidth = mTextObject.mpFont->GetStringWidth(mTextObject.mpUtf8String);
            if (mTextObject.mbAutosize) mTextObject.CalculateAutosizing();
            mTextObject.mTextColour.SetAlpha(luAlpha);

            mpTextRenderer->RenderString(lpIm2d, mTextObject);
            mTextObject.mbMultiLine = 0;
            // bgt tests: unordered deltas follow the erase branch in ARTIST.
            if (!(std::fabs(lfDeltaX) > 5.0f) && !(std::fabs(lfDeltaY) > 5.0f)) //82F257C4
            {
                maBankingScores.EraseFast(luIndex);
                --luIndex;
                --luCount;
            }
            else
            {
                const f32 lfStepX = lfDeltaX * lfSpeed;
                const f32 lfStepY = lfDeltaY * lfSpeed;
                lrScore.mv2ScreenSpacePosition.mV.x += lfStepX;
                lrScore.mv2ScreenSpacePosition.mV.y += lfStepY;
            }
        }
        lpIm2d->EndRendering();
    }
    mTextObject.mpFont = lpSavedFont;
    mTextObject.mbDropShadow = false;
    lrCamera.SetNearClipPlane(lfNearClipPlane);
}

}

#undef CGS_ARTIST_FILE_CGSARRAY_H
