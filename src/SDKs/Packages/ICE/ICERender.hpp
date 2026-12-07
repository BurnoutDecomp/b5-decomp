#ifndef SDKS_PACKAGES_ICE_ICERENDER_HPP
#define SDKS_PACKAGES_ICE_ICERENDER_HPP

#include "types.hpp"
#include <cstdarg>                              // va_list (ScrPrintfArg's forwarded args)
#include "SDKs/Packages/ICE/ICEMath.hpp"        // ICE::Vector4 / ICE::Matrix4 (param types)

// ============================================================================
// SDKs/Packages/ICE/ICERender.hpp
//
// ICE::ICERender -- the ICE camera-take system's debug-overlay drawing surface. DWARF
// (references/DecFIGS/dwarfdump/SDKs/Packages/ICE/ICERender.hpp:40) declares every draw as
// a MEMBER, and ARTIST agrees: each call site loads the editor's render context (the
// ICEController's ICERender at +0xF6C) into r3, and the bodies never read it, so the draws
// take `this` and the struct holds no data. The editor's 2D debug boxes and the on-screen
// formatted text are routed through the process-wide CgsDev debug-render subsystem
// (DebugInterface -> Get2dRender -> DebugRender::Draw2D{Box,Text}).
//
// **MINIMAL, X360-GATED.** The DecFIGS PS3 DWARF lists a wider surface -- screenshot control
// (StartScreenShot / IsScreenShotDone / ...), camera queries (IsWidescreen / IsCameraPaused),
// and the RenderPoly overloads that take a local-to-world matrix. Only the members the X360
// ARTIST ledger attests for this TU are declared here (RenderPoly(Poly*, 4 colours) and the
// two ScrPrintf overloads, ScrShadowPrintf, ScrPrintfArg).
//
// `Poly` is ICE's debug triangle/quad: four projected vertices the box-draw path
// reads (DWARF ICERender.hpp:35 -- Vector3 Vertices[4]).
// ============================================================================

namespace ICE
{
    // The debug poly the box-render path draws around (four screen-projected verts), DWARF
    // ICERender.hpp:35 (`Vector3 Vertices[4]`, :36). It has no user constructor: the unity DWARF
    // (_compile/BrnICEUnity.cpp:273) lists only the implicit `Poly()`, and the widgets that fill one in
    // (ICEWidgetIcon::Render 0x82534478 and the other quad builders) write its vertices lane by lane
    // (VecFloatRef assignments, as the unity DWARF lists them for the X / Y / Z lanes).
    // RenderPoly reads the first vertex (the box origin) + a derived extent.
    struct Poly
    {
        Vector3 Vertices[4];
    };

    struct ICERender
    {
        // DWARF ICERender.hpp:55. Format `lpcFormat` with the variadic args and draw the resulting
        // text at (liX, liY) at scale lfSize in WHITE (the ScrPrintfArg default colour).
        // The format param stays `const char*` (matches ICEFileHandler::FilePrintf;
        // /permissive- rejects passing a string literal to a `char*` vararg sink).
        void ScrPrintf(s32 liX, s32 liY, f32 lfSize, const char* lpcFormat, ...);

        // DWARF ICERender.hpp:62 (ARTIST 0x82534440, the unnamed export before the char* overload's
        // neighbour): the same text in a caller-supplied colour.
        void ScrPrintf(s32 liX, s32 liY, f32 lfSize, const Vector4* lpColour, const char* lpcFormat, ...);

        // DWARF ICERender.hpp:68. Two-pass shadowed text: a dark/offset shadow pass then the white main pass.
        void ScrShadowPrintf(s32 liX, s32 liY, f32 lfSize, const char* lpcFormat, ...);

        // DWARF ICERender.hpp:76. The shared core: vsnprintf the args into a stack buffer and draw it as 2D
        // debug text in `lpColour`. `lrArgs` is the caller's started va_list.
        void ScrPrintfArg(s32 liX, s32 liY, f32 lfSize, const Vector4* lpColour,
                          const char* lpcFormat, va_list& lrArgs);

        // DWARF ICERender.hpp:97 (the six-argument overload; ARTIST 0x82533578). Draw a 2D debug box around
        // `lpPoly` in colour0, offset by the ICE menu shift. The four colour pointers are the corner colours:
        // every X360 call site passes the same pointer in r5-r8, and the body reads colour0 (r5) only; r9 is
        // the matrix, which every call site loads as 0 (`li r9, 0` at 0x825345C4 in ICEWidgetIcon::Render) and
        // the body never reads.
        void RenderPoly(Poly* lpPoly, const Vector4* lpColour0, const Vector4* lpColour1,
                        const Vector4* lpColour2, const Vector4* lpColour3, Matrix4* lpLocalWorld);

        // DWARF ICERender.hpp:89, the four-colour overload: forwards to the six-argument one with no matrix.
        // ARTIST keeps no copy of it (the PS3 export holds a 16 B forwarder), the call sites load r9 = 0 and
        // branch to 0x82533578, so it is a header-inline member.
        void RenderPoly(Poly* lpPoly, const Vector4* lpColour0, const Vector4* lpColour1,
                        const Vector4* lpColour2, const Vector4* lpColour3)
        {
            RenderPoly(lpPoly, lpColour0, lpColour1, lpColour2, lpColour3, 0);
        }
    };
}

#endif // SDKS_PACKAGES_ICE_ICERENDER_HPP
