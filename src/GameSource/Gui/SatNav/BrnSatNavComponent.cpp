// ===================================================================================
// BrnGui::SatNavComponent -- implementation (HUD H3a slice, 2026-08-25)
//   class:BrnGui::SatNavComponent
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (decompile+asm banked in scratch
// h3_dump.txt; constants h3_dump2/3.txt). Bodied here:
//   Construct          @ 0x824472C0    Destruct        @ 0x824475C8
//   Update             @ 0x82469378    RecvEvent       @ 0x82457D00
//   UpdateFreeRoaming  @ 0x82447638    LoadResources   @ 0x82447A90
//   GetViewDistance    @ 0x82447C00    SetEventType    @ 0x82447D30
//   SetCachePointer    @ 0x82473638
//
// H3b (2026-08-25): the parked zoomed-view cluster is CLOSED -- GetZoomedCarWorldRect
// @0x8244EEC8 and SetViewParamsFromPlayerCar @0x82457C10 are bodied below; the
// MapTransform statics (incl. the 82FB36A0 <- 82FB30A0 viewport chain) are recovered
// in BrnMapUtils.cpp. The TU is MOUNTED.
// ===================================================================================
#include "GameSource/Gui/SatNav/BrnSatNavComponent.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                      // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                 // CgsCore::SPrintf
#include "GameShared/GameClasses/Containers/CgsHash.h"                  // CgsContainers::CgsHash::CalculateHash
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // StateInterface (access pointers / queues)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // CgsGui::GuiEventAptTriggerPayload
#include "GameSource/Gui/BrnGuiCache.h"                                 // GuiCache (icon manager / tracker / zoom / resources)
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"                        // GuiTracker::GetTrackerInformation
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameSource/Gui/BrnGuiPerfmons.h"
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"                        // BrnGui::MapTransform (the zoomed view install)

#include <cmath>     // sinf/cosf (the XMMatrixRotationY fold)

#include <cstring>   // strncmp / memset
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                  // GuiEventShowHideSatNav
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

// ARTIST's __FILE__ for BrnSatNav.cpp's asserts (the header-inline accessors keep their own files).
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/SatNav/BrnSatNav.cpp"

namespace BrnGui
{


// BrnSatNav.cpp:36..40; original non-const shared words, also edited by
// SatNavDebugComponent. ARTIST static initializers82C51FE0/1FF8 copy the
// distance pair into distinct BSS lerp words82FB3110/18 before game use.
f32 KF_CAR_MAX_MPH = 120.0f;       // ARTIST82F258E4
f32 KF_MIN_VIEW_DIST = 375.0f;     // ARTIST82F259CC
f32 KF_MAX_VIEW_DIST = 630.0f;     // ARTIST82F259D0
f32 KF_MIN_VIEW_LERP = KF_MIN_VIEW_DIST;
f32 KF_MAX_VIEW_LERP = KF_MAX_VIEW_DIST;

namespace
{
    // The per-zoom-level view-distance scale (X360 .rdata table @0x82F259D4, indexed
    // by the cache's miSatNavZoomLevel 0..1).
    const f32 KAF_ZOOM_VIEW_SCALE[2] = { 1.0f, 2.5f };

    // The sat-nav GUI event ids this component consumes (the X360 RecvEvent branch
    // table @0x82457DBC: base 21 + offsets 0/178/179/192).
    const s32 KI_EVENT_SATNAV_DATA    = 199;
    const s32 KI_EVENT_SATNAV_PARAMS  = 200;
    const s32 KI_EVENT_SHOW_HIDE      = 213;
}

// The 16 per-icon component-name hashes (X360 static @0x82FB2E20; Construct fills it).
u32 SatNavComponent::sauHashedSatNavIconNames[16];
}

namespace BrnGui
{

// @ 0x824472C0 -- construct the sat-nav component: base GuiComponent init ("SatNav"),
// the north-indicator + static sub-components, the icon-manager binding out of the
// cache, the per-icon name hashes and the mode/roaming seeds.
void SatNavComponent::Construct(CgsGui::StateInterface* lpStateInterface,
                                const char* lpacParentName, ESatNavMode leMode)
{
    CGS_ASSERT_AT(lpStateInterface != 0, "lpStateInterface", CGS_ARTIST_FILE, 70);   // BrnSatNav.cpp:70 (non-gating)
    mpStateInterface = lpStateInterface;

    CgsGui::GuiComponent::Construct("SatNav", lpStateInterface, lpacParentName);

    // GuiEventRenderSatNav::Construct (DWARF BrnSatNav.h:74, header-inline): the textures, the rotate/trajectory pair and
    // the X360 zoom word, in the order of ARTIST 0x82447338..0x82447350.
    mRenderSatNavEvent.Construct();

    mNorthIndicatorComponent.Construct("SatNav_mc", mpStateInterface, 0);
    mStatic.Construct("static_mc", mpStateInterface, 0);

    // The cache + icon manager, reached through the state interface's access pointers; the two checks the console emits
    // here are the header-inline ones (StateInterface::GetAccessPointers, CgsGuiShared.h:201 GetGuiCache; ARTIST
    // 0x82447398 and 0x824473C8).
    mpGuiCache = static_cast<GuiCache*>(lpStateInterface->GetAccessPointers()->GetGuiCache());
    CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 84);                    // :84 (non-gating)

    mpIconManager = mpGuiCache->GetMapIconManager();                      // cache +0x4060
    CGS_ASSERT_AT(mpIconManager != 0, "NULL != mpIconManager", CGS_ARTIST_FILE, 88);              // :88 (non-gating)

    ClearIconInfo();   // header-inline (BrnSatNav.h:303): the player-info unbind and the guarded icon-manager clear, ARTIST 0x82447448..0x82447454
    mpPlayerInfo = 0;
    mIconManagerId = MapIconManager::E_OWNERID_INVALID;

    // The 16 icon-name hashes: "<parent>_SatNavIcon<i>" (or bare "SatNavIcon<i>"
    // with no parent), through the shared name hasher.
    s32 liIndex;          // DWARF BrnSatNav.cpp:89
    char lacText[32];     // DWARF BrnSatNav.cpp:90
    if (lpacParentName != 0)
    {
        for (liIndex = 0; liIndex < KI_SATNAV_NUMBEROFICONS; ++liIndex)
        {
            CgsCore::SPrintf(lacText, 31, "%s_%s%d", lpacParentName, "SatNavIcon", liIndex);
            sauHashedSatNavIconNames[liIndex] =
                CgsContainers::CgsHash::CalculateHash(lacText, static_cast<u32>(std::strlen(lacText)));
        }
        CgsCore::SPrintf(macSatNavIconParentNameBase, KI_MAX_PARENT_NAME_LENGTH - 1, "%s_", lpacParentName);
    }
    else
    {
        for (liIndex = 0; liIndex < KI_SATNAV_NUMBEROFICONS; ++liIndex)
        {
            CgsCore::SPrintf(lacText, 31, "%s%d", "SatNavIcon", liIndex);
            sauHashedSatNavIconNames[liIndex] =
                CgsContainers::CgsHash::CalculateHash(lacText, static_cast<u32>(std::strlen(lacText)));
        }
        std::memset(macSatNavIconParentNameBase, 0, KI_MAX_PARENT_NAME_LENGTH);
    }

    mbRotateMap          = false;   // X360 stb 0 @+0x260
    mbUseTrajectory      = true;    // X360 stb 1 @+0x261
    mbUseNorthIndicator  = false;   // X360 stb 0 @+0x134
    meMode               = leMode;
    if (leMode == E_SAT_NAV_MODE_FREE_ROAMING)
        meRoamingState = E_ROAMING_STATE_PENDING_DATA;
    else
        meRoamingState = E_ROAMING_STATE_INVALID;
    mfRoamTime           = -1.0f;
    mfRoamTimeElapsed    = 0.0f;
}

// @ 0x824475C8 -- give the icon set back on teardown (a no-op with no bound manager).
void SatNavComponent::Destruct()
{
    if (mpIconManager != 0)
    {
        // ARTIST 0x824475EC-0x8244760C emits this teardown trace when bit zero is set.
        if (CgsDev::Message::gxMessageFilterFlags & 1)
        {
            *CgsDev::Log::gpDebugPrint << "MAPICONMANAGER: SatNav is calling ReleaseResources.\n";
        }
        mpIconManager->ReleaseResources(mpStateInterface, mIconManagerId);
    }
}

// @ 0x82457C10 -- refresh the zoomed view from the player-info block: build the
// corners (speed word -> float via the fcfid pair), then -- only with a bound icon
// manager -- install the zoomed world space (corners 0/2/1 as (x,z) pairs) and the
// zoomed viewport (the live sat-nav view rect @82FB36A0 == GetSatNavViewRect()).
void SatNavComponent::SetViewParamsFromPlayerCar(const GuiPlayerInfo* lpPlayerCar)
{
    CGS_ASSERT_AT(lpPlayerCar != 0, "lpPlayerCar", CGS_ARTIST_FILE, 188);   // BrnSatNav.cpp:188 (non-gating)

    // DWARF cpp:184 / :185: lv3WorldRect and lv3WorldPlayerCarPosition; ARTIST passes the position straight from the
    // player-info block (lvx128 v1 at 0x82457C68) and builds each Vector2 with one <X, Z> vperm (control 0x82CDA450).
    Vector3 lv3WorldRect[4];
    Vector3 lv3WorldPlayerCarPosition(lpPlayerCar->mv3PlayerCarPosition);
    GetZoomedCarWorldRect(lv3WorldRect, lv3WorldPlayerCarPosition,
                          static_cast<f32>(lpPlayerCar->miPlayerMPH),
                          lpPlayerCar->mfRotation,
                          mbRotateMap, mbUseTrajectory,
                          mpGuiCache->GetSatNavZoomLevel());

    if (mpIconManager != 0)
    {
        MapTransform::SetZoomedWorldRect(MapTransform::Flatten(lv3WorldRect[0]),
                                         MapTransform::Flatten(lv3WorldRect[2]),
                                         MapTransform::Flatten(lv3WorldRect[1]));
        MapTransform::SetZoomedViewportRect(MapTransform::GetSatNavViewRect());
    }
}

/// @ 0x82469378 -- the per-frame sat-nav tick: (re)claim the icon set, refresh the
// view params + icon manager, drive the north indicator, fill the render payload for
// the active mode, and post it to the view-state channel.
void SatNavComponent::Update()
{
    CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miSatNavUpdate);
    CGS_ASSERT_AT(mpGuiCache,
        "mpGuiCache", CGS_ARTIST_FILE, 228);
    mpIconManager = mpGuiCache->GetMapIconManager();
    CGS_ASSERT_AT(mpIconManager,
        "mpIconManager", CGS_ARTIST_FILE, 231);

    const MapIconManager::OwnerId lePreviousId = mIconManagerId;
    if (lePreviousId == MapIconManager::E_OWNERID_INVALID)
    {
        // Claim the icon set: component-name base "<parent>SatNavIcon", 16 icons,
        // owner E_SATNAV_MAP, no road signs, drive-thrus unless the mode is 13, no
        // drive-thru selection, display type 5, no icon parent (X360 stack args).
        const bool lbShowDriveThrus = (mpGuiCache->GetGameMode() != 13);
        char lacIconComponentName[128];
        CgsCore::SPrintf(lacIconComponentName, 127, "%s%s",
                         macSatNavIconParentNameBase, "SatNavIcon");
        lacIconComponentName[127] = '\0';
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint
                << "MAPICONMANAGER: SatNavComponent is calling SetOwnerParameters with OwnerID "
                << static_cast<s32>(MapIconManager::E_SATNAV_MAP) << "(E_SATNAV_MAP).\n";
        }
        mIconManagerId = mpIconManager->SetOwnerParameters(
            mpStateInterface, lacIconComponentName,
            16, MapIconManager::E_SATNAV_MAP,
            false, lbShowDriveThrus, false,
            static_cast<GuiEventDrawEventIcons::EIconDisplayType>(5), 0);
    }
    if (lePreviousId != mIconManagerId)
    {
        // Fresh ownership: reset the event-info flag, adopt this component's rotate
        // mode and drop the icon size back to small (X360 pokes @+0xAA18/+0xAA1C/
        // +0xAA04; by name through the friend grant).
        mpIconManager->mbIsDisplayingEventInfo = false;
        mpIconManager->mbRotateSatNav          = mbRotateMap;
        mpIconManager->meIconSizeMode          = MapIconManager::E_ICONSIZE_SMALL;
    }

    mpPlayerInfo = mpGuiCache->GetPlayerInfo();   // cache +0x4AE0
    CGS_ASSERT_AT(mpPlayerInfo,
        "mpPlayerInfo", CGS_ARTIST_FILE, 292);
    SetViewParamsFromPlayerCar(mpPlayerInfo);

    CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miMapIconMgrUpdate);
    if (mpIconManager != 0)
        mpIconManager->Update();
    CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miMapIconMgrUpdate);

    if (mbUseNorthIndicator)
    {
        // PS3 line table (BrnSatNav.cpp:293 / :297): two separate calls, one per arm.
        if (mbRotateMap)
            mNorthIndicatorComponent.Update(mpPlayerInfo->mfRotation);
        else
            mNorthIndicatorComponent.Update(3.1415927f);
    }

    if (meMode == E_SAT_NAV_MODE_TRACK_PLAYER)
    {
        mRenderSatNavEvent.mv3CarPosition =
            mpPlayerInfo->mv3PlayerCarPosition;
        mRenderSatNavEvent.mfCarOrientation = mpPlayerInfo->mfRotation;
        mRenderSatNavEvent.mfCarSpeedMph    = static_cast<f32>(mpPlayerInfo->miPlayerMPH);
        mRenderSatNavEvent.mbRotateMap      = mbRotateMap;
        mRenderSatNavEvent.mbUseTrajectory  = mbUseTrajectory;
        mRenderSatNavEvent.miZoomLevel      = mpGuiCache->GetSatNavZoomLevel();
    }
    else if (meMode == E_SAT_NAV_MODE_FREE_ROAMING)
    {
        UpdateFreeRoaming();
    }

    CGS_ASSERT_STREAM_AT(mpStateInterface,
        " state interface is invalid ", CGS_ARTIST_FILE, 333);

    // ARTIST 0x824696A8 posts the 64-byte render record on view-state channel 41.
    mpStateInterface->OutputViewState(mRenderSatNavEvent);
    CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miSatNavUpdate);
}

