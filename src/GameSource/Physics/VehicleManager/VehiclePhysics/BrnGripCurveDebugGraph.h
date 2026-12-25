#pragma once

// BrnPhysics::Vehicle::GripCurveDebugGraph -- a debug-only 2D graph that plots a tyre
// grip curve (grip coefficient vs slip ratio) into screen space for the handling debug
// component. Reconstructed from BURNOUT_X360_ARTIST.XEX (GetOrigin @0x825E8D00,
// GetPointOnGraph @0x825E8DB8) and the DecFIGS DWARF hints
// (B5PhysicsHandlingDebugComponent.cpp / BrnVehicleConstants.h:1837 forward-decl).
//
// Complete graph state: one curve pointer and the location/range/size vectors.
// The original handling TU owns Render and the label/current-sample consumers;
// the geometry helpers remain in BrnGripCurveDebugGraph.cpp.

#include "types.hpp"
#include "rw/math/vpu/vector2_operation.h"
#include "rw/math/vpu/types.h"   // rw::math::vpu::Vector2 (16-byte, 4 named lanes)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"   // BrnPhysics::Vehicle::Wheel::TireGripCurve
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"

namespace CgsDev { struct Debug2DImmediateRender; }

namespace BrnPhysics
{
namespace Vehicle
{
    // DWARF B5PhysicsHandlingDebugComponent.h declares these five without `extern` (internal linkage); ARTIST holds them in a
    // row at 0x8208F9CC..0x8208F9DC.
    const f32 KF_GRIP_CURVE_GRAPH_SIZE_X    = 300.0f;
    const f32 KF_GRIP_CURVE_GRAPH_SIZE_Y    = 225.0f;
    const f32 KF_GRIP_CURVE_GRAPH_BORDER_X  = 20.0f;
    const f32 KF_GRIP_CURVE_GRAPH_BORDER_Y  = 20.0f;
    const f32 KF_GRIP_CURVE_GRAPH_TEXT_SIZE = 18.0f;

    class GripCurveDebugGraph
    {
    public:
        // Two-phase init. The console has no out-of-line body for this: it is inlined whole into
        // GripCurveDebugWindow::Construct, once per graph, and folded back out here so the stores
        // land on the named members instead of on raw offsets inside the window. Clears the curve
        // pointer, the top-left corner and the axis ranges, and seats the axis box at its fixed
        // 300x225 pixel size. The box's unused z/w lanes are deliberately left alone -- the console
        // load-modify-stores only the two lanes it sets.
        // Header-inline: ARTIST expands it twice in GripCurveDebugWindow::Construct (0x825DAE58).
        void Construct()
        {
            mpGripCurve = 0;
            mAxisTopLeft.SetZero();
            mAxisRanges.SetZero();
            mAxisDimensions.SetX(KF_GRIP_CURVE_GRAPH_SIZE_X);
            mAxisDimensions.SetY(KF_GRIP_CURVE_GRAPH_SIZE_Y);
        }

        // B5PhysicsHandlingDebugComponent.h:173, inlined in GripCurveDebugWindow::Prepare on X360.
        // The caller stores this exact TireGripCurve pointer into the graph's first word. The
        // body is in BrnGripCurveDebugWindow.cpp (its "lpGripCurve != NULL" assert is the
        // handling debug component's own line 1910, ARTIST 0x825DB004 / 0x825DB034).
        void Prepare(const Wheel::TireGripCurve* lpGripCurve);

        // B5PhysicsHandlingDebugComponent.h:200. GripCurveDebugWindow::Prepare writes the full
        // four-lane range vector into each graph; keep that typed storage update in its named owner.
        void SetRange(rw::math::vpu::Vector2 lRange) { mAxisRanges = lRange; }
        void SetLocation(rw::math::vpu::Vector2 lLocation) { mAxisTopLeft = lLocation; }
        rw::math::vpu::Vector2 GetTitleLocation() const
        {
            rw::math::vpu::Vector2 lLocation = mAxisTopLeft;
            lLocation.GetY() -= KF_GRIP_CURVE_GRAPH_TEXT_SIZE * 2.0f;   // 0x82093AB4
            return lLocation;
        }

