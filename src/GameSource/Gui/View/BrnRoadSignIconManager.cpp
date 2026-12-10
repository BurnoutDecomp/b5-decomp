#include "GameSource/Gui/View/BrnRoadSignIconManager.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // the BRN_MAPICON_DIAG witness
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"           // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"               // CgsIDCompress
#include "GameShared/GameClasses/Core/CgsStringUtils.h"      // CgsCore::SPrintf
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"          // CgsGui::GuiEventWrapper (the 562 record)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"   // StateInterface::GetOutputEventQueue
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptObjectController.h" // CgsGui::ObjectController
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // VariableEventQueue::AddEvent
#include "GameSource/Gui/BrnGuiCache.h"                      // GuiCache::IsHighDefinition / GetActiveRoadRuleScoringMode
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"              // GuiEventRoadSignIconStatus / GuiEventRoadRuleBatchDataResponse
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"            // MapTransform::WorldToDevice
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/SatNav/BrnRoadSignIconManager.cpp"
#include <cstdlib>   // getenv (BRN_MAPICON_DIAG)

// BrnGui::RoadSignIcon / BrnGui::RoadSignIconManager (the asserts name the original home,
// GameSource/Gui/SatNav/BrnRoadSignIconManager.cpp). Every body follows the console asm; the
// asserts are the console's own strings and, as on the console, none of them gates.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/SatNav/BrnRoadSignIconManager.cpp".

namespace BrnGui
{
namespace
{
    const s32 KI_MAPICON_DIAG_MAX_LINES = 8;

    // The output GUI-event channel (the AddEvent channel OutputGuiEvent posts on).
    const s32 KI_CHANNEL_GUI_EVENT_OUT = 40;
}

    // ================================ RoadSignIcon ================================

    const char* RoadSignIcon::KAPC_SIGN_COLOURS[RoadSignIcon::E_SIGN_COLOUR_COUNT] =
    {
        "Green",    // E_SIGN_COLOUR_GREEN
        "Red",      // E_SIGN_COLOUR_RED
        "Silver",   // E_SIGN_COLOUR_SILVER
        "Gold",     // E_SIGN_COLOUR_GOLD
    };
    const char* RoadSignIcon::mpRoadPrefix      = "RD_";
    const char* RoadSignIcon::mpShowSign        = "ShowPost";
    const char* RoadSignIcon::mpTrue            = "true";
    const char* RoadSignIcon::mpFalse           = "false";
    const char* RoadSignIcon::mpacRoadFrameName = "SignName";
    const char* RoadSignIcon::mpacRoadColour    = "colour";

    // The component construct, then the sign defaults in the console's store order.
    void RoadSignIcon::Construct(const char* lacName, CgsGui::StateInterface* lpStateInterface,
                                 const char* lpacParentName, bool lbCommunicateWithApt)
    {
        CGS_ASSERT_AT(lacName != 0, "lacName", CGS_ARTIST_FILE, 73 /* ARTIST 0x824F51B4 */);                     // assert line 73
        CGS_ASSERT_AT(lpStateInterface != 0, "lpStateInterface", CGS_ARTIST_FILE, 74 /* ARTIST 0x824F51D8 */);   // assert line 74

        CgsGui::GuiComponent::Construct(lacName, lpStateInterface, lpacParentName);

        mbCommunicateWithApt = lbCommunicateWithApt;
        mRoadId              = 0;
        mv2WorldPos.SetZero();
        meSignColour         = E_SIGN_COLOUR_GREEN;
        meIconType           = E_ICON_TYPE_COUNT;
        mbSignVisible        = false;
        mbOfflineTimeRuled   = false;
        mbOfflineCrashRuled  = false;
        mbOnlineTimeRuled    = false;
        mbOnlineCrashRuled   = false;
    }

    void RoadSignIcon::SetIcon(ERoadIcon leIcon, const Vector2* lpv2WorldPos, EIconType leIconType,
                               CgsID lRoadId)
    {
        CGS_ASSERT_AT(leIcon >= 0 && leIcon < E_ROADICON_COUNT,
                   "leIcon >= 0 && leIcon < E_ROADICON_COUNT", CGS_ARTIST_FILE, 182);   // assert line 182

        mv2WorldPos.mV.x = lpv2WorldPos->mV.x;
        mv2WorldPos.mV.y = lpv2WorldPos->mV.y;
        mv2WorldPos.mV.z = lpv2WorldPos->mV.z;
        mv2WorldPos.mV.w = lpv2WorldPos->mV.w;
        meIconType         = leIconType;
        mRoadId            = lRoadId;
    }

