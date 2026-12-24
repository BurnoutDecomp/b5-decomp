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
// NAMED GATES remaining (each one-shot logged at its site): the online-route
// start/finish-point lookups.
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
        SatNavIconInfo& lrIcon = mSatNavIconInfo[liIndex];

        const s8 li8IconType = lrIcon.GetIconTypeByte();
        CGS_ASSERT_AT(li8IconType >= 0, "leIconType >= 0", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H, 1911);
        CGS_ASSERT_AT(li8IconType < SatNavIconInfo::E_SATNAVICON_MAX, "leIconType < E_SATNAVICON_MAX", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H, 1912);

        if (li8IconType == SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL)
        {
            const EActiveRaceCarIndex leActiveRaceCarIndex = lrIcon.GetActiveRaceCarIndex();
            // The two lePlayerActiveRaceCarIndex asserts are GetCurrentOnlinePlayerTeam's own (BrnGuiCache.h:3664 / :3665,
            // ARTIST 0x824F50CC / 0x824F50EC).
            const s32 li8PlayerTeam = mpGuiCache->GetCurrentOnlinePlayerTeam(leActiveRaceCarIndex);
            // X360 GsmIO::E_PLAYER_TEAM_START == 0 (E_PLAYER_TEAM_NONE here), GsmIO::E_PLAYER_TEAM_COUNT == 9.
            CGS_ASSERT_AT(li8PlayerTeam >= BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_NONE,
                       "lePlayerTeam >= GsmIO::E_PLAYER_TEAM_START", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H, 1929);
            CGS_ASSERT_AT(li8PlayerTeam < BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_COUNT,
                       "lePlayerTeam < GsmIO::E_PLAYER_TEAM_COUNT", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H, 1930);

            lrIcon.SetPlayerTeamByte(static_cast<s8>(li8PlayerTeam));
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

    mi8CurrentEventIndex = 0;          // +0x998 (stb 0)
    mOwnerId             = E_OWNERID_INVALID;
    miNumUsedIcons       = 0;
    miMaxNumberIcons     = 0;
    mpStateInterface     = 0;
    meIconSizeMode       = E_ICONSIZE_SMALL;
    mbIsDisplayingEventInfo = false;   // +0xAA18
    meIconFilterMode     = E_ICONFILTER_ALL;
    mbRivalFovFreeburn   = false;      // +0xAA19
    mbUseTrajectory      = false;      // +0xAA1B (ARTIST stores it before +0xAA1A: 0x824FA1E0 then 0x824FA1E8)
    mbRivalFovRace       = false;      // +0xAA1A
    mbRotateSatNav       = false;      // +0xAA1C
    mbShowOffLineRivalsOnSatNav = false; // +0xAA1D (the halfword-1 store's zero byte)
    mbIconsVisible       = true;       // +0xAA1E (the halfword-1 store's one byte)
    mbIsActive           = true;       // +0xAA22
    for (s32 liIndex = 0; liIndex < KI_MAX_CRASHNAV_MAP_ICONS; ++liIndex)
    {
        mCrashNavIcons[liIndex].SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);   // icon vtable slot 4
    }
    mbShowingOnlineRoute = false;      // +0xAA1F
    mbShowingCrashNavRoute = false;    // +0xAA21
    mbShowingPreRaceRoute  = false;    // +0xAA20
    miSelectedCheckpoint = 0;          // +0xAA14
    mSelectedLightTriggerID.SetInvalid(); // +0xAA0C (stw -1)
    mbUseRoadSigns       = false;      // +0xA1B0
    mbAllowDriveThruSelection = false; // +0x7080
    mbAllowRivalSelection     = false; // +0x7081
    muSelectedJunctionID = 0;          // +0xAA10
    meEventIconDisplayType = GuiEventDrawEventIcons::E_ICON_DISPLAY_TYPE_COUNT; // +0xA9F0 = 5
    mbShowingDriveThrus  = true;       // +0xA9F4 (stb 1)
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
    if (!(lCurrentOwnerId == mOwnerId && mOwnerId != E_OWNERID_INVALID))
    {
        mpStateInterface = lpStateInterface;

        if (liMaxNumberIcons > 0)
        {
            // [H3c/F3] the per-icon component bind pass (the X360 loop @0x82520E70..):
            // per icon a SPrintf'd "%s%d" name, the crash-nav ELEMENT Construct +
            // SetState(INVISIBLE) + dirty-flag raise, and -- for icons 0..15 -- the
            // sat-nav pair: SatNavMapIcon::Construct (slot 0 of the icon vtable),
            // FlaptManager::GetFile(0), the component Prepare (clip bind + icon reset)
            // and a final SetState(INVISIBLE). BOTH halves are now landed.
            //
            // The X360 keeps two independent cursors over the loop: r31 (v50) walks the
            // crash-nav pool at icon+0x90 with stride 0x1F0, r14 (v49) walks the sat-nav
            // pool with stride 0x60. It bounds-checks NEITHER against its pool size -- the
            // "Max icons is larger than possible max icons" assert (:302, both pools are
            // 50/16-shaped) fires AFTER the loop. Transcribed as the console has it; the
            // sat-nav half keeps its own `liIndex < 16` arm because that IS a console test.
            char lacText[256];
            for (s32 liIndex = 0; liIndex < liMaxNumberIcons; ++liIndex)
            {
                // ---- the crash-nav element half (X360 @0x82520E70..0x82520EAC) ----
                CgsCore::SPrintf(lacText, 256, "%s%d", lpcComponentName, liIndex);

                // `(**(icon-0x90))(icon-0x90, name, iface, parentName)` -- the ELEMENT's
                // own vtable slot 0, i.e. CrashNavMapIcon::Construct @0x824481A8.
                // THIS is what installs mpStateInterface on every pooled element; without
                // it CrashNavMapIcon::Update's first AddOutputAptViewState asserts
                // mpStateInterface null (CgsGuiComponent.cpp) and then dereferences it.
                mCrashNavIcons[liIndex].Construct(lacText, lpStateInterface, lpcIconParentName);
                // `((*icon)[4])(icon, 0)` -- icon vtable slot 4 == SetState. Construct has
                // just stored meState = 0, so this compares equal and does nothing; the two
                // dirty bytes are therefore raised explicitly right after, exactly as the
                // console's `stb 1, 0x15C/0x15D` pair does.
                mCrashNavIcons[liIndex].SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);
                mCrashNavIcons[liIndex].mbIsDirty        = true;   // icon+0x15C
                mCrashNavIcons[liIndex].mbDirtyIconState = true;   // icon+0x15D

                if (liIndex < KI_MAX_SATNAV_MAP_ICONS)
                {
                    CgsCore::SPrintf(lacText, 256, "%s%d", lpcComponentName, liIndex);

                    mSatNavMapIcons[liIndex].Construct(lacText, lpStateInterface,
                                                       lpcIconParentName);

                    CgsGui::GuiAccessPointers* lpAccessPointers =
                        lpStateInterface->GetAccessPointers();
                    CGS_ASSERT(lpAccessPointers != 0,
                               "mpAccessPointers != NULL");   // CgsGuiStateInterface.h:344 (non-gating)
                    BrnFlapt::FlaptManager* lpFlaptManager =
                        lpAccessPointers->GetFlaptManager();
                    CGS_ASSERT(lpFlaptManager != 0,
                               "NULL != mpFlaptManager");     // CgsGuiShared.h:194 (non-gating)

                    BrnFlapt::FileRef lFile = lpFlaptManager->GetFile(BrnFlapt::E_FLAPTFILE_HUD);
                    mSatNavMapIcons[liIndex].Prepare(lacText, lFile);
                    mSatNavMapIcons[liIndex].SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);
                }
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

// @ 0x825023D0 -- refresh the per-icon sat-nav info set from the incoming id-199 event.
// ⭐ H3c FIX: the X360 keeps TWO flags per record -- r31 (apply the zoomed-window bounds
// test) and r28 (wanted) -- and the earlier transcription collapsed them into one, which
// DROPPED the player record. Console truth: the PLAYER record is latched aside into
// mPlayerIconInfo AND still appended to the used set (bounds test skipped); marked-man /
// network-rival records skip the bounds test in SMALL mode (the clamped edge arrow) and
// are bounds-tested only in LARGE mode; only the rival filter can skip a record outright.
void MapIconManager::UpdateSatNavInfo(const GuiEventUpdateSatNav* lpSatNavEvent)
{
    CGS_ASSERT_AT(lpSatNavEvent != 0, "NULL != lpSatNavInfo", CGS_ARTIST_FILE, 354);   // :354 (non-gating)

    if (mbShowingOnlineRoute || mbShowingPreRaceRoute)        // +0xAA1F / +0xAA20
        return;

    const s32 liNumIcons = lpSatNavEvent->miNumIcons;         // event +0x900
    const Vector4& lv4Bounds = MapTransform::GetZoomedWorldRect();   // @0x82FB3440
    const s32 liGameMode = mpGuiCache->GetGameMode();         // cache +0x9E58

    for (s32 liIcon = 0; liIcon < liNumIcons; ++liIcon)
    {
        if (miNumUsedIcons >= miMaxNumberIcons)
            break;

        const SatNavIconInfo& lrIcon = lpSatNavEvent->maIconInfo[liIcon];
        bool lbBoundsTest = true;   // X360 r31
        bool lbWanted     = true;   // X360 r28

        switch (lrIcon.GetIconTypeByte())
        {
        case GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_PLAYER_CAR:   // 0
            mPlayerIconInfo = lrIcon;   // the +0x960 aside copy
            lbBoundsTest = false;       // the player record is ALWAYS kept
            break;

        case GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_MARKED_MAN:   // 1
        case GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL: // 2
            if (meIconSizeMode == E_ICONSIZE_SMALL)   // +0xAA04 == 0
                lbBoundsTest = false;   // small mode: kept unclipped (edge-clamped arrow)
            break;

        case GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_RIVAL:        // 3
        {
            const s32 liRaceCarIndex = lrIcon.GetActiveRaceCarIndex();
            const bool lbFilteredMode =
                liGameMode == 3 || liGameMode == 7 || liGameMode == 9 ||
                liGameMode == 5 || liGameMode == 8;
            if (lbFilteredMode
                || liRaceCarIndex < 0
                || mpGuiCache->HasRaceCarFinished(
                       static_cast<EActiveRaceCarIndex>(lrIcon.GetActiveRaceCarIndex()))
                || !IsActiveRival(&lrIcon))
            {
                if (liGameMode != -1)
                    continue;              // skip the icon entirely (the X360 LABEL_38 hop)
                if (!IsActiveRival(&lrIcon))
                    continue;
                lbBoundsTest = true;
            }
            else
            {
                lbBoundsTest = (liGameMode != 4);
            }
            break;
        }

        default:
            break;   // every other type passes straight to the bounds test
        }

        // The zoomed-window bounds test (the X360 lane picks over @0x82FB3440:
        // {minX, maxZ, maxX, minZ} in the default pi-rotated frame) -- only for the
        // records whose type asked for it; the rest append unconditionally.
        if (lbBoundsTest)
        {
            const Vector4& lv4Pos = lrIcon.GetPositionLane();
            if (lv4Bounds.mV.x > lv4Pos.mV.x || lv4Pos.mV.x > lv4Bounds.mV.z ||
                lv4Pos.mV.z > lv4Bounds.mV.y || lv4Bounds.mV.w > lv4Pos.mV.z)
                lbWanted = false;
        }

        if (!lbWanted)
            continue;

        CGS_ASSERT_STREAM_AT(miNumUsedIcons < miMaxNumberIcons,
    "Trying to update too many icons", CGS_ARTIST_FILE, 456);   // :456 (non-gating)
        mSatNavIconInfo[miNumUsedIcons] = lrIcon;        // the 48-byte record copy
        ++miNumUsedIcons;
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

// ======================= H3c: the sat-nav icon pass, LANDED =======================
namespace
{
    const f32 KF_PI = 3.1415927f;

    // X360 .rdata @0x8206F838 / @0x8206F808 (read off the image, h3c_dump.txt) -- the
    // DWARF-named lobby-colour -> icon-state tables (BrnMapIconManager.h:318/319).
    const s32 KAE_LOBBY_COLOUR_TO_PLAYER_ICON[12] = { 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 };
    // Its rival twin, read off the image: the network-rival arm.
    const s32 KAE_LOBBY_COLOUR_TO_RIVAL_ICON[12] = { 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25 };

    // The inactive-set icon alpha: the X360 computes 128 * (1/255) * 100 per call.
    const f32 KF_INACTIVE_ALPHA = (128.0f * 0.0039215689f) * 100.0f;
}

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

// @ 0x824FA320 -- the icon state for a rival / network-rival record.
s32 MapIconManager::GetSatNavIconStateForRival(const GuiEventUpdateSatNav::SatNavIconInfo* lpIcon)
{
    const s8 li8Type = lpIcon->GetIconTypeByte();
    CGS_ASSERT(li8Type == 2 || li8Type == 3, "Unexpected sat nav icon type: ");   // :2248 (non-gating)

    if (li8Type == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL)
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 2253);   // :2253 (non-gating)
        const s32 liRaceCarIndex = lpIcon->GetActiveRaceCarIndex();
        CGS_ASSERT_AT(liRaceCarIndex >= 0, "leRivalActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 2256);   // :2256
        CGS_ASSERT_AT(liRaceCarIndex < 8,  "leRivalActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 2257); // :2257

        // The network-rival arm: find the in-game player record driving this car. No record,
        // or a player not in the local game world, is invisible (state 0); the marked man is
        // the plain rival state; otherwise the lobby colour picks the rival icon in the
        // colour modes (10/12/14/15/17), the plain rival state elsewhere.
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerInfo = 0;
        for (s32 liPlayer = 0; liPlayer < 8; ++liPlayer)
        {
            const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpCandidate =
                mpGuiCache->GetOnlinePlayerInfoByIndex(liPlayer);
            if (static_cast<s32>(lpCandidate->meActiveRaceCarIndex) == liRaceCarIndex)
            {
                lpPlayerInfo = lpCandidate;
                break;
            }
        }
        if (lpPlayerInfo == 0 || !lpPlayerInfo->mbIsInLocalGameWorld)
            return 0;
        if (lpPlayerInfo->mbMarkedMan)
            return MapIconBrnBase::E_ICONSTATE_RIVAL;   // 14
        switch (mpGuiCache->GetGameMode())
        {
        case 10: case 12: case 14: case 15: case 17:
            return KAE_LOBBY_COLOUR_TO_RIVAL_ICON[mpGuiCache->GetOnlinePlayerColourFromARCI(
                static_cast<EActiveRaceCarIndex>(liRaceCarIndex))];
        default:
            return MapIconBrnBase::E_ICONSTATE_RIVAL;   // 14
        }
    }

    // ---- the plain-rival arm ----
    bool lbFovCull = false;
    if (!mpGuiCache->IsOnlineStartInProgress())   // cache +0x4B4C
    {
        lbFovCull = mpGuiCache->GetInEventColouringGate()   // cache +0x4B4A
                        ? mbRivalFovRace                    // +0xAA1A
                        : mbRivalFovFreeburn;               // +0xAA19
    }

    const s32 liGameMode = mpGuiCache->GetGameMode();
    bool lbVisible = true;
    if (liGameMode == 3
        || (liGameMode == 6
            && mpGuiCache->GetEventPositionOfRaceCar(
                   static_cast<EActiveRaceCarIndex>(lpIcon->GetActiveRaceCarIndex()))
                   > mpGuiCache->GetOpponentsInEvent() + 1))
    {
        lbVisible = false;
    }
    if (!lbVisible)
        return 0;

    s32 liState = MapIconBrnBase::E_ICONSTATE_RIVAL;   // 14
    if (lbFovCull)
    {
        // Beyond 100m (@0x82F27FB0), a rival only stays visible inside the forward
        // 90-degree cone (acos of the heading-dot against half of 90deg-in-radians).
        const Vector4& lv4Icon   = lpIcon->GetPositionLane();
        const Vector4& lv4Player = mPlayerIconInfo.GetPositionLane();
        const __vector4 lvDelta = __vsubfp(lv4Icon.mV, lv4Player.mV);
        const __vector4 lvSquared = __vmsum3fp(lvDelta, lvDelta);
        if (lvSquared.x > 100.0f * 100.0f)
        {
            // ARTIST 824FA640: the original function-local FOV is initialized lazily
            // by a VMX multiply, before constructing the heading matrix.
            static const f32 sfRivalFov = __vmulfp(
                Vector4(90.0f, 90.0f, 90.0f, 90.0f).mV,
                Vector4(0.01745329238474369f, 0.01745329238474369f,
                        0.01745329238474369f, 0.01745329238474369f).mV).x;
            const XMMATRIX lmHeading = XMMatrixRotationY(mPlayerIconInfo.GetRotation());
            const __vector4 lvZero = __vspltisw(0);
            const __vector4 lvOne = __vcfsx(__vspltisw(1), 0);
            const __vector4 lvHalf = __vcfsx(__vspltisw(1), 1);
            __vector4 lvDirection = __vmulfp(lmHeading.r[0], lvZero);
            lvDirection = __vmaddfp(lmHeading.r[1], lvZero, lvDirection);
            lvDirection = __vmaddfp(lmHeading.r[2], lvOne, lvDirection);
            __vector4 lvEstimate = __vrsqrtefp(lvSquared);
            for (s32 liRefinement = 0; liRefinement < 2; ++liRefinement)
            {
                const __vector4 lvSquare = __vmulfp(lvEstimate, lvEstimate);
                const __vector4 lvHalfEstimate = __vmulfp(lvEstimate, lvHalf);
                const __vector4 lvResidual = __vnmsubfp(lvSquared, lvSquare, lvOne);
                lvEstimate = __vmaddfp(lvHalfEstimate, lvResidual, lvEstimate);
            }
            const __vector4 lvNormalised = __vmulfp(lvDelta, lvEstimate);
            const f32 lfDot = __vmsum3fp(lvNormalised, lvDirection).x;
            if (lfDot < 0.0f)
                return 0;
            if (!(XboxMath::XMVectorACos(lfDot) <= sfRivalFov * 0.5f))
                return 0;
        }
    }
    return liState;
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
            const u16* lpLandmarkIndex = mpGuiCache->GetTargetLandmarks();   // DWARF :2754
            CGS_ASSERT_AT(lpLandmarkIndex != 0, "lpLandmarkIndex", CGS_ARTIST_FILE, 2788);
            for (s32 liIndex = 0; liIndex < mpGuiCache->GetNumTargetLandmarks(); ++liIndex, ++lpLandmarkIndex)   // DWARF :2753
            {
                if (lpIcon->GetIconType() == SatNavIconInfo::E_SATNAVICON_LANDMARK &&
                    static_cast<u16>(lpIcon->GetLandmarkIndexHalf()) == *lpLandmarkIndex)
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

// ARTIST 0x8250A970: select the active landmark source, then apply the county filter.
bool MapIconManager::IsActiveLandmark(const SatNavIconInfo* lpIcon)
{
    if (lpIcon->GetIconType() != SatNavIconInfo::E_SATNAVICON_LANDMARK)
        return false;
    u16 laBuiltLandmarks[512];
    const u16* lpLandmarks = mpGuiCache->mau16ActiveLandmarks;
    u8 luCount = mpGuiCache->GetNumActiveLandmarks();
    if (!mbShowingOnlineRoute && !mbShowingPreRaceRoute && !mbShowingCrashNavRoute)
    {
        const s32 liMode = mpGuiCache->GetGameMode();
        if (liMode == 13 || liMode == 15 || liMode == 16)
        {
            lpLandmarks = mpGuiCache->maTargetLandmarkIndices;
            luCount = static_cast<u8>(mpGuiCache->miNumTargetLandmarks);
        }
        else if (static_cast<u32>(liMode) <= 9 || mpGuiCache->GetInEventColouringGate())
        {
            GuiTracker* lpTracker = mpGuiCache->GetGuiTracker();
            CGS_ASSERT_AT(lpTracker != 0, "lpGuiTracker", CGS_ARTIST_FILE, 3098);
            const s32 liCurrent = lpTracker->GetCurrentlyTrackedIndex();
            luCount = liCurrent == -1 ? 0 : static_cast<u8>(lpTracker->GetNumTracked() - liCurrent);
            const BrnGameState::LandmarkIndex* lpTracked = lpTracker->GetActivelyTrackedLandmarks();
            for (u8 li = 0; li < luCount; ++li)
                laBuiltLandmarks[li] = static_cast<u16>(static_cast<s32>(lpTracked[li]));
            lpLandmarks = laBuiltLandmarks;
        }
        else if (meIconFilterMode >= E_ICONFILTER_LANDMARKS_ALL && meIconFilterMode <= E_ICONFILTER_LANDMARKS_DOWNTOWN_PARADISE)
        {
            s32 liCount = 0;
            for (s32 li = 0; li < mpGuiCache->GetWorldDataController()->GetTotalNumberOfLandmarks(); ++li)
            {
                SatNavIconInfo lInfo;
                mpGuiCache->GetLandmarkInfoAtPositionInList(li, &lInfo);
                if (lInfo.GetIconType() == SatNavIconInfo::E_SATNAVICON_LANDMARK)
                {
                    CGS_ASSERT_AT(liCount < 512, "Landmark list capacity exceeded", CGS_ARTIST_FILE, 3014);
                    laBuiltLandmarks[liCount++] = static_cast<u16>(lInfo.GetLandmarkIndexHalf());
                }
            }
            lpLandmarks = laBuiltLandmarks;
            luCount = static_cast<u8>(liCount);
        }
    }
    if (meIconFilterMode == E_ICONFILTER_PLAYER_ONLY)
        return false;
    if (meIconFilterMode >= E_ICONFILTER_LANDMARKS_PALM_BAY_HEIGHTS &&
        meIconFilterMode <= E_ICONFILTER_LANDMARKS_DOWNTOWN_PARADISE &&
        static_cast<s32>(lpIcon->GetCounty()) != static_cast<s32>(meIconFilterMode) - 2)
        return false;
    for (u8 li = 0; li < luCount; ++li)
        if (lpLandmarks[li] == static_cast<u16>(lpIcon->GetLandmarkIndexHalf()))
            return true;
    return false;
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

// @ 0x82511C88 -- refresh the world-derived icons into the used set.
void MapIconManager::UpdateWorldIcons()
{
    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 478);   // :478 (non-gating)

    const Vector4& lv4Bounds = MapTransform::GetZoomedWorldRect();   // @0x82FB3440 {minX, maxZ, maxX, minZ}
    const s32 liGameMode = mpGuiCache->GetGameMode();
    const bool lbRoadRageOrMarkedMan = (liGameMode == E_MODE_ROAD_RAGE
                                        || liGameMode == E_MODE_MARKED_MAN);

    if (liGameMode != -1 || mbShowingCrashNavRoute || mbShowingOnlineRoute)
    {
        if (mbShowingCrashNavRoute || mbShowingOnlineRoute)
        {
            const s32 liCount = mpGuiCache->GetWorldDataController()->GetTotalNumberOfLandmarks();
            for (s32 li = 0; li < liCount && miNumUsedIcons < miMaxNumberIcons; ++li)
            {
                SatNavIconInfo lInfo;
                mpGuiCache->GetLandmarkInfoAtPositionInList(li, &lInfo);
                if (!ShouldDisplayLandmark(&lInfo))
                    continue;
                if (mbShowingOnlineRoute)
                {
                    for (u8 lu = 0; lu < mpGuiCache->GetNumActiveLandmarks() && miNumUsedIcons < miMaxNumberIcons; ++lu)
                        if (mpGuiCache->mau16ActiveLandmarks[lu] == static_cast<u16>(lInfo.GetLandmarkIndexHalf()))
                            mSatNavIconInfo[miNumUsedIcons++] = lInfo;
                }
                else
                    mSatNavIconInfo[miNumUsedIcons++] = lInfo;
            }
        }
        else
        {
            const s32 liCount = mpGuiCache->GetCheckpointsInEvent();
            for (s32 li = 0; li < liCount && miNumUsedIcons < miMaxNumberIcons; ++li)
            {
                SatNavIconInfo lInfo;
                mpGuiCache->GetLandmarkInfoFromIndex(BrnGameState::LandmarkIndex(mpGuiCache->maCheckpointLandmarks[li]), &lInfo);
                if (ShouldDisplayLandmark(&lInfo))
                    mSatNavIconInfo[miNumUsedIcons++] = lInfo;
            }
        }
    }

    // ---- the drive-through pass: in-view appends + the nearest volunteers ----
    s32 liNearestJunkyard = -1;
    s32 liNearestBodyShop = -1;
    f32 lfBestJunkyardDistSq = FLT_MAX;
    f32 lfBestBodyShopDistSq = FLT_MAX;

    if (!mbShowingOnlineRoute && !mbShowingPreRaceRoute && mbShowingDriveThrus)
    {
        const s32 liNumDriveThroughs = mpGuiCache->GetNumberOfDriveThroughs();
        const Vector4& lv4Player = mPlayerIconInfo.GetPositionLane();   // +0x960

        for (s32 liDriveThrough = 0; liDriveThrough < liNumDriveThroughs; ++liDriveThrough)
        {
            if (miNumUsedIcons >= miMaxNumberIcons)
                break;

            const SatNavIconInfo* lpDriveThrough = mpGuiCache->GetDriveThrough(liDriveThrough);
            if (lpDriveThrough->IsHiddenDriveThru())
                continue;
            const s8 li8Type = lpDriveThrough->GetIconTypeByte();
            if (lbRoadRageOrMarkedMan
                && li8Type == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_PAINT_SHOP)
                continue;

            const Vector4& lv4Pos = lpDriveThrough->GetPositionLane();
            const bool lbInView = (lv4Pos.mV.x >= lv4Bounds.mV.x && lv4Bounds.mV.z >= lv4Pos.mV.x &&
                                   lv4Bounds.mV.y >= lv4Pos.mV.z && lv4Pos.mV.z >= lv4Bounds.mV.w);
            if (lbInView)
            {
                if (li8Type == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_JUNKYARD)   // 7
                {
                    lfBestJunkyardDistSq = 0.0f;
                    liNearestJunkyard = -1;
                    // The junkyard only appends in freeburn (-1) / online lobby (15).
                    if (!(liGameMode == -1 || liGameMode == E_MODE_ONLINE_FREE_BURN_LOBBY))
                        continue;
                }
                else if (li8Type == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_BODYSHOP) // 9
                {
                    lfBestBodyShopDistSq = 0.0f;
                    liNearestBodyShop = -1;
                }
                mSatNavIconInfo[miNumUsedIcons] = *lpDriveThrough;
                ++miNumUsedIcons;
            }
            else if (!mpGuiCache->GetInEventColouringGate()
                     && mpGuiCache->IsCarUnlockPending()
                     && li8Type == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_JUNKYARD)
            {
                const __vector4 lvDelta = __vsubfp(lv4Pos.mV, lv4Player.mV);
                const f32 lfDistSq = __vmsum3fp(lvDelta, lvDelta).x;
                if (lfDistSq < lfBestJunkyardDistSq)
                {
                    lfBestJunkyardDistSq = lfDistSq;
                    liNearestJunkyard = liDriveThrough;
                }
            }
            else if (li8Type == GuiEventUpdateSatNav::SatNavIconInfo::E_SATNAVICON_BODYSHOP)
            {
                const bool lbWantNearestBodyShop =
                    (mpGuiCache->GetShowNearestBodyShop()
                     && (liGameMode == -1 || liGameMode == E_MODE_ONLINE_FREE_BURN_LOBBY))
                    || lbRoadRageOrMarkedMan;
                if (lbWantNearestBodyShop)
                {
                    const __vector4 lvDelta = __vsubfp(lv4Pos.mV, lv4Player.mV);
                    const f32 lfDistSq = __vmsum3fp(lvDelta, lvDelta).x;
                    if (lfDistSq < lfBestBodyShopDistSq)
                    {
                        lfBestBodyShopDistSq = lfDistSq;
                        liNearestBodyShop = liDriveThrough;
                    }
                }
            }
        }

        // The nearest volunteers append at the walk's end (the X360 LABEL_76 block runs
        // from BOTH exits -- loop end and the max-icons break -- without re-checking the
        // cap; the record array holds 50 against a 16 cap, so the append is bounded).
        if (liNearestJunkyard != -1)
        {
            mSatNavIconInfo[miNumUsedIcons] = *mpGuiCache->GetDriveThrough(liNearestJunkyard);
            ++miNumUsedIcons;
        }
        if (liNearestBodyShop != -1)
        {
            mSatNavIconInfo[miNumUsedIcons] = *mpGuiCache->GetDriveThrough(liNearestBodyShop);
            ++miNumUsedIcons;
        }
    }
}

// @ 0x82522588 -- the sat-nav pass: the road-sign / freeburn-challenge / world-icon
// refreshes, AddTeamToNetworkRivals, the IconDisplaySort qsort, then the per-record
// state machine driving the 16 apt SatNavMapIcon components, and the invisible tail
// over the unused components. [H3c LANDED -- the named parks inside are the online /
// crash-route / landmark / LARGE-map arms, each one-shot logged.]
void MapIconManager::UpdateSatNavIcons()
{
    typedef GuiEventUpdateSatNav::SatNavIconInfo SatNavIconInfo;

    s32 liExtraIcons = 0;   // X360 v96 -- the route start-point icon reserves pool slot 0

    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 1533);   // :1533 (non-gating)

    if (mbUseRoadSigns)                                   // +0xA1B0
        mRoadSignIconManager.Update();
    if (mpGuiCache->GetGameMode() == E_MODE_ONLINE_FREE_BURN_LOBBY)   // 15
        UpdateFreeburnChallengeIcons();
    UpdateWorldIcons();

    CGS_ASSERT_AT(miNumUsedIcons >= 0, "miNumUsedIcons >= 0", CGS_ARTIST_FILE, 1552);                       // :1552 (non-gating)
    CGS_ASSERT_AT(miNumUsedIcons <= KI_SATNAV_MAX_ICONS,
               "miNumUsedIcons <= KI_SATNAV_MAX_ICONS", CGS_ARTIST_FILE, 1553);                          // :1553 (non-gating)
    CGS_ASSERT_STREAM_AT(miMaxNumberIcons >= 0, "Max icons is negative", CGS_ARTIST_FILE, 1554);                   // :1554 (non-gating)

    const s32 liNumIcons = (miNumUsedIcons >= miMaxNumberIcons) ? miMaxNumberIcons
                                                                : miNumUsedIcons;   // X360 v95
    AddTeamToNetworkRivals();
    qsort(mSatNavIconInfo, static_cast<size_t>(liNumIcons), sizeof(SatNavIconInfo),
          IconDisplaySort);

    // ---- the crash-nav / online route START-POINT icon (pool slot 0) ----
    const bool lbLightTriggerValid = mSelectedLightTriggerID.IsValid();
    if (mbShowingOnlineRoute && lbLightTriggerValid && miSelectedCheckpoint > 0)
    {
        // ARTIST 0x825227F4: route-head marker, resolved by the selected light-trigger id.
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(mSelectedLightTriggerID);
        SatNavMapIcon& lrStartIcon = mSatNavMapIcons[0];
        lrStartIcon.SetAlpha(mbIsActive ? 100.0f : KF_INACTIVE_ALPHA);
        lrStartIcon.SetRotation(0.0f);
        lrStartIcon.SetPosition(MapTransform::WorldToDevice(lpStart->GetPosition(), true));
        lrStartIcon.SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_START_POINT);
        lrStartIcon.Update();
        liExtraIcons = 1;
    }
    else if ((mbShowingPreRaceRoute || mbShowingCrashNavRoute) && muSelectedJunctionID != 0)
    {
        // ARTIST 0x825228D8: the separate junction-backed pre-race / crash-nav start marker.
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart =
            mpGuiCache->GetEventStartInfoFromJunctionID(muSelectedJunctionID);
        SatNavMapIcon& lrStartIcon = mSatNavMapIcons[0];
        lrStartIcon.SetAlpha(mbIsActive ? 100.0f : KF_INACTIVE_ALPHA);
        lrStartIcon.SetRotation(0.0f);
        lrStartIcon.SetPosition(MapTransform::WorldToDevice(lpStart->GetPosition(), true));
        lrStartIcon.SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_PRERACE_START_POINT);
        lrStartIcon.Update();
        liExtraIcons = 1;
    }

    // v124: the camera lane the alpha fade measures against (perm {x,z} @0x82CDA450 --
    // CalculateAlpha takes the raw lane and picks x/z itself here).
    const Vector3& lv4Camera = mpGuiCache->GetPlayerInfo()->mv3PlayerCarPosition;   // cache +0x4AE0
    Vector2 lv2CameraPosition;
    lv2CameraPosition.mV = __vpermwi(lv4Camera.mV, VPERMWI_CONST(0, 2, 0, 0));

    s32 liIcon = 0;
    for (; liIcon < liNumIcons; ++liIcon)
    {
        CGS_ASSERT_AT(liIcon + liExtraIcons < miMaxNumberIcons,
                   "Run out of icons to show", CGS_ARTIST_FILE, 1627);   // :1627 (non-gating)

        s32 liState = MapIconBrnBase::E_ICONSTATE_INVISIBLE;   // 0
        bool lbNearEventIcon = false;                          // X360 v22
        Vector2 lv2StackOffset;
        lv2StackOffset.SetZero();   // the stack offset's y lane; only the case-4
                                     // checkpoint-stacking arms raise it.

        SatNavMapIcon& lrIcon = mSatNavMapIcons[liIcon + liExtraIcons];
        SatNavIconInfo& lrRecord = mSatNavIconInfo[liIcon];

        const s8 li8IconType = lrRecord.GetIconTypeByte();
        CGS_ASSERT_AT(li8IconType >= 0, "leIconType >= 0", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H, 1911);                       // BrnGuiEventTypeDefs.h:1911
        CGS_ASSERT_AT(li8IconType < SatNavIconInfo::E_SATNAVICON_MAX,
                   "leIconType < E_SATNAVICON_MAX", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H, 1912);                           // BrnGuiEventTypeDefs.h:1912

        switch (li8IconType)
        {
        case SatNavIconInfo::E_SATNAVICON_PLAYER_CAR:   // 0 -- THE ARROW
        {
            switch (mpGuiCache->GetGameMode())
            {
            case 10: case 12: case 14: case 15: case 17:
            {
                // The online modes draw the player in its lobby colour.
                liState = KAE_LOBBY_COLOUR_TO_PLAYER_ICON[mpGuiCache->GetOnlinePlayerColourFromARCI(
                    static_cast<EActiveRaceCarIndex>(mpGuiCache->GetPlayerActiveRaceCarIndex()))];
                break;
            }
            case 11: case 13: case 16:
                liState = MapIconBrnBase::E_ICONSTATE_PLAYER_ONLINE;    // 2
                break;
            default:
                liState = MapIconBrnBase::E_ICONSTATE_PLAYER_OFFLINE;   // 1 "Offline_Player_Yellow"
                break;
            }

            lrIcon.SetRotation(mbRotateSatNav ? 0.0f                                  // +0xAA1C
                                              : (KF_PI - lrRecord.GetRotation()));    // pi - rot

            // The LARGE-map event-icon proximity fade (freeburn big map only).
            if (meIconSizeMode == E_ICONSIZE_LARGE && mpGuiCache->GetGameMode() == -1)
            {
                const Vector3 lv3Camera(lv4Camera.mV);
                const Vector2 lv2Player = MapTransform::WorldToDevice(lv3Camera, false);
                Vector2 lav2EventIcons[EventIconManager::KI_MAX_2DEVENTICONS];
                s32 liNumEventIcons = 0;
                mEventIconManager.GetEventIconPositions(lav2EventIcons, &liNumEventIcons);
                for (s32 liEvent = 0; liEvent < liNumEventIcons; ++liEvent)
                {
                    const __vector4 lvDelta = __vsubfp(lv2Player.mV, lav2EventIcons[liEvent].mV);
                    const __vector4 lvSquared = __vmulfp(lvDelta, lvDelta);
                    const __vector4 lvDistanceSq = __vaddfp(__vspltw(lvSquared, 0), __vspltw(lvSquared, 1));
                    if (900.0f > lvDistanceSq.x)
                    {
                        lrIcon.SetAlpha(50.0f);
                        lbNearEventIcon = true;
                        break;
                    }
                }
            }
            break;
        }

        case SatNavIconInfo::E_SATNAVICON_MARKED_MAN:   // 1
        {
            liState = MapIconBrnBase::E_ICONSTATE_RIVAL;   // 14
            if (mbRotateSatNav)
            {
                const GuiPlayerInfo* lpPlayerInfo = mpGuiCache->GetPlayerInfo();
                CGS_ASSERT_AT(lpPlayerInfo != 0, "lpPlayerInfo", CGS_ARTIST_FILE, 1739);   // :1776 (non-gating)
                lrIcon.SetRotation(lpPlayerInfo->mfRotation - lrRecord.GetRotation());
            }
            else
            {
                lrIcon.SetRotation(KF_PI - lrRecord.GetRotation());
            }
            break;
        }

        case SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL:   // 2
        case SatNavIconInfo::E_SATNAVICON_RIVAL:          // 3
        {
            if (li8IconType == SatNavIconInfo::E_SATNAVICON_RIVAL
                && !mbShowOffLineRivalsOnSatNav                     // +0xAA1D
                && mpGuiCache->GetGameMode() == -1)
                break;   // offline freeburn hides plain rivals unless the 200-event flag is up

            if (!(mpGuiCache->GetGameMode() == 13
                  && mpGuiCache->GetCurrentOnlinePlayerTeam(
                         static_cast<EActiveRaceCarIndex>(
                             mpGuiCache->GetPlayerActiveRaceCarIndex())) == 2))
            {
                if (meIconSizeMode != E_ICONSIZE_SMALL)
                {
                    liState = GetCrashNavIconStateForRival(&lrRecord);
                    char lacCarId[32];
                    char lacCarName[128];
                    CgsIDConvertToString(lrRecord.GetCgsId(), lacCarId);
                    lacCarId[31] = '\0';
                    CgsCore::SPrintf(lacCarName, 127, "CAR_%s", lacCarId);
                    lrIcon.SetIconText(lacCarName, true);
                    lrIcon.SetRotation(KF_PI - lrRecord.GetRotation());
                }
                else if (mbRotateSatNav)
                {
                    const GuiPlayerInfo* lpPlayerInfo = mpGuiCache->GetPlayerInfo();
                    CGS_ASSERT_AT(lpPlayerInfo != 0, "lpPlayerInfo", CGS_ARTIST_FILE, 1776);   // :1739 (non-gating)
                    liState = GetSatNavIconStateForRival(&lrRecord);
                    lrIcon.SetRotation(lpPlayerInfo->mfRotation - lrRecord.GetRotation());
                }
                else
                {
                    liState = GetSatNavIconStateForRival(&lrRecord);
                    lrIcon.SetRotation(KF_PI - lrRecord.GetRotation());
                }
            }
            break;
        }

        case SatNavIconInfo::E_SATNAVICON_LANDMARK:   // 4
        {
            if (meIconSizeMode != E_ICONSIZE_SMALL)
            {
                if (mbShowingOnlineRoute || mbShowingPreRaceRoute || mbShowingCrashNavRoute)
                {
                    liState = mbShowingOnlineRoute ? MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_FINISH_POINT :
                        (mbShowingCrashNavRoute || mpGuiCache->GetInEventColouringGate() ?
                         MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_FINISH_POINT :
                         MapIconBrnBase::E_ICONSTATE_CRASHNAV_PRERACE_FINISH_POINT);
                    const u8 luCount = mpGuiCache->GetNumActiveLandmarks();
                    const u16 luLandmark = static_cast<u16>(lrRecord.GetLandmarkIndexHalf());
                    s32 liCheckpoint = -1;
                    for (s32 li = 0; li < luCount; ++li)
                        if (mpGuiCache->mau16ActiveLandmarks[li] == luLandmark &&
                            (liCheckpoint == -1 || li + 1 == miSelectedCheckpoint))
                            liCheckpoint = li + 1;
                    CGS_ASSERT_AT(liCheckpoint != -1, "liCheckpointIndex != -1", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H, 1911);
                    s32 liDuplicates = 0, liEarlier = 0;
                    for (s32 li = 0; li < liNumIcons; ++li)
                        if (mSatNavIconInfo[li].GetLandmarkIndexHalf() == lrRecord.GetLandmarkIndexHalf())
                        {
                            ++liDuplicates;
                            if (li < liIcon) ++liEarlier;
                        }
                    const bool lbOnlineRace = mpGuiCache->GetOnlineGameMode() == 13;
                    if (lbOnlineRace || liCheckpoint != luCount)
                    {
                        if (liEarlier || mpGuiCache->mau16ActiveLandmarks[luCount - 1] != luLandmark || lbOnlineRace)
                        {
                            lv2StackOffset.mV.y = static_cast<f32>(liDuplicates - liEarlier - 1) * -4.0f;
                            char lacCheckpoint[128];
                            if (liDuplicates - liEarlier == 1)
                                CgsCore::SPrintf(lacCheckpoint, sizeof(lacCheckpoint), "%d", liCheckpoint);
                            else
                                lacCheckpoint[0] = '\0';
                            lrIcon.SetIconText(lacCheckpoint, false);
                            liState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_CHECKPOINT;
                        }
                        else
                            lv2StackOffset.mV.y = static_cast<f32>(liDuplicates - 1) * -4.0f;
                    }
                    else
                        lv2StackOffset.mV.y = static_cast<f32>(liDuplicates - liEarlier - 1) * -4.0f;
                }
                else if (IsStartIcon(&lrRecord))
                    liState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_LANDMARKSTART;
                else if (IsFinishIcon(&lrRecord))
                    liState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_LANDMARKFINISH;
            }
            else if (mpGuiCache->GetInEventColouringGate())
            {
                if (IsTrackedIcon(&lrRecord))
                    liState = IsFinishIcon(&lrRecord) ? MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH :
                        MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKTRACKED;
                else if (IsPendingRaceLandmark(&lrRecord))
                {
                    GuiTracker* lpTracker = mpGuiCache->GetGuiTracker();
                    CGS_ASSERT_AT(lpTracker != 0, "lpGuiTracker", CGS_ARTIST_FILE, 1813);
                    const GuiTracker::TrackerInformation* lpInfo = lpTracker->GetTrackerInformation(lpTracker->GetCurrentlyTrackedIndex());
                    CGS_ASSERT_AT(lpInfo != 0, "lpTrackerInfo", CGS_ARTIST_FILE, 1819);
                    if (MapTransform::IsWithinViewport(lpInfo->mv3Position, 0.0f, 0.0f))
                        liState = IsFinishIcon(&lrRecord) ? MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH_PENDING :
                            MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARK_PENDING;
                }
            }
            else if (IsFinishIcon(&lrRecord))
                liState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH;
            else if (IsTrackedIcon(&lrRecord))
                liState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKTRACKED;
            else
                liState = IsStartIcon(&lrRecord) ? MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKSTART :
                    MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARK;
            lrIcon.SetRotation(0.0f);
            break;
        }

        case SatNavIconInfo::E_SATNAVICON_FREEBURN_CHALLENGE:   // 6
            liState = MapIconBrnBase::E_ICONSTATE_SATNAV_FREEBURN_CHALLENGE;   // 40
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_JUNKYARD:   // 7
            liState = (meIconSizeMode == E_ICONSIZE_SMALL)
                          ? MapIconBrnBase::E_ICONSTATE_SATNAV_JUNKYARD          // 41
                          : MapIconBrnBase::E_ICONSTATE_CRASHNAV_JUNKYARD;       // 36
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_CAR_PARK:   // 8
            if (meIconSizeMode == E_ICONSIZE_SMALL)
                liState = MapIconBrnBase::E_ICONSTATE_SATNAV_CAR_PARK;           // 42
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_BODYSHOP:   // 9
            liState = (meIconSizeMode == E_ICONSIZE_SMALL)
                          ? MapIconBrnBase::E_ICONSTATE_SATNAV_BODYSHOP          // 43
                          : MapIconBrnBase::E_ICONSTATE_CRASHNAV_BODYSHOP;       // 37
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_GAS_STATION:   // 10
            liState = (meIconSizeMode == E_ICONSIZE_SMALL)
                          ? MapIconBrnBase::E_ICONSTATE_SATNAV_GAS_STATION       // 44
                          : MapIconBrnBase::E_ICONSTATE_CRASHNAV_GAS_STATION;    // 38
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_PAINT_SHOP:   // 11
            liState = (meIconSizeMode == E_ICONSIZE_SMALL)
                          ? MapIconBrnBase::E_ICONSTATE_SATNAV_PAINT_SHOP        // 45
                          : MapIconBrnBase::E_ICONSTATE_CRASHNAV_PAINT_SHOP;     // 39
            lrIcon.SetRotation(0.0f);
            break;

        default:
            break;   // 5 junction / 12 tire shop / 13 road sign: no state change
        }

        // ---- the shared alpha + commit tail (X360 LABEL_150/152/159) ----
        const bool lbForcedInvisible = !mbIconsVisible;         // +0xAA1E
        if (lbForcedInvisible)
            liState = MapIconBrnBase::E_ICONSTATE_INVISIBLE;
        if (!lbForcedInvisible
            && liState != MapIconBrnBase::E_ICONSTATE_INVISIBLE
            && meIconSizeMode == E_ICONSIZE_SMALL)
        {
            lrIcon.SetAlpha(CalculateAlpha(Vector3(lrRecord.GetPositionLane().mV), lv2CameraPosition));
        }
        else
        {
            if (mbIsActive)                                     // +0xAA22
            {
                if (!lbNearEventIcon)
                    lrIcon.SetAlpha(100.0f);
            }
            else
            {
                lrIcon.SetAlpha(KF_INACTIVE_ALPHA);             // 128/255 * 100
            }
        }

        {
            const Vector4& lv4Pos = lrRecord.GetPositionLane();
            const Vector3 lv3Record(lv4Pos.mV);
            Vector2 lv2Device = MapTransform::WorldToDevice(lv3Record, true);
            lv2Device.mV = __vaddfp(lv2Device.mV, lv2StackOffset.mV);
            lrIcon.SetPosition(lv2Device);
        }
        lrIcon.SetState(static_cast<MapIconBrnBase::IconState>(liState));
        lrIcon.Update();   // the X360 slot-+0x20 commit -- a folded-empty no-op for sat-nav icons
    }

    // ---- the online START-POINT icon at the route head (checkpoint == 0) ----
    s32 liUsedComponents = liIcon + liExtraIcons;
    if (mbShowingOnlineRoute && lbLightTriggerValid && miSelectedCheckpoint == 0)
    {
        // ARTIST 0x82523680: while editing the start, append that same marker after route records.
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(mSelectedLightTriggerID);
        CGS_ASSERT_AT(liUsedComponents < miMaxNumberIcons,
                   "Run out of icons to show the start point", CGS_ARTIST_FILE, 2119);
        SatNavMapIcon& lrStartIcon = mSatNavMapIcons[liUsedComponents];
        lrStartIcon.SetAlpha(mbIsActive ? 100.0f : KF_INACTIVE_ALPHA);
        lrStartIcon.SetRotation(0.0f);
        lrStartIcon.SetPosition(MapTransform::WorldToDevice(lpStart->GetPosition(), true));
        lrStartIcon.SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_START_POINT);
        lrStartIcon.Update();
        ++liUsedComponents;
    }

    // ---- hide every unused pool component (X360 LABEL_172 tail) ----
    for (s32 liPool = liUsedComponents; liPool < miMaxNumberIcons; ++liPool)
    {
        SatNavMapIcon& lrPoolIcon = mSatNavMapIcons[liPool];
        if (lrPoolIcon.GetState() != MapIconBrnBase::E_ICONSTATE_INVISIBLE)
        {
            lrPoolIcon.SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);
            lrPoolIcon.Update();
        }
    }
}