        void Render(CgsDev::Debug2DImmediateRender* lpDisplay);
        void PlotCoefficientLabel(CgsDev::Debug2DImmediateRender* lpDisplay, f32 lfCoefficient,
                                   CgsDev::RGBA lColour);
        void PlotSlipRatioLabel(CgsDev::Debug2DImmediateRender* lpDisplay, f32 lfSlipRatio,
                                 CgsDev::RGBA lColour);
        void PlotCurrentValue(CgsDev::Debug2DImmediateRender* lpDisplay, f32 lfSlipRatio,
                              CgsDev::RGBA lColour);

        // DWARF B5PhysicsHandlingDebugComponent.h:213 / :216: the box less the two text lines of the labels, 36 units (ARTIST 0x825E8D64, 0x825E8E88).
        f32 GetXAxisLength() const { return mAxisDimensions.X() - KF_GRIP_CURVE_GRAPH_TEXT_SIZE * 2.0f; }
        f32 GetYAxisLength() const { return mAxisDimensions.Y() - KF_GRIP_CURVE_GRAPH_TEXT_SIZE * 2.0f; }

        // GetOrigin @0x825E8D00 and GetPointOnGraph @0x825E8DB8: header-inline, defined below the class.
        rw::math::vpu::Vector2 GetOrigin() const;
        rw::math::vpu::Vector2 GetPointOnGraph(f32 lfSlipRatio, f32 lfCoefficient) const;

        // @+0x00 (DWARF B5PhysicsHandlingDebugComponent.h:221): the grip curve this graph plots,
        // set by Prepare(). Read by GripCurveDebugWindow::GetCoefficientRange/GetSlipRatioRange.
        const Wheel::TireGripCurve* GetGripCurve() const { return mpGripCurve; }

    private:
        // +0x00 (DWARF B5PhysicsHandlingDebugComponent.h:178-181): the grip-curve source pointer set
        // by Prepare(const Wheel::TireGripCurve*). On the X360 this is a 4-byte pointer occupying the
        // first word of the +0x00..+0x10 slot; padded here so mAxisTopLeft stays at +0x10.
        const Wheel::TireGripCurve* mpGripCurve;
        u8                          mPad0x00[16 - sizeof(const Wheel::TireGripCurve*)];

        rw::math::vpu::Vector2 mAxisTopLeft;     // +0x10: top-left screen corner of the axis box
        rw::math::vpu::Vector2 mAxisRanges;      // +0x20: .x = slip-ratio range, .y = grip range
        rw::math::vpu::Vector2 mAxisDimensions;  // +0x30: .x = box width (px), .y = box height (px)

    };

    // GetOrigin @0x825E8D00 (DWARF B5PhysicsHandlingDebugComponent.h:586): the 36-unit insets leave room for the labels.
    inline rw::math::vpu::Vector2 GripCurveDebugGraph::GetOrigin() const
    {
        rw::math::vpu::Vector2 lOrigin = mAxisTopLeft;
        lOrigin.X() += KF_GRIP_CURVE_GRAPH_TEXT_SIZE * 2.0f;   // 0x82093AB4
        lOrigin.Y() += GetYAxisLength();
        return lOrigin;
    }

    // GetPointOnGraph @0x825E8DB8 (DWARF :642): the sample in axis units, y down, from the origin.
    inline rw::math::vpu::Vector2 GripCurveDebugGraph::GetPointOnGraph(f32 lfSlipRatio, f32 lfCoefficient) const
    {
        rw::math::vpu::Vector2 lGraphPointLocal(rw::math::vpu::VecFloat(lfSlipRatio / mAxisRanges.X()) * GetXAxisLength(),
                                                -rw::math::vpu::VecFloat(lfCoefficient / mAxisRanges.Y()) * GetYAxisLength());
        return GetOrigin() + lGraphPointLocal;
    }
}
}
