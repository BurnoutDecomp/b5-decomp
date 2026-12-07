#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Widgets/CgsWidget.h" // native debug widget base
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"                // Palette / RGBA

// CgsDev::DebugUI::WidgetLineGraph -- a debug-UI widget that plots up to miFloatCount rolling
// history lines (a [KI_MAX_FLOATS][KI_HISTORY_SIZE] float grid) over a miHistoryCount-wide
// window into a background box. Recovered from the DecFIGS DWARF (CgsWidgetLineGraph.h) + the
// X360 Render asm (0x82824558). Members / offsets:
//   vptr                @+0x00
//   mpaaiValuesArray    @+0x04  (pointer to the history grid)
//   miFloatCount        @+0x08  (s32, number of active lines)
//   miHistoryCount      @+0x0C  (s32, window width in samples)
//   miFirstValueIndex   @+0x10  (s32, ring head)
//   mpColoursArray      @+0x14  (RGBA*, optional per-line colour table)
//   miColoursArraySize  @+0x18  (s32, colour table length)
//   mColourBackground   @+0x1C  (RGBA, background box fill)
//
// Widget base declaration and virtual slot order live in CgsWidget.h.

namespace CgsDev
{
    struct Debug2DImmediateRender;

    namespace DebugUI
    {

        struct WidgetLineGraph : public Widget
        {
            // X360 CgsWidgetLineGraph.h:55-77. floatBase = liFloatIndex*KI_HISTORY_SIZE, asserted
            // against KI_MAX_FLOATS (1800/360==5) and KI_HISTORY_SIZE (360).
            static const s32 KI_MAX_FLOATS   = 5;
            static const s32 KI_HISTORY_SIZE = 360;

            // DecFIGS CgsWidgetLineGraph.cpp:55 and h:87-108. ARTIST 0x82829DE8-0x82829E28
            // initializes the stack widget and inlines its setters.
            WidgetLineGraph();
            void Prepare();

            void SetValues(f32 (*lpaafValues)[KI_MAX_FLOATS][KI_HISTORY_SIZE], s32 liFloatCount)
            {
                mpaaiValuesArray = lpaafValues;
                miFloatCount = liFloatCount;
                miHistoryCount = KI_HISTORY_SIZE;
            }

            void SetFirstValue(s32 liFirstValueIndex) { miFirstValueIndex = liFirstValueIndex; }

            void SetColours(RGBA* lpaColours, s32 liColoursArraySize)
            {
                mpColoursArray = lpaColours;
                miColoursArraySize = liColoursArraySize;
            }

            void SetCustomBackgroundColour(RGBA lColour) { mColourBackground = lColour; }

            // @0x82824558 -- plot the widget into the background box (lfX,lfY,lfWidth,lfHeight).
            virtual void Render(Debug2DImmediateRender* lpRender, f32 lfX, f32 lfY, f32 lfWidth, f32 lfHeight);

        protected:
            // DecFIGS CgsWidgetLineGraph.h:71 and :87 give the pointer-to-grid type.
            f32 (*mpaaiValuesArray)[KI_MAX_FLOATS][KI_HISTORY_SIZE]; // +0x04
            s32   miFloatCount;        // +0x08
            s32   miHistoryCount;      // +0x0C
            s32   miFirstValueIndex;   // +0x10
            RGBA* mpColoursArray;      // +0x14
            s32   miColoursArraySize;  // +0x18
            RGBA  mColourBackground;   // +0x1C
        };
    }
}
