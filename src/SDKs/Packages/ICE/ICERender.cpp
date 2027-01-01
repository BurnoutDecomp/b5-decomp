// ============================================================================
// SDKs/Packages/ICE/ICERender.cpp
//
// ICE::ICERender -- the ICE camera-take debug-overlay draw surface. DWARF homes every member here
// (references/DecFIGS/dwarfdump/SDKs/Packages/ICE/ICERender.cpp: RenderPoly :186, ScrShadowPrintf :245,
// ScrPrintf :276 / :304, ScrPrintfArg :331, the file-scope KI_ICE_MENU_SHIFT_X / _Y :21 / :22):
//   * RenderPoly       @0x82533578  -- a 2D debug box around a projected poly
//   * ScrPrintfArg     @0x82533750  -- the core: vsnprintf -> Draw2DText
//   * ScrShadowPrintf  @0x825342E0  -- ScrPrintfArg x3 (dark shadow pass + main)
//   * ScrPrintf        @0x825343D0  -- white-text vararg front end -> ScrPrintfArg
//   * ScrPrintf        @0x82534440  -- the same, in a caller-supplied colour
//
// Each draw acquires a stack DebugInterface and queues the 2D primitive through its
// Get2dRender() buffered renderer; the automatic interface releases the manager.
//
// COLOUR: the colour params arrive as ICE::Vector4 with one float per channel in
// [0,255]; the X360 clamps each lane to [0,255] with ICEMath::Clamp (ICECamera::SetFadeColor's
// idiom, 0x8252B520..) and packs it to a CgsDev::RGBA before the Draw2D* call.
// ============================================================================

#include "SDKs/Packages/ICE/ICERender.hpp"
#include "rw/core/stdc/stdc.h"   // rw::core::stdc::Vsnprintf (the text formatter)
#include "rw/math/vpu/vector3_operation.h"   // Vector3 operator- (RenderPoly's extent)

#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"  // CgsDev::DebugInterface (+ DebugManager)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"         // CgsDev::DebugRender / RGBA / Vector2

namespace ICE
{
    // ICE's menu-anchor shift (the editor overlay origin): DWARF ICERender.cpp:21 / :22
    // (const int32_t KI_ICE_MENU_SHIFT_X = 10; ... _Y = 120;). All ICE debug draws are offset by this.
    static const s32 KI_ICE_MENU_SHIFT_X = 10;
    static const s32 KI_ICE_MENU_SHIFT_Y = 120;

    // ------------------------------------------------------------------------
    // RenderPoly @0x82533578 (DWARF ICERender.cpp:211, the six-argument overload)
    // Draw a 2D debug box for the projected poly. 1st Draw2DBox vector = vertex 0
    // shifted by the menu anchor; 2nd vector = the V2 - V0 geometry delta (NO menu
    // shift -- the X360 vsubfp128 v127 = Vertices[2] - Vertices[0]). Colour = clamp
    // of colour0 only. The other three colour pointers (every X360 call site passes the
    // same one in r5-r8) are never read.
    // ------------------------------------------------------------------------
    void ICERender::RenderPoly(Poly* lpPoly, const Vector4* lpColour0,
                               const Vector4* /*lpColour1*/, const Vector4* /*lpColour2*/,
                               const Vector4* /*lpColour3*/, Matrix4* /*lpLocalWorld*/)
    {
        // The vertices are Vector3 (DWARF ICERender.hpp, Poly): the size is taken from them as such (0x82533668, before the colour).
        const rw::math::vpu::Vector2 lv2Size((lpPoly->Vertices[2] - lpPoly->Vertices[0]).GetVector());
        rw::math::vpu::Vector2 lv2Corner(lpPoly->Vertices[0].GetVector());
        lv2Corner.X() += static_cast<f32>(KI_ICE_MENU_SHIFT_X);
        lv2Corner.Y() += static_cast<f32>(KI_ICE_MENU_SHIFT_Y);
        const f32 lfInRed   = lpColour0->mV.x;
        const f32 lfInGreen = lpColour0->mV.y;
        const f32 lfInBlue  = lpColour0->mV.z;
        const f32 lfInAlpha = lpColour0->mV.w;
        const f32 lfRed   = rw::math::vpu::Max(0.0f, lfInRed);
        const f32 lfGreen = rw::math::vpu::Max(0.0f, lfInGreen);
        const f32 lfBlue  = rw::math::vpu::Max(0.0f, lfInBlue);
        const f32 lfAlpha = rw::math::vpu::Max(0.0f, lfInAlpha);

        CgsDev::DebugInterface lDebugInterface;
        const CgsDev::RGBA lColour(
            static_cast<u8>(ICEMath::FloatToUInt(rw::math::vpu::Min(255.0f, lfRed))),
            static_cast<u8>(ICEMath::FloatToUInt(rw::math::vpu::Min(255.0f, lfGreen))),
            static_cast<u8>(ICEMath::FloatToUInt(rw::math::vpu::Min(255.0f, lfBlue))),
            static_cast<u8>(ICEMath::FloatToUInt(rw::math::vpu::Min(255.0f, lfAlpha))));
        lDebugInterface.Get2dRender().Draw2DBox(lv2Corner, lv2Size, lColour);
    }