// @ 0x825212C0 -- THE CRASH-NAV ICON-POOL DRIVE. [F3 2026-08-29 LANDED.]
//
// Structurally the twin of UpdateSatNavIcons above, but it drives the 50-element
// crash-nav pool (mCrashNavIcons, the GuiComponent + CrashNavMapIcon pairs) instead of
// the 16-element sat-nav one, and it commits through CrashNavMapIcon::Update
// (@0x8244F5D0), which publishes _x/_y/_rotation/_alpha and the apt_state label.
//
// Differences from the sat-nav pass that are REAL, not transcription drift:
//   * the used/max clamp asserts against 50, not 16 (:896-:898);
//   * the plain-RIVAL arm has NO "online mode 13 and team 2" gate -- the crash-nav pass
//     goes straight to LABEL_61 for network rivals (case 2) and gates only case 3 on
//     mbShowOffLineRivalsOnSatNav / freeburn;
//   * every record's CgsID low word is stamped into the pool icon's muId before the
//     position commit (the crash-nav renderer keys off it);
//   * the device position has a per-icon stack offset added; only the case-4
//     checkpoint-stacking arms raise it;
//   * the body ends by posting GUI event 561 (the used count and the pool base).
//
// NAMED GATES (each one-shot logged, none silent): the two route start-point lookups and
// the online-route start-point lookup arms.
void MapIconManager::UpdateCrashNavIcons()
{
    typedef GuiEventUpdateSatNav::SatNavIconInfo SatNavIconInfo;

    s32 liExtraIcons = 0;   // X360 v93 -- the route start-point icon reserves pool slot 0

    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 877);   // :877 (non-gating)

    if (mbUseRoadSigns)                                  // +0xA1B0
        mRoadSignIconManager.Update();
    if (mpGuiCache->GetGameMode() == E_MODE_ONLINE_FREE_BURN_LOBBY)   // 15
        UpdateFreeburnChallengeIcons();
    UpdateWorldIcons();

    CGS_ASSERT_AT(miNumUsedIcons >= 0, "miNumUsedIcons >= 0", CGS_ARTIST_FILE, 896);                        // :896
    CGS_ASSERT_AT(miNumUsedIcons <= KI_SATNAV_MAX_ICONS,
               "miNumUsedIcons <= KI_SATNAV_MAX_ICONS", CGS_ARTIST_FILE, 897);                           // :897
    CGS_ASSERT_STREAM_AT(miMaxNumberIcons >= 0, "Max icons is negative", CGS_ARTIST_FILE, 898);                    // :898

    const s32 liNumIcons = (miNumUsedIcons >= miMaxNumberIcons) ? miMaxNumberIcons
                                                                : miNumUsedIcons;   // X360 v94
    qsort(mSatNavIconInfo, static_cast<size_t>(liNumIcons), sizeof(SatNavIconInfo),
          IconDisplaySort);

    // ---- the route START-POINT icon (pool slot 0) ----
    const bool lbLightTriggerValid = mSelectedLightTriggerID.IsValid();
    if (mbShowingOnlineRoute && lbLightTriggerValid && miSelectedCheckpoint > 0)
    {
        // ARTIST 0x82521528: route-head marker, resolved by the selected light-trigger id.
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(mSelectedLightTriggerID);
        CrashNavMapIcon& lrStartIcon = mCrashNavIcons[0];
        lrStartIcon.SetAlpha(mbIsActive ? 100.0f : KF_INACTIVE_ALPHA);
        lrStartIcon.SetRotation(0.0f);
        lrStartIcon.SetPosition(MapTransform::WorldToDevice(lpStart->GetPosition(), true));
        lrStartIcon.SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_START_POINT);
        lrStartIcon.Update();
        liExtraIcons = 1;
    }
    else if ((mbShowingPreRaceRoute || mbShowingCrashNavRoute) && muSelectedJunctionID != 0)
    {
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart =
            mpGuiCache->GetEventStartInfoFromJunctionID(muSelectedJunctionID);
        CrashNavMapIcon& lrStartIcon = mCrashNavIcons[0];
        lrStartIcon.SetAlpha(mbIsActive ? 100.0f : KF_INACTIVE_ALPHA);
        lrStartIcon.SetRotation(0.0f);
        lrStartIcon.SetPosition(MapTransform::WorldToDevice(lpStart->GetPosition(), true));
        lrStartIcon.SetState(mbShowingCrashNavRoute
            ? MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_START_POINT
            : MapIconBrnBase::E_ICONSTATE_CRASHNAV_PRERACE_START_POINT);
        lrStartIcon.Update();
        liExtraIcons = 1;
    }

    // v124: the camera lane the alpha fade measures against (the @0x82CDA450 vperm picks
    // {x, z}; CalculateAlpha takes the raw lane and picks the pair itself).
    const Vector3& lv4Camera = mpGuiCache->GetPlayerInfo()->mv3PlayerCarPosition;   // cache +0x4AE0
    Vector2 lv2CameraPosition;
    lv2CameraPosition.mV = __vpermwi(lv4Camera.mV, VPERMWI_CONST(0, 2, 0, 0));

    s32 liIcon = 0;
    for (; liIcon < liNumIcons; ++liIcon)
    {
        CGS_ASSERT_AT(liIcon + liExtraIcons < miMaxNumberIcons,
                   "Run out of icons to show", CGS_ARTIST_FILE, 973);   // :973 (non-gating)

        s32  liState        = MapIconBrnBase::E_ICONSTATE_INVISIBLE;   // 0
        bool lbNearEventIcon = false;                                  // X360 v25

        // The device-space offset added to the committed position; only the case-4
        // checkpoint-stacking arms raise it.
        Vector2 lv2StackOffset;
        lv2StackOffset.SetZero();

        CrashNavMapIcon&      lrIcon   = mCrashNavIcons[liIcon + liExtraIcons];
        SatNavIconInfo& lrRecord = mSatNavIconInfo[liIcon];

        const s8 li8IconType = lrRecord.GetIconTypeByte();
        CGS_ASSERT_AT(li8IconType >= 0, "leIconType >= 0", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H, 1911);                       // TypeDefs:1911
        CGS_ASSERT_AT(li8IconType < SatNavIconInfo::E_SATNAVICON_MAX,
                   "leIconType < E_SATNAVICON_MAX", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_H, 1912);                           // TypeDefs:1912

        switch (li8IconType)
        {
        case SatNavIconInfo::E_SATNAVICON_PLAYER_CAR:   // 0 -- THE PLAYER ARROW
        {
            switch (mpGuiCache->GetGameMode())
            {
            case 10: case 12: case 14: case 15: case 17:
            {
                // The online modes draw the player in its lobby colour.
                liState = KAE_LOBBY_COLOUR_TO_PLAYER_ICON[mpGuiCache->GetOnlinePlayerColourFromARCI(
                    static_cast<EActiveRaceCarIndex>(mpGuiCache->GetPlayerActiveRaceCarIndex()))];
                break;
            }
            case 11: case 13: case 16:
                liState = MapIconBrnBase::E_ICONSTATE_PLAYER_ONLINE;    // 2
                break;
            default:
                liState = MapIconBrnBase::E_ICONSTATE_PLAYER_OFFLINE;   // 1
                break;
            }

            lrIcon.SetRotation(mbRotateSatNav ? 0.0f                                  // +0xAA1C
                                              : (KF_PI - lrRecord.GetRotation()));

            // The LARGE-map event-icon proximity fade (freeburn big map only).
            if (meIconSizeMode == E_ICONSIZE_LARGE && mpGuiCache->GetGameMode() == -1)
            {
                const Vector3 lv3Camera(lv4Camera.mV);
                const Vector2 lv2Player = MapTransform::WorldToDevice(lv3Camera, false);

                Vector2 lav2EventIcons[EventIconManager::KI_MAX_2DEVENTICONS];
                s32 liNumEventIcons = 0;
                mEventIconManager.GetEventIconPositions(lav2EventIcons, &liNumEventIcons);

                for (s32 liEvent = 0; liEvent < liNumEventIcons; ++liEvent)
                {
                    const __vector4 lvDelta = __vsubfp(lv2Player.mV, lav2EventIcons[liEvent].mV);
                    const __vector4 lvSquared = __vmulfp(lvDelta, lvDelta);
                    const __vector4 lvDistanceSq = __vaddfp(__vspltw(lvSquared, 0), __vspltw(lvSquared, 1));
                    if (900.0f > lvDistanceSq.x)
                    {
                        lrIcon.SetAlpha(50.0f);
                        lbNearEventIcon = true;
                        break;
                    }
                }
            }
            break;
        }

        case SatNavIconInfo::E_SATNAVICON_MARKED_MAN:   // 1
        {
            liState = MapIconBrnBase::E_ICONSTATE_RIVAL;   // 14
            if (mbRotateSatNav)
            {
                const GuiPlayerInfo* lpPlayerInfo = mpGuiCache->GetPlayerInfo();
                CGS_ASSERT_AT(lpPlayerInfo != 0, "lpPlayerInfo", CGS_ARTIST_FILE, 1077);   // :1114 (non-gating)
                lrIcon.SetRotation(lpPlayerInfo->mfRotation - lrRecord.GetRotation());
            }
            else
            {
                lrIcon.SetRotation(KF_PI - lrRecord.GetRotation());
            }
            break;
        }

        case SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL:   // 2 -- straight to the arm
        case SatNavIconInfo::E_SATNAVICON_RIVAL:          // 3 -- gated first
        {
            if (li8IconType == SatNavIconInfo::E_SATNAVICON_RIVAL
                && !mbShowOffLineRivalsOnSatNav                     // +0xAA1D
                && mpGuiCache->GetGameMode() == -1)
                break;   // offline freeburn hides plain rivals unless the 200-event flag is up

            if (meIconSizeMode != E_ICONSIZE_SMALL)
            {
                liState = GetCrashNavIconStateForRival(&lrRecord);
                char lacCarId[32];
                char lacCarName[128];
                CgsIDConvertToString(lrRecord.GetCgsId(), lacCarId);
                lacCarId[31] = '\0';
                CgsCore::SPrintf(lacCarName, 127, "CAR_%s", lacCarId);
                lrIcon.SetIconText(lacCarName, true);
                lrIcon.SetRotation(KF_PI - lrRecord.GetRotation());
            }
            else if (mbRotateSatNav)
            {
                const GuiPlayerInfo* lpPlayerInfo = mpGuiCache->GetPlayerInfo();
                CGS_ASSERT_AT(lpPlayerInfo != 0, "lpPlayerInfo", CGS_ARTIST_FILE, 1114);   // :1077 (non-gating)
                liState = GetSatNavIconStateForRival(&lrRecord);
                lrIcon.SetRotation(lpPlayerInfo->mfRotation - lrRecord.GetRotation());
            }
            else
            {
                liState = GetSatNavIconStateForRival(&lrRecord);
                lrIcon.SetRotation(KF_PI - lrRecord.GetRotation());
            }
            break;
        }

        case SatNavIconInfo::E_SATNAVICON_LANDMARK:   // 4
        {
            if (meIconSizeMode != E_ICONSIZE_SMALL)
            {
                if (mbShowingOnlineRoute || mbShowingPreRaceRoute || mbShowingCrashNavRoute)
                {
                    liState = mbShowingOnlineRoute ? MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_FINISH_POINT :
                        (mbShowingCrashNavRoute && mpGuiCache->GetInEventColouringGate() ?
                         MapIconBrnBase::E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_FINISH_POINT :
                         MapIconBrnBase::E_ICONSTATE_CRASHNAV_PRERACE_FINISH_POINT);
                    const u8 luCount = mpGuiCache->GetNumActiveLandmarks();
                    const u16 luLandmark = static_cast<u16>(lrRecord.GetLandmarkIndexHalf());
                    s32 liCheckpoint = -1;
                    for (s32 li = 0; li < luCount; ++li)
                        if (mpGuiCache->mau16ActiveLandmarks[li] == luLandmark &&
                            (liCheckpoint == -1 || li + 1 == miSelectedCheckpoint))
                            liCheckpoint = li + 1;
                    CGS_ASSERT_AT(liCheckpoint != -1, "liCheckpointIndex != -1", CGS_ARTIST_FILE, 1238);
                    s32 liDuplicates = 0, liEarlier = 0;
                    for (s32 li = 0; li < liNumIcons; ++li)
                        if (mSatNavIconInfo[li].GetLandmarkIndexHalf() == lrRecord.GetLandmarkIndexHalf())
                        {
                            ++liDuplicates;
                            if (li < liIcon) ++liEarlier;
                        }
                    const bool lbOnlineRace = mpGuiCache->GetOnlineGameMode() == 13;
                    if (lbOnlineRace || liCheckpoint != luCount)
                    {
                        if (liEarlier || mpGuiCache->mau16ActiveLandmarks[luCount - 1] != luLandmark || lbOnlineRace)
                        {
                            lv2StackOffset.mV.y = static_cast<f32>(liDuplicates - liEarlier - 1) * -4.0f;
                            char lacCheckpoint[128];
                            if (liDuplicates - liEarlier == 1)
                                CgsCore::SPrintf(lacCheckpoint, sizeof(lacCheckpoint), "%d", liCheckpoint);
                            else
                                lacCheckpoint[0] = '\0';
                            lrIcon.SetIconText(lacCheckpoint, false);
                            liState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_CHECKPOINT;
                        }
                        else
                            lv2StackOffset.mV.y = static_cast<f32>(liDuplicates - 1) * -4.0f;
                    }
                    else
                        lv2StackOffset.mV.y = static_cast<f32>(liDuplicates - liEarlier - 1) * -4.0f;
                }
                else if (IsStartIcon(&lrRecord))
                    liState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_LANDMARKSTART;
                else if (IsFinishIcon(&lrRecord))
                    liState = MapIconBrnBase::E_ICONSTATE_CRASHNAV_LANDMARKFINISH;
            }
            else if (mpGuiCache->GetInEventColouringGate())
            {
                if (IsTrackedIcon(&lrRecord))
                    liState = IsFinishIcon(&lrRecord) ? MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH :
                        MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKTRACKED;
                else if (IsPendingRaceLandmark(&lrRecord))
                {
                    GuiTracker* lpTracker = mpGuiCache->GetGuiTracker();
                    CGS_ASSERT_AT(lpTracker != 0, "lpGuiTracker", CGS_ARTIST_FILE, 1151);
                    const GuiTracker::TrackerInformation* lpInfo = lpTracker->GetTrackerInformation(lpTracker->GetCurrentlyTrackedIndex());
                    CGS_ASSERT_AT(lpInfo != 0, "lpTrackerInfo", CGS_ARTIST_FILE, 1157);
                    if (MapTransform::IsWithinViewport(lpInfo->mv3Position, 0.0f, 0.0f))
                        liState = IsFinishIcon(&lrRecord) ? MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH_PENDING :
                            MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARK_PENDING;
                }
            }
            else if (IsFinishIcon(&lrRecord))
                liState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKFINISH;
            else if (IsTrackedIcon(&lrRecord))
                liState = MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKTRACKED;
            else
                liState = IsStartIcon(&lrRecord) ? MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARKSTART :
                    MapIconBrnBase::E_ICONSTATE_SATNAV_LANDMARK;
            lrIcon.SetRotation(0.0f);
            break;
        }

        case SatNavIconInfo::E_SATNAVICON_FREEBURN_CHALLENGE:   // 6
            liState = MapIconBrnBase::E_ICONSTATE_SATNAV_FREEBURN_CHALLENGE;   // 40
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_JUNKYARD:   // 7
            liState = (meIconSizeMode == E_ICONSIZE_SMALL)
                          ? MapIconBrnBase::E_ICONSTATE_SATNAV_JUNKYARD          // 41
                          : MapIconBrnBase::E_ICONSTATE_CRASHNAV_JUNKYARD;       // 36
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_CAR_PARK:   // 8
            if (meIconSizeMode == E_ICONSIZE_SMALL)
                liState = MapIconBrnBase::E_ICONSTATE_SATNAV_CAR_PARK;           // 42
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_BODYSHOP:   // 9
            liState = (meIconSizeMode == E_ICONSIZE_SMALL)
                          ? MapIconBrnBase::E_ICONSTATE_SATNAV_BODYSHOP          // 43
                          : MapIconBrnBase::E_ICONSTATE_CRASHNAV_BODYSHOP;       // 37
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_GAS_STATION:   // 10
            liState = (meIconSizeMode == E_ICONSIZE_SMALL)
                          ? MapIconBrnBase::E_ICONSTATE_SATNAV_GAS_STATION       // 44
                          : MapIconBrnBase::E_ICONSTATE_CRASHNAV_GAS_STATION;    // 38
            lrIcon.SetRotation(0.0f);
            break;

        case SatNavIconInfo::E_SATNAVICON_PAINT_SHOP:   // 11
            liState = (meIconSizeMode == E_ICONSIZE_SMALL)
                          ? MapIconBrnBase::E_ICONSTATE_SATNAV_PAINT_SHOP        // 45
                          : MapIconBrnBase::E_ICONSTATE_CRASHNAV_PAINT_SHOP;     // 39
            lrIcon.SetRotation(0.0f);
            break;

        default:
            break;   // 5 junction / 12 tire shop / 13 road sign: no state change
        }

        // ---- the shared alpha + commit tail (X360 LABEL_147/149/156) ----
        const bool lbForcedInvisible = !mbIconsVisible;         // +0xAA1E
        if (lbForcedInvisible)
            liState = MapIconBrnBase::E_ICONSTATE_INVISIBLE;

        if (!lbForcedInvisible
            && liState != MapIconBrnBase::E_ICONSTATE_INVISIBLE
            && meIconSizeMode == E_ICONSIZE_SMALL)
        {
            lrIcon.SetAlpha(CalculateAlpha(Vector3(lrRecord.GetPositionLane().mV), lv2CameraPosition));
        }
        else
        {
            if (mbIsActive)                                     // +0xAA22
            {
                if (!lbNearEventIcon)
                    lrIcon.SetAlpha(100.0f);
            }
            else
            {
                lrIcon.SetAlpha(KF_INACTIVE_ALPHA);             // 128/255 * 100
            }
        }

        // The pool icon carries the record's identity so the crash-nav renderer and the
        // map cursor can key off it. X360 `stw` of the record's CgsID LOW word (`lwz
        // 20(record)` -- the id is a big-endian u64 at record+0x10) into the pool
        // element's id field. FLAG: the committed BrnSatNavIcon.h comments muId at
        // icon+0x2C, but this store lands at element+0xC0 == icon+0x30; the discrepancy
        // is in the COMMENT, not the access (this is by name). Worth settling next time
        // CrashNavMapIcon's layout is re-derived.
        lrIcon.muId = static_cast<u32>(lrRecord.GetCgsId());

        {
            const Vector4& lv4Pos = lrRecord.GetPositionLane();
            const Vector3 lv3Record(lv4Pos.mV);

            // lbClamp = TRUE here (r3 = 1): the drawn icons ARE pulled to the map edge.
            Vector2 lv2Device = MapTransform::WorldToDevice(lv3Record, true);
            lv2Device.mV = __vaddfp(lv2Device.mV, lv2StackOffset.mV);
            lrIcon.SetPosition(lv2Device);
        }

        lrIcon.SetState(static_cast<MapIconBrnBase::IconState>(liState));
        lrIcon.Update();   // @0x8244F5D0 -- the apt view-state commit
    }

    // ---- the online START-POINT icon at the route head (checkpoint == 0) ----
    s32 liUsedComponents = liIcon + liExtraIcons;
    if (mbShowingOnlineRoute && lbLightTriggerValid && miSelectedCheckpoint == 0)
    {
        // ARTIST 0x82522398: while editing the start, append that marker after route records.
        const BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface::EventStart* lpStart =
            mpGuiCache->GetEventStartInfoFromLightTriggerID(mSelectedLightTriggerID);
        CGS_ASSERT_AT(liUsedComponents < miMaxNumberIcons,
                   "Run out of icons to show the start point", CGS_ARTIST_FILE, 1459);
        CrashNavMapIcon& lrStartIcon = mCrashNavIcons[liUsedComponents];
        lrStartIcon.SetAlpha(mbIsActive ? 100.0f : KF_INACTIVE_ALPHA);
        lrStartIcon.SetRotation(0.0f);
        lrStartIcon.SetPosition(MapTransform::WorldToDevice(lpStart->GetPosition(), true));
        lrStartIcon.SetState(MapIconBrnBase::E_ICONSTATE_CRASHNAV_ONLINE_START_POINT);
        lrStartIcon.Update();
        ++liUsedComponents;
    }

    // ---- hide every unused pool component (X360 tail loop) ----
    for (s32 liPool = liUsedComponents; liPool < miMaxNumberIcons; ++liPool)
    {
        CrashNavMapIcon& lrPoolIcon = mCrashNavIcons[liPool];
        if (lrPoolIcon.GetState() != MapIconBrnBase::E_ICONSTATE_INVISIBLE)
        {
            lrPoolIcon.SetState(MapIconBrnBase::E_ICONSTATE_INVISIBLE);
            lrPoolIcon.Update();
        }
    }

    // ---- the trailing GUI post: the icon bank to the CrashNavIconRenderer ----
    // X360: when mpStateInterface (+0xA9FC) is set, the body posts a 20-byte record
    // `{8, 561, 12, miNumUsedIcons, &mCrashNavIcons[0]}` on channel 40
    // (`VariableEventQueue<65536,16>::AddEvent(iface+12, &rec, 40, 20)`): the
    // GuiEventMapIconStatus payload {bank pointer, count} behind a {size, type, offset}
    // wrapper header -- the same wrapper GuiCursor::Update writes for 560. The renderer
    // (RecvEvent case 561) copies the two words and RenderDriveThroughs walks the bank at
    // the pool-element stride. Header words are the host's own size / offset (the
    // pointer is 8 bytes here), exactly as the SatNavComponent 212 post does.
    if (mpStateInterface != 0)
    {
        GuiEventMapIconStatus lStatus;
        lStatus.lpSatNavIcons   = &mCrashNavIcons[0];   // addi +0x9A0
        lStatus.liNumberOfIcons = miNumUsedIcons;       // lwz +0x990
        mpStateInterface->OutputGuiEvent(lStatus);      // {8, 561, 12} + payload, channel 40
    }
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