    // Drive "_visible" only on a change, and only when this sign talks to apt.
    void RoadSignIcon::SetVisible(bool lbVisible)
    {
        if (lbVisible != mbSignVisible)
        {
            if (mbCommunicateWithApt == true)
            {
                // One call per arm (ARTIST 0x824F5238 hoists r6 and cross-jumps the call).
                if (lbVisible == true)
                    AddOutputAptViewState("_visible", "true", true);
                else
                    AddOutputAptViewState("_visible", "false", true);
            }
            mbSignVisible = lbVisible;
        }
    }

    // "RD_<road id>" is the sign's frame label for that road.
    void RoadSignIcon::DisplayRoad(ERoadIcon leIcon, bool lbShowPost)
    {
        // ARTIST 0x82502A88 (DWARF h:242; the export carries no name): a signed range test (`cmpwi 0 ; blt`,
        // `cmpwi 0x40 ; blt`) over a streamed plain message at line 203 (li r5,0xCB).
        CGS_ASSERT_STREAM_AT(leIcon >= 0 && leIcon < E_ROADICON_COUNT,
                   "Unable to find a valid icon name", CGS_ARTIST_FILE, 203);

        char lacRoadName[32];
        CgsCore::SPrintf(lacRoadName, sizeof(lacRoadName), "%s%s", mpRoadPrefix,
                         KAPC_ROADICON_FRAME_NAMES[leIcon]);
        DisplayRoad(lacRoadName, lbShowPost);
    }

    void RoadSignIcon::DisplayRoad(const char* lpcRoadName, bool lbShowPost)
    {
        CGS_ASSERT_AT(lpcRoadName != 0, "NULL != lpcRoadName", CGS_ARTIST_FILE, 224 /* ARTIST 0x824FB120 */);
        CGS_ASSERT_AT('\0' != lpcRoadName[0], "'\\0' != lpcRoadName[0]", CGS_ARTIST_FILE, 225 /* ARTIST 0x824FB148 */);

        if (mbCommunicateWithApt == true)
        {
            AddOutputAptViewState(mpacRoadFrameName, lpcRoadName, false);
        }
        if (mbCommunicateWithApt == true)
        {
            AddOutputAptViewState(mpShowSign, lbShowPost ? mpTrue : mpFalse, false);
        }
        SetVisible(true);
    }

    // A linear search of the 64 icon names; the console open-codes the strcmp.
    ERoadIcon RoadSignIcon::FindRoadFromName(const char* lpIconName)
    {
        CGS_ASSERT_AT(lpIconName != 0, "lpIconName", CGS_ARTIST_FILE, 334);   // assert line 334

        s32 liIcon = 0;
        for (; liIcon < E_ROADICON_COUNT; ++liIcon)
        {
            const char* lpcName = KAPC_ROADICON_FRAME_NAMES[liIcon];
            const char* lpcFind = lpIconName;
            s32 liDelta = 0;
            for (;;)
            {
                liDelta = static_cast<s32>(*lpcFind) - static_cast<s32>(*lpcName);
                if (*lpcFind == 0 || liDelta != 0)
                    break;
                ++lpcFind;
                ++lpcName;
            }
            if (liDelta == 0)
                break;
        }

        CGS_ASSERT_AT(liIcon < E_ROADICON_COUNT,
                   "Unable to find a valid icon name ( looking for ", CGS_ARTIST_FILE, 346);   // assert line 346

        return static_cast<ERoadIcon>(liIcon);
    }

    // The two lanes go to apt as "%3.3f" strings.
    void RoadSignIcon::SetScreenPosition(Vector2 lv2ScreenPos)
    {
        if (mbCommunicateWithApt == true)
        {
            char lacValue[32];
            CgsCore::SPrintf(lacValue, sizeof(lacValue), "%3.3f", static_cast<double>(lv2ScreenPos.mV.x));
            AddOutputAptViewState("_x", lacValue, true);
            CgsCore::SPrintf(lacValue, sizeof(lacValue), "%3.3f", static_cast<double>(lv2ScreenPos.mV.y));
            AddOutputAptViewState("_y", lacValue, true);
        }
    }

    // The colour is stored even when it trips the range assert.
    void RoadSignIcon::SetColour(ESignColour leColour)
    {
        CGS_ASSERT_AT(static_cast<u32>(leColour) < static_cast<u32>(E_SIGN_COLOUR_COUNT),
                   "Invalid colour (", CGS_ARTIST_FILE, 313);   // assert line 313

        meSignColour = leColour;
        if (mbCommunicateWithApt == true)
        {
            AddOutputAptViewState(mpacRoadColour, KAPC_SIGN_COLOURS[leColour], false);
        }
    }