    // ------------------------------------------------------------------------
    // ------------------------------------------------------------------------
    // ScrPrintfArg @0x82533750  (the shared core; DWARF ICERender.cpp:331)
    // vsnprintf the varargs into a 256-byte stack buffer, then draw it as 2D debug
    // text at the menu-shifted position in the given colour.
    // ------------------------------------------------------------------------
    void ICERender::ScrPrintfArg(s32 liX, s32 liY, f32 lfSize, const Vector4* lpColour,
                                 const char* lpcFormat, va_list& lrArgs)
    {
        // The four colour lanes are read once and clamped before the text is formatted, as ARTIST does
        // (0x82533778..0x825337F0: lfs x4, fneg, fsel, kept in f28..f31 across Vsnprintf); the upper bound
        // and the byte packing follow after the DebugInterface is built (0x82533824..0x825338A8).
        const f32 lfInRed   = lpColour->mV.x;
        const f32 lfInGreen = lpColour->mV.y;
        const f32 lfInBlue  = lpColour->mV.z;
        const f32 lfInAlpha = lpColour->mV.w;
        const f32 lfRed   = rw::math::vpu::Max(0.0f, lfInRed);
        const f32 lfGreen = rw::math::vpu::Max(0.0f, lfInGreen);
        const f32 lfBlue  = rw::math::vpu::Max(0.0f, lfInBlue);
        const f32 lfAlpha = rw::math::vpu::Max(0.0f, lfInAlpha);
        const rw::math::vpu::Vector2 lv2Position(static_cast<f32>(liX + KI_ICE_MENU_SHIFT_X),
                                                 static_cast<f32>(liY + KI_ICE_MENU_SHIFT_Y));

        char lacBuffer[256];
        rw::core::stdc::Vsnprintf(lacBuffer, sizeof(lacBuffer), lpcFormat, lrArgs);

        CgsDev::DebugInterface lDebugInterface;
        const CgsDev::RGBA lColour(
            static_cast<u8>(ICEMath::FloatToUInt(rw::math::vpu::Min(255.0f, lfRed))),
            static_cast<u8>(ICEMath::FloatToUInt(rw::math::vpu::Min(255.0f, lfGreen))),
            static_cast<u8>(ICEMath::FloatToUInt(rw::math::vpu::Min(255.0f, lfBlue))),
            static_cast<u8>(ICEMath::FloatToUInt(rw::math::vpu::Min(255.0f, lfAlpha))));
        lDebugInterface.Get2dRender().Draw2DText(lacBuffer, lv2Position, lfSize, lColour);
    }

    // ------------------------------------------------------------------------
    // ScrPrintf @0x825343D0 (DWARF ICERender.cpp:276)
    // Vararg front end: white text (255,255,255,255), forward to the core.
    // ------------------------------------------------------------------------
    void ICERender::ScrPrintf(s32 liX, s32 liY, f32 lfSize, const char* lpcFormat, ...)
    {
        const Vector4 lWhite(255.0f, 255.0f, 255.0f, 255.0f);

        va_list lArgs;
        va_start(lArgs, lpcFormat);
        ScrPrintfArg(liX, liY, lfSize, &lWhite, lpcFormat, lArgs);
        va_end(lArgs);
    }

    // ------------------------------------------------------------------------
    // ScrPrintf @0x82534440 (DWARF ICERender.cpp:304, the colour overload)
    // ------------------------------------------------------------------------
    void ICERender::ScrPrintf(s32 liX, s32 liY, f32 lfSize, const Vector4* lpColour, const char* lpcFormat, ...)
    {
        va_list lArgs;
        va_start(lArgs, lpcFormat);
        ScrPrintfArg(liX, liY, lfSize, lpColour, lpcFormat, lArgs);
        va_end(lArgs);
    }

    // ------------------------------------------------------------------------
    // ScrShadowPrintf @0x825342E0 (DWARF ICERender.cpp:245)
    // Three passes: a black shadow at +1,+1 then -1,-1 (offset shadow at alpha 255,
    // RGB 0), then the white main text at (x,y). Matches the X360 (ScrPrintfArg x3:
    // first two with the dark colour at +/-(1,1), the third white at the true pos).
    // ------------------------------------------------------------------------
    void ICERender::ScrShadowPrintf(s32 liX, s32 liY, f32 lfSize, const char* lpcFormat, ...)
    {
        const Vector4 lWhite(255.0f, 255.0f, 255.0f, 255.0f);
        const Vector4 lShadow(0.0f, 0.0f, 0.0f, 255.0f);     // black, opaque (RGB 0, A 255)

        // One va_start serves all three passes (0x82534328: a single `stw` of the argument pointer;
        // ScrPrintfArg reads the list through a reference and formats a copy of it).
        va_list lArgs;
        va_start(lArgs, lpcFormat);
        ScrPrintfArg(liX + 1, liY + 1, lfSize, &lShadow, lpcFormat, lArgs);
        ScrPrintfArg(liX - 1, liY - 1, lfSize, &lShadow, lpcFormat, lArgs);
        ScrPrintfArg(liX, liY, lfSize, &lWhite, lpcFormat, lArgs);
        va_end(lArgs);
    }
}
