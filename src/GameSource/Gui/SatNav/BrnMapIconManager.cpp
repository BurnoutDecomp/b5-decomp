#include "GameSource/Gui/BrnGuiWorldDataController.h"
#include <float.h>
#include <cstddef>   // offsetof (the 561 wrapper header)
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"
#include "SharedClasses/Progression/BrnRace.h"
// BrnMapIconManager.cpp
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The BrnGui::MapIconManager members the
// X360 ARTIST build emits as out-of-line functions in this slice:
//   MapIconManager (ctor)            @ 0x827DF138  -- bring the three icon pools up live
//   ResetOwnerParameter              @ 0x824EBF98  -- owner id back to E_OWNERID_INVALID
//   SetRoadRuleBatchData             @ 0x824B2F80  -- forward to the road-sign icon manager
//   GetNumRivalIcons                 @ 0x824F7B60  -- count rival/network/marked-man icons
//   GetDriveThroughOrJunkyardAtIndex @ 0x824FAC10  -- selection-index lookup over the cache
//   AddTeamToNetworkRivals           @ 0x824F4FF8  -- stamp network-rival icons with a team
//
// ⭐ H3b (2026-08-25) adds the owner/update surface the sat-nav component links against:
//   Construct         @ 0x824FA0F0    SetOwnerParameters @ 0x82520CE8
//   ReleaseResources  @ 0x82520C40    Update             @ 0x82525EF8
//   SetIconsVisible   @ 0x82525F18    UpdateSatNavInfo   @ 0x825023D0
//   UpdateSatNavParams@ 0x824F4458    IsActiveRival      @ 0x824FAE60
//   SetZoomFactor     (header inline, DWARF h:207)
// ⭐ H3c (2026-08-25): the SAT-NAV icon pass is LANDED -- the 16-element apt icon pool
// (mSatNavMapIcons, the FlaptIconComponent+SatNavMapIcon pairs), the SetOwnerParameters
// bind pass' sat-nav half, UpdateSatNavIcons @0x82522588 with its support surface
// (UpdateWorldIcons @0x82511C88 drive-through pass, CalculateAlpha @0x82502940,
// GetSatNavIconStateForRival @0x824FA320, IconDisplaySort @0x824F4508) and the
// UpdateSatNavInfo two-flag FIX (the player record now reaches the used set -- the
// yellow arrow).
//
// ⭐ F3 (2026-08-29) closes this class's link holes against the CrashNavMap mount and
// lands the CRASH-NAV pass. Bodied here:
//   SetupComponent      @0x825123C0    AppendExpectedAptComponents     @0x82502A80
//   GetSatNavIconPositions @0x8250A708 GetRivalIconAtIndex             @0x824FA7E0
//   GetRoadSignNameAtIndex @0x824FAA50 GetEventIDAtIndex               @0x824FAB38
//   GetDriveThroughAndJunkyardCount @0x824F4888
//   UpdateCrashNavIcons @0x825212C0 -- the 50-element crash-nav apt icon-pool drive,
//     committing through the newly-bodied CrashNavMapIcon::Update @0x8244F5D0.
// The pool itself (mCrashNavIcons) is modelled now; see the CrashNavMapIcon
// banner in BrnSatNavIcon.h for the element/0x90 split and its three X360 witnesses.
//
// All branch conditions and the compared constants come from the X360 asm/pseudocode; the
// game-mode and icon-type literals are resolved to their canonical enumerators (DecFIGS
// DWARF): EGameModeType (BrnGameStateSharedIO.h) and SatNavIconType (BrnGuiEventTypeDefs.h).
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/SatNav/BrnMapIconManager.cpp"
#define CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H "..\\..\\..\\GameSource\\Gui/BrnGuiEventTypeDefs.h"
#define CGS_ARTIST_FILE_BRNGUICACHE_H "..\\..\\..\\GameSource\\Gui/BrnGuiCache.h"
#include "rw/math/vpu/vector2_operation.h"
#include "GameSource/Gui/SatNav/BrnMapIconManager.h"
#include "GameSource/Gui/BrnGuiCache.h"               // BrnGui::GuiCache accessors (drive-throughs / team / mode)
#include "GameSource/Gui/BrnGuiPerfmons.h"             // GuiPerfmons::miMapIconMgrUpdate2 (ShouldDisplayLandmark)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // CgsDev::PerfMonCpu::StartMonitor / StopMonitor
#include "GameSource/GameState/BrnGameStateSharedIO.h" // BrnGameState::GameStateModuleIO::EGameModeType
#include "GameSource/BurnoutConstants.h"               // EActiveRaceCarIndex
#include "GameShared/GameClasses/Core/CgsID.h"               // native CgsIDConvertToString
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"          // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"      // [H3c] CgsCore::SPrintf (the icon-name pass)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Message::gxMessageFilterFlags / CgsDev::Log::gpDebugPrint
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // [H3c] StateInterface::GetAccessPointers
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"         // [H3c] GuiAccessPointers::GetFlaptManager
#include "GameSource/Gui/Flapt/BrnFlaptManager.h"            // [H3c] BrnFlapt::FlaptManager::GetFile
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"            // [H3c] BrnFlapt::FileRef
#include "GameSource/Gui/SatNav/BrnSatNavComponent.h"        // [H3c] the GuiPlayerInfo view (marked-man / rival heading)
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"            // MapTransform::GetZoomedWorldRect (the icon bounds test)
#include "GameSource/Gui/BrnGuiFreeburnChallengeManager.h"   // FreeburnChallengeManager (the challenge-icon pass)
#include "SharedClasses/DataLists/ChallengeListEntry.h"      // ChallengeListEntryAction locations
#include "SharedClasses/Trigger/BrnRegion.h"                 // BrnTrigger::BoxRegion (the challenge trigger box)
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h" // InGamePlayerStatusData (network-rival arm)

#include "GameSource/Gui/CustomRenderer/Renderers/BrnMainMapRenderer.h"   // MainMapRenderer::KU8_INACTIVE_ALPHA
#include "rw/core/stdc/util.h"            // rw::core::stdc::Min
#include <cmath>     // [H3c] sinf/cosf/sqrtf (the rival FOV cone / CalculateAlpha)
#include "SDKs/XboxMath/XMVectorACos.h"   // XboxMath::XMVectorACos (X360 0x821F0980), the FOV cone's arc-cosine
#include <cstdlib>   // [H3c] qsort (the IconDisplaySort pass)

// Asserts pass CGS_ARTIST_FILE below; ARTIST's reads "..\\..\\..\\GameSource\\Gui/SatNav/BrnMapIconManager.cpp".

namespace BrnGui
{
namespace
{
    // Game-mode constants the drive-through/junkyard filter branches on (DWARF:
    // BrnGameState::GameStateModuleIO::EGameModeType).
    typedef BrnGameState::GameStateModuleIO::EGameModeType EGameModeType;
    using BrnGameState::GameStateModuleIO::E_MODE_NONE;                 // -1
    using BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE;           //  3
    using BrnGameState::GameStateModuleIO::E_MODE_MARKED_MAN;          //  8
    using BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY; // 15

    // Icon-type constants (DWARF: GuiEventUpdateSatNav::SatNavIconType).
    typedef GuiEventUpdateSatNav::SatNavIconInfo SatNavIconInfo;
}

// ARTIST 0x8206F868. The last but one, 0x6C72D, is the starting body shop.
const CgsID MapIconManager::KA_HACKED_DRIVETHROUGH_IDS[15] =
{
    0x3797B, 0x37CBF, 0x3B01E, 0x3BFFF, 0x3D34C, 0x4704A, 0x476A9, 0x48A4A,
    0x4C3C8, 0x4D6F2, 0x4E090, 0x4E42F, 0x4F5B4, 0x6C72D, 0x476B9
};

// ARTIST 0x82FB51C0, filled by the start-up initializer 0x82C56600 from the pooled floats 0x8207A5FC..0x8207A660,
// 0x820137D4, 0x8206F3FC, 0x8200A034 and 0x8201BC80.
Vector3 MapIconManager::KAV_HACKED_DRIVETHROUGH_POSITIONS[15] =
{
    Vector3( 1320.0f,  0.0f, -1050.0f),    // 0x3797B
    Vector3( 1165.0f,  0.0f, -523.92f),    // 0x37CBF
    Vector3( 2907.29f, 0.0f, -1500.0f),    // 0x3B01E
    Vector3( 2421.14f, 0.0f,  320.0f),     // 0x3BFFF
    Vector3( 3000.0f,  0.0f, -2060.0f),    // 0x3D34C
    Vector3(-1049.0f,  0.0f, -1730.0f),    // 0x4704A
    Vector3( 1305.0f,  0.0f, -508.5f),     // 0x476A9
    Vector3( 1084.0f,  0.0f,  500.0f),     // 0x48A4A
    Vector3( 704.94f,  0.0f,  1315.0f),    // 0x4C3C8
    Vector3( 1125.0f,  0.0f,  260.0f),     // 0x4D6F2
    Vector3(-2483.65f, 0.0f, -364.65f),    // 0x4E090
    Vector3(-2730.0f,  0.0f, -2165.0f),    // 0x4E42F
    Vector3(-2775.0f,  0.0f, -1548.0f),    // 0x4F5B4
    Vector3( 3345.78f, 0.0f, -1712.68f),   // 0x6C72D
    Vector3(-896.84f,  0.0f, -25.0f)       // 0x476B9
};

// @ 0x827DF138
//   The X360 ctor walks each of the three icon pools and writes the per-element vtable
//   pointers (50 crash-nav icons @ stride 0x1F0 from +0x9A0, 16 sat-nav icons @ stride
//   0x60 from +0x6A80, and 64 road-sign-icon slots @ stride 0xC0 from +0x7090). In C++
//   those vtable writes are simply the pool members' own construction, so the manager's
//   constructor lets its members default-construct.
MapIconManager::MapIconManager()
{
}

// @ 0x824EBF98
//   Reset the owner id to invalid, emitting a debug trace when message logging is enabled.
void MapIconManager::ResetOwnerParameter()
{
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "MAPICONMANAGER: Resetting OwnerID to Invalid.\n";
    }

    mOwnerId = E_OWNERID_INVALID;   // X360 stores 0 at +0xAA00
}

// @ 0x824B2F80
//   Forward the road-rule batch response straight into the embedded road-sign icon manager
//   (the X360 reaches it at this+0x7090). The pointer is asserted non-null first.
void MapIconManager::SetRoadRuleBatchData(const GuiEventRoadRuleBatchDataResponse* lpRoadRules)
{
    CGS_ASSERT_AT(lpRoadRules != 0,
        "lpRoadRules",
            "..\\..\\..\\GameSource\\Gui/SatNav/BrnMapIconManager.h", 789 /* ARTIST 0x824B2FAC */);


    mRoadSignIconManager.SetRoadRuleBatchData(lpRoadRules);
}

// MapIconManager::GetNumRivalIcons (@ 0x824F7B60): header-inline in BrnMapIconManager.h (DWARF locals at h:728 / :729).

// @ 0x824F4FF8  (the network-rivals pass of UpdateSatNavIcons)
//   For every network-rival icon, look up the player's current online team for that icon's
//   active-race-car index and stamp the icon with it.
void MapIconManager::AddTeamToNetworkRivals()
{
    for (s32 liIndex = 0; liIndex < miNumUsedIcons; ++liIndex)
    {
        if (mSatNavIconInfo[liIndex].GetIconType() == SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL)
        {
            // The asserts are the callees' own: GetIconType (BrnGuiEventTypeDefs.h:1911 / :1912), GetCurrentOnlinePlayerTeam
            // (BrnGuiCache.h:3664 / :3665, ARTIST 0x824F50CC / 0x824F50EC) and SetPlayerTeam (:1929 / :1930).
            mSatNavIconInfo[liIndex].SetPlayerTeam(static_cast<BrnGameState::GameStateModuleIO::EPlayerTeam>(
                mpGuiCache->GetCurrentOnlinePlayerTeam(mSatNavIconInfo[liIndex].GetActiveRaceCarIndex())));
        }
    }
}

// @ 0x824FAC10
//   Return the drive-through / junkyard sat-nav icon that the map UI's selection sits on.
//   When rival selection is enabled the rival icons occupy the front of the selection list,
//   so the rival count is subtracted off the incoming index first. Hidden drive-throughs are
//   always skipped; in road-rage / marked-man the paint-shop entry is skipped, and outside a
//   live (or free-burn-lobby) game the junkyard entry is skipped.
const GuiEventUpdateSatNav::SatNavIconInfo* MapIconManager::GetDriveThroughOrJunkyardAtIndex(s32 liIndex) const
{
    s32 liDriveThroughIndex;
    s32 liIconIndex = liIndex;
    if (mbAllowRivalSelection)
    {
        liIconIndex = liIndex - GetNumRivalIcons();
    }

    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2668);

    bool lbIsMarkedManOrRoadRage =
        (mpGuiCache->GetGameMode() == E_MODE_ROAD_RAGE ||
         mpGuiCache->GetGameMode() == E_MODE_MARKED_MAN);

    for (liDriveThroughIndex = 0; liDriveThroughIndex < mpGuiCache->GetNumberOfDriveThroughs(); ++liDriveThroughIndex)
    {
        const SatNavIconInfo* lpDriveThroughInfo = mpGuiCache->GetDriveThrough(liDriveThroughIndex);

        if (!lpDriveThroughInfo->IsHiddenDriveThru() &&
            (!lbIsMarkedManOrRoadRage || lpDriveThroughInfo->GetIconType() != SatNavIconInfo::E_SATNAVICON_PAINT_SHOP))
        {
            if (mpGuiCache->IsInFreeburn() || lpDriveThroughInfo->GetIconType() != SatNavIconInfo::E_SATNAVICON_JUNKYARD)
            {
                if (liIconIndex == 0)
                {
                    return lpDriveThroughInfo;
                }
                --liIconIndex;
            }
        }
    }

    // Not found: the X360 fires an assert ("Unable to find drivethrough or junkyard at
    // index <liIndex>") and then leaves r3 = `this` (the manager pointer), i.e. it returns
    // the manager type-punned as a SatNavIconInfo*. The assert is fatal in dev builds; the
    // returned value is only reached in retail (asserts compiled out) and is effectively a
    // poisoned non-null. Reproduced faithfully (no offset arithmetic - a pun of `this`).
    CGS_FAIL_STREAM_AT("Unable to find drivethrough or junkyard at index " << liIndex, CGS_ARTIST_FILE, 2704);   // ARTIST 0x824FADA8..0x824FAE48
    return reinterpret_cast<const SatNavIconInfo*>(this);
}

// ===================== [F3 2026-08-29] the map-UI query surface =====================
// The seven link holes the S2 census measured against the CrashNavMap mount. Each is a
// real X360 out-of-line body, transcribed store-for-store; all seven were already
// DECLARED in the committed header, so nothing here is a new type.

// @ 0x825123C0 -- bind the apt components. The whole body is the road-sign forward,
// gated on mbUseRoadSigns (X360: `lbz r?, 0xA1B0(this); beq -> blr`).
void MapIconManager::SetupComponent()
{
    if (mbUseRoadSigns)   // +0xA1B0
    {
        mRoadSignIconManager.SetupComponent();
    }
}

// @ 0x82502A80 -- forward the expected-apt-component pass into the road-sign manager.
// The X360 body is an UNCONDITIONAL tail-call (no mbUseRoadSigns gate here, unlike
// SetupComponent above -- reproduced as the image has it, not "made consistent").
void MapIconManager::AppendExpectedAptComponents()
{
    mRoadSignIconManager.AppendExpectedComponents();
}

