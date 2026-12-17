// ============================================================================
// b5-decomp/src/GameSource/World/AI/BrnAIDebugUtils.cpp
//
// BrnAI::BrnAIDebugUtils -- AI-section debug-draw helpers (the "Main AI" overlay's
// world-space visualisers). Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX.
//
// This TU bodies the section/portal/boundary-line debug-draw helpers:
//   DrawBoundryLine        0x82767608
//   DrawBoundryLineWithY   0x827674F8
//   DrawSectionHNGGeometry 0x827745C8
//   DrawPortalGeometry     0x827744C0
//   DrawAllSectionData     0x8277F8C8
// ============================================================================

#include "GameSource/World/AI/BrnAIDebugUtils.h"

#include "SharedClasses/AI/AISectionsResourceType.h"
#include "GameSource/World/AI/BrnAIPortal.h"
#include "GameSource/World/AI/BrnAIBoundaryLine.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "BrnCommonTypes.h"   // Vector3
#define CGS_ARTIST_FILE_AISECTIONSDATA_H "..\\..\\..\\SharedClasses\\AI/AISectionsData.h"

namespace BrnAI
{
namespace BrnAIDebugUtils
{
    // ---- Module-global highlight controls (DWARF BrnAIDebugUtils.cpp:28-29). ----
    u32  _guLineToHighlight  = 0;     // dword_8300D538
    bool _gbHighlightOneLine = false; // byte_8300D53C

    // DWARF BrnAIDebugUtils.cpp:33 (PS3 value 20.0; the AI unity's .rdata 0x820C4788). The quad
    // is twice it tall: both builds subtract the folded 40.0 (ARTIST 0x82767618 reads the global
    // literal 0x82004D0C, PS3 `a4 - 40.0`).
    const f32 KF_BLINE_HALF_HEIGHT = 20.0f;

    // ---- Mutable module colour / counter words (read as data, not immediates). ----
    // Modelled as raw u32 colour words -- the X360 reads/writes them with plain
    // lwz/stw + oris/clrlwi bit-ops, i.e. as the packed RGBA8 word (rw::RGBA::m_rgba),
    // not as a struct; the word is wrapped into an rw::RGBA at the draw call. Packing is
    // AARRGGBB, alpha in the top byte, corroborated by the highlight edits below (the
    // code clears the top byte and ORs 0xFF00/0x4600 into it -- an ALPHA edit).
    //
    // ⭐ 2026-09-06 CONSTANT AUDIT. These three were carried as flagged zeros under the
    // claim "actual RGBA8 values live in the shipped .data and are NOT present in the asm
    // immediates ... value NOT recoverable from this TU's asm". That was false in the way
    // that matters: they are not immediates, but they are not .bss either -- they are
    // PLAIN INITIALISED .data, so the values are readable straight out of the image and
    // there is no CRT writer thunk to chase. And 0 is not the identity element for a
    // colour word: 0x00000000 is alpha 0, so all three overlays drew FULLY TRANSPARENT.
    //   dword_82F303E0 image 0xFF0000FF (blue)    read @0x827745F8 -> r27, the highlight arm
    //   dword_82F303E4 image 0xFF00FF00 (green)   read @0x82774560 -> r5, DrawPortalGeometry's
    //                                             lColour argument to the boundary-line draw
    //   dword_82F303EC image 0xFFFF00FF (magenta) read @0x82774604 -> r27, the normal arm
    // The two genuinely-zero words below them (_guLineToHighlight, _guHNGWindowCounter)
    // are the .bss half of the same block and DO ship 0 -- that is the distinction the
    // old comment collapsed.
    u32  _guHNGColourHighlight = 0xFF0000FFu; // dword_82F303E0 (blue,    .data image word)
    u32  _guPortalColour       = 0xFF00FF00u; // dword_82F303E4 (green,   .data image word)
    u32  _guHNGColourNormal    = 0xFFFF00FFu; // dword_82F303EC (magenta, .data image word)
    u32  _guHNGWindowCounter   = 0;           // dword_8300DC70 (.bss; ships 0)

    // Number of HNG lines drawn per frame; the window cycles across the section's
    // mpaNoGoLines list on _guHNGWindowCounter. asm: li r28,0x7D0.
    static const s32 KI_HNG_LINES_PER_FRAME = 2000;

    // Alpha edits applied to the base colour word for the one-line highlight.
    static const u32 KU_HIGHLIGHT_ALPHA_MASK = 0xFF000000u; // oris 0xFF00
    static const u32 KU_HIGHLIGHT_DIM_ALPHA  = 0x46000000u; // oris 0x4600
    static const u32 KU_RGB_MASK             = 0x00FFFFFFu; // clrlwi ..,8

