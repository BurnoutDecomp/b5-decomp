#include "GameShared/GameClasses/Development/PerfMon/DebugComponent/CgsDebugComponentPerfMonGpu.h"

#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // DrawBox/DrawFrame/DrawText
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"             // DebugManager::GetInstance()
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"               // GetUI().GetMetrics()
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"                 // DebugUI::Metrics
#include "GameShared/GameClasses/Development/PerfMon/Gpu/CgsPerfMonGpu.h"                    // PerfMonGpu / PerfMonGpuMonitorData
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                      // CgsCore::SPrintf

#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <cstdlib>

// CgsDev::DebugComponentPerfMonGpu - the GPU performance overlay bodies. RenderHUD picks the table or
// graph view; both walk the PerfMonGpu registry via ReportMonitors, drawing one row/bar per monitor
// through the static RenderTableCallback / RenderGraphCallback (the shared draw cursor + running total
// are threaded through RenderCallbackParameter). The layout metrics come from the debug UI's screen
// Metrics (row/text height + the first draw origin).

namespace CgsDev
{
    namespace
    {
        // ARTIST RenderGraph constants, read from the original image with x360rd.py and checked
        // against the loads/stores in 0x8282CEA0 and 0x8281F250. The two scales differ by one ULP.
        const f32 KF_GRAPHSEGMENTSCALE      = 2.8800001f;       // flt_820DC614, word 0x403851EC
        const f32 KF_GRAPHREFERENCEBARSCALE = 2.8799999f;       // flt_820DD6F4, word 0x403851EB
        const f32 KF_GRAPHBARHEIGHT         = 4.0f;             // flt_82004EF4

        const f32 KF_GRAPHORIGINX  = 32.0f;                     // flt_82013FA8
        const f32 KF_GRAPHORIGINY  = 416.0f;                    // flt_820DDC58
        const f32 KF_GRAPHSCALEMIN = 0.0f;                      // flt_82001CC0
        const f32 KF_GRAPHSCALEMAX = 200.0f;                    // flt_8201A1F0

        const f32 KF_GRAPHFRAMERIGHT  = 608.0f;                 // flt_820DD6FC
        const f32 KF_GRAPHFRAMEBOTTOM = 420.0f;                 // flt_8206B4A0
        const f32 KF_GRAPHFRAMEBORDER = 2.0f;                   // flt_82001D9C

        const f32 KF_GRAPHCOLUMNPITCH = 144.0f;                 // flt_82020A78
        const f32 KF_GRAPHGRIDHALF    = 5.0f;                    // flt_8200426C
        const f32 KF_GRAPHGRIDEND     = 7.0f;                    // flt_820054D0, relative to origin Y
        const f32 KF_GRAPHLABELDROP   = 8.0f;                    // flt_820DC2E0
        const f32 KF_GRAPHLABEL50INSET = 8.0f;                   // same flt_820DC2E0 load
        const f32 KF_GRAPHLABELINSET  = 16.0f;                   // flt_82004000
        const f32 KF_GRAPHLABELSIZE   = 15.0f;                   // flt_820047C4
        const f32 KF_GRAPHLABEL100X   = 288.0f;                  // flt_820DDC4C
        const f32 KF_GRAPHLABEL150X   = 432.0f;                  // flt_820DDC40
        const f32 KF_GRAPHLABEL200X   = 576.0f;                  // flt_820DDC34

        const f32 KF_TABLETITLEHEIGHT = 1.5f;                    // flt_82004D04
        const f32 KF_TABLEVALUEOFFSET = 270.0f;                  // flt_82058984

        // KC_GRAPHGRID retired (no DWARF name): its 1 uses spell rw::RGBA(255, 255, 255, 255), the immediate the u32 constant gave
        // KC_GRAPHFRAME retired (no DWARF name): its 1 uses spell rw::RGBA(0, 0, 0, 128), the immediate the u32 constant gave
        // KC_GRAPHLABEL retired (no DWARF name): its 1 uses spell rw::RGBA(255, 102, 102, 255), the immediate the u32 constant gave
        // KC_GRAPHSCALEBAR retired (no DWARF name): its 1 uses spell rw::RGBA(37, 37, 37, 128), the immediate the u32 constant gave

    }

