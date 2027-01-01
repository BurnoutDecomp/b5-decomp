#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnGripCurveDebugWindow.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"   // GetUI().AddWindow/RemoveWindow/IsWindowAdded
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT

#define CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/B5PhysicsHandlingDebugComponent.cpp"
// BrnPhysics::Vehicle::GripCurveDebugWindow -- the four ledger functions homed by the Vehicle-physics
// group. Reconstructed from BURNOUT_X360_ARTIST.XEX.

namespace BrnPhysics
{
namespace Vehicle
{
    // ARTIST 825B9418 recomputes each graph from its own bound curve. Unlike
    // the range getters, this update does not ceil the scaled maxima.
    void GripCurveDebugWindow::Update(f32 lfTimeStep, CgsDev::DebugUI::InputEvent leEvent)
    {
        // DWARF B5PhysicsHandlingDebugComponent.cpp:1853: one local, lRange, filled by Vector2::Set (the vperm
        // against the 0x82CDA350 control) from two Max<VecFloat> results scaled by the 1.2f splat (0x82009B84).
        rw::math::vpu::Vector2 lRange;
        lRange.Set(rw::math::vpu::Max(mLongGripCurveGraph.GetGripCurve()->GetPeakSlipRatio(),
                                      mLongGripCurveGraph.GetGripCurve()->GetFloorSlipRatio()) * 1.2f, // 0x82009B84
                   rw::math::vpu::Max(mLongGripCurveGraph.GetGripCurve()->GetPeakCoefficient(),
                                      mLongGripCurveGraph.GetGripCurve()->GetFallCoefficient()) * 1.2f); // 1.2f = 0x82009B84
        mLongGripCurveGraph.SetRange(lRange);
        lRange.Set(rw::math::vpu::Max(mLatGripCurveGraph.GetGripCurve()->GetPeakSlipRatio(),
                                      mLatGripCurveGraph.GetGripCurve()->GetFloorSlipRatio()) * 1.2f, // 0x82009B84
                   rw::math::vpu::Max(mLatGripCurveGraph.GetGripCurve()->GetPeakCoefficient(),
                                      mLatGripCurveGraph.GetGripCurve()->GetFallCoefficient()) * 1.2f); // 1.2f = 0x82009B84
        mLatGripCurveGraph.SetRange(lRange);
        CgsDev::DebugUI::Window::Update(lfTimeStep, leEvent);
    }

    // ARTIST 8262FEC8: both graph bodies and all four axle-wheel samples.
    void GripCurveDebugWindow::Render(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(mbVisible, "mbVisible", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1777);
        CgsDev::DebugUI::Window::Render(lpDisplay);
        // The locations live in an inner block: ARTIST keeps lTopGraphLocation (stored at 0x8262FFD8) in slot 0x50, the one its constructor's own
        // temporary had, and the frame is 0xE0; the compiler gives a local of the outermost block a slot of its own (frame 0xF0). DWARF proves the
        // statics' block (:1800, :1801) only: that the locations (:1785, :1788) have one too is read from ARTIST's slot alone.
        {
            // ARTIST 0x8262FF20..0x8262FFE4: the long graph sits inside the window, the lateral graph 225 + 60 (0x82092BC4) below.
            rw::math::vpu::Vector2 lTopGraphLocation(GetX() + KF_GRIP_CURVE_GRAPH_BORDER_X, GetY() + 40.0f);   // 0x8208FBD0
            rw::math::vpu::Vector2 lBottomGraphLocation(lTopGraphLocation.X(), lTopGraphLocation.Y() + KF_GRIP_CURVE_GRAPH_SIZE_Y + 60.0f);
            mLongGripCurveGraph.SetLocation(lTopGraphLocation);
            mLatGripCurveGraph.SetLocation(lBottomGraphLocation);
            mLongGripCurveGraph.Render(lpDisplay);
            mLatGripCurveGraph.Render(lpDisplay);

            {
                // ARTIST guards two function-local statics (0x82630004, bits 0 and 1): red 0x82FBA2B0 for the left wheel and blue
                // 0x82FBA2AC for the right.
                static const rw::RGBA kLeftWheelGripColour(255, 0, 0, 255);
                static const rw::RGBA kRightWheelGripColour(0, 0, 255, 255);
                mLongGripCurveGraph.PlotCurrentValue(lpDisplay, mpLeftWheel->GetLongSlipRatio(), kLeftWheelGripColour);
                mLongGripCurveGraph.PlotCurrentValue(lpDisplay, mpRightWheel->GetLongSlipRatio(), kRightWheelGripColour);
                mLatGripCurveGraph.PlotCurrentValue(lpDisplay, mpLeftWheel->GetLatSlipRatio(), kLeftWheelGripColour);
                mLatGripCurveGraph.PlotCurrentValue(lpDisplay, mpRightWheel->GetLatSlipRatio(), kRightWheelGripColour);
            }

            lpDisplay->DrawText("Long grip curve", mLongGripCurveGraph.GetTitleLocation().X(),
                                mLongGripCurveGraph.GetTitleLocation().Y(), KF_GRIP_CURVE_GRAPH_TEXT_SIZE, rw::RGBA(0, 0, 0, 255));
            lpDisplay->DrawText("Lateral grip curve", mLatGripCurveGraph.GetTitleLocation().X(),
                                mLatGripCurveGraph.GetTitleLocation().Y(), KF_GRIP_CURVE_GRAPH_TEXT_SIZE, rw::RGBA(0, 0, 0, 255));
        }
    }

