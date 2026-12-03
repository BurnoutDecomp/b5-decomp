#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnGripCurveDebugWindow.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"   // GetUI().AddWindow/RemoveWindow/IsWindowAdded
#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CGS_ASSERT

#include <cmath>
#include <vectorintrinsics.h>
#include <ppcintrinsics.h>
#define CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/B5PhysicsHandlingDebugComponent.cpp"
// BrnPhysics::Vehicle::GripCurveDebugWindow -- the four ledger functions homed by the Vehicle-physics
// group. Reconstructed from BURNOUT_X360_ARTIST.XEX.

namespace BrnPhysics
{
namespace Vehicle
{
    namespace
    {
        // ARTIST 825B4C14/18 and 825B94D0..9514 use native VMX.
        f32 GripMaximum(f32 a, f32 b)
        {
            const __vector4 va = { a, a, a, a }, vb = { b, b, b, b };
            return __vmaxfp(va, vb).x;
        }
        f32 GripMultiply(f32 a, f32 b)
        {
            const __vector4 va = { a, a, a, a }, vb = { b, b, b, b };
            return __vmulfp(va, vb).x;
        }

        // Prepare uses scalar fsubs/fsel/fmuls and ceil after each curve's
        // vector maximum. Those scalar operations are not VMX-flushed.
        f32 InitialGripRange(f32 lfLongMax, f32 lfLatMax)
        {
            const f32 lfDifference = lfLongMax - lfLatMax;
            const f32 lfMaximum = static_cast<f32>(__fsel(lfDifference, lfLongMax, lfLatMax));
            return static_cast<f32>(std::ceil(lfMaximum * 1.2f));
        }
    }

    // ARTIST 825B9418 recomputes each graph from its own bound curve. Unlike
    // the initial Prepare ranges, this update does not ceil the scaled maxima.
    void GripCurveDebugWindow::Update(f32 lfTimeStep, CgsDev::DebugUI::InputEvent leEvent)
    {
        GripCurveDebugGraph* lapGraphs[] = { &mLongGripCurveGraph, &mLatGripCurveGraph };
        for (s32 liGraph = 0; liGraph < 2; ++liGraph)
        {
            GripCurveDebugGraph* lpGraph = lapGraphs[liGraph];
            const Vector4& lrCurve = lpGraph->GetGripCurve()->maGripVariables;
            rw::math::vpu::Vector2 lRange;
            lRange.mV.x = GripMultiply(GripMaximum(lrCurve.GetVector().x, lrCurve.GetVector().y), 1.2f);
            lRange.mV.y = GripMultiply(GripMaximum(lrCurve.GetVector().z, lrCurve.GetVector().w), 1.2f);
            // ARTIST vperm mask 82CDA350 is {A.x, B.y, A.x, A.x}.
            lRange.mV.z = lRange.mV.w = lRange.mV.x;
            lpGraph->SetRange(lRange);
        }
        CgsDev::DebugUI::Window::Update(lfTimeStep, leEvent);
    }