    // PS3 DecFIGS @0xB213B0; the X360 inlines the identical body into DebugManager::Construct
    // (@0x828333C8-E4: +0x10 <- 0.0 [flt_82001CC0], +0xD <- 0, +0xC <- 1, then
    // PerfMonGpu::Construct). Reset the overlay state and bring up the GPU perfmon registry.
    void DebugComponentPerfMonGpu::Construct()
    {
        mfMaxGpu         = 0.0f;
        mbVisible        = true;
        mbDisplayAsGraph = false;
        PerfMonGpu::Construct();
    }

    // X360 CgsDev::DebugComponentPerfMonGpu::OnActivate @ 0x8282F488.
    // Register the two overlay toggles with the debug menu under this component's own path.
    // The asm inlines DebugComponent::RegisterVariable(bool*, name) twice: each builds a Variant
    // (tag 8 = E_TYPE_PTR_BOOL, pointing at the member), fetches the component path via
    // GetComponentPath, and funnels it into GetUI().GetVariableManager().RegisterVariable (see
    // CgsDebugComponent.cpp:187, the leaf RegisterVariable(bool*, name) overload).
    void DebugComponentPerfMonGpu::OnActivate()
    {
        RegisterVariable( &mbVisible,        "Draw GPU monitors" );
        RegisterVariable( &mbDisplayAsGraph, "Draw As Graph" );
    }

    // X360 CgsDev::DebugComponentPerfMonGpu::RenderHUD @ 0x8282F520.
    // Draw nothing unless the overlay is enabled; then pick the graph or the table view.
    // (Unlike the CPU sibling, this does NOT null-check the render pointer.)
    void DebugComponentPerfMonGpu::RenderHUD( Debug2DImmediateRender* lpDebug2DRender )
    {
        if ( !mbVisible )
            return;

        if ( mbDisplayAsGraph )
            RenderPerformanceGraph( lpDebug2DRender );
        else
            RenderPerformanceTable( lpDebug2DRender );
    }

    // X360 0x8282CDF0. Draw the GPU performance table: the "GPU Render Cost" title one and a half
    // text-rows above the first entry, then walk every registered monitor (plus the totals) via
    // PerfMonGpu::ReportMonitors, each row rendered by RenderTableCallback. The layout metrics (text
    // size = row height, and the top-left screen border as the first draw origin) come from the debug
    // UI's screen metrics (X360: mpInstance->mpUI(+0x140)->Metrics @ +0x5C/+0x70/+0x74).
    void DebugComponentPerfMonGpu::RenderPerformanceTable( Debug2DImmediateRender* lpRender )
    {
        const f32 lfFontSize = DebugManager::GetInstance()->GetUI().GetMetrics().mfTextSize;

        RenderCallbackParameter lCallbackParam;
        lCallbackParam.mpThis   = this;
        lCallbackParam.mpRender = lpRender;
        lCallbackParam.mfDrawX  = DebugManager::GetInstance()->GetUI().GetMetrics().mfScreenBorderLeft;
        lCallbackParam.mfDrawY  = DebugManager::GetInstance()->GetUI().GetMetrics().mfScreenBorderTop;

        // DecFIGS cpp:172-182 and ARTIST 0x8282CE2C-0x8282CE68 read the metrics separately.
        lpRender->DrawText("GPU Render Cost", lCallbackParam.mfDrawX,
            lCallbackParam.mfDrawY - lfFontSize * KF_TABLETITLEHEIGHT, lfFontSize, rw::RGBA(255, 255, 255, 255));

        PerfMonGpu::ReportMonitors(&RenderTableCallback, &lCallbackParam, true);
    }