    // Construct: seat both graphs, clear the wheel pair and start hidden. The console inlines the
    // whole thing (both graph Constructs included) into the handling debug component's Construct,
    // once per window; it is folded back out here so the stores land on named members. The Window
    // base is untouched, exactly as on the console -- Prepare is what fills that in.
    void GripCurveDebugWindow::Construct()
    {
        mLongGripCurveGraph.Construct();
        mLatGripCurveGraph.Construct();

        mpLeftWheel  = 0;
        mpRightWheel = 0;

        mbVisible = false;
    }

    // Prepare @0x825DAF20. The assembly stores the two wheel pointers, then the long and lateral
    // TireGripCurve pointers from the left wheel's TireAttribs at graph offsets +0x00. It computes
    // coefficient range before slip range, writes {slip, coefficient, 0, 0} to both graph range
    // vectors, and finally prepares the Window base at 340 x 550 with no flags.
    void GripCurveDebugWindow::Prepare(Wheel* lpLeftWheel, Wheel* lpRightWheel,
                                       const char* lpacWindowCaption)
    {
        CGS_ASSERT_AT(lpLeftWheel != 0, "lpLeftWheel != NULL", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1736);
        CGS_ASSERT_AT(lpRightWheel != 0, "lpRightWheel != NULL", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1737);

        mpLeftWheel = lpLeftWheel;
        mpRightWheel = lpRightWheel;

        CGS_ASSERT_AT(mpLeftWheel->mpTireAttribs != NULL, "mpLeftWheel->mpTireAttribs != NULL", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1742);
        CGS_ASSERT_AT(mpLeftWheel->mpTireAttribs != 0, "mpLeftWheel->mpTireAttribs != NULL", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1743);

        // DWARF lists one local, lRange (B5PhysicsHandlingDebugComponent.cpp:1749): each graph reads the tire
        // attribs through the left wheel again (ARTIST 0x825DB01C / 0x825DB024 reload mpLeftWheel->mpTireAttribs).
        // The two "lpGripCurve != NULL" asserts of line 1910 (0x825DB004 / 0x825DB034) are the graph Prepare's own,
        // inlined here: they did not leave this function.
        mLongGripCurveGraph.Prepare(&mpLeftWheel->mpTireAttribs->GetLongGripCurve());
        mLatGripCurveGraph.Prepare(&mpLeftWheel->mpTireAttribs->GetLatGripCurve());

        // The arguments are evaluated right to left: ARTIST calls GetCoefficientRange (0x825DB054) first.
        const rw::math::vpu::Vector2 lRange(GetSlipRatioRange(), GetCoefficientRange());
        mLongGripCurveGraph.SetRange(lRange);
        mLatGripCurveGraph.SetRange(lRange);

        CgsDev::DebugUI::Window::Prepare(GetRequiredWindowWidth(), GetRequiredWindowHeight(), lpacWindowCaption, 0);
    }