    void RoadSignIcon::SetScale(Vector2 lv2Scale)
    {
        if (mbCommunicateWithApt == true)
        {
            char lacValue[32];
            CgsCore::SPrintf(lacValue, sizeof(lacValue), "%3.3f", static_cast<double>(lv2Scale.mV.x));
            AddOutputAptViewState("_xscale", lacValue, true);
            CgsCore::SPrintf(lacValue, sizeof(lacValue), "%3.3f", static_cast<double>(lv2Scale.mV.y));
            AddOutputAptViewState("_yscale", lacValue, true);
        }
    }

    // ============================= RoadSignIconManager =============================

    // KF_ZOOM_RANGE is not stored in the image: Update multiplies by its folded reciprocal
    // (1.6666666f, bits 0x3FD55555 == 1.0f / 0.6f), and KF_ZOOM_ADJUST's stored bits
    // (0x3ECCCCCC) are exactly 1.0f - 0.6f. FLAG: which of the two 30/55 pairs is the
    // VIEW_LERP pair and which the SCALE_FACTOR pair is inferred from Update's locals (the lerp
    // result is lfScaleLerp, the clamped value lfScaleFactor); the values are the image's.
    const f32 RoadSignIconManager::KF_ZOOM_RANGE       = 0.6f;
    const f32 RoadSignIconManager::KF_ZOOM_ADJUST      = 0.39999998f;
    const f32 RoadSignIconManager::KF_MIN_SCALE_FACTOR = 30.0f;
    const f32 RoadSignIconManager::KF_MAX_SCALE_FACTOR = 55.0f;
    const f32 RoadSignIconManager::KF_MIN_VIEW_LERP    = 30.0f;
    const f32 RoadSignIconManager::KF_MAX_VIEW_LERP    = 55.0f;
    f32       RoadSignIconManager::KF_SD_MIN_SCALE_FACTOR = 30.0f;
    f32       RoadSignIconManager::KF_SD_MAX_SCALE_FACTOR = 85.0f;
    // The console's static initialiser copies these two from the SD scale pair at startup.
    f32       RoadSignIconManager::KF_SD_MIN_VIEW_LERP    = RoadSignIconManager::KF_SD_MIN_SCALE_FACTOR;
    f32       RoadSignIconManager::KF_SD_MAX_VIEW_LERP    = RoadSignIconManager::KF_SD_MAX_SCALE_FACTOR;

    // mbComponentVisible is left alone, as the console leaves it.
    void RoadSignIconManager::Construct()
    {
        for (u32 luIcon = 0; luIcon < KU_NUM_SIGN_ICONS; ++luIcon)
        {
            mapObjectController[luIcon] = 0;
        }
        mpGuiCache         = 0;
        mbIconsTransformed = false;
        mpStateInterface   = 0;
        meRoadRuleType     = 0;
        mfZoomFactor       = 1.0f;
    }

    // One sign per icon name, each wrapped in a freshly allocated apt ObjectController.
    void RoadSignIconManager::Prepare(CgsGui::StateInterface* lpStateInterface, GuiCache* lpGuiCache)
    {
        CGS_ASSERT_AT(lpStateInterface != 0, "lpStateInterface", CGS_ARTIST_FILE, 382);   // assert line 382
        CGS_ASSERT_AT(lpGuiCache != 0, "lpGuiCache", CGS_ARTIST_FILE, 383);               // assert line 383

        // The index is a signed int bounded by the ERoadIcon count: ARTIST walks the name table by pointer and ends
        // on a signed `cmpw` against names + 0x100 (0x824F569C), where a u32 index and bound count down with `cmplwi`.
        // SetControlledObject is the header-inline member whose out-of-line copy ARTIST calls at 0x824F5680.
        for (s32 liIcon = 0; liIcon < E_ROADICON_COUNT; ++liIcon)
        {
            mIcons[liIcon].Construct(KAPC_ROADICON_FRAME_NAMES[liIcon], lpStateInterface, 0, false);

            CgsGui::ObjectController* lpController = new CgsGui::ObjectController();
            CGS_ASSERT_STREAM_AT(lpController != 0,
    "Unable to allocate space for the ObjectController in the Apt cache", CGS_ARTIST_FILE, 391);   // assert line 391
            mapObjectController[liIcon] = lpController;
            lpController->SetControlledObject(&mIcons[liIcon]);
            lpController->Register();
        }

        mpGuiCache         = lpGuiCache;
        mpStateInterface   = lpStateInterface;
        mbIconsTransformed = false;
        mbComponentVisible = false;

    }