    // X360 CgsDev::DebugComponentPerfMonGpu::RenderPerformanceGraph @ 0x8282CEA0.
    // Draw the original frame, grid bars, 0/50/100/150/200% labels and mfMaxGpu reference bar, then
    // each reported monitor segment. Raw ARTIST loads and the original data strings pin the values.
    // ReportMonitors updates the callback parameter's total. ARTIST reloads
    // that same stack field after the callbacks and raises the stored maximum,
    // capped at200, for the next frame's translucent reference bar.
    void DebugComponentPerfMonGpu::RenderPerformanceGraph( Debug2DImmediateRender* lp2dRender )
    {
        // The user-data threaded through the per-monitor callback.
        RenderCallbackParameter lCallbackParam;
        lCallbackParam.mpThis     = this;
        lCallbackParam.mpRender   = lp2dRender;
        lCallbackParam.mfDrawX    = KF_GRAPHORIGINX;
        lCallbackParam.mfDrawY    = KF_GRAPHORIGINY;
        lCallbackParam.mfTotalGpu = KF_GRAPHSCALEMIN;

        // sub_8281C960 is DrawFrame(x0,y0,x1,y1,colour,border); r8 carries packed color 0x80000000.
        lp2dRender->DrawFrame( lCallbackParam.mfDrawX, lCallbackParam.mfDrawY,
                               KF_GRAPHFRAMERIGHT, KF_GRAPHFRAMEBOTTOM,
                               rw::RGBA(0, 0, 0, 128), KF_GRAPHFRAMEBORDER );

        // ARTIST 0x8282CF38-0x8282CFB8 inlines the corner-based DrawBox.
        // DecFIGS :234-241 gives the spacing, index and scoped X coordinate.
        f32 lfWidth = KF_GRAPHCOLUMNPITCH;
        for ( u32 liIndex = 0; liIndex < 5u; ++liIndex )
        {
            f32 lfPosX = lCallbackParam.mfDrawX + liIndex * lfWidth;
            lp2dRender->DrawBox( lfPosX - KF_GRAPHGRIDHALF, lCallbackParam.mfDrawY + KF_GRAPHBARHEIGHT,
                                 lfPosX + KF_GRAPHGRIDHALF, lCallbackParam.mfDrawY + KF_GRAPHGRIDEND,
                                 rw::RGBA(255, 255, 255, 255) );
        }

        // Five DrawText calls at 0x8282D010, 0x8282D058, 0x8282D0B0, 0x8282D100 and 0x8282D150.
        lp2dRender->DrawText( "0%", lCallbackParam.mfDrawX,
                              lCallbackParam.mfDrawY + KF_GRAPHLABELDROP, KF_GRAPHLABELSIZE,
                              rw::RGBA(255, 102, 102, 255) );
        lp2dRender->DrawText( "50%", lCallbackParam.mfDrawX + lfWidth - KF_GRAPHLABEL50INSET,
                              lCallbackParam.mfDrawY + KF_GRAPHLABELDROP, KF_GRAPHLABELSIZE,
                              rw::RGBA(255, 102, 102, 255) );
        lp2dRender->DrawText( "100%", lCallbackParam.mfDrawX + KF_GRAPHLABEL100X - KF_GRAPHLABELINSET,
                              lCallbackParam.mfDrawY + KF_GRAPHLABELDROP, KF_GRAPHLABELSIZE,
                              rw::RGBA(255, 102, 102, 255) );
        lp2dRender->DrawText( "150%", lCallbackParam.mfDrawX + KF_GRAPHLABEL150X - KF_GRAPHLABELINSET,
                              lCallbackParam.mfDrawY + KF_GRAPHLABELDROP, KF_GRAPHLABELSIZE,
                              rw::RGBA(255, 102, 102, 255) );
        lp2dRender->DrawText( "200%", lCallbackParam.mfDrawX + KF_GRAPHLABEL200X - KF_GRAPHLABELINSET,
                              lCallbackParam.mfDrawY + KF_GRAPHLABELDROP, KF_GRAPHLABELSIZE,
                              rw::RGBA(255, 102, 102, 255) );

        // The translucent reference bar showing the current vertical scale (mfMaxGpu).
        lp2dRender->DrawBox( lCallbackParam.mfDrawX, lCallbackParam.mfDrawY,
                             lCallbackParam.mfDrawX + mfMaxGpu * KF_GRAPHREFERENCEBARSCALE,
                             lCallbackParam.mfDrawY + KF_GRAPHBARHEIGHT, rw::RGBA(37, 37, 37, 128) );

        // Draw every monitor's segment (report-total suppressed: last arg false).
        PerfMonGpu::ReportMonitors( &DebugComponentPerfMonGpu::RenderGraphCallback, &lCallbackParam, false );

        // ARTIST8282D1D4 reloads var60: &var70+0x10, the total written by
        // RenderGraphCallback. Compare after drawing, as the original does.
        if ( mfMaxGpu < lCallbackParam.mfTotalGpu )
        {
            mfMaxGpu = lCallbackParam.mfTotalGpu;
            if ( lCallbackParam.mfTotalGpu > KF_GRAPHSCALEMAX )
                mfMaxGpu = KF_GRAPHSCALEMAX;
        }
    }

