#include "GameSource/Gui/BrnGuiSatNavDebugComponent.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiSatNavDebugComponent.cpp"
// ARTIST's inlined Lock/UnlockBuffersForIO (Update) load the relative spelling of CgsModuleUtils.h's path (0x8250D960).
#ifndef CGS_ARTIST_CGSMODULEUTILS_FILE
#define CGS_ARTIST_CGSMODULEUTILS_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleUtils.h"
#endif
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // DrawFrame
#include "GameSource/Gui/CustomRenderer/Renderers/BrnSatNavRenderer.h"                       // SatNavRenderer::UpdateRendererTransform
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                           // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"                                       // CgsGuiModuleIO::InputBuffer (Update)
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"                                    // Lock/UnlockBuffersForIO (Update)
#include "GameSource/Gui/BrnGuiModule.h"                                                     // GuiModule::mGuiCache (Update)
#include "GameSource/Gui/SatNav/BrnSatNavComponent.h"                                        // SatNavComponent::GetViewDistance (Update)
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"                                            // MapTransform (the live sat-nav viewport rect)

// BrnGui::SatNavDebugComponent -- the sat-nav (mini-map) debug component bodies. OnActivate wires
// every editable to the debug menu; the change callbacks re-publish the state / rectangle to the
// renderer; RenderHUD draws the rect outline when its toggle is on. See the header for the layout.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/BrnGuiSatNavDebugComponent.cpp".

namespace BrnGui
{
    // Original C++ initialization writes no module/toggle/status/base data.
    // SatNavDebugComponent::SatNavDebugComponent is implicit: DWARF BrnGuiSatNavDebugComponent.h:45 lists no declaration line.
        // the base CgsDev::DebugComponent constructor is compiler-generated (DWARF h:61)
        // Empty: mInputQueue's own constructor stores the sentinel byte (ARTIST 0x827E5D64, once).

    // Actual enclosing module Destruct82507720..A4 inlines this derived body.
    void SatNavDebugComponent::Destruct()
    {
        CGS_ASSERT_AT(mpGuiModule,
            "mpGuiModule != NULL", "..\\..\\..\\GameSource\\Gui/BrnGuiSatNavDebugComponent.cpp", 84);
        mpGuiModule = 0;
        mInputQueue.Destruct();
        // The original following base call is folded to empty8284CB38.
    }

    // BrnSatNav.cpp:36..40 (DecFIGS); these are the actual shared tuning
    // words and the separately initialized/runtime-published lerp band.
    extern f32 KF_CAR_MAX_MPH;
    extern f32 KF_MIN_VIEW_DIST;
    extern f32 KF_MAX_VIEW_DIST;
    extern f32 KF_MIN_VIEW_LERP;
    extern f32 KF_MAX_VIEW_LERP;

    namespace
    {
        // Rect-corner slider step + normalised range, and the alpha range (asm: step flt_82013F90,
        // min flt_82001CC0=0, max flt_82001C98=1, alpha SetRange 0..100).
        const f32 KF_SATNAV_POS_STEP   = 0.001f;
        const f32 KF_SATNAV_POS_MIN    = 0.0f;
        const f32 KF_SATNAV_POS_MAX    = 1.0f;
        const u32 KU_SATNAV_ALPHA_MAX  = 100u;

        // RenderHUD: the normalised rect scaled into the 1280x720 virtual HUD space, 2px frame border.
        const f32 KF_SATNAV_HUD_WIDTH      = 1280.0f;   // flt_8201A7A8
        const f32 KF_SATNAV_HUD_HEIGHT     = 720.0f;    // flt_8201A7A4
        const f32 KF_SATNAV_OUTLINE_BORDER = 2.0f;      // flt_82001D9C
    }

    // @ 0x824ED338 -- debug-menu label.
    const char* SatNavDebugComponent::GetName() const
    {
        return "Sat Nav";
    }

    // ARTIST vtable 0x820CE830 slot 4 points to the ICF-shared 0x824ED348 body.
    const char* SatNavDebugComponent::GetPath() const
    {
        return "Gui";
    }

