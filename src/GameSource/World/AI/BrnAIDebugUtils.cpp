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

    // DWARF BrnAIDebugUtils.cpp, in declaration order; the words are ARTIST's .data 0x82F303E0..0x82F303F8 (packed ABGR),
    // read from storage at each use.
    const RGBA KU_RED_COLOUR(255, 0, 0, 255);         // 0x82F303E0
    const RGBA KU_GREEN_COLOUR(0, 255, 0, 255);       // 0x82F303E4
    const RGBA KU_BLUE_COLOUR(0, 0, 255, 255);        // 0x82F303E8
    const RGBA KU_PURPLE_COLOUR(255, 0, 255, 255);    // 0x82F303EC
    const RGBA KU_ORANGE_COLOUR(255, 100, 0, 255);    // 0x82F303F0
    const RGBA KU_YELLOW_COLOUR(255, 255, 0, 255);    // 0x82F303F4
    const RGBA KU_BROWN_COLOUR(91, 35, 11, 255);      // 0x82F303F8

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

    // BrnAI::BrnAIDebugUtils::DrawBoundryLineWithY @0x827674F8 (DWARF :485).
    // One vertical quad over the line's two endpoints, with a top and a bottom height for each.
    void DrawBoundryLineWithY(CgsDev::Debug3DImmediateRender* lpDisplay,
                              const BoundaryLine* lpBoundryLine,
                              RGBA luColour,
                              f32* lpafTopY,
                              f32* lpafBottomY)
    {
        Vector3 laTopEdge[2];                                                              // DWARF :487
        Vector3 laBottomEdge[2];                                                           // DWARF :488

        for (u8 luVertIndex = 0; luVertIndex < 2; luVertIndex++)                           // DWARF :490
        {
            laTopEdge[luVertIndex].Set(lpBoundryLine->GetX(luVertIndex), lpafTopY[luVertIndex], lpBoundryLine->GetY(luVertIndex));         // PS3 :497
            laBottomEdge[luVertIndex].Set(lpBoundryLine->GetX(luVertIndex), lpafBottomY[luVertIndex], lpBoundryLine->GetY(luVertIndex));   // :501
        }

        lpDisplay->DrawQuad(laTopEdge[0], laTopEdge[1], laBottomEdge[1], laBottomEdge[0], luColour);   // :504
    }

    // BrnAI::BrnAIDebugUtils::DrawSectionHNGGeometry @0x827745C8 (DWARF :114).
    // The section's hard-no-go lines, at most 2000 a frame, in turn.
    void DrawSectionHNGGeometry(CgsDev::Debug3DImmediateRender* lpDisplay,
                                const AISection* lpSection,
                                bool lbPlayerSection)
    {
        u16  luHNGLineIndex;                                                               // DWARF :116
        s32  liNumHNGLines = lpSection->GetHNGLineCount();                                 // DWARF :117
        RGBA lColour;                                                                      // DWARF :118

        if (liNumHNGLines == 0)                                                            // PS3 :120
        {
            return;
        }

        if (lbPlayerSection)                                                               // :126
        {
            lColour = KU_RED_COLOUR;
        }
        else
        {
            lColour = KU_PURPLE_COLOUR;
        }

        static s32 liFrame = 0;                                                            // DWARF :136, ARTIST .bss 0x8300DC70
        const s32  liNumLinesToDrawPerFrame = 2000;                                        // DWARF :137
        liFrame++;
        s32 liNumGroupsToDraw        = (liNumHNGLines + liNumLinesToDrawPerFrame - 1) / liNumLinesToDrawPerFrame;   // DWARF :139
        s32 liGroupToDrawThisFrame   = liFrame % liNumGroupsToDraw;                        // DWARF :140
        s32 liGroupToDrawOffset      = liGroupToDrawThisFrame * liNumLinesToDrawPerFrame;  // DWARF :141
        s32 liNumLinesToDrawThisFrame = rw::math::vpu::Min<s32>(liNumLinesToDrawPerFrame, liNumHNGLines - liGroupToDrawOffset);   // DWARF :142

        for (luHNGLineIndex = 0; luHNGLineIndex < liNumLinesToDrawThisFrame; luHNGLineIndex++)   // :143
        {
            const BoundaryLine* lpLine = lpSection->GetHNGLine(static_cast<u16>(luHNGLineIndex + liGroupToDrawOffset));   // DWARF :145

            if (_gbHighlightOneLine)                                                       // :147
            {
                if (luHNGLineIndex == _guLineToHighlight)                                  // :149
                {
                    lColour.SetAlpha(255);
                }
                else
                {
                    lColour.SetAlpha(70);
                }
            }

            f32 lfY = lpSection->GetPortal(0)->GetPosition().GetY();                       // DWARF :210
            DrawBoundryLine(lpDisplay, lpLine, lColour, lfY);                              // :211
        }
    }

    // BrnAI::BrnAIDebugUtils::DrawPortalGeometry @0x827744C0 (DWARF :88). lbPlayerSection is not read.
    void DrawPortalGeometry(CgsDev::Debug3DImmediateRender* lpDisplay,
                            const Portal* lpPortal,
                            bool /*lbPlayerSection*/)
    {
        f32 lfY = lpPortal->GetPosition().GetY();                                          // DWARF :90
        u8  lu8NumBoundryLines = lpPortal->GetNumBoundryLines();                           // DWARF :91

        for (u8 lu8BoundryLineIndex = 0; lu8BoundryLineIndex < lu8NumBoundryLines; lu8BoundryLineIndex++)   // DWARF :92
        {
            const BoundaryLine* lpLine = lpPortal->GetBoundaryLine(lu8BoundryLineIndex);   // DWARF :96
            DrawBoundryLine(lpDisplay, lpLine, KU_GREEN_COLOUR, lfY);                      // PS3 :98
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
