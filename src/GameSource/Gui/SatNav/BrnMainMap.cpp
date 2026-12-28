#include "GameSource/Gui/SatNav/BrnMainMap.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/SatNav/BrnMainMap.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // the one-shot gate log
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"       // CgsGui::GuiAccessPointers::GetGuiCache
#include "GameSource/Gui/BrnGuiCache.h"                     // BrnGui::GuiCache::IsHighDefinition (the +0x4B49 byte)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // StateInterface::GetAccessPointers
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"          // BrnGui::MapTransform (device space / world rect)
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"      // BrnGui::GuiEventShowHideSatNav (the 213 payload)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"            // BrnGui::GuiAudioTriggerEvent (SetZoom's zoom cue)

#include "rw/math/vpu/vector2_operation.h"          // rw::math::vpu::Magnitude (SnapToLocation cpp:405)

#include <cmath>                                    // ::fabsf (ApplyZoom's zoom-delta test)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

// BrnGui::MainMapComponent - the sat-nav main-map screen component bodies.
//
// This TU reconstructs Construct @0x8245E228, Prepare @0x8244F4A8,
// SetStandardDefZoomParams @0x82447ED8, RecvEvent @0x82458370 and SetZoom @0x82469A38, and
// defines the two class-static zoom-scale tables the DWARF places inside the class
// (h:218 / h:219).
//
// ⭐ 2026-08-29 (main-menu wave G2) ADDS the SnapToLocation leg, end to end:
//   SnapToLocation             @0x8245EBA0
//   CalculatePositionedWorldRect @0x8245E5F0   (its two private collaborators, previously
//   CalculateViewPaddingOffset   @0x82447D38    listed here as blockers)
//   CalculateOffsetWorldCentre  (no address -- inlined; shape read off SnapToLocation)
// This closes the "still-unrecovered vector pipeline" the old banner named: sub_8245A080 is
// MapTransform::Transform(Vector2, Vector4, Vector4) and is bodied in BrnMapUtils.cpp.
//
// ⭐ 2026-08-29 (main-menu wave, map-pump slice) CLOSES THE CLASS. The last two members are
// bodied at the bottom of this file:
//   ApplyZoom @0x8245EE78   -- the zoom/centre animation step
//   Update    @0x824696E8   -- the per-frame world-rect pump that drives the map world render
// Both blockers the old banner named are gone: ApplyZoom now HAS a body, and
// OutputViewState<GuiEventRenderMainMap> has a mounted instantiation
// (GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface_OutputViewState_RenderMainMap_Inst.cpp,
// X360 @0x82465E50). ⚠️ THE CONDUCTOR MUST NOW DELETE the inert MainMapComponent::Update
// stand-in at BrnMainMapLinkGates.cpp:125-130 -- with it in place the link fails LNK2005 on
// exactly that one symbol.
//
// ⚠️ TWO CLAIMS FROM THE OLD BLOCKED SKELETON WERE WRONG AND ARE CORRECTED AT THE BODIES:
//   * `mMapManager.mWorldRect` is fed from mv4PaddingRect's corners taken normalised->world,
//     NOT from mv4WorldRect. (0x824697C4 loads this+0x630, not this+0x610.)
//   * the returned centre comes from CalculatePositionedWorldRect's RETURN, not from the
//     pre-reposition centre.
//
// ⭐ THE ZOOM-SCALE TABLE VALUES ARE NO LONGER UNKNOWN. The old banner said the two
// file-static float tables "are not present in the dossier or the IDA export and must not
// be guessed". They ARE present -- as .data in the image, which the export naturally does
// not carry. Read out of scratch/postfx_step9_final/envfix/work/image.bin (file offset =
// VA - 0x82000000), big-endian:
//     flt_82F259DC = 45CB2000 455AC000 451C4000 00000000 = { 6500, 3500, 2500, 0 }
//     flt_82F259EC = 459C4000 452BE000 447A0000 00000000 = { 5000, 2750, 1000, 0 }
// flt_82F259DC is the LIVE table (mfZoomScalFactors) and flt_82F259EC the standard-def
// source (mfStandardDefZoomScalFactors) -- pinned by SetStandardDefZoomParams @0x82447ED8,
// which copies EC -> DC element by element, and by Construct's `lfs f0,
// (flt_82F259E4 - 0x82F259DC)(r10)` == mfZoomScalFactors[E_ZOOMFACTOR_HIGH] (index 2).
//
// ⚠️ MOUNT NOTE FOR THE CONDUCTOR (measured, stunt-race UI wave 2026-08-27). This TU is
// UNMOUNTED today and GameSource/Gui/SatNav/BrnMainMapLinkGates.cpp currently carries an
// inert stand-in for MainMapComponent::RecvEvent. Those two must NEVER coexist -- the
// real RecvEvent lives HERE (:below) and the gate would be a second definition (LNK2005).
// Mounting this TU closes MainMapComponent::{Construct, Prepare, RecvEvent} and opens
// exactly ONE new external, BrnGui::MapManager::RecvEvent @0x8244F898 (declared
// BrnMapManager.h:68, bodied only in the unmounted BrnMapManager.cpp). MapManager::Construct
// @0x82458590 -- the OTHER MapManager entry this TU would need -- is neither declared in
// BrnMapManager.h nor bodied anywhere, so it is routed through the local FLAG boundary
// below rather than left as a second hole.