    // BrnAI::BrnAIDebugUtils::DrawBoundryLine @0x82767608.
    //
    // Draw a boundary line as a vertical quad at a single ground height lfY: the two top
    // vertices sit at lfY and the two bottom vertices sit at lfY - KF_BLINE_HALF_HEIGHT.
    // The X360 fills a 2-element top-Y array (both == lfY) and a 2-element bottom-Y array
    // (both == lfY - 40.0) and forwards them to DrawBoundryLineWithY (a4 = top, a5 = bottom).
    void DrawBoundryLine(CgsDev::Debug3DImmediateRender* lpRenderer,
                         const BoundaryLine* lpLine,
                         RGBA lColour,
                         f32 lfY)
    {
        // DWARF locals :522 lafTopY, :523 lafBottomY, :525 uint8_t luVertIndex.
        f32 lafTopY[2];
        f32 lafBottomY[2];
        for (u8 luVertIndex = 0; luVertIndex < 2; ++luVertIndex)
        {
            lafTopY[luVertIndex]    = lfY;
            lafBottomY[luVertIndex] = lfY - KF_BLINE_HALF_HEIGHT * 2.0f;
        }
        DrawBoundryLineWithY(lpRenderer, lpLine, lColour, lafTopY, lafBottomY);
    }

    // BrnAI::BrnAIDebugUtils::DrawBoundryLineWithY @0x827674F8.
    //
    // The core boundary-line draw: emit a single vertical quad spanning the boundary
    // line's two 2D endpoints, with a per-endpoint top height (lapfTopY[0..1]) and
    // bottom height (lapfBottomY[0..1]). The line's 2D endpoints map to the world
    // ground plane as (x, z); the Y arrays supply the world height (y). The four quad
    // corners handed to DrawQuad in winding order: top-start, top-end, bottom-end,
    // bottom-start.
    //
    // X360: the line is loaded whole as one 16-byte register (startX, startY, endX,
    // endY) and re-read lane-by-lane while building each corner: for endpoint i (0 =
    // start, 1 = end) the boundary X comes from lane 2*i and the boundary Y (world z)
    // from lane 2*i+1. Each Vector3's w lane is cleared to 0.
    void DrawBoundryLineWithY(CgsDev::Debug3DImmediateRender* lpRenderer,
                              const BoundaryLine* lpLine,
                              RGBA lColour,
                              const f32* lapfTopY,
                              const f32* lapfBottomY)
    {
        // The two boundary-line endpoints as (x, z) ground positions.
        const f32 lafX[2] = { lpLine->GetX(0), lpLine->GetX(1) };
        const f32 lafZ[2] = { lpLine->GetY(0), lpLine->GetY(1) };

        Vector3 laTop[2];
        Vector3 laBottom[2];
        for (u32 lu = 0; lu < 2; ++lu)
        {
            laTop[lu].mV.x = lafX[lu];
            laTop[lu].mV.y = lapfTopY[lu];
            laTop[lu].mV.z = lafZ[lu];
            laTop[lu].mV.w = 0.0f;

            laBottom[lu].mV.x = lafX[lu];
            laBottom[lu].mV.y = lapfBottomY[lu];
            laBottom[lu].mV.z = lafZ[lu];
            laBottom[lu].mV.w = 0.0f;
        }

        lpRenderer->DrawQuad(laTop[0], laTop[1], laBottom[1], laBottom[0], lColour);
    }

    // BrnAI::BrnAIDebugUtils::DrawSectionHNGGeometry @0x827745C8.
    void DrawSectionHNGGeometry(CgsDev::Debug3DImmediateRender* lpRender,
                                const AISection* lpSection, bool lbHighlightPlanes)
    {
        const s32 liNumHNGLines = lpSection->muNumNoGoLines;   // lhz 0x12(section) -- +18
        if (liNumHNGLines == 0)
        {
            return;
        }

        // Base colour word for this section's HNG lines (raw packed RGBA8; bit-twiddled below).
        u32 luColour = lbHighlightPlanes ? _guHNGColourHighlight : _guHNGColourNormal;

        // Window this frame: ceil(count / perFrame) chunks, cycled on the rolling counter.
        // The X360 signed divisions carry twllei/twlgei div-by-zero / INT_MIN traps; those
        // are compiler-emitted PPC traps with no observable behaviour and are not reproduced.
        const s32 liNumChunks   = (liNumHNGLines + (KI_HNG_LINES_PER_FRAME - 1)) / KI_HNG_LINES_PER_FRAME;
        const u32 luCounter     = _guHNGWindowCounter + 1;
        _guHNGWindowCounter     = luCounter;
        const s32 liWindowStart = KI_HNG_LINES_PER_FRAME * (static_cast<s32>(luCounter) % liNumChunks);

        s32 liWindowCount = KI_HNG_LINES_PER_FRAME;
        if ((liNumHNGLines - liWindowStart) <= KI_HNG_LINES_PER_FRAME)
        {
            liWindowCount = liNumHNGLines - liWindowStart;
        }

        if (liWindowCount <= 0)
        {
            return;
        }

        for (s32 liIndex = 0; liIndex < liWindowCount; ++liIndex)
        {
            const u32 luLine = static_cast<u32>(liIndex + liWindowStart);
            CGS_ASSERT_AT(luLine < lpSection->muNumNoGoLines, "luHNGLineIndex < muNumNoGoLines", CGS_ARTIST_FILE_AISECTIONSDATA_H, 894);

            const BoundaryLine* lpLine = &lpSection->mpaNoGoLines[luLine];   // *(+4) + 16*luLine

            // One-line highlight: the selected loop index becomes opaque, the rest dim. The
            // colour word is mutated in place (matching the X360 -- the mutation carries to
            // later lines).
            if (_gbHighlightOneLine)
            {
                if (static_cast<u32>(liIndex) == _guLineToHighlight)
                {
                    luColour |= KU_HIGHLIGHT_ALPHA_MASK;
                }
                else
                {
                    luColour = (luColour & KU_RGB_MASK) | KU_HIGHLIGHT_DIM_ALPHA;
                }
            }

            // Reference Y for the quad is the section's first portal's Y position. (The X360
            // builds a full (x,y,z,0) vector on the stack and consumes only lane 1 = Y.)
            const Portal* lpPortal = lpSection->GetPortal(0);
            const f32 lfPortalY = lpPortal->GetPositionY();

            // Wrap the packed word into an rw::RGBA (its sole field is the u32 word).
            RGBA lLineColour;
            lLineColour.m_rgba = luColour;
            DrawBoundryLine(lpRender, lpLine, lLineColour, lfPortalY);
        }
    }