// @ 0x82447638 -- the free-roaming camera path: pick the roam position for the
// state, then reset the render event's motion fields and advance the roam clock.
void SatNavComponent::UpdateFreeRoaming()
{
    switch (meRoamingState)
    {
    case E_ROAMING_STATE_INVALID:
    case E_ROAMING_STATE_PENDING_DATA:
        // Follow the player until roam data lands.
        mRenderSatNavEvent.mv3CarPosition =
            mpPlayerInfo->mv3PlayerCarPosition;
        break;

    case E_ROAMING_STATE_READY:
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 387);
        CGS_ASSERT_AT(mpGuiCache->GetGuiTracker(), "mpGuiCache->GetGuiTracker()", CGS_ARTIST_FILE, 388);
        CGS_ASSERT_AT(mpGuiCache->GetGuiTracker()->GetTrackerInformation(0),
                      "mpGuiCache->GetGuiTracker()->GetTrackerInformation(0)", CGS_ARTIST_FILE, 389);
        {
            const GuiTracker::TrackerInfo* lpFirstTrackedItem = mpGuiCache->GetGuiTracker()->GetTrackerInformation(0);
            mRenderSatNavEvent.mv3CarPosition = lpFirstTrackedItem->mv3Position;   // X360 lvx info+0x10
        }
        break;

    case E_ROAMING_STATE_IN_PROGRESS:
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 400);
        CGS_ASSERT_AT(mpGuiCache->GetGuiTracker(), "mpGuiCache->GetGuiTracker()", CGS_ARTIST_FILE, 401);
        CGS_ASSERT_AT(mpGuiCache->GetGuiTracker()->GetTrackerInformation(0),
                      "mpGuiCache->GetGuiTracker()->GetTrackerInformation(0)", CGS_ARTIST_FILE, 402);
        CGS_ASSERT_AT(mpGuiCache->GetGuiTracker()->GetTrackerInformation(mpGuiCache->GetGuiTracker()->GetNumTracked() - 1),
                      "mpGuiCache->GetGuiTracker()->GetTrackerInformation(mpGuiCache->GetGuiTracker()->GetNumTracked()-1)", CGS_ARTIST_FILE, 403);
        {
            const GuiTracker::TrackerInfo* lpFirstTrackedItem = mpGuiCache->GetGuiTracker()->GetTrackerInformation(0);
            const GuiTracker::TrackerInfo* lpLastTrackedItem =
                mpGuiCache->GetGuiTracker()->GetTrackerInformation(mpGuiCache->GetGuiTracker()->GetNumTracked() - 1);
            Vector3 lv3CurrentPosition;
            if (mfRoamTime > 0.0f)
            {
                float lfProp = mfRoamTimeElapsed / mfRoamTime;
                Vector3 lv3DirectionV = lpLastTrackedItem->mv3Position - lpFirstTrackedItem->mv3Position;
                lv3CurrentPosition = lpFirstTrackedItem->mv3Position + lv3DirectionV * lfProp;
            }
            else
            {
                // ARTIST 0x824478BC..0x824478D0: v0 = last, v13 = first, v12 = splat(0.5f) (stored at sp+0x60 and
                // splatted by vspltw), `vmaddfp v0, v0, v12, v13` = last * 0.5 + first (D = A * C + B). The arm
                // had been transcribed as `last * first + 0.5`, which reads the wrong operand pair.
                lv3CurrentPosition = lpFirstTrackedItem->mv3Position + lpLastTrackedItem->mv3Position * 0.5f;
            }
            mRenderSatNavEvent.mv3CarPosition = lv3CurrentPosition;
        }
        break;

    case E_ROAMING_STATE_DONE:
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 431);
        CGS_ASSERT_AT(mpGuiCache->GetGuiTracker(), "mpGuiCache->GetGuiTracker()", CGS_ARTIST_FILE, 432);
        CGS_ASSERT_AT(mpGuiCache->GetGuiTracker()->GetTrackerInformation(mpGuiCache->GetGuiTracker()->GetNumTracked() - 1),
                      "mpGuiCache->GetGuiTracker()->GetTrackerInformation(mpGuiCache->GetGuiTracker()->GetNumTracked()-1)", CGS_ARTIST_FILE, 433);
        {
            const GuiTracker::TrackerInfo* lpLastTrackedItem =
                mpGuiCache->GetGuiTracker()->GetTrackerInformation(mpGuiCache->GetGuiTracker()->GetNumTracked() - 1);
            mRenderSatNavEvent.mv3CarPosition = lpLastTrackedItem->mv3Position;
        }
        break;

    default:
        CGS_FAIL_STREAM_AT("Invalid roaming state : " << meRoamingState << "\n", CGS_ARTIST_FILE, 444);
        break;
    }

    // The roaming camera has no car motion: zero the readouts, force the rotate /
    // trajectory flags off, refresh the zoom word and advance the roam clock by the
    // cache's frame step (GuiCache +0x00).
    mRenderSatNavEvent.mfCarOrientation = 0.0f;
    mRenderSatNavEvent.mfCarSpeedMph    = 0.0f;
    mRenderSatNavEvent.mbRotateMap      = false;
    mRenderSatNavEvent.mbUseTrajectory  = false;
    mRenderSatNavEvent.miZoomLevel      = mpGuiCache->GetSatNavZoomLevel();   // cache +0x803C

    mfRoamTimeElapsed += mpGuiCache->GetTimeStep();   // cache +0x00
    if (mfRoamTime > 0.0f && mfRoamTime <= mfRoamTimeElapsed)
    {
        mfRoamTimeElapsed = 0.0f;
        meRoamingState    = E_ROAMING_STATE_DONE;
    }
}