    // The controllers are unregistered and dropped; the console never deletes them here.
    void RoadSignIconManager::ReleaseResources()
    {
        for (u32 luIcon = 0; luIcon < KU_NUM_SIGN_ICONS; ++luIcon)
        {
            if (mapObjectController[luIcon] != 0)
            {
                mapObjectController[luIcon]->UnRegister();
                mapObjectController[luIcon] = 0;
            }
        }
    }

    // The zoom-driven sign scale, then per sign: screen position, scale, and the road-rule
    // colour for the current scoring mode; finally the bank goes to the renderer.
    void RoadSignIconManager::Update()
    {
        // Every clamp below is the console's fsel pair: the lower bound wins when the value is
        // at or below it, the upper bound when the value is above it or unordered.
        f32 lZoomProp = (mfZoomFactor - KF_ZOOM_ADJUST) * (1.0f / KF_ZOOM_RANGE);
        if (lZoomProp <= 0.0f)
            lZoomProp = 0.0f;
        if (!(lZoomProp <= 1.0f))
            lZoomProp = 1.0f;

        f32 lfMinViewLerp;
        f32 lfMaxViewLerp;
        f32 lfMinScaleFactor;
        f32 lfMaxScaleFactor;
        if (mpGuiCache->IsHighDefinition())
        {
            lfMinViewLerp    = KF_MIN_VIEW_LERP;
            lfMaxViewLerp    = KF_MAX_VIEW_LERP;
            lfMinScaleFactor = KF_MIN_SCALE_FACTOR;
            lfMaxScaleFactor = KF_MAX_SCALE_FACTOR;
        }
        else
        {
            lfMinViewLerp    = KF_SD_MIN_VIEW_LERP;
            lfMaxViewLerp    = KF_SD_MAX_VIEW_LERP;
            lfMinScaleFactor = KF_SD_MIN_SCALE_FACTOR;
            lfMaxScaleFactor = KF_SD_MAX_SCALE_FACTOR;
        }

        const f32 lfScaleLerp = lfMinViewLerp + (lfMaxViewLerp - lfMinViewLerp) * lZoomProp;

        f32 lfScaleFactor = lfScaleLerp;
        if (lfScaleFactor <= lfMinScaleFactor)
            lfScaleFactor = lfMinScaleFactor;
        if (!(lfScaleFactor <= lfMaxScaleFactor))
            lfScaleFactor = lfMaxScaleFactor;

        Vector2 lv2ScaleFactor;
        lv2ScaleFactor.mV.x = lfScaleFactor;
        lv2ScaleFactor.mV.y = lfScaleFactor;
        lv2ScaleFactor.mV.z = 0.0f;
        lv2ScaleFactor.mV.w = 0.0f;

        for (u32 luIndex = 0; luIndex < KU_NUM_SIGN_ICONS; ++luIndex)
        {
            RoadSignIcon* lpIcon = &mIcons[luIndex];

            // The 2D world lane unflattened to {x, 0, z}.
            Vector3 lv3World;
            lv3World.mV.x = lpIcon->mv2WorldPos.mV.x;
            lv3World.mV.y = 0.0f;
            lv3World.mV.z = lpIcon->mv2WorldPos.mV.y;
            lv3World.mV.w = 0.0f;
            const Vector2 lv2ScreenPos = MapTransform::WorldToDevice(lv3World, false);
            lpIcon->SetScreenPosition(lv2ScreenPos);
            lpIcon->SetScale(lv2ScaleFactor);

            bool lbTimeRuled;
            bool lbCrashRuled;
            if (mpGuiCache->GetActiveRoadRuleScoringMode() == 0)   // E_ROAD_PANEL_MODE_OFFLINE
            {
                lbTimeRuled  = lpIcon->mbOfflineTimeRuled;
                lbCrashRuled = lpIcon->mbOfflineCrashRuled;
            }
            else
            {
                CGS_ASSERT_AT(mpGuiCache->GetActiveRoadRuleScoringMode() == 1,
                           "mpGuiCache->GetActiveRoadRuleScoringMode() == "
                           "GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_ONLINE", CGS_ARTIST_FILE, 477);   // assert line 477
                lbTimeRuled  = lpIcon->mbOnlineTimeRuled;
                lbCrashRuled = lpIcon->mbOnlineCrashRuled;
            }

            // Both rules held: gold. One held: silver when it is the rule being shown, red
            // otherwise. Neither: red. (Score type 0 is time, 1 crash.)
            if (lbTimeRuled && lbCrashRuled)
            {
                lpIcon->meSignColour = RoadSignIcon::E_SIGN_COLOUR_GOLD;
            }
            else if (lbTimeRuled)
            {
                lpIcon->meSignColour = (meRoadRuleType == 0) ? RoadSignIcon::E_SIGN_COLOUR_SILVER
                                                             : RoadSignIcon::E_SIGN_COLOUR_RED;
            }
            else if (lbCrashRuled)
            {
                lpIcon->meSignColour = (meRoadRuleType == 1) ? RoadSignIcon::E_SIGN_COLOUR_SILVER
                                                             : RoadSignIcon::E_SIGN_COLOUR_RED;
            }
            else
            {
                lpIcon->meSignColour = RoadSignIcon::E_SIGN_COLOUR_RED;
            }
            lpIcon->SetColour(lpIcon->meSignColour);
        }

        if (mpStateInterface != 0)
        {
            // Console record {8, 562, 12, &mIcons[0], lfScaleFactor * 0.01f}, 20 bytes on
            // channel 40; the host wrapper carries its own size and payload offset.
            GuiEventRoadSignIconStatus lRoadSignStatus;
            lRoadSignStatus.mpRoadSignIcons = &mIcons[0];
            lRoadSignStatus.mfScaleFactor   = lfScaleFactor * 0.01f;

            mpStateInterface->OutputGuiEvent(lRoadSignStatus);

        }
    }