    // BrnAI::BrnAIDebugUtils::DrawPortalGeometry @0x827744C0.
    //
    // Draw a portal's boundary lines: each drivable-gap line becomes a vertical quad
    // whose top edge sits at the portal's Y height and whose bottom edge sits
    // KF_BLINE_HALF_HEIGHT below it. The X360 assembles the portal's full (x, y, z, 0)
    // position on the stack but the quad build consumes only the Y lane; the reference Y
    // is taken from the portal position (lfs 4(portal)). The third DWARF bool arg is set
    // up by the caller but the body never reads it.
    void DrawPortalGeometry(CgsDev::Debug3DImmediateRender* lpRender,
                            const Portal* lpPortal,
                            bool /*lbDebugFlag*/)
    {
        const u32 luNumBoundaryLines = lpPortal->GetNumBoundryLines(); // lbz 0x12(portal)

        // Reference Y for every quad on this portal (lane 1 of the portal position).
        const f32 lfPortalY = lpPortal->GetPositionY();               // lfs 4(portal)

        if (luNumBoundaryLines == 0)
        {
            return;
        }

        const f32 lfBottomY = lfPortalY - KF_BLINE_HALF_HEIGHT * 2.0f; // fsubs f31, 40.0

        for (u32 lu = 0; lu < luNumBoundaryLines; ++lu)
        {
            // GetBoundaryLine folds the inlined bounds-assert
            // ("lu8BoundryIndex < mu8NumBoundaryLines") and returns &mpaBoundaryLines[lu].
            const BoundaryLine* lpLine = lpPortal->GetBoundaryLine(static_cast<u8>(lu));

            // Portal boundary-line colour word (mutable module word; read fresh each line).
            u32 luColour = _guPortalColour;

            // Per-endpoint top / bottom height arrays (both endpoints share this portal's Y).
            f32 lafTopY[2];
            f32 lafBottomY[2];
            for (u32 luv = 0; luv < 2; ++luv)
            {
                lafTopY[luv]    = lfPortalY;
                lafBottomY[luv] = lfBottomY;
            }

            RGBA lLineColour;
            lLineColour.m_rgba = luColour;
            DrawBoundryLineWithY(lpRender, lpLine, lLineColour, lafTopY, lafBottomY);
        }
    }

    // BrnAI::BrnAIDebugUtils::DrawAllSectionData @0x8277F8C8.
    //
    // Draw all debug geometry for one AI section: first the section's HNG (hard-no-go)
    // lines, then every portal's boundary-line quads. The bool is forwarded verbatim to
    // both helpers.
    void DrawAllSectionData(CgsDev::Debug3DImmediateRender* lpDisplay,
                            const AISection* lpSection,
                            bool lbPlayerSection)
    {
        const u8 lu8NumPortals = lpSection->mu8NumPortals;            // lbz 0x14(section)

        DrawSectionHNGGeometry(lpDisplay, lpSection, lbPlayerSection);

        for (u8 lu8PortalIndex = 0; lu8PortalIndex < lu8NumPortals; ++lu8PortalIndex)
        {
            // ARTIST 0x8277F908 uses the 20-byte stride and 0x8277F918 truncates the index.
            const Portal* lpPortal = &lpSection->mpaPortals[lu8PortalIndex];
            DrawPortalGeometry(lpDisplay, lpPortal, lbPlayerSection);
        }
    }
}
}

#undef CGS_ARTIST_FILE_AISECTIONSDATA_H