    // X360 0x82826FC8. Per-monitor row of the GPU performance table: draw the name at the cursor and
    // the value as "%.03f" at x+270 (flt_82058984). The color is opaque monitor color or red over budget.
    // Advances the shared draw-Y cursor by one text row so the next monitor stacks below.
    void DebugComponentPerfMonGpu::RenderTableCallback( const PerfMonGpuMonitorData& lParameters,
                                                        void* lpUserData )
    {
        RenderCallbackParameter* lpData = static_cast<RenderCallbackParameter*>( lpUserData );

        f32 lfFontSize = DebugManager::GetInstance()->GetUI().GetMetrics().mfTextSize;   // metrics @ +0x5C

        RGBA lRealColour;   // DWARF CgsDebugComponentPerfMonGpu.cpp:295; the CU lists rw::RGBA::SetAlpha
        if (lParameters.mbOverBudget) lRealColour = rw::RGBA(255, 0, 0, 255);                   // red - over budget
        else { lRealColour = lParameters.mColour; lRealColour.SetAlpha(255); }                  // monitor colour, opaque (oris 0xFF00)

        // The monitor name.
        lpData->mpRender->DrawText( lParameters.mpcName, Vector2(lpData->mfDrawX, lpData->mfDrawY), lfFontSize,
                                    lRealColour, false );

        // The cost value.
        char lacBuffer[32];
        CgsCore::SPrintf( lacBuffer, 32, "%.03f", lParameters.mfCurrentValue );

        lpData->mpRender->DrawText( lacBuffer, Vector2(lpData->mfDrawX + KF_TABLEVALUEOFFSET, lpData->mfDrawY),
                                    lfFontSize, lRealColour, false );

        // Advance to the next row.
        lpData->mfDrawY += lfFontSize;
    }

    // X360 CgsDev::DebugComponentPerfMonGpu::RenderGraphCallback @ 0x8281F250.
    // Per-monitor callback for the graph view: draw this monitor's percentage-of-frame contribution
    // as a horizontal segment, advance the draw-X cursor, and update the threaded total. ARTIST
    // writes that total to RenderCallbackParameter; the graph reads it afterward
    // to raise and cap the reference-bar maximum.
    // Static: ReportMonitors receives this as a plain FPerfMonGpuReportCallback*.
    void DebugComponentPerfMonGpu::RenderGraphCallback( const PerfMonGpuMonitorData& lParameters, void* lpUserData )
    {
        RenderCallbackParameter* lpData = static_cast<RenderCallbackParameter*>( lpUserData );   // DWARF :332

        RGBA lRealColour = lParameters.mColour;   // DWARF :335
        lRealColour.SetAlpha(255);                // force the segment opaque (the CU lists rw::RGBA::SetAlpha)

        // Percentage-of-frame -> pixels along the bar (flt_820DC614, word 0x403851EC); ARTIST keeps the
        // product in f31 (0x8281F28C) for the box edge and the cursor advance, so it is a separate value.
        f32 lfScaledValue = lParameters.mfCurrentValue * KF_GRAPHSEGMENTSCALE;   // DWARF :359

        // The segment box is the four-float DrawBox (CgsDebug2DImmediateRender.h:115), which the XDK inlines
        // as DrawBox(Vector2(x0, y0), Vector2(x1 - x0, y1 - y0)): ARTIST 0x8281F2C4/CC form the size from
        // the origin-relative subtractions.
        lpData->mpRender->DrawBox( lpData->mfDrawX, lpData->mfDrawY,
                                   lpData->mfDrawX + lfScaledValue,
                                   lpData->mfDrawY + KF_GRAPHBARHEIGHT, lRealColour );

        lpData->mfDrawX    += lfScaledValue;
        lpData->mfTotalGpu += lParameters.mfCurrentValue;
    }
}