// @ 0x82457D00 -- the sat-nav event pump.
void SatNavComponent::RecvEvent(const CgsModule::Event* lpEvent, s32 liEventId)
{
    CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event passed to SatNavComponent::RecvEvent", CGS_ARTIST_FILE, 481);   // non-gating

    switch (liEventId)
    {
    case KI_EVENT_SATNAV_DATA:   // 199
    {
        const GuiEventUpdateSatNav* lpSatNavInfo = reinterpret_cast<const GuiEventUpdateSatNav*>(lpEvent);   // DWARF :464
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 489);   // :489 (non-gating)
        // Bind the cache's player-info block (the X360 takes cache+0x4AE0 -- the
        // world-camera lane heads it; see the header's GuiPlayerInfo note).
        mpPlayerInfo = mpGuiCache->GetPlayerInfo();
        CGS_ASSERT_AT(mpPlayerInfo != 0, "mpPlayerInfo", CGS_ARTIST_FILE, 494);   // :494 (non-gating)
        SetViewParamsFromPlayerCar(mpPlayerInfo);
        if (mpIconManager != 0)
        {
            mpIconManager->UpdateSatNavInfo(lpSatNavInfo);
        }
        break;
    }
    case KI_EVENT_SATNAV_PARAMS:   // 200
    {
        CGS_ASSERT_AT(mpIconManager != 0, "mpIconManager", CGS_ARTIST_FILE, 510);   // :510 (non-gating)
        const GuiEventSatNavParameters* lpSatNavParams = static_cast<const GuiEventSatNavParameters*>(lpEvent);   // DWARF :485
        mpIconManager->UpdateSatNavParams(lpSatNavParams);
        mbRotateMap     = lpSatNavParams->mbRotateSatNav;     // X360 lbz +3
        mbUseTrajectory = lpSatNavParams->mbViewTrajectory;   // X360 lbz +2
        break;
    }
    case KI_EVENT_SHOW_HIDE:   // 213
    {
        const GuiEventShowHideSatNav* lpShowHideEvent = reinterpret_cast<const GuiEventShowHideSatNav*>(lpEvent);   // DWARF :499
        if (mpIconManager != 0)
        {
            if (lpShowHideEvent->GetMapType() == GuiEventShowHideSatNav::E_MAPTYPE_GPS)
            {
                mpIconManager->SetIconsVisible(lpShowHideEvent->GetShow());
            }
        }
        break;
    }
    case KI_EVENT_APT_TRIGGER:   // 21
    {
        // A type-4 apt trigger naming the static overlay's component makes the icon
        // set visible (the "static burst finished" handshake).
        const CgsGui::GuiEventAptTriggerPayload* lpAptTrigger =
            reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);   // DWARF :510
        if (lpAptTrigger->meEventType == 4
            && std::strncmp(lpAptTrigger->mpacComponentName, mStatic.GetName(), 128) == 0)
        {
            mpIconManager->SetIconsVisible(true);
        }
        break;
    }
    default:
        break;
    }
}