// @ 0x824F4888 -- how many drive-through / junkyard icons occupy the front of the
// selection-index space. Same filter chain as GetDriveThroughOrJunkyardAtIndex above
// (hidden skip, paint-shop skip in road-rage/marked-man, junkyard only in freeburn or
// the online free-burn lobby) -- this one just counts. The console re-loads the cache
// pointer and the mode each iteration; the mode re-read is kept because the loop body
// really does read it twice on the console.
s32 MapIconManager::GetDriveThroughAndJunkyardCount() const
{
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2720);   // :2720 (non-gating)

    s32 liDriveThroughCount = 0;
    s32 liIconIndex;

    bool lbIsMarkedManOrRoadRage = (mpGuiCache->GetGameMode() == E_MODE_ROAD_RAGE
                                  || mpGuiCache->GetGameMode() == E_MODE_MARKED_MAN);

    for (liIconIndex = 0; liIconIndex < mpGuiCache->GetNumberOfDriveThroughs(); ++liIconIndex)
    {
        const SatNavIconInfo* lpDriveThroughInfo = mpGuiCache->GetDriveThrough(liIconIndex);

        if (!lpDriveThroughInfo->IsHiddenDriveThru()
            && (!lbIsMarkedManOrRoadRage
                || lpDriveThroughInfo->GetIconType() != SatNavIconInfo::E_SATNAVICON_PAINT_SHOP))
        {
            if (mpGuiCache->IsInFreeburn()
                || lpDriveThroughInfo->GetIconType() != SatNavIconInfo::E_SATNAVICON_JUNKYARD)
            {
                ++liDriveThroughCount;
            }
        }
    }

    return liDriveThroughCount;
}

// @ 0x824FAA50 -- the interned component name of the road-sign icon at a map selection
// index (callers compare the returned pointer by identity). Rivals occupy the front of
// the selection space when rival selection is on, so their count comes off first.
const char* MapIconManager::GetRoadSignNameAtIndex(s32 liIndex) const
{
    CGS_ASSERT_AT(liIndex >= 0,
        "liIndex >= 0", CGS_ARTIST_FILE, 2591 /* ARTIST 0x824FAA7C */);                        // :2591 (non-gating)
    CGS_ASSERT_AT(mbUseRoadSigns == true,
        "mbUseRoadSigns == true", CGS_ARTIST_FILE, 2592 /* ARTIST 0x824FAAAC */);    // :2592 (non-gating)

    s32 liRoadSignIndex = liIndex;
    if (mbAllowRivalSelection)   // +0x7081
    {
        liRoadSignIndex -= GetNumRivalIcons();
    }

    CGS_ASSERT_AT(liRoadSignIndex >= 0,
        "liRoadSignIndex >= 0", CGS_ARTIST_FILE, 2601 /* ARTIST 0x824FAAE8 */);        // :2601 (non-gating)
    CGS_ASSERT_AT(liRoadSignIndex < mRoadSignIconManager.GetNumIcons(),
        "liRoadSignIndex < mRoadSignIconManager.GetNumIcons()",
            CGS_ARTIST_FILE, 2602 /* ARTIST 0x824FAB0C */);   // :2602 (non-gating)


    return mRoadSignIconManager.GetIconNameAtIndex(liRoadSignIndex);
}

// @ 0x824FAB38 -- the event id of the event icon at a map selection index. The index
// space in front of the event icons is: rivals (when selectable), then EITHER the 64
// road signs (when road signs are on) OR the drive-throughs/junkyards -- never both.
u32 MapIconManager::GetEventIDAtIndex(s32 liIndex) const
{
    CGS_ASSERT_AT(meEventIconDisplayType != GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT,
        "meEventIconDisplayType != GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT",
            CGS_ARTIST_FILE, 2618 /* ARTIST 0x824FAB70 */);

                                                                     // :2618 (non-gating)

    s32 liEventStartIndex = liIndex;

    if (mbAllowRivalSelection)   // +0x7081
    {
        liEventStartIndex -= GetNumRivalIcons();
    }

    if (mbUseRoadSigns)          // +0xA1B0
    {
        // X360 `subi 64` -- the whole road-sign pool always occupies the slice.
        liEventStartIndex -= static_cast<s32>(RoadSignIconManager::KU_NUM_SIGN_ICONS);
    }
    else if (mbAllowDriveThruSelection && !mbShowingOnlineRoute)   // +0x7080 / +0xAA1F
    {
        liEventStartIndex -= GetDriveThroughAndJunkyardCount();
    }

    return mEventIconManager.GetEventIDForIconIndex(liEventStartIndex);
}

// @ 0x824FA7E0 -- the rival icon at a map selection index. Walks the used set counting
// rival-family records (network rival / marked man / rival) and returns the liIndex'th.
const GuiEventUpdateSatNav::SatNavIconInfo* MapIconManager::GetRivalIconAtIndex(s32 liIndex)
{
    CGS_ASSERT_AT(mbAllowRivalSelection, "mbAllowRivalSelection", CGS_ARTIST_FILE, 2558);                 // :2558
    CGS_ASSERT_AT(liIndex >= 0, "liIndex >= 0", CGS_ARTIST_FILE, 2559);                                   // :2559
    CGS_ASSERT_AT(liIndex < GetNumRivalIcons(), "liIndex < GetNumRivalIcons()", CGS_ARTIST_FILE, 2560);   // :2560

    s32 liRivalIndex = 0;

    for (s32 liIconIndex = 0; liIconIndex < miNumUsedIcons; ++liIconIndex)
    {
        // IsRival inlined: ARTIST inlines its first GetIconType() (asserts 0x824FA8B8/0x824FA8D8 = h:1911/1912)
        // and calls the out-of-line copy (0x823A6B30) for the other two tests.
        if (IsRival(&mSatNavIconInfo[liIconIndex]))
        {
            if (liIndex == liRivalIndex)
            {
                return &mSatNavIconInfo[liIconIndex];
            }
            ++liRivalIndex;
        }
    }

    // The X360 builds "Failed to find a rival icon for index <n>." into the assert
    // message buffer, fires it, and returns r3 = 0.
    CGS_FAIL_STREAM_AT("Failed to find a rival icon for index " << liIndex << ".\n", CGS_ARTIST_FILE, 2576);   // ARTIST 0x824FA94C..0x824FAA3C, tail literal 0x8202D8D0 (non-gating)
    return 0;
}

// @ 0x8250A708 -- every on-screen icon position in device space, in the map cursor's
// snap-index order: rivals, road signs, drive-throughs/junkyards, event icons, then the
// local player last. Every transform is WorldToDevice with lbClamp = FALSE (the console
// passes r3 = 0 at all four sites) -- off-screen icons are NOT pulled to the edge here,
// unlike the icon-drawing passes, because these are snap targets.
void MapIconManager::GetSatNavIconPositions(Vector2* lpav2Positions, s32* lpiNumIcons)
{
    CGS_ASSERT_AT(lpiNumIcons != 0, "lpiNumIcons != NULL", "..\\..\\..\\GameSource\\Gui/SatNav/BrnMapIconManager.cpp", 2484 /* ARTIST 0x8250A744 */);   // :2484 (non-gating)
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", "..\\..\\..\\GameSource\\Gui/SatNav/BrnMapIconManager.cpp", 2485 /* ARTIST 0x8250A774 */);             // :2485 (non-gating)

    *lpiNumIcons = 0;

    // ---- rivals (only when they are selectable; they own the front of the space) ----
    if (mbAllowRivalSelection)   // +0x7081
    {
        s32 liNumRivals = 0;

        for (s32 liIcon = 0; liIcon < miNumUsedIcons; ++liIcon)
        {
            const SatNavIconInfo& lrIcon = mSatNavIconInfo[liIcon];
            if (IsRival(&lrIcon))
            {
                const Vector4& lv4Pos = lrIcon.GetPositionLane();
                const Vector3 lv3World(lv4Pos.mV);

                lpav2Positions[liNumRivals] = MapTransform::WorldToDevice(lv3World, false);
                ++liNumRivals;
            }
        }

        *lpiNumIcons += liNumRivals;
    }

    // ---- the 64 road signs ----
    if (mbUseRoadSigns)   // +0xA1B0
    {
        s32 liNumRoadSigns = 0;
        mRoadSignIconManager.GetRoadSignIconPositions(lpav2Positions + *lpiNumIcons,
                                                      &liNumRoadSigns);
        *lpiNumIcons += liNumRoadSigns;
    }

    // ---- the drive-throughs / junkyards ----
    if (mbAllowDriveThruSelection)   // +0x7080
    {
        if (!mbShowingOnlineRoute)   // +0xAA1F
        {
            // The console re-calls GetDriveThroughAndJunkyardCount as the loop bound on
            // every iteration; kept, because the count is derived from live cache state.
            for (s32 liDriveThrough = 0;
                 liDriveThrough < GetDriveThroughAndJunkyardCount();
                 ++liDriveThrough)
            {
                const SatNavIconInfo* lpIcon =
                    GetDriveThroughOrJunkyardAtIndex(liDriveThrough);

                const Vector4& lv4Pos = lpIcon->GetPositionLane();
                const Vector3 lv3World(lv4Pos.mV);

                lpav2Positions[*lpiNumIcons] = MapTransform::WorldToDevice(lv3World, false);
                ++(*lpiNumIcons);
            }
        }
    }

    // ---- the 2D event icons (already in device space; a straight copy) ----
    if (meEventIconDisplayType != GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT)
    {
        s32 liNumEventIcons = 0;
        mEventIconManager.GetEventIconPositions(lpav2Positions + *lpiNumIcons,
                                                &liNumEventIcons);
        *lpiNumIcons += liNumEventIcons;
    }

    // ---- the local player, last (the cache's world camera lane @+0x4AE0) ----
    if (mbAllowPlayerSelection)   // +0xA1B1
    {
        const Vector3& lv3World = mpGuiCache->GetPlayerInfo()->mv3PlayerCarPosition;

        lpav2Positions[*lpiNumIcons] = MapTransform::WorldToDevice(lv3World, false);
        ++(*lpiNumIcons);
    }
}

// ============================ H3b: the owner/update surface ============================

// @ 0x824FA0F0 -- bind the cache and reset the whole selection/flag surface. The X360
// also drives all 50 crash-nav icons invisible, then runs the two embedded managers'
// Construct (both inlined on the console: the event-icon table wipe and the road-sign
// controller/cache/zoom tail).
void MapIconManager::Construct(GuiCache* lpGuiCache)
{
    CGS_ASSERT_AT(lpGuiCache != 0, "lpGuiCache", CGS_ARTIST_FILE, 144 /* ARTIST 0x824FA124 */);   // BrnMapIconManager.cpp:144 (non-gating)
    mpGuiCache = lpGuiCache;

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "MAPICONMANAGER: Constructing. Setting OwnerID to Invalid.\n";
    }

    // Statement order: the PS3 line table (cpp:149..:203).
    mOwnerId             = E_OWNERID_INVALID;
    mpStateInterface     = 0;
    meIconSizeMode       = E_ICONSIZE_SMALL;
    meIconFilterMode     = E_ICONFILTER_ALL;
    mbIsDisplayingEventInfo = false;   // +0xAA18
    mi8CurrentEventIndex = 0;          // +0x998 (stb 0)
    miNumUsedIcons       = 0;
    miMaxNumberIcons     = 0;
    mbRivalFovFreeburn   = false;      // +0xAA19
    mbRivalFovRace       = false;      // +0xAA1A
    mbUseTrajectory      = false;      // +0xAA1B
    mbRotateSatNav       = false;      // +0xAA1C
    mbShowOffLineRivalsOnSatNav = false; // +0xAA1D
    mbIconsVisible       = true;       // +0xAA1E
    mbIsActive           = true;       // +0xAA22
    for (s32 liIndex = 0; liIndex < KI_MAX_CRASHNAV_MAP_ICONS; ++liIndex)
    {
        mCrashNavIcons[liIndex].SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);   // icon vtable slot 4
    }
    mbShowingOnlineRoute = false;      // +0xAA1F
    mbShowingPreRaceRoute  = false;    // +0xAA20
    mbShowingCrashNavRoute = false;    // +0xAA21
    miSelectedCheckpoint = 0;          // +0xAA14
    mSelectedLightTriggerID.SetInvalid(); // +0xAA0C (stw -1)
    muSelectedJunctionID = 0;          // +0xAA10
    mbUseRoadSigns       = false;      // +0xA1B0
    meEventIconDisplayType = GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT; // +0xA9F0 = 5
    mbShowingDriveThrus  = true;       // +0xA9F4 (stb 1)
    mbAllowDriveThruSelection = false; // +0x7080
    mbAllowRivalSelection     = false; // +0x7081
    mbAllowPlayerSelection = true;     // +0xA1B1 (stb 1)
    mEventIconManager.Construct();
    mRoadSignIconManager.Construct();
}

// @ 0x82520CE8 -- take ownership of the shared icon set for one screen. The parameter
// -> member stores and the owner handshake are transcribed whole. The 50+16 apt icon
// component Construct/Prepare loop is LANDED (F3 2026-08-29 -- it is the only writer of
// mpStateInterface on the crash-nav pool, so the CrashNavMap main screen used to Update
// never-constructed elements), followed by the road-sign and event-icon managers' Prepare.
MapIconManager::OwnerId MapIconManager::SetOwnerParameters(
    CgsGui::StateInterface* lpStateInterface,
    const char* lpcComponentName,
    s32 liMaxNumberIcons,
    OwnerId lCurrentOwnerId,
    bool lbUseRoadSigns,
    bool lbShowingDriveThrus,
    bool lbAllowDriveThruSelection,
    GuiEventDrawEventIcons::EIconDisplayType leEventIconDisplayType,
    const char* lpcIconParentName)
{
    CGS_ASSERT_AT(lpStateInterface != 0, "lpStateInterface", CGS_ARTIST_FILE, 263);   // :263 (non-gating)
    CGS_ASSERT_AT(lpcComponentName != 0, "lpcComponentName", CGS_ARTIST_FILE, 264);   // :264 (non-gating)

    // ARTIST 0x82520D78..0x82520E00: the verbose trace (message filter bit 0, CgsDev::Log::gpDebugPrint 0x82F31904)
    // runs on every call, before the owner handshake.
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "MAPICONMANAGER: SetOwnerParameters called with OwnerID " << lCurrentOwnerId
                                   << " when current OwnerID is " << mOwnerId << ".\n";   // 0x82079544 / 0x82079528 / 0x8202D8D0
    }

    // Owner handshake: a repeat claim by the CURRENT owner is a no-op.
    if (!IsCurrentOwner(lCurrentOwnerId))
    {
        char lacText[256];
        s32  liIndex;

        mpStateInterface = lpStateInterface;

        // Every icon of the crash-nav pool is constructed under "<component><n>" and hidden; the first sixteen also bind their
        // sat-nav component to its clip of the HUD movie. Neither pool is bounds-checked before the assert below (ARTIST).
        for (liIndex = 0; liIndex < liMaxNumberIcons; ++liIndex)
        {
            CgsCore::SPrintf(lacText, 256, "%s%d", lpcComponentName, liIndex);

            mCrashNavIcons[liIndex].Construct(lacText, lpStateInterface, lpcIconParentName);
            mCrashNavIcons[liIndex].SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);
            mCrashNavIcons[liIndex].SetDirty();

            if (liIndex < KI_MAX_SATNAV_MAP_ICONS)
            {
                CgsCore::SPrintf(lacText, 256, "%s%d", lpcComponentName, liIndex);

                mSatNavMapIcons[liIndex].Construct(lacText, lpStateInterface,
                                                   lpcIconParentName);

                mSatNavMapIcons[liIndex].Prepare(lacText,
                    lpStateInterface->GetAccessPointers()->GetFlaptManager()->GetFile(BrnFlapt::E_FLAPTFILE_HUD));
                mSatNavMapIcons[liIndex].SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);
            }
        }

        CGS_ASSERT_STREAM_AT(liMaxNumberIcons <= KI_SATNAV_MAX_ICONS,
    "Max icons is larger than possible max icons", CGS_ARTIST_FILE, 302);   // :302 (non-gating)
        CGS_ASSERT_STREAM_AT(liMaxNumberIcons >= 0, "Max icons is negative", CGS_ARTIST_FILE, 303);  // :303 (non-gating)
        miMaxNumberIcons = liMaxNumberIcons;                          // +0x994

        mbShowingDriveThrus       = lbShowingDriveThrus;              // +0xA9F4
        mbAllowDriveThruSelection = lbShowingDriveThrus && lbAllowDriveThruSelection; // +0x7080
        mbAllowRivalSelection     = false;                            // +0x7081
        mbAllowPlayerSelection    = (lCurrentOwnerId != E_CRASHNAV_MAP_ONLINE_SELECT_ROUTE); // +0xA1B1

        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 313);   // :313 (non-gating)
        mRoadSignIconManager.Prepare(lpStateInterface, mpGuiCache);
        mRoadSignIconManager.SetSignsVisible(lbUseRoadSigns);
        mbUseRoadSigns = lbUseRoadSigns;                              // +0xA1B0

        if (leEventIconDisplayType != GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT)
        {
            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 321);   // :321 (non-gating)
            // The console passes the constant display type 0 (offline events), no fade and
            // no ignore list here, whatever leEventIconDisplayType is; the requested type is
            // only latched below.
            mEventIconManager.Prepare(lpStateInterface, mpGuiCache, 0.0f,
                                      GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS,
                                      NULL, 0);
        }
        meEventIconDisplayType = leEventIconDisplayType;              // +0xA9F0

        mbShowingOnlineRoute   = false;   // +0xAA1F
        mbShowingPreRaceRoute  = false;   // +0xAA20
        mbShowingCrashNavRoute = false;   // +0xAA21
        mbIsActive             = true;    // +0xAA22
        miSelectedCheckpoint   = 0;       // +0xAA14
        mSelectedLightTriggerID.SetInvalid(); // +0xAA0C
        muSelectedJunctionID   = 0;       // +0xAA10

        // ARTIST 0x82521210..0x825212AC: the second verbose trace, before the owner is latched (0x825212B0).
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "MAPICONMANAGER: Setting current OwnerID to " << lCurrentOwnerId << ".\n";   // 0x820794B8 / 0x8202D8D0
        }

        mOwnerId = lCurrentOwnerId;             // +0xAA00
    }

    return mOwnerId;
}

