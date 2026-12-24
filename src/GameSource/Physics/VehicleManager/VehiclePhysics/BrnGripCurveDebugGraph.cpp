#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnGripCurveDebugGraph.h"

// BrnPhysics::Vehicle::GripCurveDebugGraph::Construct. The geometry accessors are header-inline, where the DWARF has them.
//
// The handling debug component folds Construct back out of GripCurveDebugWindow::Construct, which inlines it once per graph.

namespace BrnPhysics
{
namespace Vehicle
{
    // Two-phase init, inlined by the console into GripCurveDebugWindow::Construct (once per
    // graph). Four stores: the curve pointer word at +0x00, a zero quadword over mAxisTopLeft
    // (+0x10), a zero quadword over mAxisRanges (+0x20), and a two-lane insert into
    // mAxisDimensions (+0x30). The axis box is a fixed 300 x 225 pixels -- the same 225 the
    // window's Render uses as the vertical advance between its two stacked graphs.
    void GripCurveDebugGraph::Construct()
    {
        mpGripCurve = 0;

        mAxisTopLeft.SetZero();
        mAxisRanges.SetZero();

        // Lanes z/w of +0x30 are NOT touched: the console load-modify-stores the quadword and
        // only replaces the two lanes it sets.
        mAxisDimensions.mV.x = 300.0f;   // box width, pixels
        mAxisDimensions.mV.y = 225.0f;   // box height, pixels
    }
}
}