// @ 0x82447A90 -- adopt the two sat-nav textures out of the cache's loaded-resource
// set (ids 199 == SatNavMap, 201 == SatNavMask -- the GUITEXTURES pair verified in
// build/game by CRC). Each may only ever bind once (the ==NULL || same asserts).
void SatNavComponent::LoadResources()
{
    // The streamed form of the :565 assert (ARTIST 0x82447AD8..0x82447B1C streams the message once, li r5,0x235).
    CGS_ASSERT_STREAM_AT(mpGuiCache != 0, "Invalid gui cache", CGS_ARTIST_FILE, 565);   // :565 (non-gating)

    // DWARF's one local lpNewTexture (cpp:544, a Texture2D*; the event's texture slots are void* here), named by the assert texts
    // for both textures. GuiCache::GetLoadedResource returns void* (DWARF h:858), so no cast is needed.
    void* lpNewTexture = mpGuiCache->GetLoadedResource(199u);
    CGS_ASSERT_AT(mRenderSatNavEvent.mpMapTexture == 0
                   || lpNewTexture == mRenderSatNavEvent.mpMapTexture,
               "mRenderSatNavEvent.mpMapTexture==NULL || lpNewTexture==mRenderSatNavEvent.mpMapTexture", CGS_ARTIST_FILE, 572);   // :572 (non-gating)
    mRenderSatNavEvent.mpMapTexture = lpNewTexture;
    CGS_ASSERT_AT(mRenderSatNavEvent.mpMapTexture != 0, "mRenderSatNavEvent.mpMapTexture!=NULL", CGS_ARTIST_FILE, 574);   // :574 (non-gating)

    lpNewTexture = mpGuiCache->GetLoadedResource(201u);

    CGS_ASSERT_AT(mRenderSatNavEvent.mpMaskTexture == 0
                   || lpNewTexture == mRenderSatNavEvent.mpMaskTexture,
               "mRenderSatNavEvent.mpMaskTexture==NULL || lpNewTexture==mRenderSatNavEvent.mpMaskTexture", CGS_ARTIST_FILE, 579);   // :579 (non-gating)
    mRenderSatNavEvent.mpMaskTexture = lpNewTexture;
    CGS_ASSERT_AT(mRenderSatNavEvent.mpMaskTexture != 0, "mRenderSatNavEvent.mpMaskTexture!=NULL", CGS_ARTIST_FILE, 581);   // :581 (non-gating)
}