// @ 0x82520C40 -- give the icon set back. A no-op unless leOwnerId is the current
// owner; otherwise unregister the 64 road-sign object controllers (the road-sign manager's
// ReleaseResources, inlined on the console), release the event icons when a display type is
// set (no fade), raise mbIsActive and reset the owner id.
void MapIconManager::ReleaseResources(CgsGui::StateInterface* lpStateInterface, OwnerId leOwnerId)
{
    if (leOwnerId != mOwnerId)
        return;

    mRoadSignIconManager.ReleaseResources();
    if (meEventIconDisplayType != GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT)
    {
        mEventIconManager.ReleaseResources(lpStateInterface, 0.0f);
    }

    mbIsActive = true;   // +0xAA22 (the X360's stbx 1 -- the stored value is what it writes)
    ResetOwnerParameter();
}

// @ 0x82525EF8 -- the per-frame icon pass for the current owner.
void MapIconManager::Update()
{
    if (mOwnerId == E_SATNAV_MAP)
        UpdateSatNavIcons();
    else
        UpdateCrashNavIcons();
}

// @ 0x82525F18 -- show/hide the whole on-map icon set. Hiding also clears the used-icon
// count and re-runs the owner's icon pass so the components latch the hidden state.
void MapIconManager::SetIconsVisible(bool lbVisible)
{
    mbIconsVisible = lbVisible;   // +0xAA1E
    if (!lbVisible)
    {
        miNumUsedIcons = 0;       // +0x990
        if (mOwnerId == E_SATNAV_MAP)
            UpdateSatNavIcons();
        else
            UpdateCrashNavIcons();
    }
}

// @ 0x825023D0 (DWARF cpp:352) -- refresh the per-icon sat-nav info set from the incoming id-199 event. The player record is
// latched into mPlayerIconInfo and always kept; on the small map marked men and network rivals are kept outside the window too
// (their icons clamp to its edge); the other records are tested against the zoomed world rect.
void MapIconManager::UpdateSatNavInfo(const GuiEventUpdateSatNav* lpSatNavInfo)
{
    CGS_ASSERT_AT(lpSatNavInfo != 0, "NULL != lpSatNavInfo", CGS_ARTIST_FILE, 354);

    if (!mbShowingOnlineRoute && !mbShowingPreRaceRoute)
    {
        const EGameModeType leGameMode   = mpGuiCache->GetGameMode();
        const Vector4       lv4WorldRect = MapTransform::GetZoomedWorldRect();
        const s32           liNumIcons   = lpSatNavInfo->miNumIcons;
        s32                 liIndex;

        for (liIndex = 0; liIndex < liNumIcons && miNumUsedIcons < miMaxNumberIcons; ++liIndex)
        {
            const SatNavIconInfo* lpSatNavIconInfo = &lpSatNavInfo->maIconInfo[liIndex];
            f32  lfAdjustmentX;   // DWARF cpp:373 / :374; ARTIST (0x825023D0) and the PS3 line table have no code for either
            f32  lfAdjustmentY;
            bool lbCheckViewport = true;
            bool lbVisible       = true;

            switch (lpSatNavIconInfo->GetIconType())
            {
                case SatNavIconInfo::E_SATNAVICON_MARKED_MAN:
                case SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL:
                    if (meIconSizeMode == E_ICONSIZE_SMALL)
                    {
                        lbCheckViewport = false;
                    }
                    break;

                case SatNavIconInfo::E_SATNAVICON_RIVAL:
                    if (leGameMode != E_MODE_ROAD_RAGE
                        && leGameMode != BrnGameState::GameStateModuleIO::E_MODE_STUNT_ATTACK
                        && leGameMode != BrnGameState::GameStateModuleIO::E_MODE_TRAFFIC_ATTACK
                        && leGameMode != BrnGameState::GameStateModuleIO::E_MODE_BURNING_ROUTE
                        && leGameMode != E_MODE_MARKED_MAN
                        && lpSatNavIconInfo->GetActiveRaceCarIndex() >= E_ACTIVE_RACE_CAR_INDEX_0
                        && !mpGuiCache->HasRaceCarFinished(lpSatNavIconInfo->GetActiveRaceCarIndex())
                        && IsActiveRival(lpSatNavIconInfo))
                    {
                        lbCheckViewport = leGameMode != BrnGameState::GameStateModuleIO::E_MODE_PURSUIT;
                    }
                    else if (leGameMode == E_MODE_NONE && IsActiveRival(lpSatNavIconInfo))
                    {
                        lbCheckViewport = true;
                    }
                    else
                    {
                        continue;
                    }
                    break;

                case SatNavIconInfo::E_SATNAVICON_PLAYER_CAR:
                    mPlayerIconInfo = *lpSatNavIconInfo;
                    lbCheckViewport = false;
                    break;
            }

            if (lbCheckViewport)
            {
                // The rect is (min x, max z, max x, min z) over (x, y, z, w), as in ShouldDisplayLandmark.
                if (lpSatNavIconInfo->GetPositionLane().GetX() < lv4WorldRect[0]
                    || lpSatNavIconInfo->GetPositionLane().GetX() > lv4WorldRect[2]
                    || lpSatNavIconInfo->GetPositionLane().GetZ() > lv4WorldRect[1]
                    || lpSatNavIconInfo->GetPositionLane().GetZ() < lv4WorldRect[3])
                {
                    lbVisible = false;
                }
            }

            if (lbVisible)
            {
                CGS_ASSERT_STREAM_AT(miNumUsedIcons < miMaxNumberIcons, "Trying to update too many icons", CGS_ARTIST_FILE, 456);
                mSatNavIconInfo[miNumUsedIcons] = *lpSatNavIconInfo;
                ++miNumUsedIcons;
            }
        }
    }
}

// @ 0x824F4458 -- adopt the id-200 sat-nav parameter record: five payload bytes into
// the flag tail (+0xAA19..+0xAA1D).
void MapIconManager::UpdateSatNavParams(const GuiEventSatNavParameters* lpParams)
{
    CGS_ASSERT_AT(lpParams != 0, "lpParams", CGS_ARTIST_FILE, 766 /* ARTIST 0x824F4494 */);   // :766 (non-gating)
    mbRivalFovFreeburn          = lpParams->mbRivalFovFreeBurn;           // +0xAA19
    mbRivalFovRace              = lpParams->mbRivalFovRace;               // +0xAA1A
    mbUseTrajectory             = lpParams->mbViewTrajectory;             // +0xAA1B
    mbRotateSatNav              = lpParams->mbRotateSatNav;               // +0xAA1C
    mbShowOffLineRivalsOnSatNav = lpParams->mbShowOffLineRivalsOnSatNav;  // +0xAA1D
}

// @ 0x824FAE60 -- a rival-type icon is "active" unless the mode is road-rage or the
// filter hides rivals.
bool MapIconManager::IsActiveRival(const GuiEventUpdateSatNav::SatNavIconInfo* lpIcon) const
{
    // DWARF cpp:3152 lbIsActiveRival: the bool ARTIST materialises (0x824FAEA0..0x824FAEB0) from three out-of-line
    // GetIconType calls (0x823A6B30), then the plain-string assert at :3155.
    const bool lbIsActiveRival = lpIcon->GetIconType() == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL
                              || lpIcon->GetIconType() == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_MARKED_MAN
                              || lpIcon->GetIconType() == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_RIVAL;
    CGS_ASSERT_STREAM_AT(lbIsActiveRival, "Icon is not even a rival, never mind an active one", CGS_ARTIST_FILE, 3190);   // :3190 (non-gating)

    if (mpGuiCache->GetGameMode() == 3)
    {
        return false;
    }
    switch (meIconFilterMode)
    {
        case E_ICONFILTER_PLAYER_ONLY:
        case E_ICONFILTER_NO_RIVALS:
            return false;
    }
    return true;
}

// DWARF BrnMapIconManager.h:310..:319: the class constants, read off the image (0x8206F7F4..0x8206F864).
const f32 MapIconManager::KF_ONLINE_CHECKPOINT_Y_OFFSET = -4.0f;     // 0x8206F7FC
const f32 MapIconManager::KF_PLAYER_EVENT_ALPHA_DISTANCE = 900.0f;   // 0x8206F800
const f32 MapIconManager::KF_PLAYER_EVENT_ALPHA_AMOUNT = 50.0f;      // 0x8206F804
const MapIconBrnBase::IconState MapIconManager::KAE_LOBBY_COLOUR_TO_RIVAL_ICON[12] =   // 0x8206F808
{
    MapIconBrnBase::E_ICONSTATE_RIVAL,        MapIconBrnBase::E_ICONSTATE_RIVAL_YELLOW, MapIconBrnBase::E_ICONSTATE_RIVAL_RED,
    MapIconBrnBase::E_ICONSTATE_RIVAL_BLUE,   MapIconBrnBase::E_ICONSTATE_RIVAL_PINK,   MapIconBrnBase::E_ICONSTATE_RIVAL_GREEN,
    MapIconBrnBase::E_ICONSTATE_RIVAL_ORANGE, MapIconBrnBase::E_ICONSTATE_RIVAL_PURPLE, MapIconBrnBase::E_ICONSTATE_RIVAL_CYAN,
    MapIconBrnBase::E_ICONSTATE_RIVAL_WHITE,  MapIconBrnBase::E_ICONSTATE_RIVAL_GRAY,   MapIconBrnBase::E_ICONSTATE_RIVAL_BLACK,
};
const MapIconBrnBase::IconState MapIconManager::KAE_LOBBY_COLOUR_TO_PLAYER_ICON[12] =   // 0x8206F838
{
    MapIconBrnBase::E_ICONSTATE_PLAYER_ONLINE, MapIconBrnBase::E_ICONSTATE_PLAYER_YELLOW, MapIconBrnBase::E_ICONSTATE_PLAYER_RED,
    MapIconBrnBase::E_ICONSTATE_PLAYER_BLUE,   MapIconBrnBase::E_ICONSTATE_PLAYER_PINK,   MapIconBrnBase::E_ICONSTATE_PLAYER_GREEN,
    MapIconBrnBase::E_ICONSTATE_PLAYER_ORANGE, MapIconBrnBase::E_ICONSTATE_PLAYER_PURPLE, MapIconBrnBase::E_ICONSTATE_PLAYER_CYAN,
    MapIconBrnBase::E_ICONSTATE_PLAYER_WHITE,  MapIconBrnBase::E_ICONSTATE_PLAYER_GRAY,   MapIconBrnBase::E_ICONSTATE_PLAYER_BLACK,
};

// @ 0x824F4508 -- the qsort comparator (48-byte records): DESCENDING icon type -- the
// player (type 0) sorts LAST; equal NETWORKRIVAL records order by the player-team byte
// (team 2 after everything else).
int MapIconManager::IconDisplaySort(const void* lpA, const void* lpB)
{
    CGS_ASSERT_STREAM_AT(lpA != 0, "Invalid element pointer passed", CGS_ARTIST_FILE, 786);   // :786 (non-gating)
    CGS_ASSERT_STREAM_AT(lpB != 0, "Invalid element pointer passed", CGS_ARTIST_FILE, 787);   // :787 (non-gating)

    // DWARF locals lpSatNavIconA / lpSatNavIconB (cpp:789 / :790). ARTIST reads every field through the range-checked
    // accessors (GetIconType 0x823A6B30, GetPlayerTeam 0x824EB190), five GetIconType calls in all.
    const GuiEventUpdateSatNav::SatNavIconInfo* lpSatNavIconA =
        static_cast<const GuiEventUpdateSatNav::SatNavIconInfo*>(lpA);
    const GuiEventUpdateSatNav::SatNavIconInfo* lpSatNavIconB =
        static_cast<const GuiEventUpdateSatNav::SatNavIconInfo*>(lpB);

    if (lpSatNavIconA->GetIconType() == lpSatNavIconB->GetIconType())
    {
        if (lpSatNavIconA->GetIconType() == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL)
        {
            // 0x824F4634 `cmpwi 2 ; beq`: the blue team (2) sorts after the others.
            if (lpSatNavIconA->GetPlayerTeam() == BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM)
                return 1;
            return -1;
        }
        return 0;
    }
    if (lpSatNavIconA->GetIconType() > lpSatNavIconB->GetIconType())
        return -1;
    return 1;
}

// @ 0x82502940 -- the small-mode icon alpha by x/z-plane distance from the camera lane, on DWARF's locals
// (BrnMapIconManager.cpp:2132..2156). 850.0 (0x82074ACC) and 2150.0 (0x82074AC8) bound the fade; 50.0 (0x820138DC)
// and 100.0 (0x82074AD0) are its ends. The Lerp ends KF_MIN_ALPHA_LERP / KF_MAX_ALPHA_LERP are function-local statics
// initialised from the two end constants (ARTIST 0x82502958..0x82502998 seeds them behind the two guard bits of
// 0x82FB591C; 0x82502A34 / 0x82502A3C read them back through lvewx). 0.00046511628897860646 @0x82074AC4 == 1/2150.
f32 MapIconManager::CalculateAlpha(Vector3 lv3IconPosition, Vector2 lv2PlayerPosition)
{
    const f32 KF_CLOSE_DISTANCE = 850.0f;    // 0x82074ACC (ARTIST 0x82502A10)
    const f32 KF_FAR_DISTANCE = 2150.0f;     // 0x82074AC8 (ARTIST 0x82502A28)
    const f32 KF_MIN_ALPHA = 50.0f;          // 0x820138DC (ARTIST 0x8250294C)
    const f32 KF_MAX_ALPHA = 100.0f;         // 0x82074AD0 (ARTIST 0x82502984)
    // DWARF cpp:2136 / :2137. Function-local statics seeded from the two constants above: the guard bits 0x82FB591C
    // (bit 0 -> 0x82FB5918 = 50.0, bit 1 -> 0x82FB5914 = 100.0, ARTIST 0x82502950..0x82502994) and the lvewx reads of
    // both slots (0x82502A34 / 0x82502A3C) attest the storage (a plain const would be folded away).
    static const f32 KF_MIN_ALPHA_LERP = KF_MIN_ALPHA;
    static const f32 KF_MAX_ALPHA_LERP = KF_MAX_ALPHA;

    const Vector2 lv2Distance = lv2PlayerPosition - MapTransform::Flatten(lv3IconPosition);
    const f32 lfDistance = rw::math::vpu::Magnitude(lv2Distance);
    if (lfDistance < KF_CLOSE_DISTANCE)
        return KF_MAX_ALPHA;
    if (lfDistance > KF_FAR_DISTANCE)
        return KF_MIN_ALPHA;

    const f32 lfAlphaProp = (lfDistance - KF_CLOSE_DISTANCE) / KF_FAR_DISTANCE;
    const f32 lfAlphaValue = rw::math::vpu::Lerp(KF_MAX_ALPHA_LERP, KF_MIN_ALPHA_LERP, lfAlphaProp);
    return lfAlphaValue;
}

