#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Widgets/CgsWidgetLineGraph.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"

// ARTIST 0x82824644 loads the path at 0x820DD078 for all four Render assertions.
#define CGS_ARTIST_WIDGET_LINE_GRAPH_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/Widgets/CgsWidgetLineGraph.cpp"

namespace CgsDev
{
namespace DebugUI
{
WidgetLineGraph::WidgetLineGraph()
    : mpaaiValuesArray(0)
    , miFloatCount(0)
    , miHistoryCount(KI_HISTORY_SIZE)
    , miFirstValueIndex(0)
    , mpColoursArray(0)
    , miColoursArraySize(0)
    , mColourBackground(0, 0, 0, 0)
{
}

// DecFIGS CgsWidgetLineGraph.cpp:55-65. ARTIST 0x82829DE0-0x82829E0C preserves
// the background load after eliminating stores overwritten by the setters.
void WidgetLineGraph::Prepare()
{
    mpaaiValuesArray = 0;
    miFloatCount = 0;
    miHistoryCount = 0;
    miFirstValueIndex = 0;
    mpColoursArray = 0;
    miColoursArraySize = 0;
    mColourBackground = GetPalette().mColourBarBackground;
}

// X360 0x82824558. Plots up to miFloatCount polylines over a miHistoryCount-wide window into
// the background box (lfX,lfY,lfWidth,lfHeight). The value buffer is a [KI_MAX_FLOATS]
// [KI_HISTORY_SIZE] float grid; each line reads its history ring backwards from miFirstValueIndex.
void WidgetLineGraph::Render(Debug2DImmediateRender* lp2dRender, f32 lfX, f32 lfY, f32 lfWidth, f32 lfHeight)
{
    if (mpaaiValuesArray == 0 || miFloatCount == 0 || miHistoryCount == 0)
        return;

    const Palette& lPalette = GetPalette();
    lp2dRender->DrawBox(lfX, lfY, lfX + lfWidth, lfY + lfHeight, mColourBackground);

    const f32 lfBarSegmentWidth = (lfWidth / static_cast<f32>(miHistoryCount));
    for (s32 liFloatIndex = 0; liFloatIndex < miFloatCount; ++liFloatIndex)
    {
        RGBA lColour = lPalette.mColourBar;
        if (mpColoursArray)
            lColour = mpColoursArray[liFloatIndex % miColoursArraySize];

        s32 liHistoryIndex = (miHistoryCount + miFirstValueIndex - 1) % miHistoryCount;
        s32 liCount = miHistoryCount;
        f32 lfLastBarSegmentHeight = -1.0f; // ARTIST 0x820037C8.
        while (liCount--)
        {
            CGS_ASSERT_AT(liFloatIndex >= 0, "liFloatIndex >= 0", CGS_ARTIST_WIDGET_LINE_GRAPH_FILE, 119);
            CGS_ASSERT_AT(liFloatIndex < WidgetLineGraph::KI_MAX_FLOATS,
                          "liFloatIndex < WidgetLineGraph::KI_MAX_FLOATS", CGS_ARTIST_WIDGET_LINE_GRAPH_FILE, 120);
            CGS_ASSERT_AT(liHistoryIndex >= 0, "liHistoryIndex >= 0", CGS_ARTIST_WIDGET_LINE_GRAPH_FILE, 121);
            CGS_ASSERT_AT(liHistoryIndex < WidgetLineGraph::KI_HISTORY_SIZE,
                          "liHistoryIndex < WidgetLineGraph::KI_HISTORY_SIZE", CGS_ARTIST_WIDGET_LINE_GRAPH_FILE, 122);
            const f32 lfPercent = (*mpaaiValuesArray)[liFloatIndex][liHistoryIndex];

            if (lfPercent > 0.0f) // ARTIST 0x82001CC0.
            {
                const f32 lfBarSegmentHeight = lfPercent * lfHeight;
                if (lfLastBarSegmentHeight > 0.0f && liCount > 0)
                {
                    const f32 lfPrevOffsetX = static_cast<f32>(liCount - 1) * lfBarSegmentWidth + lfX;
                    const f32 lfOffsetX = static_cast<f32>(liCount) * lfBarSegmentWidth + lfX;
                    const f32 lfPrevOffsetY = lfY + lfHeight - lfLastBarSegmentHeight;
                    const f32 lfOffsetY = lfY + lfHeight - lfBarSegmentHeight;
                    const Vector2 lStartPoint(lfPrevOffsetX, lfPrevOffsetY);
                    const Vector2 lEndPoint(lfOffsetX, lfOffsetY);
                    lp2dRender->DrawLine(lStartPoint, lEndPoint, lColour);
                }
                lfLastBarSegmentHeight = lfBarSegmentHeight;
            }

            liHistoryIndex = (miHistoryCount + liHistoryIndex - 1) % miHistoryCount;
        }
    }
}
}
}

#undef CGS_ARTIST_WIDGET_LINE_GRAPH_FILE