// @ 0x82447C00 -- the camera view distance for a car speed + zoom level: lerp the
// live lerp band by speed/max MPH, clamp against the tuning band, then scale
// by the zoom table (ARTIST82447C00).
f32 SatNavComponent::GetViewDistance(f32 lfSpeedMph, s32 liCurrentZoomLevel)
{
    // DWARF BrnSatNav.cpp:675..677 locals lfCarSpeedProp / lfCarSpeedLerp / lfViewDist; the call list names Lerp, the float
    // Clamp (Min<float> / fsel) and the VecFloat constructors that Lerp's float arguments convert through. ARTIST 0x82447C00.
    f32 lfCarSpeedProp = rw::math::vpu::Clamp(lfSpeedMph / KF_CAR_MAX_MPH, 0.0f, 1.0f);
    f32 lfCarSpeedLerp = rw::math::vpu::Lerp(KF_MIN_VIEW_LERP, KF_MAX_VIEW_LERP, lfCarSpeedProp);
    f32 lfViewDist = rw::math::vpu::Clamp(lfCarSpeedLerp, KF_MIN_VIEW_DIST, KF_MAX_VIEW_DIST);

    CGS_ASSERT_AT(liCurrentZoomLevel >= 0, "leCurrentZoomLevel >= E_SAT_NAV_ZOOM_IN_MAX", CGS_ARTIST_FILE, 705);   // :705 (non-gating)
    CGS_ASSERT_AT(liCurrentZoomLevel <= 1, "leCurrentZoomLevel <= E_SAT_NAV_ZOOM_OUT_MAX", CGS_ARTIST_FILE, 706);  // :706 (non-gating)

    return KAF_ZOOM_VIEW_SCALE[liCurrentZoomLevel] * lfViewDist;
}