// @ 0x824FA320 (DWARF cpp:2204) -- the small-map icon state of a rival / network rival. A network rival shows its lobby colour in
// the colour modes, provided its player is in the local world. An offline rival can be limited to the player's view cone: beyond
// 100 m it only shows inside a 90-degree field of view.
MapIconBrnBase::IconState MapIconManager::GetSatNavIconStateForRival(GuiEventUpdateSatNav::SatNavIconInfo* lpSatNavIconInfo)
{
    MapIconBrnBase::IconState leIconState;
    EActiveRaceCarIndex       leRivalActiveRaceCarIndex;
    const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerData;

    CGS_ASSERT_STREAM_AT(lpSatNavIconInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL ||
                         lpSatNavIconInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_RIVAL,
                         "Unexpected sat nav icon type: " << lpSatNavIconInfo->GetIconType() << "\n", CGS_ARTIST_FILE, 2248);

    if (lpSatNavIconInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL)
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2253);
        leRivalActiveRaceCarIndex = lpSatNavIconInfo->GetActiveRaceCarIndex();
        CGS_ASSERT_AT(leRivalActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                      "leRivalActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 2256);
        CGS_ASSERT_AT(leRivalActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                      "leRivalActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 2257);

        lpPlayerData = mpGuiCache->GetOnlinePlayerInfo(leRivalActiveRaceCarIndex);
        if (lpPlayerData != 0 && lpPlayerData->mbIsInLocalGameWorld)
        {
            if (lpPlayerData->mbMarkedMan)
            {
                leIconState = MapIconBrnBase::E_ICONSTATE_RIVAL;
            }
            else
            {
                switch (mpGuiCache->GetGameMode())
                {
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
                        leIconState = KAE_LOBBY_COLOUR_TO_RIVAL_ICON[mpGuiCache->GetOnlinePlayerColourFromARCI(leRivalActiveRaceCarIndex)];
                        break;

                    default:
                        leIconState = MapIconBrnBase::E_ICONSTATE_RIVAL;
                        break;
                }
            }
        }
        else
        {
            leIconState = MapIconBrnBase::E_ICONSTATE_INVISIBLE;
        }
    }
    else
    {
        bool lbUseViewCone = false;
        if (!mpGuiCache->IsOnlineStartInProgress())
        {
            if (mpGuiCache->GetInEventColouringGate())
            {
                if (mbRivalFovRace)
                {
                    lbUseViewCone = true;
                }
            }
            else if (mbRivalFovFreeburn)
            {
                lbUseViewCone = true;
            }
        }

        bool lbShowThisIcon = true;
        if (mpGuiCache->GetGameMode() == E_MODE_ROAD_RAGE)
        {
            lbShowThisIcon = false;
        }
        else if (mpGuiCache->GetGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ELIMINATOR)
        {
            // Rivals already eliminated are not shown.
            EActiveRaceCarIndex leIndexFromIcon = lpSatNavIconInfo->GetActiveRaceCarIndex();
            if (mpGuiCache->GetEventPositionOfRaceCar(leIndexFromIcon) > mpGuiCache->GetOpponentsInEvent() + 1)
            {
                lbShowThisIcon = false;
            }
        }

        if (lbShowThisIcon)
        {
            leIconState = MapIconBrnBase::E_ICONSTATE_RIVAL;
            if (lbUseViewCone)
            {
                static f32 lfMaxDistToRival = 100.0f;   // 0x82F27FB0
                f32 lfDistToRivalSquared = rw::math::vpu::MagnitudeSquared(Vector3(lpSatNavIconInfo->GetPositionLane().mV) - Vector3(mPlayerIconInfo.GetPositionLane().mV));
                if (lfDistToRivalSquared > lfMaxDistToRival * lfMaxDistToRival)
                {
                    static f32 lfFOV = rw::math::vpu::DegToRad(90.0f);   // 0x82FB58E8, guard 0x82FB58EC
                    // Matrix33FromYRotationAngle: on this platform the XDK's XMMatrixRotationY, whose first three rows are read back
                    // through the returned pointer (ARTIST 0x824FA6BC..0x824FA724).
                    const rw::math::vpu::Matrix33 lm33CarRotation =
                        reinterpret_cast<const rw::math::vpu::Matrix33&>(XMMatrixRotationY(VecFloat(mPlayerIconInfo.GetRotation())));
                    Vector3 lv3PlayerLookahead;
                    lv3PlayerLookahead.Set(0.0f, 0.0f, 1.0f);
                    lv3PlayerLookahead = rw::math::vpu::Mult(lv3PlayerLookahead, lm33CarRotation);
                    Vector3 lv3PlayerToRival = rw::math::vpu::Normalize(Vector3(lpSatNavIconInfo->GetPositionLane().mV) - Vector3(mPlayerIconInfo.GetPositionLane().mV));
                    f32 lfCosAngle = rw::math::vpu::Dot(lv3PlayerLookahead, lv3PlayerToRival);
                    if (lfCosAngle < 0.0f)
                    {
                        leIconState = MapIconBrnBase::E_ICONSTATE_INVISIBLE;
                    }
                    else
                    {
                        f32 lfAngle = rw::math::vpu::ACos(lfCosAngle);
                        if (lfAngle > lfFOV * 0.5f)
                        {
                            leIconState = MapIconBrnBase::E_ICONSTATE_INVISIBLE;
                        }
                    }
                }
            }
        }
        else
        {
            leIconState = MapIconBrnBase::E_ICONSTATE_INVISIBLE;
        }
    }

    return leIconState;
}

// ARTIST824F4680. LARGE-map rivals deliberately have different team/colour
// selection from the minimap helper; DecFIGS h416 supplies the exact signature.
MapIconBrnBase::IconState MapIconManager::GetCrashNavIconStateForRival(
    GuiEventUpdateSatNav::SatNavIconInfo* lpIcon)
{
    // ARTIST 0x824F4698-0x824F474C calls the checked icon accessor for each use.
    CGS_ASSERT_STREAM_AT(lpIcon->GetIconType() == SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL ||
                         lpIcon->GetIconType() == SatNavIconInfo::E_SATNAVICON_RIVAL,
                         "Unexpected sat nav icon type: " << lpIcon->GetIconType() << "\n", CGS_ARTIST_FILE, 2414);
    if (lpIcon->GetIconType() == SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL)
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2419);   // cpp2419
        const EActiveRaceCarIndex leRivalActiveRaceCarIndex =
            static_cast<EActiveRaceCarIndex>(lpIcon->GetActiveRaceCarIndex());
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerData = mpGuiCache->GetOnlinePlayerInfo(leRivalActiveRaceCarIndex);
        if (lpPlayerData == 0 || !lpPlayerData->mbIsInLocalGameWorld)
            return MapIconBrnBase::E_ICONSTATE_INVISIBLE;
        if (mpGuiCache->GetCurrentOnlinePlayerTeam(leRivalActiveRaceCarIndex) == 2)
            return MapIconBrnBase::E_ICONSTATE_RIVAL_BLUE;
        if (mpGuiCache->GetCurrentOnlinePlayerTeam(leRivalActiveRaceCarIndex) == 1)
            return MapIconBrnBase::E_ICONSTATE_RIVAL_RED;
        if (!lpPlayerData->mbMarkedMan)
        {
            const s32 liMode = mpGuiCache->GetGameMode();
            if (liMode == 10 || liMode == 15)
                return static_cast<MapIconBrnBase::IconState>(
                    KAE_LOBBY_COLOUR_TO_RIVAL_ICON[mpGuiCache->GetOnlinePlayerColourFromARCI(leRivalActiveRaceCarIndex)]);
        }
    }
    return MapIconBrnBase::E_ICONSTATE_RIVAL;
}

// @ 0x82502738 -- append the current freeburn-challenge target icon. ONLINE free-burn
// lobby only (the entry assert). While a challenge is active and this player is its host
// or it has started, the current action's first location, when it is a trigger, is
// resolved to its box region and a FREEBURN_CHALLENGE record is appended at the box
// centre (the record's other bytes keep what the slot last held, as on the console).
void MapIconManager::UpdateFreeburnChallengeIcons()
{
    CGS_ASSERT_AT(mpGuiCache->GetGameMode() == E_MODE_ONLINE_FREE_BURN_LOBBY,
               "mpGuiCache->GetGameMode() == GsmIO::E_MODE_ONLINE_FREE_BURN_LOBBY", CGS_ARTIST_FILE, 683);   // :683 (non-gating)

    const FreeburnChallengeManager* lpChallengeManager = mpGuiCache->GetFreeburnChallengeManager();
    if (!lpChallengeManager->IsActive())
        return;
    if (!lpChallengeManager->IsLocalHost() && !lpChallengeManager->IsStarted())
        return;

    const BrnResource::ChallengeListEntryAction* lpAction = lpChallengeManager->GetCurrentAction();
    // DWARF cpp:702 (uint8_t luLocationIndex): the first location is the one the icon marks.
    const u8 luLocationIndex = 0;
    if (lpAction->GetNumLocations() == 0)
        return;
    if (lpAction->GetLocationType(luLocationIndex) != BrnResource::ChallengeListEntryAction::E_LOCATION_TYPE_TRIGGER)
        return;

    BrnTrigger::BoxRegion lBox;
    mpGuiCache->GetWorldDataController()->GetTriggerVolumeRegion(lpAction->GetTriggerID(luLocationIndex), &lBox);

    mSatNavIconInfo[miNumUsedIcons].SetIconType(SatNavIconInfo::E_SATNAVICON_FREEBURN_CHALLENGE);
    mSatNavIconInfo[miNumUsedIcons].SetPositionLane(lBox.GetPosition());
    mSatNavIconInfo[miNumUsedIcons].SetCgsId(0);
    mSatNavIconInfo[miNumUsedIcons].SetDesignIndex(0);
    mSatNavIconInfo[miNumUsedIcons].SetRotation(0.0f);
    mSatNavIconInfo[miNumUsedIcons].SetSpeedMph(0.0f);
    ++miNumUsedIcons;
}

// ARTIST 0x824F49E0.
bool MapIconManager::IsTrackedIcon(const SatNavIconInfo* lpIcon)
{
    CGS_ASSERT_AT(lpIcon != 0, "lpSatNavIconInfo", CGS_ARTIST_FILE, 2769);
    bool lbIsTrackedIcon = false;   // DWARF cpp:2743 (the PS3 line; ARTIST's asserts sit 26 lines later)
    if (mpGuiCache)
    {
        GuiTracker* lpGuiTracker = mpGuiCache->GetGuiTracker();   // DWARF :2747
        CGS_ASSERT_STREAM_AT(lpGuiTracker != 0, "Invalid tracker pointer", CGS_ARTIST_FILE, 2776);
        if (BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(mpGuiCache->GetGameMode()))
        {
            s32        liIndex;                                              // DWARF :2753
            const u16* lpLandmarkIndex = mpGuiCache->GetTargetLandmarks();   // DWARF :2754
            CGS_ASSERT_AT(lpLandmarkIndex != 0, "lpLandmarkIndex", CGS_ARTIST_FILE, 2788);
            for (liIndex = 0; liIndex < mpGuiCache->GetNumTargetLandmarks(); ++liIndex)
            {
                if (lpIcon->GetIconType() == SatNavIconInfo::E_SATNAVICON_LANDMARK &&
                    static_cast<u16>(lpIcon->GetLandmarkIndexHalf()) == lpLandmarkIndex[liIndex])
                {
                    lbIsTrackedIcon = true;
                    break;
                }
            }
        }
        else if (lpGuiTracker->IsTrackingActive())
        {
            const GuiTracker::TrackerInformation* lpTrackerInfo =   // DWARF :2772
                lpGuiTracker->GetTrackerInformation(lpGuiTracker->GetCurrentlyTrackedIndex());
            if (lpTrackerInfo->meIconType == lpIcon->GetIconType())
            {
                if (static_cast<u16>(lpIcon->GetLandmarkIndexHalf()) == static_cast<u16>(lpTrackerInfo->mTargetLandmarkIndex))
                {
                    lbIsTrackedIcon = true;
                }
            }
        }
    }
    if (lpIcon->GetIconType() == SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL)
    {
        return true;
    }
    return lbIsTrackedIcon;
}

// ARTIST 0x824F4BC0.
bool MapIconManager::IsStartIcon(const SatNavIconInfo* lpIcon)
{
    CGS_ASSERT_AT(lpIcon != 0, "lpSatNavIconInfo", CGS_ARTIST_FILE, 2835 /* ARTIST 0x824F4BF8 */);
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2836 /* ARTIST 0x824F4C28 */);
    if ((mbIsDisplayingEventInfo || mpGuiCache->GetInEventColouringGate()) && mpGuiCache->GetNumPresetRaces() > 0)
    {
        CGS_ASSERT_AT(mi8CurrentEventIndex >= 0 && mi8CurrentEventIndex < mpGuiCache->GetNumPresetRaces(), "mi8CurrentEventIndex >= 0 && mi8CurrentEventIndex < mpGuiCache->GetNumPresetRaces()", CGS_ARTIST_FILE, 2842 /* ARTIST 0x824F4C90 */);
        const PresetRace* lpPresetRace = mpGuiCache->GetPresetRace(mi8CurrentEventIndex);
        CGS_ASSERT_AT(lpPresetRace != 0, "lpPresetRace", CGS_ARTIST_FILE, 2844 /* ARTIST 0x824F4CC8 */);
        if (static_cast<u16>(lpPresetRace->GetStartLandmarkIndex()) == static_cast<u16>(lpIcon->GetLandmarkIndexHalf()))
        {
            return true;
        }
    }
    return false;
}

// ARTIST 0x824F4D00.
bool MapIconManager::IsPendingRaceLandmark(const SatNavIconInfo* lpIcon) const
{
    CGS_ASSERT_AT(lpIcon != 0, "lpSatNavIconInfo", CGS_ARTIST_FILE, 2868 /* ARTIST 0x824F4D38 */);
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2869 /* ARTIST 0x824F4D68 */);
    // The lobby test is the header-inline GsmIO::IsOnlineFreeBurnLobby: ARTIST materialises its bool
    // (0x824F4D80..0x824F4DAC) after the gate test.
    if (mpGuiCache->GetInEventColouringGate() &&
        !BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(mpGuiCache->GetGameMode()))
    {
        GuiTracker* lpTracker = mpGuiCache->GetGuiTracker();
        CGS_ASSERT_AT(lpTracker != 0, "lpTracker", CGS_ARTIST_FILE, 2881 /* ARTIST 0x824F4DD0 */);
        const s32 liNumTracked = lpTracker->GetNumTracked();
        const s32 liCurrentlyTrackedIndex = lpTracker->GetCurrentlyTrackedIndex();
        if (liCurrentlyTrackedIndex < liNumTracked - 1)
        {
            const GuiTracker::TrackerInfo* lpTrackerInfo = lpTracker->GetTrackerInformation(liCurrentlyTrackedIndex + 1);
            CGS_ASSERT_AT(lpTrackerInfo != 0, "lpTrackerInfo", CGS_ARTIST_FILE, 2889 /* ARTIST 0x824F4E20 */);
            if (static_cast<u16>(lpTrackerInfo->mTargetLandmarkIndex) == static_cast<u16>(lpIcon->GetLandmarkIndexHalf()))
            {
                return true;
            }
        }
    }
    return false;
}