    // ARTIST 8262FEC8: both graph bodies and all four axle-wheel samples.
    void GripCurveDebugWindow::Render(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        CGS_ASSERT_AT(mbVisible, "mbVisible", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1777);
        CgsDev::DebugUI::Window::Render(lpDisplay);
        rw::math::vpu::Vector2 lLongLocation;
        lLongLocation.SetZero();
        lLongLocation.mV.x = GetX() + 20.0f;
        lLongLocation.mV.y = GetY() + 40.0f;
        mLongGripCurveGraph.SetLocation(lLongLocation);
        rw::math::vpu::Vector2 lLatLocation = lLongLocation;
        lLatLocation.mV.y = (lLongLocation.mV.y + 225.0f) + 60.0f;
        lLatLocation.mV.z = lLatLocation.mV.w = lLongLocation.mV.x;
        mLatGripCurveGraph.SetLocation(lLatLocation);
        mLongGripCurveGraph.Render(lpDisplay);
        mLatGripCurveGraph.Render(lpDisplay);
        mLongGripCurveGraph.PlotCurrentValue(lpDisplay, mpLeftWheel->mSlipVariables.GetVector().y, rw::RGBA(255, 0, 0, 255));
        mLongGripCurveGraph.PlotCurrentValue(lpDisplay, mpRightWheel->mSlipVariables.GetVector().y, rw::RGBA(0, 0, 255, 255));
        mLatGripCurveGraph.PlotCurrentValue(lpDisplay, mpLeftWheel->mSlipVariables.GetVector().x, rw::RGBA(255, 0, 0, 255));
        mLatGripCurveGraph.PlotCurrentValue(lpDisplay, mpRightWheel->mSlipVariables.GetVector().x, rw::RGBA(0, 0, 255, 255));
        const rw::math::vpu::Vector2 lLongTitle = mLongGripCurveGraph.GetTitleLocation();
        lpDisplay->DrawText("Long grip curve", lLongTitle.mV.x, lLongTitle.mV.y, 18.0f, rw::RGBA(0, 0, 0, 255));
        const rw::math::vpu::Vector2 lLatTitle = mLatGripCurveGraph.GetTitleLocation();
        lpDisplay->DrawText("Lateral grip curve", lLatTitle.mV.x, lLatTitle.mV.y, 18.0f, rw::RGBA(0, 0, 0, 255));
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

        CGS_ASSERT_AT(lpLeftWheel->mpTireAttribs != 0, "mpLeftWheel->mpTireAttribs != NULL", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1742);
        CGS_ASSERT_AT(mpLeftWheel->mpTireAttribs != 0, "mpLeftWheel->mpTireAttribs != NULL", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1743);

        const Wheel::TireAttribs* lpTireAttribs = mpLeftWheel->mpTireAttribs;
        CGS_ASSERT_AT(lpTireAttribs != 0, "lpGripCurve != NULL", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1910);
        const Wheel::TireGripCurve* lpLongGripCurve = &lpTireAttribs->mLongGripCurve;
        mLongGripCurveGraph.Prepare(lpLongGripCurve);

        const Wheel::TireGripCurve* lpLatGripCurve = &lpTireAttribs->mLatGripCurve;
        CGS_ASSERT_AT(lpLatGripCurve != 0, "lpGripCurve != NULL", CGS_ARTIST_BRNGRIPCURVEDEBUGWINDOW_FILE, 1910);
        mLatGripCurveGraph.Prepare(lpLatGripCurve);

        const f32 lfCoefficientRange = GetCoefficientRange();
        const f32 lfSlipRatioRange = GetSlipRatioRange();
        rw::math::vpu::Vector2 lvGraphRange;
        lvGraphRange.SetZero();
        lvGraphRange.mV.x = lfSlipRatioRange;
        lvGraphRange.mV.y = lfCoefficientRange;
        mLongGripCurveGraph.SetRange(lvGraphRange);
        mLatGripCurveGraph.SetRange(lvGraphRange);

        CgsDev::DebugUI::Window::Prepare(340.0f, 550.0f, lpacWindowCaption, 0);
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
        const Wheel::TireGripCurve* lpLong = mLongGripCurveGraph.GetGripCurve();
        const Wheel::TireGripCurve* lpLat = mLatGripCurveGraph.GetGripCurve();
        const f32 lfLongMax = GripMaximum(lpLong->maGripVariables.GetVector().x,
                                          lpLong->maGripVariables.GetVector().y);
        const f32 lfLatMax = GripMaximum(lpLat->maGripVariables.GetVector().x,
                                         lpLat->maGripVariables.GetVector().y);
        return InitialGripRange(lfLongMax, lfLatMax);
    }

    // GetCoefficientRange @0x825B4C90: the Y-axis (grip-coefficient) range for the graph. Same math as
    // GetSlipRatioRange but on lanes 2 (peakCoefficient) and 3 (fallCoefficient) of each curve's
    // packed Vector4 maGripVariables.
    f32 GripCurveDebugWindow::GetCoefficientRange()
    {
        const Wheel::TireGripCurve* lpLong = mLongGripCurveGraph.GetGripCurve();
        const Wheel::TireGripCurve* lpLat = mLatGripCurveGraph.GetGripCurve();
        const f32 lfLongMax = GripMaximum(lpLong->maGripVariables.GetVector().z,
                                          lpLong->maGripVariables.GetVector().w);
        const f32 lfLatMax = GripMaximum(lpLat->maGripVariables.GetVector().z,
                                         lpLat->maGripVariables.GetVector().w);
        return InitialGripRange(lfLongMax, lfLatMax);
    }
}
}