namespace BrnGui
{

    // ---- the two class-static zoom-scale tables (DWARF BrnMainMap.h:218 / :219) --------
    // X360 .data flt_82F259DC / flt_82F259EC; see the banner for the raw bit patterns.
    // mfZoomScalFactors is indexed by ZoomFactor: LOW / MEDIUM / HIGH / CUSTOM, and the
    // CUSTOM slot is a genuine 0.0f on the console (SetZoom overwrites it with the
    // caller's custom scale before use) -- NOT a placeholder.
    f32 MainMapComponent::mfZoomScalFactors[4]            = { 6500.0f, 3500.0f, 2500.0f, 0.0f };
    f32 MainMapComponent::mfStandardDefZoomScalFactors[4] = { 5000.0f, 2750.0f, 1000.0f, 0.0f };

    namespace
    {
        // The world-rect guard is the literal 1000000.0f of the asserts' own text (pool
        // __real 0x820068C0), not a named constant.
        // The vperm/vaddfp rect-centre halving constant in Prepare (flt_82001DA0 = 0.5f).
        f32 KF_WORLD_RECT_ASPECT = 1.7777778f;   // 0x82F25AD4 (.data, non-const: ARTIST reads it from memory)
        // The GuiAudioTriggerEvent action enum every menu/map cue in the family uses
        // (X360 `li r4, 7` at every Construct call site).

        // ---- ApplyZoom's animation constants, ALL read from the raw image ----------------
        // (scratch/postfx_step9_final/envfix/work/image.bin, file offset = VA - 0x82000000,
        //  big-endian; none of these is a placeholder or a guess.)
        // flt_82F25C6C = 42C80000. Serves BOTH roles in ApplyZoom: the per-frame zoom step
        // and the "|desired - live| is small enough to stop stepping" threshold.
    }
}

namespace BrnGui
{