// ARTIST 0x824F4E48.
bool MapIconManager::IsFinishIcon(const SatNavIconInfo* lpIcon)
{
    if (mpGuiCache->GetInEventColouringGate())
    {
        if (mpGuiCache->GetGameMode() != 13 &&
            static_cast<u16>(mpGuiCache->GetEventFinishLandmark()) == static_cast<u16>(lpIcon->GetLandmarkIndexHalf()))
        {
            return true;
        }
    }
    else if (mbIsDisplayingEventInfo && mpGuiCache->GetNumPresetRaces() > 0)
    {
        CGS_ASSERT_AT(mi8CurrentEventIndex >= 0 && mi8CurrentEventIndex < mpGuiCache->GetNumPresetRaces(),
                      "mi8CurrentEventIndex >= 0 && mi8CurrentEventIndex < mpGuiCache->GetNumPresetRaces()", CGS_ARTIST_FILE, 2925);
        const PresetRace* lpPresetRace = mpGuiCache->GetPresetRace(mi8CurrentEventIndex);
        CGS_ASSERT_AT(lpPresetRace != 0, "lpPresetRace", CGS_ARTIST_FILE, 2927);
        if (static_cast<u16>(lpPresetRace->GetFinishLandmarkIndex()) == static_cast<u16>(lpIcon->GetLandmarkIndexHalf()))
        {
            return true;
        }
    }
    return false;
}

// ARTIST 0x8250A970 (DWARF cpp:2914): is this landmark in the list the current mode shows, and does the icon filter let its county
// through?
bool MapIconManager::IsActiveLandmark(const SatNavIconInfo* lpSatNavIconInfo)
{
    BrnGameState::LandmarkIndex laBuiltLandmarkList[512];
    u8                          luNumActiveLandmarks;
    s32                         liIndex;
    s32                         liNumLandmarkIcons = 0;
    const BrnGameState::LandmarkIndex* lpActiveLandmarkIndices;

    if (!IsLandmark(lpSatNavIconInfo))
    {
        return false;
    }

    if (mbShowingOnlineRoute || mbShowingPreRaceRoute || mbShowingCrashNavRoute)
    {
        luNumActiveLandmarks    = mpGuiCache->GetNumActiveLandmarks();
        lpActiveLandmarkIndices = mpGuiCache->GetActiveLandmarks();
    }
    else if (mpGuiCache->GetGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN
             || BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(mpGuiCache->GetGameMode()))
    {
        luNumActiveLandmarks    = static_cast<u8>(mpGuiCache->GetNumTargetLandmarks());
        lpActiveLandmarkIndices = reinterpret_cast<const BrnGameState::LandmarkIndex*>(mpGuiCache->GetTargetLandmarks());
    }
    else if (mpGuiCache->GetGameMode() > E_MODE_NONE
             && mpGuiCache->GetGameMode() < BrnGameState::GameStateModuleIO::E_MODE_OFFLINE_COUNT)
    {
        GuiTracker* lpGuiTracker = mpGuiCache->GetGuiTracker();
        CGS_ASSERT_AT(lpGuiTracker != 0, "lpGuiTracker", CGS_ARTIST_FILE, 2979);
        luNumActiveLandmarks    = static_cast<u8>(lpGuiTracker->GetNumActivelyTrackedLandmarks());
        lpActiveLandmarkIndices = lpGuiTracker->GetActivelyTrackedLandmarks();
    }
    else if (mpGuiCache->GetInEventColouringGate())
    {
        GuiTracker* lpGuiTracker = mpGuiCache->GetGuiTracker();
        CGS_ASSERT_AT(lpGuiTracker != 0, "lpGuiTracker", CGS_ARTIST_FILE, 2997);
        luNumActiveLandmarks    = static_cast<u8>(lpGuiTracker->GetNumActivelyTrackedLandmarks());
        lpActiveLandmarkIndices = lpGuiTracker->GetActivelyTrackedLandmarks();
    }
    else if (meIconFilterMode >= E_ICONFILTER_LANDMARKS_ALL && meIconFilterMode <= E_ICONFILTER_LANDMARKS_DOWNTOWN_PARADISE)
    {
        SatNavIconInfo lLandmarkInfo;
        for (liIndex = 0; liIndex < mpGuiCache->GetWorldDataController()->GetTotalNumberOfLandmarks(); ++liIndex)
        {
            mpGuiCache->GetLandmarkInfoAtPositionInList(liIndex, &lLandmarkInfo);
            if (IsLandmark(&lLandmarkInfo))
            {
                CGS_ASSERT_AT(liNumLandmarkIcons < 512,
                              "liNumLandmarkIcons < static_cast<int32_t>( sizeof( laBuiltLandmarkList ) / sizeof( laBuiltLandmarkList[0] ) )",
                              CGS_ARTIST_FILE, 3014);
                laBuiltLandmarkList[liNumLandmarkIcons] = BrnGameState::LandmarkIndex(lLandmarkInfo.GetLandmarkIndexHalf());
                ++liNumLandmarkIcons;
            }
        }
        luNumActiveLandmarks    = static_cast<u8>(liNumLandmarkIcons);
        lpActiveLandmarkIndices = laBuiltLandmarkList;
    }
    else
    {
        luNumActiveLandmarks    = mpGuiCache->GetNumActiveLandmarks();
        lpActiveLandmarkIndices = mpGuiCache->GetActiveLandmarks();
    }

    bool lbFilteredOut = true;
    if (meIconFilterMode == E_ICONFILTER_ALL || meIconFilterMode == E_ICONFILTER_LANDMARKS_ALL || meIconFilterMode == E_ICONFILTER_NO_RIVALS)
    {
        lbFilteredOut = false;
    }
    else if (meIconFilterMode == E_ICONFILTER_PLAYER_ONLY)
    {
        lbFilteredOut = true;
    }
    else
    {
        switch (meIconFilterMode)
        {
            case E_ICONFILTER_LANDMARKS_PALM_BAY_HEIGHTS:
                if (lpSatNavIconInfo->GetCounty() == BrnWorld::E_COUNTY_PALM_BAY_HEIGHTS)
                {
                    lbFilteredOut = false;
                }
                break;

            case E_ICONFILTER_LANDMARKS_SILVER_LAKE:
                if (lpSatNavIconInfo->GetCounty() == BrnWorld::E_COUNTY_SILVER_LAKE)
                {
                    lbFilteredOut = false;
                }
                break;

            case E_ICONFILTER_LANDMARKS_HARBOR_TOWN:
                if (lpSatNavIconInfo->GetCounty() == BrnWorld::E_COUNTY_HARBOR_TOWN)
                {
                    lbFilteredOut = false;
                }
                break;

            case E_ICONFILTER_LANDMARKS_WHITE_MOUNTAIN:
                if (lpSatNavIconInfo->GetCounty() == BrnWorld::E_COUNTY_WHITE_MOUNTAIN)
                {
                    lbFilteredOut = false;
                }
                break;

            case E_ICONFILTER_LANDMARKS_DOWNTOWN_PARADISE:
                if (lpSatNavIconInfo->GetCounty() == BrnWorld::E_COUNTY_DOWNTOWN_PARADISE)
                {
                    lbFilteredOut = false;
                }
                break;

            case E_ICONFILTER_ALL:
            case E_ICONFILTER_LANDMARKS_ALL:
            case E_ICONFILTER_PLAYER_ONLY:
            case E_ICONFILTER_NO_RIVALS:
                CGS_ASSERT_AT(false, "Filtering code screwed up", CGS_ARTIST_FILE, 3098);
                lbFilteredOut = false;
                break;

            default:
                lbFilteredOut = false;
                break;
        }
    }

    bool lbIsActiveLandmark = false;
    if (!lbFilteredOut)
    {
        for (liIndex = 0; liIndex < luNumActiveLandmarks; ++liIndex)
        {
            if (lpSatNavIconInfo->GetLandmarkIndexHalf() == lpActiveLandmarkIndices[liIndex])
            {
                lbIsActiveLandmark = true;
                break;
            }
        }
    }
    return lbIsActiveLandmark;
}

// ARTIST 0x8250AD40: tracked and next checkpoints remain visible outside the map bounds.
bool MapIconManager::ShouldDisplayLandmark(const SatNavIconInfo* lpIcon)
{
    // ARTIST 0x8250AD60..0x8250AD64 / 0x8250AE70..0x8250AE74: the whole test runs inside the monitor stored at
    // 0x82F2764C (GuiPerfmons::miMapIconMgrUpdate2: Initialise stores AddMonitor("MapIconMgr Upd 2", 0x82070F34) there at 0x824EF288; PlayerPosTbl is 0x82F27650, 0x824EF2B0), and the active-landmark result is
    // the value returned unless the bounds test (0x8250AE6C) clears it.
    CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miMapIconMgrUpdate2);
    bool lbShouldDisplay = IsActiveLandmark(lpIcon);
    if (lbShouldDisplay == true)
    {
        // DWARF lv4WorldRect (cpp:3119) is a by-value copy of the zoomed world rect, taken before the two calls
        // (ARTIST 0x8250AD84..0x8250AD94: lvx128 v127, kept across IsTrackedIcon / IsPendingRaceLandmark), laid out
        // (minX, maxZ, maxX, minZ) over (x, y, z, w): the four early-out tests are DWARF's operator< <X>,
        // operator> <X>, operator> <Z>, operator< <Z> on the position's lanes against the runtime-indexed rect lanes
        // 0 / 2 / 1 / 3 (lvsl / vperm128 at 0x8250ADCC, 0x8250ADF8, 0x8250AE24, 0x8250AE4C, vcmpgtfp.), a failing
        // test leaving the result false (0x8250AE6C: r29 = the zero in r11).
        const Vector4 lv4WorldRect = MapTransform::GetZoomedWorldRect();
        if (!IsTrackedIcon(lpIcon) && !IsPendingRaceLandmark(lpIcon))
        {
            const Vector4& lrPos = lpIcon->GetPositionLane();
            if (lrPos.GetX() < lv4WorldRect[0] || lrPos.GetX() > lv4WorldRect[2] ||
                lrPos.GetZ() > lv4WorldRect[1] || lrPos.GetZ() < lv4WorldRect[3])
            {
                lbShouldDisplay = false;
            }
        }
    }
    CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miMapIconMgrUpdate2);
    return lbShouldDisplay;
}

// @ 0x82511C88 (DWARF cpp:476) -- add the world's own icons to the used set: the event's checkpoints or the landmarks of the
// route being shown, then the drive-throughs in view and the nearest junkyard / body shop out of view.
void MapIconManager::UpdateWorldIcons()
{
    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 478);

    const EGameModeType leGameMode   = mpGuiCache->GetGameMode();
    const Vector4       lv4WorldRect = MapTransform::GetZoomedWorldRect();
    SatNavIconInfo      lIconInfo;
    s32                 liIndex;
    s32                 liLandmarksToConsider;
    s32                 liActiveJunkYardIndex;
    s32                 liActiveBodyShopIndex;
    f32                 lfBodyShopDistance;
    f32                 lfCurrentBodyShopDistance;
    f32                 lfCurrentJunkyardDistance;
    f32                 lfJunkyardDistance;
    bool                lbIsMarkedManOrRoadRage = (leGameMode == E_MODE_ROAD_RAGE || leGameMode == E_MODE_MARKED_MAN);

    if (leGameMode != E_MODE_NONE || mbShowingCrashNavRoute || mbShowingOnlineRoute)
    {
        if (!mbShowingCrashNavRoute && !mbShowingOnlineRoute)
        {
            liLandmarksToConsider = mpGuiCache->GetCheckpointsInEvent();
            for (liIndex = 0; liIndex < liLandmarksToConsider && miNumUsedIcons < miMaxNumberIcons; ++liIndex)
            {
                const BrnGameState::LandmarkIndex* laLandmarkIndices = mpGuiCache->GetEventLandmarks();
                BrnGameState::LandmarkIndex lNextLandmark = laLandmarkIndices[liIndex];
                mpGuiCache->GetLandmarkInfoFromIndex(lNextLandmark, &lIconInfo);
                if (ShouldDisplayLandmark(&lIconInfo) == true)
                {
                    CgsCore::MemCpy(&mSatNavIconInfo[miNumUsedIcons], &lIconInfo, sizeof(SatNavIconInfo));
                    ++miNumUsedIcons;
                }
            }
        }
        else
        {
            liLandmarksToConsider = mpGuiCache->GetWorldDataController()->GetTotalNumberOfLandmarks();
            for (liIndex = 0; liIndex < liLandmarksToConsider && miNumUsedIcons < miMaxNumberIcons; ++liIndex)
            {
                mpGuiCache->GetLandmarkInfoAtPositionInList(liIndex, &lIconInfo);
                if (ShouldDisplayLandmark(&lIconInfo) == true)
                {
                    if (mbShowingOnlineRoute == true)
                    {
                        // A route may visit a landmark more than once: one icon per visit.
                        s32 liActiveLandmarkIndex;
                        u8  luNumActiveLandmarks = mpGuiCache->GetNumActiveLandmarks();
                        const BrnGameState::LandmarkIndex* lpActiveLandmarkIndices = mpGuiCache->GetActiveLandmarks();
                        for (liActiveLandmarkIndex = 0;
                             liActiveLandmarkIndex < luNumActiveLandmarks && miNumUsedIcons < miMaxNumberIcons;
                             ++liActiveLandmarkIndex)
                        {
                            if (lpActiveLandmarkIndices[liActiveLandmarkIndex] == lIconInfo.GetLandmarkIndexHalf())
                            {
                                CgsCore::MemCpy(&mSatNavIconInfo[miNumUsedIcons], &lIconInfo, sizeof(SatNavIconInfo));
                                ++miNumUsedIcons;
                            }
                        }
                    }
                    else
                    {
                        CgsCore::MemCpy(&mSatNavIconInfo[miNumUsedIcons], &lIconInfo, sizeof(SatNavIconInfo));
                        ++miNumUsedIcons;
                    }
                }
            }
        }
    }

    liActiveJunkYardIndex = -1;
    liActiveBodyShopIndex = -1;
    lfJunkyardDistance    = FLT_MAX;   // 0x8206F11C
    lfBodyShopDistance    = FLT_MAX;

    if (!mbShowingOnlineRoute && !mbShowingPreRaceRoute && mbShowingDriveThrus == true)
    {
        for (liIndex = 0; liIndex < mpGuiCache->GetNumberOfDriveThroughs() && miNumUsedIcons < miMaxNumberIcons; ++liIndex)
        {
            const SatNavIconInfo* lpDriveThroughInfo = mpGuiCache->GetDriveThrough(liIndex);

            if (!lpDriveThroughInfo->IsHiddenDriveThru()
                && (!lbIsMarkedManOrRoadRage || lpDriveThroughInfo->GetIconType() != SatNavIconInfo::E_SATNAVICON_PAINT_SHOP))
            {
                if (lpDriveThroughInfo->GetPositionLane().GetX() >= lv4WorldRect[0]
                    && lpDriveThroughInfo->GetPositionLane().GetX() <= lv4WorldRect[2]
                    && lpDriveThroughInfo->GetPositionLane().GetZ() <= lv4WorldRect[1]
                    && lpDriveThroughInfo->GetPositionLane().GetZ() >= lv4WorldRect[3])
                {
                    if (lpDriveThroughInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_JUNKYARD)
                    {
                        lfJunkyardDistance    = 0.0f;
                        liActiveJunkYardIndex = -1;
                        if (!mpGuiCache->IsInFreeburn())
                        {
                            continue;
                        }
                    }
                    else if (lpDriveThroughInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_BODYSHOP)
                    {
                        lfBodyShopDistance    = 0.0f;
                        liActiveBodyShopIndex = -1;
                    }

                    mSatNavIconInfo[miNumUsedIcons] = *lpDriveThroughInfo;
                    ++miNumUsedIcons;
                }
                else if (!mpGuiCache->GetInEventColouringGate() && mpGuiCache->IsCarUnlockPending()
                         && lpDriveThroughInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_JUNKYARD)
                {
                    lfCurrentJunkyardDistance = rw::math::vpu::MagnitudeSquared(
                        Vector3(lpDriveThroughInfo->GetPositionLane().mV) - Vector3(mPlayerIconInfo.GetPositionLane().mV));
                    if (lfCurrentJunkyardDistance < lfJunkyardDistance)
                    {
                        lfJunkyardDistance    = lfCurrentJunkyardDistance;
                        liActiveJunkYardIndex = liIndex;
                    }
                }
                else if (lpDriveThroughInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_BODYSHOP
                         && ((mpGuiCache->GetShowNearestBodyShop() && mpGuiCache->IsInFreeburn()) || lbIsMarkedManOrRoadRage))
                {
                    lfCurrentBodyShopDistance = rw::math::vpu::MagnitudeSquared(
                        Vector3(lpDriveThroughInfo->GetPositionLane().mV) - Vector3(mPlayerIconInfo.GetPositionLane().mV));
                    if (lfCurrentBodyShopDistance < lfBodyShopDistance)
                    {
                        lfBodyShopDistance    = lfCurrentBodyShopDistance;
                        liActiveBodyShopIndex = liIndex;
                    }
                }
            }
        }

        if (liActiveJunkYardIndex != -1)
        {
            mSatNavIconInfo[miNumUsedIcons] = *mpGuiCache->GetDriveThrough(liActiveJunkYardIndex);
            ++miNumUsedIcons;
        }
        if (liActiveBodyShopIndex != -1)
        {
            mSatNavIconInfo[miNumUsedIcons] = *mpGuiCache->GetDriveThrough(liActiveBodyShopIndex);
            ++miNumUsedIcons;
        }
    }
}