    // Per road in the batch: find its sign by the decimal road id and copy the four ruled
    // flags. FindRoadFromName reads no member, so the console calls it on the pool base; a
    // road with no sign is asserted there and its index (64) is used unchecked, as on the
    // console.
    void RoadSignIconManager::SetRoadRuleBatchData(const GuiEventRoadRuleBatchDataResponse* lpRoadRules)
    {
        CGS_ASSERT_AT(lpRoadRules != 0,
            "lpRoadRules", CGS_ARTIST_FILE, 677 /* ARTIST 0x824F5844 */);   // assert line 677

        for (s32 liRoadRuleIndex = 0; liRoadRuleIndex < lpRoadRules->miRoadCount; ++liRoadRuleIndex)
        {
            CGS_ASSERT_AT(lpRoadRules->maRoadIds[liRoadRuleIndex] != 0,
                "lpRoadRules->maRoadIds[ liRoadRuleIndex ] != kCGSID_NULL",
                    CGS_ARTIST_FILE, 683 /* ARTIST 0x824F5894 */);   // assert line 683


            char lacRoadNameString[32];
            CgsCore::SPrintf(lacRoadNameString, 31, "%llu",
                             static_cast<unsigned long long>(lpRoadRules->maRoadIds[liRoadRuleIndex]));
            lacRoadNameString[31] = '\0';

            const ERoadIcon leRoadIcon = mIcons[0].FindRoadFromName(lacRoadNameString);

            RoadSignIcon& lrIcon = mIcons[leRoadIcon];
            lrIcon.mbOfflineTimeRuled  = lpRoadRules->mabPlayerBeatenOfflineTime[liRoadRuleIndex];
            lrIcon.mbOfflineCrashRuled = lpRoadRules->mabPlayerBeatenOfflineCrash[liRoadRuleIndex];
            lrIcon.mbOnlineTimeRuled   = lpRoadRules->mabPlayerBeatenOnlineTime[liRoadRuleIndex];
            lrIcon.mbOnlineCrashRuled  = lpRoadRules->mabPlayerBeatenOnlineCrash[liRoadRuleIndex];
        }
    }

    // Skipped entirely when the value already matches the master flag; each sign's own flag
    // (and, for apt-bound signs, its "_visible" state) only on a change.
    void RoadSignIconManager::SetSignsVisible(bool lbVisible)
    {
        if (lbVisible == mbComponentVisible)
            return;

        for (u32 luIcon = 0; luIcon < KU_NUM_SIGN_ICONS; ++luIcon)
        {
            mIcons[luIcon].SetVisible(lbVisible);   // inlined in ARTIST 0x824F5778
        }

        mbComponentVisible = lbVisible;
    }