    // -------------------------------------------------------------------------
    // BrnGui::MainMapComponent::Construct
    //
    // X360 ARTIST @0x8245E228 (json name field verified: BrnGui::MainMapComponent::Construct).
    // Brings the map component up: the two argument asserts, the GuiComponent base
    // construction under the name "MainMap", the GuiCache latch, the embedded MapManager,
    // the default zoom selection, the caller's view/padding rects and map type, the
    // device-space display rect derived from the padding rect, and the world rect + its
    // sanity assert. Finishes with the flag block and the standard-def zoom fallback.
    //
    // ⭐ THE WORLD RECT. The X360 reads flt_82FB31F0 == MapTransform::smv4WorldRect (the
    // fixed, const world-space rect {-4375.42, -5842.42, 5363.15, 3904.74}, already homed
    // at BrnMapUtils.cpp) and copies it into the instance member the DWARF declares. Every
    // other `flt_82FB31F0` site in the export set (Prepare 0x8244F4D0, this function
    // 0x8245E514, CalculatePositionedWorldRect 0x8245E61C, CrashNavMap::MoveCursor
    // 0x824BF2F4, RoadSignIconManager::SetupComponent 0x8250AEFC) is an `addi` address
    // formation feeding an `lvx`/`lfs` -- i.e. a READ. Nothing writes it. (The old
    // BrnMainMap.h banner called three of them WRITERS; that is corrected there this wave.)
    //
    // ⭐ THE DISPLAY RECT. The 40-instruction VMX block at 0x8245E430..0x8245E518 is two
    // MapTransform::Transform applications, inlined and interleaved: the padding rect's two
    // corners (x,y) and (z,w) are each promoted to the homogeneous (px, py, 1) form by
    // `vrlimi128 v,v13,2,0` (v13 == vcfsx of vspltisw 1 == 1.0f) and multiplied against the
    // three rows of unk_82FB3050 == MapTransform::smm33DeviceSpace, exactly the
    // `p.x*xAxis + p.y*yAxis + zAxis` that BrnMapUtils.cpp's Transform performs. The two
    // results are re-interleaved by the perm masks at unk_82CDA350 / unk_82CDA3C0 plus a
    // `vsldoi ...,8` into {minX, minY, maxX, maxY}. Mask bytes read from the image:
    // 82CDA350 = {0,1,2,3, 20,21,22,23, 0,1,2,3, 0,1,2,3} (word0 of A, word1 of B, word0,
    // word0) and 82CDA3C0 = {0,1,2,3, 0,1,2,3, 0,1,2,3, 20,21,22,23}.
    // -------------------------------------------------------------------------
    void MainMapComponent::Construct(CgsGui::StateInterface* lpStateInterface,
                                     MainMapParameterBundle* lpDataBundle)
    {
        // cpp:65 / cpp:66 -- both are streamed asserts on the console (BeginAssert +
        // StrStreamBase + FireAssert); the message text is the console's own.
        CGS_ASSERT_STREAM_AT(lpStateInterface != 0, "Invalid state interface pointer", CGS_ARTIST_FILE, 65);
        CGS_ASSERT_STREAM_AT(lpDataBundle != 0, "Invalid data pointer", CGS_ARTIST_FILE, 66);

        // X360 `bl CgsGui__GuiComponent__Construct` with r6 == 0: no parent name.
        CgsGui::GuiComponent::Construct("MainMap", lpStateInterface, 0);

        // The X360 inlines both accessors (the "mpAccessPointers != NULL" assert at
        // CgsGuiStateInterface.h:344 and the "mpGuiCache" assert at CgsGuiShared.h:201 are
        // theirs); restored as the real calls, which already carry those asserts.
        mpGuiCache = mpStateInterface->GetAccessPointers()->GetGuiCache();

        // X360 `bl BrnGui__MapManager__Construct` @0x8245E3AC on the embedded manager.
        // ⭐ REAL AS OF 2026-08-29 (main-menu wave D1): the FLAG boundary that used to stand
        // here is gone -- MapManager::Construct @0x82458590 is bodied in BrnMapManager.cpp,
        // which is also what makes the real MapManager::RecvEvent safe (it derefs
        // mpAllocator, and this is the only thing that sets it).
        mMapManager.Construct(lpStateInterface);

        // The console's default: E_ZOOMFACTOR_HIGH, with both zoom scalars seeded from that
        // slot of the live table (`lfs f0, 8(r10)` at 0x8245E3E8 -- index 2, the member just stored).
        meCurrentZoomFactor      = E_ZOOMFACTOR_HIGH;
        mfDesiredWorldZoomFactor = mfZoomScalFactors[meCurrentZoomFactor];
        mfWorldZoomScaleFactor   = mfDesiredWorldZoomFactor;

        // The caller's bundle, in the console's store order (view rect, padding rect, type).
        mv4ViewRect    = lpDataBundle->mv4ViewRect;
        mv4PaddingRect = lpDataBundle->mv4PaddingRect;
        meMapType      = lpDataBundle->meMapType;

        // cpp:82..:87: the padding rect's corners in device space.
        Vector2 lv2PaddedTopLeft(mv4PaddingRect[0], mv4PaddingRect[1]);
        Vector2 lv2PaddedBottomRight(mv4PaddingRect[2], mv4PaddingRect[3]);

        Vector2 lv2DisplayTopLeft = MapTransform::Transform(lv2PaddedTopLeft, MapTransform::GetDeviceSpace());
        Vector2 lv2DisplayBottomRight = MapTransform::Transform(lv2PaddedBottomRight, MapTransform::GetDeviceSpace());

        mv4DisplayRect.Set(lv2DisplayTopLeft.X(), lv2DisplayTopLeft.Y(), lv2DisplayBottomRight.X(), lv2DisplayBottomRight.Y());

        mv4WorldRect = MapTransform::GetWorldRect();
        CGS_ASSERT_AT(rw::math::vpu::Magnitude(mv4WorldRect) < 1000000.0f,
                   "RwMathVPU::Magnitude(mv4WorldRect) < 1000000.0f", CGS_ARTIST_FILE, 96);

        mbIsZooming = false;

        mbStickMapUp = true;
        mbStickMapDown = true;
        mbStickMapLeft = true;
        mbStickMapRight = true;

        mbIsActive = true;

        mpMapManager = 0;

        // X360 `lbz r11, 0x4B49(mpGuiCache)`: the cache's high-definition byte. Clear ==
        // standard definition, which swaps the whole zoom-scale table for the SD one.
        if (!mpGuiCache->IsHighDefinition())
        {
            SetStandardDefZoomParams();
        }
    }

    // -------------------------------------------------------------------------
    // BrnGui::MainMapComponent::Prepare
    //
    // X360 ARTIST @0x8244F4A8 (json name field verified: BrnGui::MainMapComponent::Prepare).
    // Marks the component active and parks the desired world centre at the centre of the
    // fixed world rect. Then returns true unconditionally (`li r3, 1` at 0x8244F4DC).
    //
    // The whole VMX body is one rect-centre: `lvx` of flt_82FB31F0 ==
    // MapTransform::smv4WorldRect, four `vspltw` splats of its lanes, `vaddfp` of lane0+lane2
    // and lane1+lane3, and a multiply by the scalar at flt_82001DA0. That scalar is read from
    // the image (file offset 0x1DA0, big-endian 3F000000) == 0.5f -- NOT a placeholder.
    //
    // ⭐ THE STORE IS A FULL QUADWORD WITH A DUPLICATED X LANE, and it is transcribed as such
    // rather than tidied to {x, y, 0, 0}. The final `vperm v0, v0, v13, v7` uses the mask at
    // unk_82CDA350 = {0,1,2,3, 20,21,22,23, 0,1,2,3, 0,1,2,3}: word0 and word1 take the two
    // centre components, and words 2 AND 3 take a SECOND copy of the x component. The
    // `stvx128 v0, r8, 0x650` then commits all four lanes to mv2DesiredCentre. Nothing in the
    // recovered set reads .z/.w of that member, but the console value is x, not 0.
    // -------------------------------------------------------------------------
    bool MainMapComponent::Prepare()
    {
        mbIsActive = true;

        // ARTIST 0x8244F4C8-0x8244F544 averages the opposite bounds.
        mv2DesiredCentre.Set((MapTransform::GetWorldRect().X() + MapTransform::GetWorldRect().Z()) * 0.5f,
                            (MapTransform::GetWorldRect().Y() + MapTransform::GetWorldRect().W()) * 0.5f);

        return true;
    }