// @ 0x82522588 (DWARF cpp:1497) -- the sat-nav pass: the road-sign / freeburn-challenge / world-icon refreshes, the qsort by
// icon type, then one of the 16 apt icons per record, and the unused ones hidden. Statements from the PS3 line table.
void MapIconManager::UpdateSatNavIcons()
{
    SatNavIconInfo*           lpSatNavIconInfo;
    SatNavMapIcon* lpSatNavIcon;
    MapIconBrnBase::IconState leIconState;
    char                      lacSatNavNameBuffer[128];
    Vector2                   lIconOffset;
    Vector2                   lv2PlayerPosition;
    bool                      lbIgnoreIconAlpha;
    s32                       liIndex;
    s32                       liStartPointOffset = 0;
    const GuiEventNetworkGameParams* lpGameParams;
    SatNavMapIcon* lpSatNavIconSet = mSatNavMapIcons;

    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 1533);
    lpGameParams = mpGuiCache->GetOnlineGameModeOptions();

    if (mbUseRoadSigns)
    {
        mRoadSignIconManager.Update();
    }

    if (mpGuiCache->GetGameMode() == E_MODE_ONLINE_FREE_BURN_LOBBY)
    {
        UpdateFreeburnChallengeIcons();
    }

    UpdateWorldIcons();

    CGS_ASSERT_AT(miNumUsedIcons >= 0, "miNumUsedIcons >= 0", CGS_ARTIST_FILE, 1552);
    CGS_ASSERT_AT(miNumUsedIcons <= KI_SATNAV_MAX_ICONS, "miNumUsedIcons <= KI_SATNAV_MAX_ICONS", CGS_ARTIST_FILE, 1553);
    CGS_ASSERT_STREAM_AT(miMaxNumberIcons >= 0, "Max icons is negative", CGS_ARTIST_FILE, 1554);

    s32 liNumIcons = rw::core::stdc::Min(miNumUsedIcons, miMaxNumberIcons);
    AddTeamToNetworkRivals();
    qsort(mSatNavIconInfo, liNumIcons, sizeof(SatNavIconInfo), IconDisplaySort);

    // The route start point takes the first component of the pool.
    if (mbShowingOnlineRoute && mSelectedLightTriggerID.IsValid() && miSelectedCheckpoint > 0)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(mSelectedLightTriggerID);
        lpSatNavIcon = lpSatNavIconSet;

        if (!mbIsActive)
        {
            lpSatNavIcon->SetAlpha(100.0f * (static_cast<f32>(MainMapRenderer::KU8_INACTIVE_ALPHA) / 255.0f));
        }
        else
        {
            lpSatNavIcon->SetAlpha(100.0f /* 0x82074AD0 */);
        }
        lpSatNavIcon->SetRotation(0.0f);
        lpSatNavIcon->SetPosition(MapTransform::WorldToDevice(lpEventStart->GetPosition(), true));
        lpSatNavIcon->SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_START_POINT);
        lpSatNavIcon->Update();
        liStartPointOffset = 1;
    }
    else if ((mbShowingPreRaceRoute || mbShowingCrashNavRoute) && muSelectedJunctionID != 0)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromJunctionID(muSelectedJunctionID);
        lpSatNavIcon = lpSatNavIconSet;

        if (!mbIsActive)
        {
            lpSatNavIcon->SetAlpha(100.0f * (static_cast<f32>(MainMapRenderer::KU8_INACTIVE_ALPHA) / 255.0f));
        }
        else
        {
            lpSatNavIcon->SetAlpha(100.0f /* 0x82074AD0 */);
        }
        lpSatNavIcon->SetRotation(0.0f);
        lpSatNavIcon->SetPosition(MapTransform::WorldToDevice(lpEventStart->GetPosition(), true));
        lpSatNavIcon->SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_PRERACE_START_POINT);
        lpSatNavIcon->Update();
        liStartPointOffset = 1;
    }

    lv2PlayerPosition = MapTransform::Flatten(mpGuiCache->GetPlayerInfo()->mv3PlayerCarPosition);

    for (liIndex = 0; liIndex < liNumIcons; ++liIndex)
    {
        CGS_ASSERT_AT(liIndex + liStartPointOffset < miMaxNumberIcons, "Run out of icons to show", CGS_ARTIST_FILE, 1627);

        lIconOffset.SetZero();
        leIconState       = MapIconBrnBase::E_ICONSTATE_INVISIBLE;
        lbIgnoreIconAlpha = false;
        lpSatNavIcon      = &lpSatNavIconSet[liIndex + liStartPointOffset];
        lpSatNavIconInfo  = &mSatNavIconInfo[liIndex];

        switch (lpSatNavIconInfo->GetIconType())
        {
            case SatNavIconInfo::E_SATNAVICON_PLAYER_CAR:
            {
                switch (mpGuiCache->GetGameMode())
                {
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
                        leIconState = KAE_LOBBY_COLOUR_TO_PLAYER_ICON[
                            mpGuiCache->GetOnlinePlayerColourFromARCI(mpGuiCache->GetPlayerActiveRaceCarIndex())];
                        break;

                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME:
                        leIconState = MapIconBrnBase::E_ICONSTATE_PLAYER_ONLINE;
                        break;

                    default:
                        leIconState = MapIconBrnBase::E_ICONSTATE_PLAYER_OFFLINE;
                        break;
                }

                if (mbRotateSatNav)
                {
                    lpSatNavIcon->SetRotation(0.0f);
                }
                else
                {
                    lpSatNavIcon->SetRotation((-1.0f * lpSatNavIconInfo->GetRotation()) + rw::math::fpu::PI);
                }

                // On the large map in freeburn, the player icon fades next to an event icon.
                if (meIconSizeMode == E_ICONSIZE_LARGE && mpGuiCache->GetGameMode() == E_MODE_NONE)
                {
                    Vector2 lv2PlayerScreenPos = MapTransform::WorldToDevice(mpGuiCache->GetPlayerInfo()->mv3PlayerCarPosition, false);
                    Vector2 lv2IconPositions[EventIconManager::KI_MAX_2DEVENTICONS];
                    s32     liNumEventIcons;
                    s32     liEventIconIndex;

                    mEventIconManager.GetEventIconPositions(lv2IconPositions, &liNumEventIcons);
                    for (liEventIconIndex = 0; liEventIconIndex < liNumEventIcons; ++liEventIconIndex)
                    {
                        if (rw::math::vpu::MagnitudeSquared(lv2PlayerScreenPos - lv2IconPositions[liEventIconIndex]) < KF_PLAYER_EVENT_ALPHA_DISTANCE)
                        {
                            lpSatNavIcon->SetAlpha(KF_PLAYER_EVENT_ALPHA_AMOUNT);
                            lbIgnoreIconAlpha = true;
                            break;
                        }
                    }
                }
                break;
            }

            case SatNavIconInfo::E_SATNAVICON_RIVAL:
                // In offline freeburn the plain rivals only show with the id-200 option.
                if (!mbShowOffLineRivalsOnSatNav && mpGuiCache->GetGameMode() == E_MODE_NONE)
                {
                    break;
                }
                // Falls through.

            case SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL:
                if (mpGuiCache->GetGameMode() != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN
                    || mpGuiCache->GetCurrentOnlinePlayerTeam(mpGuiCache->GetPlayerActiveRaceCarIndex())
                        != BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM)
                {
                    f32 lfRotation;

                    if (meIconSizeMode == E_ICONSIZE_SMALL)
                    {
                        if (mbRotateSatNav)
                        {
                            const GuiPlayerInfo* lpPlayerInfo = mpGuiCache->GetPlayerInfo();
                            CGS_ASSERT_AT(lpPlayerInfo != 0, "lpPlayerInfo", CGS_ARTIST_FILE, 1739);
                            lfRotation = lpPlayerInfo->mfRotation - lpSatNavIconInfo->GetRotation();
                        }
                        else
                        {
                            lfRotation = (-1.0f * lpSatNavIconInfo->GetRotation()) + rw::math::fpu::PI;
                        }
                        leIconState = GetSatNavIconStateForRival(lpSatNavIconInfo);
                    }
                    else
                    {
                        leIconState = GetCrashNavIconStateForRival(lpSatNavIconInfo);

                        char lacCarIdString[32];
                        CgsIDConvertToString(lpSatNavIconInfo->GetCgsId(), lacCarIdString);
                        lacCarIdString[31] = '\0';
                        CgsCore::SPrintf(lacSatNavNameBuffer, 127, "CAR_%s", lacCarIdString);
                        lpSatNavIcon->SetIconText(lacSatNavNameBuffer, true);
                        lfRotation = (-1.0f * lpSatNavIconInfo->GetRotation()) + rw::math::fpu::PI;
                    }
                    lpSatNavIcon->SetRotation(lfRotation);
                }
                break;

            case SatNavIconInfo::E_SATNAVICON_MARKED_MAN:
                leIconState = MapIconBrnBase::E_ICONSTATE_RIVAL;
                if (mbRotateSatNav)
                {
                    const GuiPlayerInfo* lpPlayerInfo = mpGuiCache->GetPlayerInfo();
                    CGS_ASSERT_AT(lpPlayerInfo != 0, "lpPlayerInfo", CGS_ARTIST_FILE, 1776);
                    lpSatNavIcon->SetRotation(lpPlayerInfo->mfRotation - lpSatNavIconInfo->GetRotation());
                }
                else
                {
                    lpSatNavIcon->SetRotation((-1.0f * lpSatNavIconInfo->GetRotation()) + rw::math::fpu::PI);
                }
                break;

            case SatNavIconInfo::E_SATNAVICON_LANDMARK:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1791);
                    if (mpGuiCache->GetInEventColouringGate())
                    {
                        if (IsTrackedIcon(lpSatNavIconInfo))
                        {
                            if (IsFinishIcon(lpSatNavIconInfo))
                            {
                                leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH;
                            }
                            else
                            {
                                leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKTRACKED;
                            }
                            lpSatNavIcon->SetRotation(0.0f);
                        }
                        else if (IsPendingRaceLandmark(lpSatNavIconInfo))
                        {
                            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1810);
                            GuiTracker* lpGuiTracker = mpGuiCache->GetGuiTracker();
                            CGS_ASSERT_AT(lpGuiTracker != 0, "lpGuiTracker", CGS_ARTIST_FILE, 1813);

                            // The pending landmark only shows while the tracked one is in view.
                            const s32 liTrackedIndex = lpGuiTracker->GetCurrentlyTrackedIndex();
                            const GuiTracker::TrackerInfo* lpTrackerInfo = lpGuiTracker->GetTrackerInformation(liTrackedIndex);
                            CGS_ASSERT_AT(lpTrackerInfo != 0, "lpTrackerInfo", CGS_ARTIST_FILE, 1819);
                            if (MapTransform::IsWithinViewport(lpTrackerInfo->mv3Position, 0.0f, 0.0f))
                            {
                                if (IsFinishIcon(lpSatNavIconInfo))
                                {
                                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH_PENDING;
                                }
                                else
                                {
                                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARK_PENDING;
                                }
                            }
                        }
                    }
                    else if (IsFinishIcon(lpSatNavIconInfo))
                    {
                        leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH;
                    }
                    else if (IsTrackedIcon(lpSatNavIconInfo))
                    {
                        leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKTRACKED;
                    }
                    else if (IsStartIcon(lpSatNavIconInfo))
                    {
                        leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKSTART;
                    }
                    else
                    {
                        leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARK;
                    }
                }
                else if (mbShowingOnlineRoute || mbShowingPreRaceRoute || mbShowingCrashNavRoute)
                {
                    MapIconBrnBase::IconState leCheckpointIconState;
                    MapIconBrnBase::IconState leFinishPointIconState;
                    s32 liActiveLandmarkIndex;
                    s32 liCheckpointIndex     = -1;
                    s32 liDuplicateIconNumber = 0;
                    s32 liDuplicateIconCount  = 0;

                    leCheckpointIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_CHECKPOINT;
                    if (mbShowingOnlineRoute)
                    {
                        leFinishPointIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_FINISH_POINT;
                    }
                    else if (mbShowingCrashNavRoute || mpGuiCache->GetInEventColouringGate())
                    {
                        leFinishPointIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_FINISH_POINT;
                    }
                    else
                    {
                        leFinishPointIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_PRERACE_FINISH_POINT;
                    }

                    for (liActiveLandmarkIndex = 0; liActiveLandmarkIndex < mpGuiCache->GetNumActiveLandmarks(); ++liActiveLandmarkIndex)
                    {
                        if (lpSatNavIconInfo->GetLandmarkIndexHalf() == mpGuiCache->GetActiveLandmarks()[liActiveLandmarkIndex])
                        {
                            if (liCheckpointIndex == -1 || liActiveLandmarkIndex + 1 == miSelectedCheckpoint)
                            {
                                liCheckpointIndex = liActiveLandmarkIndex + 1;
                            }
                        }
                    }
                    CGS_ASSERT_AT(liCheckpointIndex != -1, "liCheckpointIndex != -1", CGS_ARTIST_FILE, 1900);

                    if (lpGameParams->meGameMode != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN
                        && liCheckpointIndex == mpGuiCache->GetNumActiveLandmarks())
                    {
                        for (liActiveLandmarkIndex = 0; liActiveLandmarkIndex < liNumIcons; ++liActiveLandmarkIndex)
                        {
                            if (lpSatNavIconInfo->GetLandmarkIndexHalf() == mSatNavIconInfo[liActiveLandmarkIndex].GetLandmarkIndexHalf())
                            {
                                if (liActiveLandmarkIndex < liIndex)
                                {
                                    ++liDuplicateIconNumber;
                                }
                                ++liDuplicateIconCount;
                            }
                        }
                        lIconOffset.SetY(static_cast<f32>(liDuplicateIconCount - liDuplicateIconNumber - 1) * KF_ONLINE_CHECKPOINT_Y_OFFSET);
                        leIconState = leFinishPointIconState;
                    }
                    else
                    {
                        for (liActiveLandmarkIndex = 0; liActiveLandmarkIndex < liNumIcons; ++liActiveLandmarkIndex)
                        {
                            if (lpSatNavIconInfo->GetLandmarkIndexHalf() == mSatNavIconInfo[liActiveLandmarkIndex].GetLandmarkIndexHalf())
                            {
                                if (liActiveLandmarkIndex < liIndex)
                                {
                                    ++liDuplicateIconNumber;
                                }
                                ++liDuplicateIconCount;
                            }
                        }

                        if (liDuplicateIconNumber == 0
                            && lpSatNavIconInfo->GetLandmarkIndexHalf() == mpGuiCache->GetActiveLandmarks()[mpGuiCache->GetNumActiveLandmarks() - 1]
                            && lpGameParams->meGameMode != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
                        {
                            lIconOffset.SetY(static_cast<f32>(liDuplicateIconCount - 1) * KF_ONLINE_CHECKPOINT_Y_OFFSET);
                            leIconState = leFinishPointIconState;
                        }
                        else
                        {
                            lIconOffset.SetY(static_cast<f32>(liDuplicateIconCount - liDuplicateIconNumber - 1) * KF_ONLINE_CHECKPOINT_Y_OFFSET);
                            // Only the top icon of a stack carries its number.
                            if (liDuplicateIconCount - liDuplicateIconNumber - 1 == 0)
                            {
                                CgsCore::SPrintf(lacSatNavNameBuffer, 128, "%d", liCheckpointIndex);
                            }
                            else
                            {
                                CgsCore::SPrintf(lacSatNavNameBuffer, 128, "", liCheckpointIndex);
                            }
                            lpSatNavIcon->SetIconText(lacSatNavNameBuffer, false);
                            leIconState = leCheckpointIconState;
                        }
                    }
                }
                else if (IsStartIcon(lpSatNavIconInfo))
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_LANDMARKSTART;
                }
                else if (IsFinishIcon(lpSatNavIconInfo))
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_LANDMARKFINISH;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_FREEBURN_CHALLENGE:
                leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_FREEBURN_CHALLENGE;
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_JUNKYARD:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_JUNKYARD;
                }
                else
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_JUNKYARD;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_BODYSHOP:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_BODYSHOP;
                }
                else
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_BODYSHOP;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_CAR_PARK:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_CAR_PARK;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_GAS_STATION:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_GAS_STATION;
                }
                else
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_GAS_STATION;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_PAINT_SHOP:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_PAINT_SHOP;
                }
                else
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_PAINT_SHOP;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;
        }

        if (!mbIconsVisible)
        {
            leIconState = MapIconBrnBase::E_ICONSTATE_INVISIBLE;
        }

        if (leIconState != MapIconBrnBase::E_ICONSTATE_INVISIBLE && meIconSizeMode == E_ICONSIZE_SMALL)
        {
            lpSatNavIcon->SetAlpha(CalculateAlpha(Vector3(lpSatNavIconInfo->GetPositionLane().mV), lv2PlayerPosition));
        }
        else if (!mbIsActive)
        {
            lpSatNavIcon->SetAlpha(100.0f * (static_cast<f32>(MainMapRenderer::KU8_INACTIVE_ALPHA) / 255.0f));
        }
        else if (!lbIgnoreIconAlpha)
        {
            lpSatNavIcon->SetAlpha(100.0f /* 0x82074AD0 */);
        }

        lpSatNavIcon->SetPosition(MapTransform::WorldToDevice(Vector3(lpSatNavIconInfo->GetPositionLane().mV), true) + lIconOffset);
        lpSatNavIcon->SetState(leIconState);
        lpSatNavIcon->Update();
    }

    // With no checkpoint selected the start point follows the route's icons.
    if (mbShowingOnlineRoute && mSelectedLightTriggerID.IsValid() && miSelectedCheckpoint == 0)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(mSelectedLightTriggerID);
        CGS_ASSERT_AT(liIndex < miMaxNumberIcons, "Run out of icons to show the start point", CGS_ARTIST_FILE, 2119);
        lpSatNavIcon = &lpSatNavIconSet[liIndex];

        if (!mbIsActive)
        {
            lpSatNavIcon->SetAlpha(100.0f * (static_cast<f32>(MainMapRenderer::KU8_INACTIVE_ALPHA) / 255.0f));
        }
        else
        {
            lpSatNavIcon->SetAlpha(100.0f /* 0x82074AD0 */);
        }
        lpSatNavIcon->SetRotation(0.0f);
        lpSatNavIcon->SetPosition(MapTransform::WorldToDevice(lpEventStart->GetPosition(), true));
        lpSatNavIcon->SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_START_POINT);
        lpSatNavIcon->Update();
        ++liStartPointOffset;
    }

    // Hide the components that hold no icon this frame.
    for (liIndex += liStartPointOffset; liIndex < miMaxNumberIcons; ++liIndex)
    {
        lpSatNavIcon = &lpSatNavIconSet[liIndex];
        if (lpSatNavIcon->GetState() != MapIconBrnBase::E_ICONSTATE_INVISIBLE)
        {
            lpSatNavIcon->SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);
            lpSatNavIcon->Update();
        }
    }
}