    // The base Construct, the module binding, the input queue, every toggle off, alpha 90, and the
    // four rect corners copied out of the live sat-nav viewport rect.
    void SatNavDebugComponent::Construct(GuiModule* lpGuiModule)
    {
        CGS_ASSERT_STREAM_AT(lpGuiModule != 0, "Invalid Gui module passed to SatNavDebugComponent::Construct", CGS_ARTIST_FILE, 50);

        // ARTIST 0x825056D0 calls the empty base Construct (folded at 0x8284CB38, registered alias
        // CgsDev::DebugComponent::Construct).
        CgsDev::DebugComponent::Construct();
        mpGuiModule = lpGuiModule;
        mInputQueue.Construct();

        mbRivalFovFreeBurn          = false;
        mbRivalFovRace              = false;
        mbViewTrajectory            = false;
        mbRotateSatNav              = false;
        mbShowOffLineRivalsOnSatNav = false;
        mbDrawSatNavOutline         = false;

        // DWARF BrnGuiSatNavDebugComponent.cpp:64 lv4SatNavViewRect, a by-value copy (ARTIST 0x82505704..0x82505710
        // copies the rect through the stack with lvx128 / stvx128, then reads the lanes with lfs). The PS3 line
        // table puts the alpha store (:72) after the four rect stores (:66 / :67 / :69 / :70).
        Vector4 lv4SatNavViewRect = MapTransform::GetSatNavViewRect();
        mfSatNavTopLeftX     = static_cast<f32>(lv4SatNavViewRect.GetX());
        mfSatNavTopLeftY     = static_cast<f32>(lv4SatNavViewRect.GetY());
        mfSatNavBottomRightX = static_cast<f32>(lv4SatNavViewRect.GetZ());
        mfSatNavBottomRightY = static_cast<f32>(lv4SatNavViewRect.GetW());

        miSatNavAlpha = 90;
    }

    // Republish the (debug-tunable) view band as the lerp band, read the current view distance
    // for the player's speed and zoom level into the read-only readout, then append the queued
    // toggle events to the GUI module's input events and clear the local queue.
    void SatNavDebugComponent::Update(CgsGui::CgsGuiModuleIO::InputBuffer* lpInputBuffer)
    {
        KF_MIN_VIEW_LERP = KF_MIN_VIEW_DIST;
        KF_MAX_VIEW_LERP = KF_MAX_VIEW_DIST;

        mfCurrentZoomValue = SatNavComponent::GetViewDistance(
            static_cast<f32>(mpGuiModule->mGuiCache.GetPlayerInfo()->miPlayerMPH), mpGuiModule->mGuiCache.GetSatNavZoomLevel());

        // The buffer assert is LockBuffersForIO's / UnlockBuffersForIO's own (CgsModuleUtils.h:238 / :248, ARTIST
        // li r5,0xee / 0xf8 at 0x8250D960 / 0x8250D99C): no assert of this function's own.
        CgsModule::LockBuffersForIO(lpInputBuffer);
        lpInputBuffer->GetGuiEvents()->AppendGuiQueue(mInputQueue);
        CgsModule::UnlockBuffersForIO(lpInputBuffer);

        mInputQueue.Clear();
    }