    // GripCurveDebugGraph::Prepare (B5PhysicsHandlingDebugComponent.h:173), inlined into Window::Prepare on X360:
    // the "lpGripCurve != NULL" assert (cpp line 1910, ARTIST 0x825DB004 / 0x825DB034) then the curve pointer store.
    void GripCurveDebugGraph::Prepare(const Wheel::TireGripCurve* lpGripCurve)
    {
        CGS_ASSERT_AT(lpGripCurve != 0, "lpGripCurve != NULL", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1910);
        mpGripCurve = lpGripCurve;
    }

    // Show @0x825B4B00: if currently hidden, add the window to the debug-UI stack (only if it is not
    // already added) and set the visible flag.
    void GripCurveDebugWindow::Show()
    {
        if (!mbVisible)                             // lbz r11,0xB8(r31); bne -> skip
        {
            if (!GetUI().IsWindowAdded(this))       // clrlwi test; bne skip AddWindow
            {
                GetUI().AddWindow(this);
            }
            mbVisible = true;                       // li 1; stb r11,0xB8(r31)
        }
    }

    // Hide @0x825B4B60: if currently shown, unlink the window from the debug-UI stack (only if it is
    // actually added) and clear the visible flag.
    void GripCurveDebugWindow::Hide()
    {
        if (mbVisible)                              // lbz r11,0xB8(r31); beq -> skip
        {
            if (GetUI().IsWindowAdded(this))        // clrlwi test
            {
                GetUI().RemoveWindow(this);
            }
            mbVisible = false;                      // li 0; stb r11,0xB8(r31)
        }
    }

    // GetSlipRatioRange @0x825B4BC0: the X-axis (slip-ratio) range for the graph. The console splats
    // lanes 0 (peakSlipRatio) and 1 (floorSlipRatio) out of each curve's packed Vector4
    // maGripVariables, takes the per-curve max (vmaxfp) then the max across the two curves
    // (fsel(a-b,a,b) == max), scales by 1.2 and ceils.
    f32 GripCurveDebugWindow::GetSlipRatioRange()
    {
        const f32 lfLongCurveRange = rw::math::vpu::Max(mLongGripCurveGraph.GetGripCurve()->GetPeakSlipRatio(),
                                                        mLongGripCurveGraph.GetGripCurve()->GetFloorSlipRatio());
        const f32 lfLatCurveRange = rw::math::vpu::Max(mLatGripCurveGraph.GetGripCurve()->GetPeakSlipRatio(),
                                                       mLatGripCurveGraph.GetGripCurve()->GetFloorSlipRatio());
        // 1.2f = 0x82009B84 (the same constant 0x825B4C14 loads).
        return rw::math::vpu::Ceil(rw::math::vpu::Max(lfLongCurveRange, lfLatCurveRange) * 1.2f); // 0x82009B84
    }

    // GetCoefficientRange @0x825B4C90: the Y-axis (grip-coefficient) range for the graph. Same math as
    // GetSlipRatioRange but on lanes 2 (peakCoefficient) and 3 (fallCoefficient) of each curve's
    // packed Vector4 maGripVariables.
    f32 GripCurveDebugWindow::GetCoefficientRange()
    {
        // DWARF B5PhysicsHandlingDebugComponent.h:724 / :725: lfLongCurveRange, lfLatCurveRange (VecFloat maxima
        // narrowed to float), then Max<float>, the 1.2f scale (0x82009B84) and the VecFloat Ceil.
        const f32 lfLongCurveRange = rw::math::vpu::Max(mLongGripCurveGraph.GetGripCurve()->GetPeakCoefficient(),
                                                        mLongGripCurveGraph.GetGripCurve()->GetFallCoefficient());
        const f32 lfLatCurveRange = rw::math::vpu::Max(mLatGripCurveGraph.GetGripCurve()->GetPeakCoefficient(),
                                                       mLatGripCurveGraph.GetGripCurve()->GetFallCoefficient());
        return rw::math::vpu::Ceil(rw::math::vpu::Max(lfLongCurveRange, lfLatCurveRange) * 1.2f); // 0x82009B84
    }
}
}
