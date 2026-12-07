#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/MenuItems/CgsMenuItemVariableLineGraph.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                                             // CGS_ASSERT
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Widgets/CgsWidgetLineGraph.h"  // WidgetLineGraph (stack plot)
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"                     // Metrics / Palette / RGBA
#include <math.h> // The rwmath scalar platform header uses the XDK's global fabs.
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"

// ARTIST 0x82829C58 loads the path at 0x820DCEB0 for Render.
#define CGS_ARTIST_VARIABLE_LINE_GRAPH_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/Variables/MenuItems/CgsMenuItemVariableLineGraph.cpp"

// CgsDev::DebugUI::MenuItemVariableLineGraph - the line-graph menu-item bodies. AddFloat binds a
// live float into the next free plot slot; Update samples every bound float into its history ring
// and tracks the running min/max, fully recomputing it on ring wrap; RecalculateMinMax rebuilds
// the min/max from scratch. See the header for the (X360-pinned) member layout.

namespace CgsDev
{
    namespace DebugUI
    {
        // DecFIGS CgsMenuItemVariableLineGraph.cpp:30-31 and ARTIST ABGR words at 0x82F32E64-0x82F32E78.
        const u32 KN_NUM_COLOURS = 6;
        RGBA      KA_COLOURS_ARRAY[KN_NUM_COLOURS] =
        {
            rw::RGBA(255, 255, 255, 255),
            rw::RGBA(255, 0, 0, 255),
            rw::RGBA(0, 255, 0, 255),
            rw::RGBA(170, 170, 170, 255),
            rw::RGBA(70, 255, 70, 255),
            rw::RGBA(255, 170, 170, 255),
        };

        // X360 0x82823610. Bind a live float into the first free plot slot: clear that line's
        // history ring, reset the ring head, and fold the new value into the running min/max.
        void MenuItemVariableLineGraph::AddFloat(f32* lpFloat)
        {
            s32 liFloatIndex = 0;
            for (; liFloatIndex < KI_MAX_FLOATS; ++liFloatIndex)
            {
                if (!mapfFloats[liFloatIndex])
                    break;
            }
            CGS_ASSERT_AT(liFloatIndex < KI_MAX_FLOATS, "liFloatIndex < WidgetLineGraph::KI_MAX_FLOATS",
                          CGS_ARTIST_VARIABLE_LINE_GRAPH_FILE, 225); // ARTIST 0x82823680-0x82823698.

            mapfFloats[liFloatIndex] = lpFloat;

            for (s32 liHistoryIndex = 0; liHistoryIndex < KI_HISTORY_SIZE; ++liHistoryIndex)
                maafHistory[liFloatIndex][liHistoryIndex] = 0.0f;

            miHistoryHead = 0;

            // DecFIGS cpp:238-239 uses both SDK float helpers. ARTIST reloads
            // the bound value at 0x828236E0 and 0x828236F4.
            mfMinVal = rw::math::vpu::Min(mfMinVal, *lpFloat);
            mfMaxVal = rw::math::vpu::Max(mfMaxVal, *lpFloat);
        }

        // X360 0x82816860. Rebuild the running min/max from scratch by scanning every bound line's
        // full history ring (called once each time the ring wraps).
        void MenuItemVariableLineGraph::RecalculateMinMax()
        {
            mfMinVal = 0.0f;
            mfMaxVal = 0.0f;

            for (s32 liFloatIndex = 0; liFloatIndex < KI_MAX_FLOATS; ++liFloatIndex)
            {
                if (mapfFloats[liFloatIndex])
                {
                    for (s32 liHistoryIndex = 0; liHistoryIndex < KI_HISTORY_SIZE; ++liHistoryIndex)
                    {
                        mfMinVal = rw::math::vpu::Min(mfMinVal, maafHistory[liFloatIndex][liHistoryIndex]);
                        mfMaxVal = rw::math::vpu::Max(mfMaxVal, maafHistory[liFloatIndex][liHistoryIndex]);
                    }
                }
            }
        }

        // X360 0x82818008. Sample each bound float into its history ring at the current head, updating
        // the running min/max as it goes; on wrap (head == 0) fully recompute min/max, then advance the
        // ring head modulo KI_HISTORY_SIZE. The lfTimeStep / input event are unused by the graph row.
        void MenuItemVariableLineGraph::Update(f32 /*lfTimeStep*/, InputEvent /*leEvent*/)
        {
            for (s32 liFloatIndex = 0; liFloatIndex < KI_MAX_FLOATS; ++liFloatIndex)
            {
                const f32* lpfValue = mapfFloats[liFloatIndex];
                if (lpfValue != 0)
                {
                    const f32 lfValue = *lpfValue;
                    if (lfValue < mfMinVal)
                        mfMinVal = lfValue;
                    if (lfValue > mfMaxVal)
                        mfMaxVal = lfValue;
                    maafHistory[liFloatIndex][miHistoryHead] = lfValue;
                }
            }

            if (miHistoryHead == 0)
                RecalculateMinMax();

            miHistoryHead = (miHistoryHead + 1) % KI_HISTORY_SIZE;
        }