    // =============================================================================================
    // OnActivate  @ 0x82513280
    //
    // Register every editable of the SatNav debug component with the debug menu, in the asm's order:
    //   * six state toggles (rotate / rival-FOV free-burn / rival-FOV race / trajectory / off-line
    //     rivals / rect outline);
    //   * a SatNavStateCallback on five of them (all but the rect-outline toggle);
    //   * the four normalised rect corners + alpha, each wired to SatNavPositionCallback;
    //   * step 0.001 and range [0,1] on the four corners, range [0,100] on alpha;
    //   * the three module-scope view-distance / max-speed tuning globals;
    //   * the read-only "current zoom" display.
    // =============================================================================================
    void SatNavDebugComponent::OnActivate()
    {
        RegisterVariable( &mbRotateSatNav,               "SatNav: Rotate SatNav as player car turns" );
        RegisterVariable( &mbRivalFovFreeBurn,           "SatNav: FOV for rivals in Free Burn" );
        RegisterVariable( &mbRivalFovRace,               "SatNav: FOV for rivals in races" );
        RegisterVariable( &mbViewTrajectory,             "SatNav: ToggleTrajectoryView" );
        RegisterVariable( &mbShowOffLineRivalsOnSatNav,  "SatNav: Show off-line Rivals" );
        RegisterVariable( &mbDrawSatNavOutline,          "SatNav: Show Sat Nav Rect outline" );

        SetChangeCallback( &mbRivalFovFreeBurn,          &SatNavStateCallback, this );
        SetChangeCallback( &mbRivalFovRace,              &SatNavStateCallback, this );
        SetChangeCallback( &mbViewTrajectory,            &SatNavStateCallback, this );
        SetChangeCallback( &mbRotateSatNav,              &SatNavStateCallback, this );
        SetChangeCallback( &mbShowOffLineRivalsOnSatNav, &SatNavStateCallback, this );

        RegisterVariable( &mfSatNavTopLeftX,     "SatNav: Top Left X" );
        RegisterVariable( &mfSatNavTopLeftY,     "SatNav: Top Left Y" );
        RegisterVariable( &mfSatNavBottomRightX, "SatNav: Bottom Right X" );
        RegisterVariable( &mfSatNavBottomRightY, "SatNav: Bottom Right Y" );
        RegisterVariable( &miSatNavAlpha,        "SatNav: Alpha" );

        SetChangeCallback( &mfSatNavTopLeftX,     &SatNavPositionCallback, this );
        SetChangeCallback( &mfSatNavTopLeftY,     &SatNavPositionCallback, this );
        SetChangeCallback( &mfSatNavBottomRightX, &SatNavPositionCallback, this );
        SetChangeCallback( &mfSatNavBottomRightY, &SatNavPositionCallback, this );
        SetChangeCallback( &miSatNavAlpha,        &SatNavPositionCallback, this );

        SetStep( &mfSatNavTopLeftX,     KF_SATNAV_POS_STEP );
        SetStep( &mfSatNavTopLeftY,     KF_SATNAV_POS_STEP );
        SetStep( &mfSatNavBottomRightX, KF_SATNAV_POS_STEP );
        SetStep( &mfSatNavBottomRightY, KF_SATNAV_POS_STEP );

        SetRange( &mfSatNavTopLeftX,     KF_SATNAV_POS_MIN, KF_SATNAV_POS_MAX );
        SetRange( &mfSatNavTopLeftY,     KF_SATNAV_POS_MIN, KF_SATNAV_POS_MAX );
        SetRange( &mfSatNavBottomRightX, KF_SATNAV_POS_MIN, KF_SATNAV_POS_MAX );
        SetRange( &mfSatNavBottomRightY, KF_SATNAV_POS_MIN, KF_SATNAV_POS_MAX );
        SetRange( &miSatNavAlpha,        0u, KU_SATNAV_ALPHA_MAX );

        RegisterVariable( &KF_MAX_VIEW_DIST, "SatNav: Max View Distance" );
        RegisterVariable( &KF_MIN_VIEW_DIST, "SatNav: Min View Distance" );
        RegisterVariable( &KF_CAR_MAX_MPH,     "SatNav: Max Speed MPH" );

        RegisterVariable( &mfCurrentZoomValue, "SatNav: Current Zoom variable (Read Only)" );
        SetReadOnly( &mfCurrentZoomValue, true );
    }