// @ 0x8244EEC8 -- the four corners of the zoomed world window around the car. Locals and helpers from DWARF
// (BrnSatNav.cpp:696..769); the trajectory shift and the two rotations follow ARTIST.
void SatNavComponent::GetZoomedCarWorldRect(Vector3* lv3Dest, Vector3 lv3CarPosition,
                                            f32 lfCarSpeedMph, f32 lfCarRotation,
                                            bool lbRotateMap, bool lbUseTrajectory,
                                            s32 liZoomLevel)
{
    CGS_ASSERT_AT(liZoomLevel >= 0, "leCurrentZoomLevel >= E_SAT_NAV_ZOOM_IN_MAX", CGS_ARTIST_FILE, 729);   // :729 (non-gating)
    CGS_ASSERT_AT(liZoomLevel <= 1, "leCurrentZoomLevel <= E_SAT_NAV_ZOOM_OUT_MAX", CGS_ARTIST_FILE, 730);  // :730 (non-gating)

    f32 lfViewDist = GetViewDistance(lfCarSpeedMph, liZoomLevel);          // :698
    f32 lfFront    = lfViewDist;   // :701
    f32 lfBack     = lfViewDist;   // :702
    f32 lfLeft     = lfViewDist;   // :703
    f32 lfRight    = lfViewDist;   // :704
    f32 lfScalar;                    // :706, nothing in ARTIST reads it

    static const f32 KF_CAR_MAX_MPH   = 120.0f;                            // :712, folded into 0x82056EDC
    static const f32 KF_MIN_VIEW      = 0.5f;                              // :713, 0x82001DA0
    static const f32 KF_MAX_VIEW      = 0.75f;                             // :714, 0x82004018
    static const f32 KF_MIN_VIEW_LERP = KF_MIN_VIEW;                       // :715, 0x82FB3744, set on the first call (guard 0x82FB3748)
    static const f32 KF_MAX_VIEW_LERP = KF_MAX_VIEW;                       // :716, 0x82FB3740

    f32 lfCarSpeedProp = rw::math::vpu::Clamp(lfCarSpeedMph / KF_CAR_MAX_MPH, 0.0f, 1.0f);                      // :718
    f32 lfCarSpeedLerp = rw::math::vpu::Lerp(KF_MIN_VIEW_LERP, KF_MAX_VIEW_LERP, lfCarSpeedProp);               // :719
    lfCarSpeedLerp     = rw::math::vpu::Clamp(lfCarSpeedLerp, KF_MIN_VIEW, KF_MAX_VIEW);
    f32 lfViewBack     = (1.0f - lfCarSpeedLerp) * (lfViewDist * 2.0f);    // :724

    Matrix33 lm33MapRotation = rw::math::vpu::IsNaN(lfCarRotation) ? Matrix33(rw::math::vpu::GetVector3_XAxis(), rw::math::vpu::GetVector3_YAxis(), rw::math::vpu::GetVector3_ZAxis()) : rw::math::vpu::Matrix33FromYRotationAngle(lfCarRotation);   // :727

    Vector3 lv3Front(0.0f, 0.0f, lfFront);   // :730
    Vector3 lv3Left(lfLeft, 0.0f, 0.0f);   // :731
    Vector3 lv3Right(-lfRight, 0.0f, 0.0f);   // :732
    Vector3 lv3Back(0.0f, 0.0f, -lfBack);   // :733

    if (lbRotateMap)                                                       // :735
    {
        lv3Front = lv3Front * lm33MapRotation;
        lv3Left  = lv3Left * lm33MapRotation;
        lv3Right = lv3Right * lm33MapRotation;
        lv3Back  = lv3Back * lm33MapRotation;
    }
    else
    {
        Matrix33 lm33CarRotation = rw::math::vpu::Matrix33FromYRotationAngle(rw::math::fpu::PI);    // :746, 0x82054BDC
        if (lbUseTrajectory)
        {
            // The window moves back along the car's heading, 0x8244F224..0x8244F270.
            Vector3 lv3MapOffset(0.0f, 0.0f, (lfViewDist - lfViewBack) * 0.5f);    // :750
            lv3MapOffset = lv3MapOffset * lm33MapRotation;
            lv3Left  -= lv3MapOffset;
            lv3Right -= lv3MapOffset;
            lv3Front -= lv3MapOffset;
            lv3Back  -= lv3MapOffset;
        }
        lv3Front = lv3Front * lm33CarRotation;
        lv3Left  = lv3Left * lm33CarRotation;
        lv3Right = lv3Right * lm33CarRotation;
        lv3Back  = lv3Back * lm33CarRotation;
    }

    lv3Dest[0] = lv3CarPosition + lv3Front + lv3Left;                      // :766
    lv3Dest[1] = lv3CarPosition + lv3Back + lv3Left;
    lv3Dest[2] = lv3CarPosition + lv3Front + lv3Right;
    lv3Dest[3] = lv3CarPosition + lv3Back + lv3Right;
}

// @ 0x82447D30 -- a bare forward: restyle the embedded north indicator for the mode.
void SatNavComponent::SetEventType(BrnGameState::GameStateModuleIO::EGameModeType leGameMode)
{
    mNorthIndicatorComponent.SetEventType(leGameMode);
}
}