        // X360 0x828167C0. Reset the row: the base MenuItem reset (width/height + list-link detach),
        // then clear the running min/max, blank every bound line's history ring, drop every bound
        // float and rewind the ring head.
        void MenuItemVariableLineGraph::Prepare()
        {
            MenuItem::Prepare();   // X360 stfs 0->+4/+8 (mfWidth/mfHeight) + stw 0->+0xC (list link)

            mfMinVal = 0.0f;
            mfMaxVal = 0.0f;

            for (s32 liFloat = 0; liFloat < KI_MAX_FLOATS; ++liFloat)
                for (s32 liSample = 0; liSample < KI_HISTORY_SIZE; ++liSample)
                    maafHistory[liFloat][liSample] = 0.0f;

            for (s32 liFloat = 0; liFloat < KI_MAX_FLOATS; ++liFloat)
                mapfFloats[liFloat] = 0;

            miHistoryHead = 0;
        }

        // X360 0x82816818. Size the row off the shared debug-UI metrics: a fixed 360-wide plot padded
        // by the sub-item indent on both sides, and a caption-height row scaled from the big-bar factor
        // and the text size plus the menu gap.
        void MenuItemVariableLineGraph::ComputeSize()
        {
            const Metrics& lMetrics = GetMetrics();
            const f32 lfTextSize = lMetrics.mfTextSize; // DecFIGS CgsMenuItemVariableLineGraph.cpp:197.

            // ARTIST 0x8281681C/0x82816828 load 2.0f and 360.0f from 0x82001D9C and 0x82004928.
            mfWidth = lMetrics.mfSubItemIndent * 2.0f + 360.0f;
            mfHeight = (lMetrics.mfBarHeightScaleBig * lfTextSize + lMetrics.mfMenuGap) + lfTextSize;
        }

        // DecFIGS CgsMenuItemVariableLineGraph.cpp:149-181 and ARTIST 0x82829BD0.
        void MenuItemVariableLineGraph::Render(Debug2DImmediateRender* lp2dRender, f32 lfX, f32 lfY,
                                               bool /*lbHighlight*/, f32 lfMenuWidth)
        {
            const Metrics& lMetrics = GetMetrics();
            lfX = lMetrics.mfSubItemIndent + lfX;
            const f32 lfBarWidth = lfMenuWidth - lMetrics.mfSubItemIndent * 2.0f; // ARTIST 0x82001D9C.
            const f32 lfBarHeight = 450.0f; // ARTIST 0x8203869C.

            f32 laafHistory[KI_MAX_FLOATS][KI_HISTORY_SIZE];
            for (s32 liFloatIndex = 0; liFloatIndex < KI_MAX_FLOATS; ++liFloatIndex)
            {
                for (s32 liHistoryIndex = 0; liHistoryIndex < KI_HISTORY_SIZE; ++liHistoryIndex)
                {
                    CGS_ASSERT_AT(liFloatIndex >= 0, "liFloatIndex >= 0", CGS_ARTIST_VARIABLE_LINE_GRAPH_FILE, 165);
                    CGS_ASSERT_AT(liFloatIndex < KI_MAX_FLOATS, "liFloatIndex < WidgetLineGraph::KI_MAX_FLOATS",
                                  CGS_ARTIST_VARIABLE_LINE_GRAPH_FILE, 166);
                    CGS_ASSERT_AT(liHistoryIndex >= 0, "liHistoryIndex >= 0", CGS_ARTIST_VARIABLE_LINE_GRAPH_FILE, 167);
                    CGS_ASSERT_AT(liHistoryIndex < KI_HISTORY_SIZE, "liHistoryIndex < WidgetLineGraph::KI_HISTORY_SIZE",
                                  CGS_ARTIST_VARIABLE_LINE_GRAPH_FILE, 168);
                    laafHistory[liFloatIndex][liHistoryIndex] = ScaleDown(maafHistory[liFloatIndex][liHistoryIndex]);
                }
            }

            WidgetLineGraph lWidgetLineGraph;
            lWidgetLineGraph.Prepare();
            lWidgetLineGraph.SetValues(&laafHistory, KI_MAX_FLOATS);
            lWidgetLineGraph.SetFirstValue(miHistoryHead);
            lWidgetLineGraph.SetColours(KA_COLOURS_ARRAY, KN_NUM_COLOURS);
            lWidgetLineGraph.Render(lp2dRender, lfX, lfY, lfBarWidth, lfBarHeight);
        }
    }
}

#undef CGS_ARTIST_VARIABLE_LINE_GRAPH_FILE