    // =============================================================================================
    // RenderHUD  @ 0x824F7F28
    //
    // When the "Show Sat Nav Rect outline" toggle is on, draw the SatNav rect as a 2-pixel frame. The
    // live normalised sat-nav viewport rect (written by the position path) is read, the X lanes
    // scaled by the virtual-screen width (1280) and the Y lanes by the height (720),
    // and tail-calls DrawFrame(x0,y0,x1,y1,colour,border). (The X360 does the four scalings as a VMX
    // splat/multiply cascade; reproduced here as the equivalent per-corner scalar arithmetic.)
    //
    // ARTIST824F7FD8 loads r8 with 0xFFFF0000; the scalar DrawFrame entry
    // at8281C960 saves that colour at8281C990 and forwards it to each DrawBox.
    // The five float arguments occupy f1..f5; r8 is the packed-colour argument.
    // =============================================================================================
    void SatNavDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRender)
    {
        if ( !mbDrawSatNavOutline )
        {
            return;
        }

        const Vector4& lrv4Rect = MapTransform::GetSatNavViewRect();
        const f32 lfX0 = static_cast<f32>(lrv4Rect.GetX()) * KF_SATNAV_HUD_WIDTH;   // TopLeftX     * 1280
        const f32 lfY0 = static_cast<f32>(lrv4Rect.GetY()) * KF_SATNAV_HUD_HEIGHT;  // TopLeftY     *  720
        const f32 lfX1 = static_cast<f32>(lrv4Rect.GetZ()) * KF_SATNAV_HUD_WIDTH;   // BottomRightX * 1280
        const f32 lfY1 = static_cast<f32>(lrv4Rect.GetW()) * KF_SATNAV_HUD_HEIGHT;  // BottomRightY *  720

        lpRender->DrawFrame( lfX0, lfY0, lfX1, lfY1, rw::RGBA(0, 0, 255, 255), KF_SATNAV_OUTLINE_BORDER );
    }

    // =============================================================================================
    // SatNavStateCallback  @ 0x8250D9C8  (registered VariableCallbackFunction; static)
    //
    // A sat-nav debug TOGGLE changed (Rotate / FOV-in-FreeBurn / FOV-in-races / ToggleTrajectoryView /
    // Show-off-line-rivals -- the five bools registered with a change callback in OnActivate). The X360
    // passes the component as the user-data (2nd arg), ignoring the unused value ptr (1st). It packs
    // the five toggle bytes into a 5-byte event and posts it (event type 200) into the component's
    // input queue for the GUI model to consume.
    // =============================================================================================
    void SatNavDebugComponent::SatNavStateCallback(void* /*lpValue*/, void* lpUserData)
    {
        CGS_ASSERT_AT(lpUserData != 0,
            "lpUserData", CGS_ARTIST_FILE, 247 /* ARTIST 0x8250D9EC */);   // BrnGuiSatNavDebugComponent.cpp:247

        SatNavDebugComponent* lpThis = static_cast<SatNavDebugComponent*>(lpUserData);

        // Byte image of the five sat-nav debug toggles (mbRivalFovFreeBurn@0x10 .. mbShowOffLineRivalsOnSatNav@0x14).
        SatNavStateChangeEvent lEvent;
        lEvent.macToggles[0] = static_cast<u8>(lpThis->mbRivalFovFreeBurn);
        lEvent.macToggles[1] = static_cast<u8>(lpThis->mbRivalFovRace);
        lEvent.macToggles[2] = static_cast<u8>(lpThis->mbViewTrajectory);
        lEvent.macToggles[3] = static_cast<u8>(lpThis->mbRotateSatNav);
        lEvent.macToggles[4] = static_cast<u8>(lpThis->mbShowOffLineRivalsOnSatNav);

        // Event type 200 (X360 0xC8), size 5 -- posted to the GUI model input queue (queue @+0x30).
        lpThis->mInputQueue.AddEvent(&lEvent, 200, 5);
    }

    // =============================================================================================
    // SatNavPositionCallback  @ 0x8250DB40  (registered VariableCallbackFunction; static)
    //
    // Any of the four rect corners / alpha changed: re-push the SatNav rect + alpha to the renderer.
    // The X360 passes the component as lpUserData and tail-calls the instance update.
    // =============================================================================================
    void SatNavDebugComponent::SatNavPositionCallback(void* /*lpValue*/, void* lpUserData)
    {
        CGS_ASSERT_AT( lpUserData != 0,
            "lpUserData", CGS_ARTIST_FILE, 281 /* ARTIST 0x8250DB64 */);   // BrnGuiSatNavDebugComponent.cpp:281

        static_cast<SatNavDebugComponent*>(lpUserData)->TriggerSatNavPositionUpdate();
    }

    // =============================================================================================
    // TriggerSatNavPositionUpdate  @ 0x8250DA58
    //
    // A sat-nav rectangle/alpha slider changed (top-left/bottom-right X/Y, or Alpha). Republishes the
    // on-screen sat-nav viewport rectangle to the shared descriptor, rebuilds the renderer's screen-
    // space transform from it, then repacks the rectangle's tint colour (RGB white, A = alpha*2.55).
    //
    // FLAGS:
    //  - The rect goes to the live sat-nav viewport rect (MapTransform::SetSatNavRect, one aligned
    //    Vector4 store); BrnGui::SatNavRenderer::UpdateRendererTransform reads it.
    //  - The renderer and tint use the named GuiModule::mCustomRendererManager::mSatNavRenderer
    //    owner chain; both operations below target that same embedded renderer instance.
    // =============================================================================================
    void SatNavDebugComponent::TriggerSatNavPositionUpdate()
    {
        // Republish the sat-nav viewport rectangle (a single aligned Vector4 store on the X360).
        Vector4 lv4Rect;
        lv4Rect.SetX(mfSatNavTopLeftX);
        lv4Rect.SetY(mfSatNavTopLeftY);
        lv4Rect.SetZ(mfSatNavBottomRightX);
        lv4Rect.SetW(mfSatNavBottomRightY);
        MapTransform::SetSatNavRect(lv4Rect);

        CGS_ASSERT_AT(miSatNavAlpha <= 100, "miSatNavAlpha <= 100", CGS_ARTIST_FILE, 264);   // BrnGuiSatNavDebugComponent.cpp:264

        // Follow the named owner chain; declaration friendship preserves these private owners
        // and fields without using guest-layout arithmetic on the host object.
        SatNavRenderer& lrRenderer = mpGuiModule->mCustomRendererManager.mSatNavRenderer;
        lrRenderer.UpdateRendererTransform();

        // ARTIST flt_820552E0 is 2.55: fmuls then fctidz truncates toward zero.
        const f32 lfScaledAlpha = static_cast<f32>(miSatNavAlpha & 0xFFu) * 2.55f;
        const u8 luAlpha = static_cast<u8>(static_cast<s64>(lfScaledAlpha));
        // The X360 insrwi places this low byte in the packed word's top byte.
        lrRenderer.mMapQuadColour = rw::RGBA(255, 255, 255, luAlpha);
    }
}