    // Bind every sign to its apt object. The first pass reads each sign's authored stage
    // position off its controller and maps it into the world rect; later
    // passes keep the position already stored. Every sign then gets its road id, its "RD_"
    // artwork with the post shown, and is made visible.
    void RoadSignIconManager::SetupComponent()
    {
        // The stage rect the apt positions are authored in: ARTIST stores 0.0f (0x82001CC0) into the first two
        // lanes and 2048.0f (0x8207583C) into the last two (0x8250AEC0..0x8250AEE4), then loads the four as a
        // vector (0x8250AF04). The tree held other values here and left the first lane unwritten.
        Vector4 lv4StageRect(0.0f, 0.0f, 2048.0f, 2048.0f);

        for (s32 liIndex = 0; liIndex < GetNumIcons(); ++liIndex)
        {
            RoadSignIcon&             lrIcon       = mIcons[liIndex];
            CgsGui::ObjectController* lpController = mapObjectController[liIndex];
            const CgsID               lRoadId      = CgsIDCompress(lrIcon.GetName());

            Vector2 lv2WorldPos;
            if (mbIconsTransformed)
            {
                lv2WorldPos.mV.x = lrIcon.mv2WorldPos.mV.x;
                lv2WorldPos.mV.y = lrIcon.mv2WorldPos.mV.y;
                lv2WorldPos.mV.z = lrIcon.mv2WorldPos.mV.z;
                lv2WorldPos.mV.w = lrIcon.mv2WorldPos.mV.w;
            }
            else
            {
                lv2WorldPos = MapTransform::Transform(lpController->GetPos(), lv4StageRect,
                                                      MapTransform::GetWorldRect());
            }

            const ERoadIcon leIcon = static_cast<ERoadIcon>(liIndex);
            lrIcon.SetIcon(leIcon, &lv2WorldPos, RoadSignIcon::E_ICON_TYPE_A, lRoadId);
            lrIcon.DisplayRoad(leIcon, true);
            lpController->SetObjectVariableBoolean("_visible", true);
        }

        mbComponentVisible = true;
        mbIconsTransformed = true;

    }

    // Register the 64 sign names as expected screen components and queue each controller to
    // attach to its apt object on ONLOAD. The controlled list is cleared first.
    void RoadSignIconManager::AppendExpectedComponents()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 538);   // assert line 538

        mpGuiCache->ClearExpectedControlledAptComponentList();

        for (s32 liIndex = 0; liIndex < GetNumIcons(); ++liIndex)
        {
            CGS_ASSERT_AT(mapObjectController[liIndex] != 0,
                       "mapObjectController[liIndex]", CGS_ARTIST_FILE, 545);   // assert line 545

            // DWARF lists only liIndex (cpp:542): the name is read through the accessor at both calls.
            mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mIcons[liIndex].GetName());
            mpGuiCache->AppendExpectedControlledAptComponent(mIcons[liIndex].GetName(), mapObjectController[liIndex]);
        }
    }

    // The sign component's own name buffer.
    const char* RoadSignIconManager::GetIconNameAtIndex(s32 liIndex) const
    {
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < GetNumIcons(), "Invalid index", CGS_ARTIST_FILE, 586);   // assert line 586

        return mIcons[liIndex].GetName();
    }

    // Every sign's world lane unflattened to {x, 0, z} and taken to device space; the count
    // is the literal 64 the console stores.
    void RoadSignIconManager::GetRoadSignIconPositions(Vector2* lpav2Positions,
                                                       s32* lpiNumIcons) const
    {
        CGS_ASSERT_AT(lpiNumIcons != 0, "lpiNumIcons", CGS_ARTIST_FILE, 564);   // assert line 564

        for (u32 luIcon = 0; luIcon < KU_NUM_SIGN_ICONS; ++luIcon)
        {
            const Vector2& lv4Lane = mIcons[luIcon].mv2WorldPos;

            Vector3 lv3World;
            lv3World.mV.x = lv4Lane.mV.x;
            lv3World.mV.y = 0.0f;
            lv3World.mV.z = lv4Lane.mV.y;
            lv3World.mV.w = 0.0f;

            lpav2Positions[luIcon] = MapTransform::WorldToDevice(lv3World, false);
        }

        *lpiNumIcons = static_cast<s32>(KU_NUM_SIGN_ICONS);
    }

    // A change-guarded single store.
    void RoadSignIconManager::SetRoadIconFilter(s32 leRoadRuleType)
    {
        if (meRoadRuleType != leRoadRuleType)
        {
            meRoadRuleType = leRoadRuleType;
        }
    }

}