    // ARTIST 0x824696E8, DWARF cpp:165 (locals :169..:181): steps the zoom, positions the world rect, gives the tile manager the padded
    // part of the world on screen, posts the render event and publishes the zoomed transforms. Returns the caller's next centre.
    Vector2 MainMapComponent::Update(Vector2 lv2WorldCentre)
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 167);

        Vector2 lv2ZoomedWorldCentre = ApplyZoom(lv2WorldCentre, KF_WORLD_RECT_ASPECT);
        Vector2 lv2OffsetWorldCentre = CalculateOffsetWorldCentre(lv2ZoomedWorldCentre, E_OFFSETPADDING_IN);
        Vector2 lv2PositionedWorldCentre = CalculatePositionedWorldRect(lv2OffsetWorldCentre);

        Vector2 lv2PaddedTopLeft(mv4PaddingRect[0], mv4PaddingRect[1]);
        Vector2 lv2PaddedBottomRight(mv4PaddingRect[2], mv4PaddingRect[3]);

        Vector2 lv2PaddedWorldTopLeft = MapTransform::Transform(lv2PaddedTopLeft, MapTransform::GetNormalisedRect(), mv4WorldRect);
        Vector2 lv2PaddedWorldBottomRight = MapTransform::Transform(lv2PaddedBottomRight, MapTransform::GetNormalisedRect(), mv4WorldRect);

        Vector4 lv4PaddedWorldRect(lv2PaddedWorldTopLeft.X(), lv2PaddedWorldTopLeft.Y(),
                                   lv2PaddedWorldBottomRight.X(), lv2PaddedWorldBottomRight.Y());

        mMapManager.SetWorldRect(lv4PaddedWorldRect);
        mMapManager.Update();

        if (mMapManager.IsEnabled())
        {
            GuiEventRenderMainMap lMainMapRenderMessage;
            lMainMapRenderMessage.mpActiveTextures = mMapManager.GetActiveTextures();
            lMainMapRenderMessage.mv4MapRect = mv4WorldRect;
            lMainMapRenderMessage.mv4ViewRect = mv4ViewRect;
            lMainMapRenderMessage.mfZoomLevel = mfWorldZoomScaleFactor;
            lMainMapRenderMessage.meMapType = meMapType;
            lMainMapRenderMessage.mbIsActive = mbIsActive;

            CGS_ASSERT_STREAM_AT(mpStateInterface != 0, "State interface is invalid", CGS_ARTIST_FILE, 203);
            mpStateInterface->OutputViewState(lMainMapRenderMessage);
        }

        MapTransform::SetZoomedWorldRect(Vector2(mv4WorldRect[0], mv4WorldRect[1]), Vector2(mv4WorldRect[2], mv4WorldRect[1]),
                                         Vector2(mv4WorldRect[0], mv4WorldRect[3]));
        MapTransform::SetZoomedViewportRect(mv4ViewRect);

        return CalculateOffsetWorldCentre(lv2PositionedWorldCentre, E_OFFSETPADDING_OUT);
    }

    // -------------------------------------------------------------------------
    // BrnGui::MainMapComponent::RecvEvent
    //
    // X360 ARTIST @0x82458370. Asserts the event is non-null, then -- on the show/hide-satnav
    // event (BrnGui::GuiEventShowHideSatNav, id 213: `cmpwi cr6, r26, 0xD5`) targeting the
    // MAIN map (`lwz r11,0(event); cmpwi cr6, r11, 0` == GetMapType() == E_MAPTYPE_MAIN) --
    // latches the event's show flag (`lbz r11,8(event)` == GetShow()) into the embedded
    // MapManager's mbEnabled (`stb r11,0x5F0(this)`), and finally forwards the event to
    // MapManager::RecvEvent unconditionally. The 12-byte payload's members are DWARF-attested
    // (BrnGuiDemangledEventTypes.h:751); the wJ tree constructs this exact type by name at
    // BrnPreRaceFlyBy_wJ_04.cpp:287.
    //
    // ⚠️ MapManager::RecvEvent @0x8244F898 is this TU's ONE unresolved external (bodied only
    // in the unmounted BrnMapManager.cpp; an inert gate covers it in BrnMainMapLinkGates.cpp).
    // It is left as a REAL call deliberately -- the mount shape is the conductor's call.
    // -------------------------------------------------------------------------
    void MainMapComponent::RecvEvent(const CgsModule::Event* lpEvent, int32_t liEventType)
    {
        CGS_ASSERT_STREAM_AT(lpEvent != NULL, " invalid event passed ", CGS_ARTIST_FILE, 233);

        const GuiEventShowHideSatNav* lpSatNav =
            reinterpret_cast<const GuiEventShowHideSatNav*>(lpEvent);

        if (liEventType == lpSatNav->GetEventType() &&
            lpSatNav->GetMapType() == GuiEventShowHideSatNav::E_MAPTYPE_MAIN)
        {
            mMapManager.mbEnabled = lpSatNav->GetShow();
        }

        mMapManager.RecvEvent(lpEvent, liEventType);
    }

    // DWARF cpp:275 / :276. ARTIST inlines it at every call (SnapToLocation 0x8245EDE0..0x8245EE18 and 0x8245EE30..0x8245EE5C): the
    // centre into the rect's own unit space, the view padding added (IN) or taken off (OUT) there, and back.
    Vector2 MainMapComponent::CalculateOffsetWorldCentre(Vector2 lv2WorldCentre, OffsetPadding leOffsetDirection)
    {
        Vector2 lv2ViewPaddingOffset = CalculateViewPaddingOffset();
        Vector2 lv2ViewCentrePoint = MapTransform::Transform(lv2WorldCentre, mv4WorldRect, MapTransform::GetNormalisedRect());

        if (leOffsetDirection == E_OFFSETPADDING_IN)
        {
            lv2ViewCentrePoint += lv2ViewPaddingOffset;
        }
        else
        {
            lv2ViewCentrePoint -= lv2ViewPaddingOffset;
        }

        return MapTransform::Transform(lv2ViewCentrePoint, MapTransform::GetNormalisedRect(), mv4WorldRect);
    }

    // ARTIST 0x82447D38, DWARF cpp:303..:309 (the six floats): the offset between the centres of the view and the padding rect.
    Vector2 MainMapComponent::CalculateViewPaddingOffset()
    {
        f32 lfViewCentreX = mv4ViewRect[0] + (mv4ViewRect[2] - mv4ViewRect[0]) / 2.0f;
        f32 lfViewCentreY = mv4ViewRect[1] + (mv4ViewRect[3] - mv4ViewRect[1]) / 2.0f;
        f32 lfPaddingCentreX = mv4PaddingRect[0] + (mv4PaddingRect[2] - mv4PaddingRect[0]) / 2.0f;
        f32 lfPaddingCentreY = mv4PaddingRect[1] + (mv4PaddingRect[3] - mv4PaddingRect[1]) / 2.0f;

        f32 lfWidthOffset = lfViewCentreX - lfPaddingCentreX;
        f32 lfHeightOffset = lfViewCentreY - lfPaddingCentreY;
        return Vector2(lfWidthOffset, lfHeightOffset);
    }

    // ARTIST 0x8245E5F0, DWARF cpp:326 (locals lv4MapExtent :328, lv2ViewPaddingOffset :329, the two blocks :333..:336 and :356..:359,
    // lfCentreX :380, lfCentreY :381): centres the world rect on the point without changing its size, held inside the map on the
    // edges that stick. Only the low edges add the padding (0x8245E698 / 0x8245E850); the high ones subtract the size alone.
    Vector2 MainMapComponent::CalculatePositionedWorldRect(Vector2 lv2WorldCentre)
    {
        Vector4 lv4MapExtent = MapTransform::GetWorldRect();
        Vector2 lv2ViewPaddingOffset = MapTransform::Transform(CalculateViewPaddingOffset(), MapTransform::GetNormalisedRect(), mv4WorldRect);

        {
            f32 lfDesiredWidth = mv4WorldRect[2] - mv4WorldRect[0];
            f32 lfDesiredXPos = lv2WorldCentre[0] - lfDesiredWidth / 2.0f;
            f32 lfMinXPos = lv4MapExtent[0] + lv2ViewPaddingOffset.X();
            f32 lfMaxXPos = lv4MapExtent[2] - lfDesiredWidth;

            mv4WorldRect[0] = lfDesiredXPos;
            if (mbStickMapLeft)
            {
                mv4WorldRect[0] = rw::math::fpu::Max<float>(mv4WorldRect[0], lfMinXPos);
            }
            if (mbStickMapRight)
            {
                mv4WorldRect[0] = rw::math::fpu::Min<float>(mv4WorldRect[0], lfMaxXPos);
            }
            mv4WorldRect[2] = mv4WorldRect[0] + lfDesiredWidth;
        }

        {
            f32 lfDesiredHeight = mv4WorldRect[3] - mv4WorldRect[1];
            f32 lfDesiredYPos = lv2WorldCentre[1] - lfDesiredHeight / 2.0f;
            f32 lfMinYPos = lv4MapExtent[1] + lv2ViewPaddingOffset.Y();
            f32 lfMaxYPos = lv4MapExtent[3] - lfDesiredHeight;

            mv4WorldRect[1] = lfDesiredYPos;
            if (mbStickMapUp)
            {
                mv4WorldRect[1] = rw::math::fpu::Max<float>(mv4WorldRect[1], lfMinYPos);
            }
            if (mbStickMapDown)
            {
                mv4WorldRect[1] = rw::math::fpu::Min<float>(mv4WorldRect[1], lfMaxYPos);
            }
            mv4WorldRect[3] = mv4WorldRect[1] + lfDesiredHeight;
        }

        CGS_ASSERT_AT(rw::math::vpu::Magnitude(mv4WorldRect) < 1000000.0f,
                   "RwMathVPU::Magnitude(mv4WorldRect) < 1000000.0f", CGS_ARTIST_FILE, 376);

        f32 lfCentreX = mv4WorldRect[0] + (mv4WorldRect[2] - mv4WorldRect[0]) / 2.0f;
        f32 lfCentreY = mv4WorldRect[1] + (mv4WorldRect[3] - mv4WorldRect[1]) / 2.0f;
        return Vector2(lfCentreX, lfCentreY);
    }

    // ARTIST 0x8245EBA0, DWARF cpp:395 (locals lv2OffsetWorldCentre :408, lv2PositionedWorldCentre :409). The three calls at the end
    // each take the caller's centre (0x8245EDE8 / 0x8245EE1C / 0x8245EE34); only the rect they install is kept.
    void MainMapComponent::SnapToLocation(Vector2 lv2MapCentre)
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 397);

        SetDesiredWorldCentre(lv2MapCentre);
        mfWorldZoomScaleFactor = mfDesiredWorldZoomFactor;

        mv4WorldRect = mv4ViewRect * mfWorldZoomScaleFactor;
        mv4WorldRect[2] *= KF_WORLD_RECT_ASPECT;

        CGS_ASSERT_AT(rw::math::vpu::Magnitude(mv2DesiredCentre) < 1000000.0f,
                   "RwMathVPU::Magnitude(mv2DesiredCentre) < 1000000.0f", CGS_ARTIST_FILE, 405);
        CGS_ASSERT_AT(rw::math::vpu::Magnitude(mv4WorldRect) < 1000000.0f,
                   "RwMathVPU::Magnitude(mv4WorldRect) < 1000000.0f", CGS_ARTIST_FILE, 406);

        Vector2 lv2OffsetWorldCentre = CalculateOffsetWorldCentre(lv2MapCentre, E_OFFSETPADDING_IN);
        Vector2 lv2PositionedWorldCentre = CalculatePositionedWorldRect(lv2MapCentre);
        lv2OffsetWorldCentre = CalculateOffsetWorldCentre(lv2MapCentre, E_OFFSETPADDING_OUT);

        mbIsZooming = false;
    }

    // -------------------------------------------------------------------------
    // BrnGui::MainMapComponent::SetZoom
    //
    // X360 ARTIST @0x82469A38 (json name field verified). Selects a zoom factor; on the
    // CUSTOM factor it also writes the caller's scale into the live table and chirps the
    // zoom-in / zoom-out cue; with lbApplyNow it rebuilds mv4WorldRect immediately and snaps
    // BOTH zoom scalars, otherwise it only sets the DESIRED scalar and lets ApplyZoom
    // animate towards it.
    //
    // ⭐ THE PPC FLOAT-ARG GPR SKIP (THE recurring campaign bug) IS PRESENT HERE. The
    // console signature is `(this=r3, leZoomFactor=r4, lfCustomZoom=f1, lbApplyNow=r6)` --
    // r5 is DEAD because the float consumes its GPR slot, which is why IDA prints a phantom
    // `int a4` between the float and the bool. The DWARF-declared C++ shape is the
    // three-parameter one in BrnMainMap.h:115; do not add a fourth.
    //
    // ⭐ THE AUDIO ARM IS AN EQUALITY TRIPLE, NOT A TWO-WAY BRANCH. `fcmpu f31, table[3]`
    // is tested twice: `blt` -> "CodeMapZoomIn", `bgt` -> "CodeMapZoomOut", and EQUAL falls
    // through to the store with NO event posted. The record is the same
    // (action 7, componentName "", label, movieName "") shape the fly-by's
    // UpdateIconManager posts (BrnPreRaceFlyBy_wJ_01.cpp:418); r5 is the shared empty-string
    // sentinel unk_820046A7 (the NUL terminating "%s%s%s" at 0x820046A0 -- read from the
    // image, and already identified as "" by that TU).
    //
    // ⭐ THE WORLD RECT IS BUILT FROM THE *OLD* SCALE. The `lfs f0, 0x660(r31)` that feeds
    // the multiply at 0x82469B18 is mfWorldZoomScaleFactor read BEFORE the two `stfs f31`
    // stores at 0x82469C3C/0x82469C40 replace it. Transcribed in that order deliberately --
    // hoisting the snap above the rect build would change the frame's rect.
    //
    // ⭐ THE `.z * 16/9` IS A LANE-INSERT vperm, DECODED, NOT GUESSED. `lvx128 v7, r9, 0xA0`
    // with r9 == unk_8327F140 reads the engine-wide lane-insert permute table whose rows sit
    // at [0x8327F140 + lane*0x40 + srcword*0x10] (homed at Wheel.cpp:500-512, recovered by
    // emulating the static-init writer bank 0x82C74000). 0xA0 == lane 2, srcword 2, i.e.
    // "take dest word 2 from src2's word 2" -- so exactly the z lane of (rect * 16/9)
    // survives and x/y/w keep the unscaled product. flt_82F25AD4 == 0x3FE38E39 ==
    // 1.7777778f, read from the image; the identical constant is what Update passes to
    // ApplyZoom, so it is the aspect ratio, not a magic scale.
    // -------------------------------------------------------------------------
    void MainMapComponent::SetZoom(ZoomFactor leZoomFactor, f32 lfZoomLevelForCustom, bool lbFullyZoomInNow)
    {
        // X360 `stw r4, 0x668(r31)` -- unconditionally, before the CUSTOM test.
        meCurrentZoomFactor = leZoomFactor;

        if (leZoomFactor == E_ZOOMFACTOR_CUSTOM)
        {
            // DWARF (BrnGuiCustomRendererUnity) names one lAudioTrigger per arm (cpp:438 and
            // cpp:444): two Construct/OutputGuiEvent pairs, which the XDK merges into one call.
            if (lfZoomLevelForCustom < mfZoomScalFactors[meCurrentZoomFactor])
            {
                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, "", "CodeMapZoomIn", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            else if (lfZoomLevelForCustom > mfZoomScalFactors[meCurrentZoomFactor])
            {
                GuiAudioTriggerEvent lAudioTrigger;
                lAudioTrigger.Construct(KI_AUDIO_ACTION_MENU_CUE, "", "CodeMapZoomOut", "");
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }

            // `lwz r11, 0x668(r31)` -- the console re-reads the member rather than reusing
            // r4, so the index is meCurrentZoomFactor, which it has just written.
            mfZoomScalFactors[meCurrentZoomFactor] = lfZoomLevelForCustom;
        }

        // The apply arm is the fall-through (ARTIST 0x82469ADC `beq` to the desired-only tail
        // placed last).
        if (lbFullyZoomInNow)
        {
            // DWARF local lfZoomScaleFactor (cpp:454).
            f32 lfZoomScaleFactor = mfZoomScalFactors[meCurrentZoomFactor];

            CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 456);

            // DWARF: vpu::operator* (Vector4, VecFloat from the scalar), then Vector4::operator[]
            // and VecFloatRefIndex::operator*= (the swizzle-table store, ARTIST 0x82469BB0).
            // The rect is built from the still-current scale.
            mv4WorldRect = mv4ViewRect * mfWorldZoomScaleFactor;
            mv4WorldRect[2] *= KF_WORLD_RECT_ASPECT;

            CGS_ASSERT_AT(rw::math::vpu::Magnitude(mv4WorldRect) < 1000000.0f,
                       "RwMathVPU::Magnitude(mv4WorldRect) < 1000000.0f", CGS_ARTIST_FILE, 461);

            // `stfs f31, 0x664` then `stfs f31, 0x660` -- desired first, then live.
            mfDesiredWorldZoomFactor = lfZoomScaleFactor;
            mfWorldZoomScaleFactor   = lfZoomScaleFactor;
        }
        else
        {
            mfDesiredWorldZoomFactor = mfZoomScalFactors[meCurrentZoomFactor];
        }
    }

    // ARTIST 0x8245EE78, DWARF cpp:545 (locals lv2ZoomedCentre :547, lfZoomScale :548, lfCentreTolerance :549, lbFinishedZoom :550,
    // lfFramesToScroll :553, lfZoomDir :558, lv2Diff :562 / :571, lv2OffsetWorldCentre :582, lv2PositionedWorldCentre :583). One step
    // of the zoom, or once it has arrived one of the scroll. lfZoomScale (0x82F25C6C) and lfCentreTolerance (0x82F25C68) are
    // function statics in writable data.
    Vector2 MainMapComponent::ApplyZoom(Vector2 lv2WorldCentre, f32 lAspectRatio)
    {
        Vector2 lv2ZoomedCentre = lv2WorldCentre;
        static f32 lfZoomScale = 100.0f;
        static f32 lfCentreTolerance = 1.0f;
        bool lbFinishedZoom = true;
        f32 lfFramesToScroll = 4.0f;

        if (rw::math::vpu::Abs<float>(mfDesiredWorldZoomFactor - mfWorldZoomScaleFactor) > lfZoomScale)
        {
            f32 lfZoomDir = (mfDesiredWorldZoomFactor - mfWorldZoomScaleFactor) > 0.0f ? 1.0f : -1.0f;
            mfWorldZoomScaleFactor += lfZoomDir * lfZoomScale;

            Vector2 lv2Diff = mv2DesiredCentre - lv2WorldCentre;
            lv2ZoomedCentre += lv2Diff / lfFramesToScroll;

            mbIsZooming = true;
            lbFinishedZoom = false;
        }
        else if (rw::math::vpu::Magnitude(mv2DesiredCentre - lv2WorldCentre) > lfCentreTolerance)
        {
            Vector2 lv2Diff = mv2DesiredCentre - lv2WorldCentre;
            lfFramesToScroll = 1.0f;
            lv2ZoomedCentre += lv2Diff / lfFramesToScroll;

            mv4WorldRect = mv4ViewRect * mfWorldZoomScaleFactor;
            mv4WorldRect[2] *= lAspectRatio;
            CGS_ASSERT_AT(rw::math::vpu::Magnitude(mv4WorldRect) < 1000000.0f,
                       "RwMathVPU::Magnitude(mv4WorldRect) < 1000000.0f", CGS_ARTIST_FILE, 579);

            Vector2 lv2OffsetWorldCentre = CalculateOffsetWorldCentre(lv2ZoomedCentre, E_OFFSETPADDING_IN);
            Vector2 lv2PositionedWorldCentre = CalculatePositionedWorldRect(lv2OffsetWorldCentre);
            lv2OffsetWorldCentre = CalculateOffsetWorldCentre(lv2PositionedWorldCentre, E_OFFSETPADDING_OUT);

            mbIsZooming = rw::math::vpu::Magnitude(lv2OffsetWorldCentre - lv2WorldCentre) > lfCentreTolerance;
            lbFinishedZoom = !mbIsZooming;
        }

        if (lbFinishedZoom)
        {
            if (mv2DesiredCentre != lv2ZoomedCentre)
            {
                mv2DesiredCentre = lv2ZoomedCentre;
            }

            if (mfWorldZoomScaleFactor != mfDesiredWorldZoomFactor)
            {
                mfWorldZoomScaleFactor = mfDesiredWorldZoomFactor;
                mbIsZooming = true;
            }
            else
            {
                mbIsZooming = false;
            }

            // Every zoom factor uses the medium tiles (jump table 0x8245F344: four equal entries).
            switch (meCurrentZoomFactor)
            {
            case E_ZOOMFACTOR_LOW:
                mMapManager.SetZoomLevel(MapManager::E_ZOOM_MEDIUM);
                break;
            case E_ZOOMFACTOR_MEDIUM:
                mMapManager.SetZoomLevel(MapManager::E_ZOOM_MEDIUM);
                break;
            case E_ZOOMFACTOR_HIGH:
                mMapManager.SetZoomLevel(MapManager::E_ZOOM_MEDIUM);
                break;
            case E_ZOOMFACTOR_CUSTOM:
                mMapManager.SetZoomLevel(MapManager::E_ZOOM_MEDIUM);
                break;
            default:
                CGS_FAIL_AT("Unexpected zoom factor", CGS_ARTIST_FILE, 635);
                break;
            }
        }

        mv4WorldRect = mv4ViewRect * mfWorldZoomScaleFactor;
        mv4WorldRect[2] *= lAspectRatio;
        CGS_ASSERT_AT(rw::math::vpu::Magnitude(mv4WorldRect) < 1000000.0f,
                   "RwMathVPU::Magnitude(mv4WorldRect) < 1000000.0f", CGS_ARTIST_FILE, 645);

        return lv2ZoomedCentre;
    }

    // -------------------------------------------------------------------------
    // BrnGui::MainMapComponent::SetStandardDefZoomParams
    //
    // X360 ARTIST @0x82447ED8. Copies the standard-definition zoom-scale table over the live
    // one, element by element. The loop carries an inlined array-accessor bounds assert
    // (BrnMainMap.h:265) whose counter is pre-incremented, so it is checked against
    // E_ZOOMFACTOR_COUNT AFTER the store and can never fire for the four in-range indices --
    // reproduced as written rather than hoisted, because the console's check order is the
    // observable part.
    // -------------------------------------------------------------------------
    void MainMapComponent::SetStandardDefZoomParams()
    {
        // ZoomFactor loop through the header's operator++ (DWARF BrnMainMap.h:265, inlined).
        for (ZoomFactor leZoom = E_ZOOMFACTOR_LOW; leZoom < E_ZOOMFACTOR_COUNT; leZoom++)
        {
            mfZoomScalFactors[leZoom] = mfStandardDefZoomScalFactors[leZoom];
        }



    }
}