// @ 0x825212C0 (DWARF cpp:842) -- the crash-nav pass: UpdateSatNavIcons' twin over the 50 CrashNavMapIcon components. It does
// not stamp teams, has no Burning Home Run test on the rivals, gives each icon its record's id and posts the bank (event 561).
void MapIconManager::UpdateCrashNavIcons()
{
    SatNavIconInfo*           lpSatNavIconInfo;
    CrashNavMapIcon* lpSatNavIcon;
    MapIconBrnBase::IconState leIconState;
    char                      lacSatNavNameBuffer[128];
    Vector2                   lIconOffset;
    Vector2                   lv2PlayerPosition;
    bool                      lbIgnoreIconAlpha;
    s32                       liIndex;
    s32                       liStartPointOffset = 0;
    const GuiEventNetworkGameParams* lpGameParams;
    CrashNavMapIcon* lpSatNavIconSet = mCrashNavIcons;

    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 877);
    lpGameParams = mpGuiCache->GetOnlineGameModeOptions();

    if (mbUseRoadSigns)
    {
        mRoadSignIconManager.Update();
    }

    if (mpGuiCache->GetGameMode() == E_MODE_ONLINE_FREE_BURN_LOBBY)
    {
        UpdateFreeburnChallengeIcons();
    }

    UpdateWorldIcons();

    CGS_ASSERT_AT(miNumUsedIcons >= 0, "miNumUsedIcons >= 0", CGS_ARTIST_FILE, 896);
    CGS_ASSERT_AT(miNumUsedIcons <= KI_SATNAV_MAX_ICONS, "miNumUsedIcons <= KI_SATNAV_MAX_ICONS", CGS_ARTIST_FILE, 897);
    CGS_ASSERT_STREAM_AT(miMaxNumberIcons >= 0, "Max icons is negative", CGS_ARTIST_FILE, 898);

    s32 liNumIcons = rw::core::stdc::Min(miNumUsedIcons, miMaxNumberIcons);
    qsort(mSatNavIconInfo, liNumIcons, sizeof(SatNavIconInfo), IconDisplaySort);

    // The route start point takes the first component of the pool.
    if (mbShowingOnlineRoute && mSelectedLightTriggerID.IsValid() && miSelectedCheckpoint > 0)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(mSelectedLightTriggerID);
        lpSatNavIcon = lpSatNavIconSet;

        if (!mbIsActive)
        {
            lpSatNavIcon->SetAlpha(100.0f * (static_cast<f32>(MainMapRenderer::KU8_INACTIVE_ALPHA) / 255.0f));
        }
        else
        {
            lpSatNavIcon->SetAlpha(100.0f /* 0x82074AD0 */);
        }
        lpSatNavIcon->SetRotation(0.0f);
        lpSatNavIcon->SetPosition(MapTransform::WorldToDevice(lpEventStart->GetPosition(), true));
        lpSatNavIcon->SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_START_POINT);
        lpSatNavIcon->Update();
        liStartPointOffset = 1;
    }
    else if ((mbShowingPreRaceRoute || mbShowingCrashNavRoute) && muSelectedJunctionID != 0)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromJunctionID(muSelectedJunctionID);
        lpSatNavIcon = lpSatNavIconSet;

        if (!mbIsActive)
        {
            lpSatNavIcon->SetAlpha(100.0f * (static_cast<f32>(MainMapRenderer::KU8_INACTIVE_ALPHA) / 255.0f));
        }
        else
        {
            lpSatNavIcon->SetAlpha(100.0f /* 0x82074AD0 */);
        }
        lpSatNavIcon->SetRotation(0.0f);
        lpSatNavIcon->SetPosition(MapTransform::WorldToDevice(lpEventStart->GetPosition(), true));
        leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_PRERACE_START_POINT;
        if (mbShowingCrashNavRoute)
        {
            leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_START_POINT;
        }
        lpSatNavIcon->SetState(leIconState);
        lpSatNavIcon->Update();
        liStartPointOffset = 1;
    }

    lv2PlayerPosition = MapTransform::Flatten(mpGuiCache->GetPlayerInfo()->mv3PlayerCarPosition);

    for (liIndex = 0; liIndex < liNumIcons; ++liIndex)
    {
        CGS_ASSERT_AT(liIndex + liStartPointOffset < miMaxNumberIcons, "Run out of icons to show", CGS_ARTIST_FILE, 973);

        lIconOffset.SetZero();
        leIconState       = MapIconBrnBase::E_ICONSTATE_INVISIBLE;
        lbIgnoreIconAlpha = false;
        lpSatNavIcon      = &lpSatNavIconSet[liIndex + liStartPointOffset];
        lpSatNavIconInfo  = &mSatNavIconInfo[liIndex];

        switch (lpSatNavIconInfo->GetIconType())
        {
            case SatNavIconInfo::E_SATNAVICON_PLAYER_CAR:
            {
                switch (mpGuiCache->GetGameMode())
                {
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
                        leIconState = KAE_LOBBY_COLOUR_TO_PLAYER_ICON[
                            mpGuiCache->GetOnlinePlayerColourFromARCI(mpGuiCache->GetPlayerActiveRaceCarIndex())];
                        break;

                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
                    case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME:
                        leIconState = MapIconBrnBase::E_ICONSTATE_PLAYER_ONLINE;
                        break;

                    default:
                        leIconState = MapIconBrnBase::E_ICONSTATE_PLAYER_OFFLINE;
                        break;
                }

                if (mbRotateSatNav)
                {
                    lpSatNavIcon->SetRotation(0.0f);
                }
                else
                {
                    lpSatNavIcon->SetRotation((-1.0f * lpSatNavIconInfo->GetRotation()) + rw::math::fpu::PI);
                }

                // On the large map in freeburn, the player icon fades next to an event icon.
                if (meIconSizeMode == E_ICONSIZE_LARGE && mpGuiCache->GetGameMode() == E_MODE_NONE)
                {
                    Vector2 lv2PlayerScreenPos = MapTransform::WorldToDevice(mpGuiCache->GetPlayerInfo()->mv3PlayerCarPosition, false);
                    Vector2 lv2IconPositions[EventIconManager::KI_MAX_2DEVENTICONS];
                    s32     liNumEventIcons;
                    s32     liEventIconIndex;

                    mEventIconManager.GetEventIconPositions(lv2IconPositions, &liNumEventIcons);
                    for (liEventIconIndex = 0; liEventIconIndex < liNumEventIcons; ++liEventIconIndex)
                    {
                        if (rw::math::vpu::MagnitudeSquared(lv2PlayerScreenPos - lv2IconPositions[liEventIconIndex]) < KF_PLAYER_EVENT_ALPHA_DISTANCE)
                        {
                            lpSatNavIcon->SetAlpha(KF_PLAYER_EVENT_ALPHA_AMOUNT);
                            lbIgnoreIconAlpha = true;
                            break;
                        }
                    }
                }
                break;
            }

            case SatNavIconInfo::E_SATNAVICON_RIVAL:
                // In offline freeburn the plain rivals only show with the id-200 option.
                if (!mbShowOffLineRivalsOnSatNav && mpGuiCache->GetGameMode() == E_MODE_NONE)
                {
                    break;
                }
                // Falls through.

            case SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL:
                {
                    f32 lfRotation;

                    if (meIconSizeMode == E_ICONSIZE_SMALL)
                    {
                        if (mbRotateSatNav)
                        {
                            const GuiPlayerInfo* lpPlayerInfo = mpGuiCache->GetPlayerInfo();
                            CGS_ASSERT_AT(lpPlayerInfo != 0, "lpPlayerInfo", CGS_ARTIST_FILE, 1077);
                            lfRotation = lpPlayerInfo->mfRotation - lpSatNavIconInfo->GetRotation();
                        }
                        else
                        {
                            lfRotation = (-1.0f * lpSatNavIconInfo->GetRotation()) + rw::math::fpu::PI;
                        }
                        leIconState = GetSatNavIconStateForRival(lpSatNavIconInfo);
                    }
                    else
                    {
                        leIconState = GetCrashNavIconStateForRival(lpSatNavIconInfo);

                        char lacCarIdString[32];
                        CgsIDConvertToString(lpSatNavIconInfo->GetCgsId(), lacCarIdString);
                        lacCarIdString[31] = '\0';
                        CgsCore::SPrintf(lacSatNavNameBuffer, 127, "CAR_%s", lacCarIdString);
                        lpSatNavIcon->SetIconText(lacSatNavNameBuffer, true);
                        lfRotation = (-1.0f * lpSatNavIconInfo->GetRotation()) + rw::math::fpu::PI;
                    }
                    lpSatNavIcon->SetRotation(lfRotation);
                }
                break;

            case SatNavIconInfo::E_SATNAVICON_MARKED_MAN:
                leIconState = MapIconBrnBase::E_ICONSTATE_RIVAL;
                if (mbRotateSatNav)
                {
                    const GuiPlayerInfo* lpPlayerInfo = mpGuiCache->GetPlayerInfo();
                    CGS_ASSERT_AT(lpPlayerInfo != 0, "lpPlayerInfo", CGS_ARTIST_FILE, 1114);
                    lpSatNavIcon->SetRotation(lpPlayerInfo->mfRotation - lpSatNavIconInfo->GetRotation());
                }
                else
                {
                    lpSatNavIcon->SetRotation((-1.0f * lpSatNavIconInfo->GetRotation()) + rw::math::fpu::PI);
                }
                break;

            case SatNavIconInfo::E_SATNAVICON_LANDMARK:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1129);
                    if (mpGuiCache->GetInEventColouringGate())
                    {
                        if (IsTrackedIcon(lpSatNavIconInfo))
                        {
                            if (IsFinishIcon(lpSatNavIconInfo))
                            {
                                leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH;
                            }
                            else
                            {
                                leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKTRACKED;
                            }
                            lpSatNavIcon->SetRotation(0.0f);
                        }
                        else if (IsPendingRaceLandmark(lpSatNavIconInfo))
                        {
                            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 1148);
                            GuiTracker* lpGuiTracker = mpGuiCache->GetGuiTracker();
                            CGS_ASSERT_AT(lpGuiTracker != 0, "lpGuiTracker", CGS_ARTIST_FILE, 1151);

                            // The pending landmark only shows while the tracked one is in view.
                            const s32 liTrackedIndex = lpGuiTracker->GetCurrentlyTrackedIndex();
                            const GuiTracker::TrackerInfo* lpTrackerInfo = lpGuiTracker->GetTrackerInformation(liTrackedIndex);
                            CGS_ASSERT_AT(lpTrackerInfo != 0, "lpTrackerInfo", CGS_ARTIST_FILE, 1157);
                            if (MapTransform::IsWithinViewport(lpTrackerInfo->mv3Position, 0.0f, 0.0f))
                            {
                                if (IsFinishIcon(lpSatNavIconInfo))
                                {
                                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH_PENDING;
                                }
                                else
                                {
                                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARK_PENDING;
                                }
                            }
                        }
                    }
                    else if (IsFinishIcon(lpSatNavIconInfo))
                    {
                        leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH;
                    }
                    else if (IsTrackedIcon(lpSatNavIconInfo))
                    {
                        leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKTRACKED;
                    }
                    else if (IsStartIcon(lpSatNavIconInfo))
                    {
                        leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKSTART;
                    }
                    else
                    {
                        leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARK;
                    }
                }
                else if (mbShowingOnlineRoute || mbShowingPreRaceRoute || mbShowingCrashNavRoute)
                {
                    MapIconBrnBase::IconState leCheckpointIconState;
                    MapIconBrnBase::IconState leFinishPointIconState;
                    s32 liActiveLandmarkIndex;
                    s32 liCheckpointIndex     = -1;
                    s32 liDuplicateIconNumber = 0;
                    s32 liDuplicateIconCount  = 0;

                    leCheckpointIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_CHECKPOINT;
                    if (mbShowingOnlineRoute)
                    {
                        leFinishPointIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_FINISH_POINT;
                    }
                    else if (mbShowingCrashNavRoute && mpGuiCache->GetInEventColouringGate())
                    {
                        leFinishPointIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_FINISH_POINT;
                    }
                    else
                    {
                        leFinishPointIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_PRERACE_FINISH_POINT;
                    }

                    for (liActiveLandmarkIndex = 0; liActiveLandmarkIndex < mpGuiCache->GetNumActiveLandmarks(); ++liActiveLandmarkIndex)
                    {
                        if (lpSatNavIconInfo->GetLandmarkIndexHalf() == mpGuiCache->GetActiveLandmarks()[liActiveLandmarkIndex])
                        {
                            if (liCheckpointIndex == -1 || liActiveLandmarkIndex + 1 == miSelectedCheckpoint)
                            {
                                liCheckpointIndex = liActiveLandmarkIndex + 1;
                            }
                        }
                    }
                    CGS_ASSERT_AT(liCheckpointIndex != -1, "liCheckpointIndex != -1", CGS_ARTIST_FILE, 1238);

                    if (lpGameParams->meGameMode != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN
                        && liCheckpointIndex == mpGuiCache->GetNumActiveLandmarks())
                    {
                        for (liActiveLandmarkIndex = 0; liActiveLandmarkIndex < liNumIcons; ++liActiveLandmarkIndex)
                        {
                            if (lpSatNavIconInfo->GetLandmarkIndexHalf() == mSatNavIconInfo[liActiveLandmarkIndex].GetLandmarkIndexHalf())
                            {
                                if (liActiveLandmarkIndex < liIndex)
                                {
                                    ++liDuplicateIconNumber;
                                }
                                ++liDuplicateIconCount;
                            }
                        }
                        lIconOffset.SetY(static_cast<f32>(liDuplicateIconCount - liDuplicateIconNumber - 1) * KF_ONLINE_CHECKPOINT_Y_OFFSET);
                        leIconState = leFinishPointIconState;
                    }
                    else
                    {
                        for (liActiveLandmarkIndex = 0; liActiveLandmarkIndex < liNumIcons; ++liActiveLandmarkIndex)
                        {
                            if (lpSatNavIconInfo->GetLandmarkIndexHalf() == mSatNavIconInfo[liActiveLandmarkIndex].GetLandmarkIndexHalf())
                            {
                                if (liActiveLandmarkIndex < liIndex)
                                {
                                    ++liDuplicateIconNumber;
                                }
                                ++liDuplicateIconCount;
                            }
                        }

                        if (liDuplicateIconNumber == 0
                            && lpSatNavIconInfo->GetLandmarkIndexHalf() == mpGuiCache->GetActiveLandmarks()[mpGuiCache->GetNumActiveLandmarks() - 1]
                            && lpGameParams->meGameMode != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN)
                        {
                            lIconOffset.SetY(static_cast<f32>(liDuplicateIconCount - 1) * KF_ONLINE_CHECKPOINT_Y_OFFSET);
                            leIconState = leFinishPointIconState;
                        }
                        else
                        {
                            lIconOffset.SetY(static_cast<f32>(liDuplicateIconCount - liDuplicateIconNumber - 1) * KF_ONLINE_CHECKPOINT_Y_OFFSET);
                            // Only the top icon of a stack carries its number.
                            if (liDuplicateIconCount - liDuplicateIconNumber - 1 == 0)
                            {
                                CgsCore::SPrintf(lacSatNavNameBuffer, 128, "%d", liCheckpointIndex);
                            }
                            else
                            {
                                CgsCore::SPrintf(lacSatNavNameBuffer, 128, "", liCheckpointIndex);
                            }
                            lpSatNavIcon->SetIconText(lacSatNavNameBuffer, false);
                            leIconState = leCheckpointIconState;
                        }
                    }
                }
                else if (IsStartIcon(lpSatNavIconInfo))
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_LANDMARKSTART;
                }
                else if (IsFinishIcon(lpSatNavIconInfo))
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_LANDMARKFINISH;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_FREEBURN_CHALLENGE:
                leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_FREEBURN_CHALLENGE;
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_JUNKYARD:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_JUNKYARD;
                }
                else
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_JUNKYARD;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_BODYSHOP:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_BODYSHOP;
                }
                else
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_BODYSHOP;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_CAR_PARK:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_CAR_PARK;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_GAS_STATION:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_GAS_STATION;
                }
                else
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_GAS_STATION;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;

            case SatNavIconInfo::E_SATNAVICON_PAINT_SHOP:
                if (meIconSizeMode == E_ICONSIZE_SMALL)
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_SATNAV_PAINT_SHOP;
                }
                else
                {
                    leIconState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_PAINT_SHOP;
                }
                lpSatNavIcon->SetRotation(0.0f);
                break;
        }

        if (!mbIconsVisible)
        {
            leIconState = MapIconBrnBase::E_ICONSTATE_INVISIBLE;
        }

        if (leIconState != MapIconBrnBase::E_ICONSTATE_INVISIBLE && meIconSizeMode == E_ICONSIZE_SMALL)
        {
            lpSatNavIcon->SetAlpha(CalculateAlpha(Vector3(lpSatNavIconInfo->GetPositionLane().mV), lv2PlayerPosition));
        }
        else if (!mbIsActive)
        {
            lpSatNavIcon->SetAlpha(100.0f * (static_cast<f32>(MainMapRenderer::KU8_INACTIVE_ALPHA) / 255.0f));
        }
        else if (!lbIgnoreIconAlpha)
        {
            lpSatNavIcon->SetAlpha(100.0f /* 0x82074AD0 */);
        }

        // The record's id (its low word) goes with the icon: ARTIST 0x825222BC..0x825222C4.
        lpSatNavIcon->muId = static_cast<u32>(lpSatNavIconInfo->GetCgsId());
        lpSatNavIcon->SetPosition(MapTransform::WorldToDevice(Vector3(lpSatNavIconInfo->GetPositionLane().mV), true) + lIconOffset);
        lpSatNavIcon->SetState(leIconState);
        lpSatNavIcon->Update();
    }

    // With no checkpoint selected the start point follows the route's icons.
    if (mbShowingOnlineRoute && mSelectedLightTriggerID.IsValid() && miSelectedCheckpoint == 0)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpEventStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(mSelectedLightTriggerID);
        CGS_ASSERT_AT(liIndex < miMaxNumberIcons, "Run out of icons to show the start point", CGS_ARTIST_FILE, 1459);
        lpSatNavIcon = &lpSatNavIconSet[liIndex];

        if (!mbIsActive)
        {
            lpSatNavIcon->SetAlpha(100.0f * (static_cast<f32>(MainMapRenderer::KU8_INACTIVE_ALPHA) / 255.0f));
        }
        else
        {
            lpSatNavIcon->SetAlpha(100.0f /* 0x82074AD0 */);
        }
        lpSatNavIcon->SetRotation(0.0f);
        lpSatNavIcon->SetPosition(MapTransform::WorldToDevice(lpEventStart->GetPosition(), true));
        lpSatNavIcon->SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_START_POINT);
        lpSatNavIcon->Update();
        ++liStartPointOffset;
    }

    // Hide the components that hold no icon this frame.
    for (liIndex += liStartPointOffset; liIndex < miMaxNumberIcons; ++liIndex)
    {
        lpSatNavIcon = &lpSatNavIconSet[liIndex];
        if (lpSatNavIcon->GetState() != MapIconBrnBase::E_ICONSTATE_INVISIBLE)
        {
            lpSatNavIcon->SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);
            lpSatNavIcon->Update();
        }
    }

    if (mpStateInterface != 0)
    {
        GuiEventMapIconStatus lGuiEventMapIconStatus;
        lGuiEventMapIconStatus.lpSatNavIcons   = lpSatNavIconSet;
        lGuiEventMapIconStatus.liNumberOfIcons = miNumUsedIcons;
        mpStateInterface->OutputGuiEvent(lGuiEventMapIconStatus);   // id 561
    }
}

// DWARF cpp:3250 (local lbIsLandmark :3252). Always inlined in ARTIST (no out-of-line copy): IsActiveLandmark 0x8250A98C, 0x8250AB5C.
bool MapIconManager::IsLandmark(const SatNavIconInfo* lpSatNavIconInfo)
{
    bool lbIsLandmark = lpSatNavIconInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_LANDMARK;
    return lbIsLandmark;
}

// DWARF cpp:3229 (local lbIsRival :3231, three GetIconType calls). Always inlined in ARTIST (no out-of-line copy):
// GetRivalIconAtIndex 0x824FA8B8 tests the three types.
bool MapIconManager::IsRival(const SatNavIconInfo* lpSatNavIconInfo) const
{
    bool lbIsRival = lpSatNavIconInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL ||
        lpSatNavIconInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_MARKED_MAN ||
        lpSatNavIconInfo->GetIconType() == SatNavIconInfo::E_SATNAVICON_RIVAL;
    return lbIsRival;
}

// =====================================================================================
// ⭐ FIX1 (2026-08-29, main-menu closure wave). The five per-filter setters
// CrashNavMap::SetFilterFromPanel @0x824CC0E0 pushes at the manager in one run. They were
// declared by the F3 grow but had no bodies anywhere in the tree -- a guaranteed LNK2019
// against the mounted BrnCrashNavMap.cpp. Store-for-store from the X360 exports; every
// access is BY NAME over the members the header already pins at the measured offsets.
// =====================================================================================

// @0x824F4F68 -- one store, `stbx r4, r3, 0xA9F4`. No assert, no guard.
void MapIconManager::SetShowDrivethrus(bool lbShowDrivethrus)
{
    mbShowingDriveThrus = lbShowDrivethrus;   // X360 +0xA9F4
}

// @0x824F4F78 -- assert then one store at +0x7080. The assert reads the SHOW flag
// (`lbzx r11, r31, 0xA9F4`) and only fires when the caller asks for selection while
// drive-throughs are hidden; it is non-gating, the store happens either way.
void MapIconManager::SetAllowDriveThruSelection(bool lbAllowDriveThruSelection)
{
    CGS_ASSERT_AT(mbShowingDriveThrus || !lbAllowDriveThruSelection,
        "mbShowingDriveThrus || !lbAllowDriveThruSelection",
            CGS_ARTIST_FILE, 3409 /* ARTIST 0x824F4FBC */);   // cpp:3409


    mbAllowDriveThruSelection = lbAllowDriveThruSelection;   // X360 +0x7080
}

// @0x824F4FF0 -- one store, `stb r4, 0x7081(r3)`.
void MapIconManager::SetAllowRivalSelection(bool lbAllowRivalSelection)
{
    mbAllowRivalSelection = lbAllowRivalSelection;   // X360 +0x7081
}

// @0x825123E0 -- assert "lpStateInterface" (cpp:3457), then a CHANGE-GUARDED arm: only
// when the requested flag differs from the latched one at +0xA1B0 does it touch the
// embedded road-sign manager (at +0x7090). Turning ON runs SetupComponent first, then
// SetSignsVisible(1); turning OFF is SetSignsVisible(0) alone. Both arms latch the flag;
// the unchanged path latches nothing (the console falls straight through to the epilogue).
void MapIconManager::SetUseRoadSigns(bool lbUseRoadSigns, CgsGui::StateInterface* lpStateInterface)
{
    CGS_ASSERT_AT(lpStateInterface != 0,
        "lpStateInterface",
            "..\\..\\..\\GameSource\\Gui/SatNav/BrnMapIconManager.cpp", 3457 /* ARTIST 0x82512404 */);   // cpp:3457


    if (mbUseRoadSigns != lbUseRoadSigns)
    {
        if (lbUseRoadSigns)
        {
            mRoadSignIconManager.SetupComponent();
            mRoadSignIconManager.SetSignsVisible(true);
        }
        else
        {
            mRoadSignIconManager.SetSignsVisible(false);
        }

        mbUseRoadSigns = lbUseRoadSigns;   // X360 +0xA1B0
    }
}

// @0x82523820 -- assert "lpStateInterface" (cpp:3493), then the same change-guard shape
// over meEventIconDisplayType (+0xA9F0). The one-past-the-end sentinel
// E_ICON_DISPLAY_TYPE_COUNT (5, `cmpwi cr6, r30, 5`) means "release"; anything else
// re-prepares the embedded EventIconManager (+0xA1B4) with the manager's own GuiCache
// (`lwzx r5, r31, 0xA9F8`).
//
// ⚠️ PPC FLOAT-ARG GPR SKIP. lfOptionalFadeDuration is argument 3 and rides f1, so its
// GPR slot (r6) is SKIPPED and the two trailing args land in r7/r8 -- which is exactly
// what the asm does (`mr r28, r7` / `mr r27, r8`) and why Hex-Rays renders a garbage
// `int a4` here. The DWARF row governs the host signature; see the same note in
// BrnCrashNavMap.cpp at the call site.
void MapIconManager::SetUseEventIcons(GuiEventDrawEventIcons::EIconDisplayType leIconDisplayType,
                                      CgsGui::StateInterface* lpStateInterface,
                                      f32 lfValue,
                                      u32* lpuUnknown,
                                      s32 liUnknown)
{
    CGS_ASSERT_AT(lpStateInterface != 0, "lpStateInterface", CGS_ARTIST_FILE, 3493);   // cpp:3493

    if (meEventIconDisplayType != leIconDisplayType)
    {
        // ARTIST 0x82523898 `beq` to the release arm on COUNT: the Prepare arm is the fall-through, so it is
        // the `if` (the release call sits last, 0x825238C8).
        if (leIconDisplayType != GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT)
        {
            mEventIconManager.Prepare(lpStateInterface, mpGuiCache, lfValue,
                                      static_cast<s32>(leIconDisplayType),
                                      lpuUnknown, liUnknown);
        }
        else
        {
            mEventIconManager.ReleaseResources(lpStateInterface, lfValue);
        }
        // One store after both arms: ARTIST's two `stw r30` (0x825238B8 / 0x825238CC) write the parameter
        // register in each arm's tail.
        meEventIconDisplayType = leIconDisplayType;
    }
}

}

#undef CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H
#undef CGS_ARTIST_FILE_BRNGUICACHE_H
