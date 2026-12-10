// ===================================================================================
// BrnGui::RoadSign  -- implementation
//   class:BrnGui::RoadSign
//
// DWARF (BrnCrashNavIconRenderer.h:48) declares RoadSign without a constructor, a copy
// constructor or an assignment operator: ARTIST's RoadSign::RoadSign(const RoadSign&)
// 0x8244BAD8 and RoadSign::operator=(const RoadSign&) 0x8244BBB8 are the compiler-generated
// member-wise copies, emitted by the units that copy a record (CrashNavIconRenderer's
// RenderRoadSigns / RenderRoadSign), so this file holds only RoadSignList::Construct.
// ===================================================================================
#include "GameSource/Gui/CustomRenderer/Renderers/BrnRoadSign.h"
#include "GameSource/Gui/CustomRenderer/Renderers/BrnCrashNavIconRenderer.h" // BrnGui::RoadSignList (the DWARF homes it on the renderer header)

namespace BrnGui
{
    // ===============================================================================
    // RoadSignList::Construct  @0x8244BC90 (BrnCrashNavIconRenderer.cpp:2822, DWARF)
    //
    // The 65-record AUTHORED road-sign table, written as the original wrote it: straight-line
    // member stores and `Set` calls on the list's own records (DWARF's call list for the
    // function is 520 calls, 65 x (2 x Vector4Template<float>::Set + 6 x
    // Vector2Template<float>::Set), no loop and no table). Statement order follows the PS3 line
    // table (BrnCrashNavIconRenderer.cpp:2824 + 15 * record: id, coords, pole, sign, text offsets,
    // size, text 0, font 0, individual offset 0, bounds 0, text 1, font 1, individual offset 1,
    // bounds 1). Every value was read from the ARTIST image (each statement cites the literal-pool
    // addresses its floats load from, the strings sit at the pointer targets), never typed from a printed decimal:
    //   * mvCoords.y is MONOTONICALLY NON-DECREASING across the records (469.3 .. 1517.0);
    //   * every mpcRoadId but one appears in the icon table this renderer matches against
    //     (KAPC_ROAD_IDS, BrnCrashNavIconRenderer_wK_01.cpp).
    // RECORD 26 ("392373" / "6th ST") HAS NO ICON SLOT, ON THE CONSOLE TOO: its road id is the
    // one of the 65 absent from the 64 live ids, so RenderRoadSign's id scan finds no match and
    // returns before drawing. This is authored data; do not substitute a nearby id.
    // ===============================================================================
    void RoadSignList::Construct()
    {
        maRoadSigns[0].mpcRoadId = "393756";
        maRoadSigns[0].mvCoords.Set(514.0f, 469.3f);   // 0x82056E08 0x82056E04
        maRoadSigns[0].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[0].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[0].mvTextOffset.Set(71.3f, -69.9f);   // 0x82056DD4 0x82056DCC
        maRoadSigns[0].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[0].mapcText[0] = "READ";
        maRoadSigns[0].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[0].mavIndividualTextOffsets[0].Set(-133.9f, -18.0f);   // 0x82056DC4 0x82054368
        maRoadSigns[0].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[0].mapcText[1] = "LN";
        maRoadSigns[0].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[0].mavIndividualTextOffsets[1].Set(8.5f, -17.0f);   // 0x82056DE0 0x82056DD8
        maRoadSigns[0].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[1].mpcRoadId = "393762";
        maRoadSigns[1].mvCoords.Set(1026.7f, 480.0f);   // 0x82056DC8 0x82056DC0
        maRoadSigns[1].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[1].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[1].mvTextOffset.Set(107.8f, -62.4f);   // 0x82056DA8 0x82056D98
        maRoadSigns[1].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[1].mapcText[0] = "N. ROUSE";
        maRoadSigns[1].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[1].mavIndividualTextOffsets[0].Set(-147.2f, -25.5f);   // 0x82056D8C 0x82056D7C
        maRoadSigns[1].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[1].mapcText[1] = "DR";
        maRoadSigns[1].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[1].mavIndividualTextOffsets[1].Set(19.6f, -24.5f);   // 0x82056D9C 0x82056D74
        maRoadSigns[1].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[2].mpcRoadId = "393760";
        maRoadSigns[2].mvCoords.Set(875.4f, 505.3f);   // 0x82056D94 0x82056D88
        maRoadSigns[2].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[2].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[2].mvTextOffset.Set(70.5f, -62.2f);   // 0x82056D64 0x82056D60
        maRoadSigns[2].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[2].mapcText[0] = "LEWIS";
        maRoadSigns[2].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[2].mavIndividualTextOffsets[0].Set(-125.6f, -25.5f);   // 0x82056D54 0x82056D7C
        maRoadSigns[2].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[2].mapcText[1] = "PASS";
        maRoadSigns[2].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[2].mavIndividualTextOffsets[1].Set(14.0f, -24.5f);   // 0x820271DC 0x82056D74
        maRoadSigns[2].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[3].mpcRoadId = "393860";
        maRoadSigns[3].mvCoords.Set(642.7f, 534.6f);   // 0x82056D34 0x82056D28
        maRoadSigns[3].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[3].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[3].mvTextOffset.Set(88.6f, -69.9f);   // 0x82056D18 0x82056DCC
        maRoadSigns[3].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[3].mapcText[0] = "NELSON";
        maRoadSigns[3].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[3].mavIndividualTextOffsets[0].Set(-135.0f, -18.0f);   // 0x82056D14 0x82054368
        maRoadSigns[3].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[3].mapcText[1] = "WAY";
        maRoadSigns[3].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[3].mavIndividualTextOffsets[1].Set(6.4f, -17.0f);   // 0x82056D10 0x82056DD8
        maRoadSigns[3].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[4].mpcRoadId = "394306";
        maRoadSigns[4].mvCoords.Set(261.5f, 584.6f);   // 0x82056D04 0x82056D30
        maRoadSigns[4].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[4].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[4].mvTextOffset.Set(126.6f, -69.9f);   // 0x82056D48 0x82056DCC
        maRoadSigns[4].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[4].mapcText[0] = "N. MOUNTAIN";
        maRoadSigns[4].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[4].mavIndividualTextOffsets[0].Set(-157.5f, -18.0f);   // 0x82056CF8 0x82054368
        maRoadSigns[4].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 177.7f, 38.0f);   // 0x82056CF4 0x82056DEC
        maRoadSigns[4].mapcText[1] = "DR";
        maRoadSigns[4].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[4].mavIndividualTextOffsets[1].Set(24.9f, -17.0f);   // 0x82056CF0 0x82056DD8
        maRoadSigns[4].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[5].mpcRoadId = "396228";
        maRoadSigns[5].mvCoords.Set(1173.4f, 600.6f);   // 0x82056CEC 0x82056CE8
        maRoadSigns[5].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[5].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[5].mvTextOffset.Set(137.6f, -61.3f);   // 0x82056CE0 0x82056CD4
        maRoadSigns[5].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[5].mapcText[0] = "W.CRAWFORD";
        maRoadSigns[5].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[5].mavIndividualTextOffsets[0].Set(-154.0f, -26.6f);   // 0x82056CCC 0x82056CBC
        maRoadSigns[5].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[5].mapcText[1] = "DR";
        maRoadSigns[5].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[5].mavIndividualTextOffsets[1].Set(13.0f, -24.4f);   // 0x820139EC 0x82056CD0
        maRoadSigns[5].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[6].mpcRoadId = "395600";
        maRoadSigns[6].mvCoords.Set(1367.6f, 621.0f);   // 0x82056CE4 0x82056CC0
        maRoadSigns[6].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[6].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[6].mvTextOffset.Set(83.3f, -62.5f);   // 0x82056CB8 0x82056CA8
        maRoadSigns[6].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[6].mapcText[0] = "NEWTON";
        maRoadSigns[6].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[6].mavIndividualTextOffsets[0].Set(-146.2f, -25.5f);   // 0x82056CA0 0x82056D7C
        maRoadSigns[6].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[6].mapcText[1] = "DR";
        maRoadSigns[6].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[6].mavIndividualTextOffsets[1].Set(19.1f, -24.5f);   // 0x82056C98 0x82056D74
        maRoadSigns[6].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[7].mpcRoadId = "396456";
        maRoadSigns[7].mvCoords.Set(1637.2f, 673.1f);   // 0x82056C84 0x82056C80
        maRoadSigns[7].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[7].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[7].mvTextOffset.Set(75.5f, -69.9f);   // 0x82056CA4 0x82056DCC
        maRoadSigns[7].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[7].mapcText[0] = "MOORE";
        maRoadSigns[7].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[7].mavIndividualTextOffsets[0].Set(-131.4f, -18.0f);   // 0x82056C9C 0x82054368
        maRoadSigns[7].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[7].mapcText[1] = "AV";
        maRoadSigns[7].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[7].mavIndividualTextOffsets[1].Set(8.8f, -17.0f);   // 0x82056C7C 0x82056DD8
        maRoadSigns[7].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[8].mpcRoadId = "535195";
        maRoadSigns[8].mvCoords.Set(509.9f, 682.0f);   // 0x82056C70 0x82056C64
        maRoadSigns[8].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[8].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[8].mvTextOffset.Set(82.5f, -69.8f);   // 0x82056C78 0x82056C60
        maRoadSigns[8].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[8].mapcText[0] = "CANNON";
        maRoadSigns[8].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[8].mavIndividualTextOffsets[0].Set(-129.6f, -18.0f);   // 0x82056C54 0x82054368
        maRoadSigns[8].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[8].mapcText[1] = "PASS";
        maRoadSigns[8].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[8].mavIndividualTextOffsets[1].Set(10.0f, -17.0f);   // 0x82004A20 0x82056DD8
        maRoadSigns[8].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[9].mpcRoadId = "396460";
        maRoadSigns[9].mvCoords.Set(1757.4f, 696.2f);   // 0x82056C48 0x82056C3C
        maRoadSigns[9].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[9].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[9].mvTextOffset.Set(95.7f, -69.8f);   // 0x82056C38 0x82056C60
        maRoadSigns[9].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[9].mapcText[0] = "HUDSON";
        maRoadSigns[9].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[9].mavIndividualTextOffsets[0].Set(-134.1f, -18.0f);   // 0x82056C34 0x82054368
        maRoadSigns[9].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[9].mapcText[1] = "AV";
        maRoadSigns[9].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[9].mavIndividualTextOffsets[1].Set(6.5f, -17.0f);   // 0x82054378 0x82056DD8
        maRoadSigns[9].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[10].mpcRoadId = "397601";
        maRoadSigns[10].mvCoords.Set(1366.9f, 698.3f);   // 0x82056C28 0x82056C24
        maRoadSigns[10].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[10].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[10].mvTextOffset.Set(129.4f, -69.9f);   // 0x82056C1C 0x82056DCC
        maRoadSigns[10].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[10].mapcText[0] = "E. CRAWFORD";
        maRoadSigns[10].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[10].mavIndividualTextOffsets[0].Set(-158.5f, -18.0f);   // 0x82056C08 0x82054368
        maRoadSigns[10].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 177.7f, 38.0f);   // 0x82056CF4 0x82056DEC
        maRoadSigns[10].mapcText[1] = "DR";
        maRoadSigns[10].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[10].mavIndividualTextOffsets[1].Set(24.9f, -17.0f);   // 0x82056CF0 0x82056DD8
        maRoadSigns[10].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[11].mpcRoadId = "396114";
        maRoadSigns[11].mvCoords.Set(1513.9f, 717.4f);   // 0x82056C20 0x82056C18
        maRoadSigns[11].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[11].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[11].mvTextOffset.Set(117.8f, -62.5f);   // 0x82056C0C 0x82056CA8
        maRoadSigns[11].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[11].mapcText[0] = "NAKAMURA";
        maRoadSigns[11].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[11].mavIndividualTextOffsets[0].Set(-145.7f, -25.5f);   // 0x82056C04 0x82056D7C
        maRoadSigns[11].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[11].mapcText[1] = "AV";
        maRoadSigns[11].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[11].mavIndividualTextOffsets[1].Set(21.1f, -24.5f);   // 0x82056BF4 0x82056D74
        maRoadSigns[11].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[12].mpcRoadId = "396188";
        maRoadSigns[12].mvCoords.Set(1694.1f, 731.0f);   // 0x82056BE8 0x82056BD4
        maRoadSigns[12].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[12].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[12].mvTextOffset.Set(96.5f, -62.2f);   // 0x82056BE4 0x82056D60
        maRoadSigns[12].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[12].mapcText[0] = "HAWLEY";
        maRoadSigns[12].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[12].mavIndividualTextOffsets[0].Set(-132.9f, -25.5f);   // 0x82056BD8 0x82056D7C
        maRoadSigns[12].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[12].mapcText[1] = "AV";
        maRoadSigns[12].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[12].mavIndividualTextOffsets[1].Set(7.8f, -24.5f);   // 0x82056BCC 0x82056D74
        maRoadSigns[12].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[13].mpcRoadId = "393900";
        maRoadSigns[13].mvCoords.Set(330.1f, 757.3f);   // 0x82056BD0 0x82056BBC
        maRoadSigns[13].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[13].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[13].mvTextOffset.Set(81.5f, -62.4f);   // 0x82056BC8 0x82056D98
        maRoadSigns[13].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[13].mapcText[0] = "UPHILL";
        maRoadSigns[13].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[13].mavIndividualTextOffsets[0].Set(-134.3f, -25.5f);   // 0x82056BB8 0x82056D7C
        maRoadSigns[13].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[13].mapcText[1] = "DR";
        maRoadSigns[13].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[13].mavIndividualTextOffsets[1].Set(2.7f, -24.5f);   // 0x82056BA4 0x82056D74
        maRoadSigns[13].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[14].mpcRoadId = "397702";
        maRoadSigns[14].mvCoords.Set(1824.6f, 759.3f);   // 0x82056BA0 0x82056B9C
        maRoadSigns[14].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[14].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[14].mvTextOffset.Set(75.9f, -69.8f);   // 0x82056B94 0x82056C60
        maRoadSigns[14].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[14].mapcText[0] = "I-88";
        maRoadSigns[14].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[14].mavIndividualTextOffsets[0].Set(-133.0f, -18.0f);   // 0x82056B90 0x82054368
        maRoadSigns[14].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[14].mapcText[1] = "SECTION 2";
        maRoadSigns[14].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[14].mavIndividualTextOffsets[1].Set(7.9f, -17.0f);   // 0x82056B84 0x82056DD8
        maRoadSigns[14].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[15].mpcRoadId = "396133";
        maRoadSigns[15].mvCoords.Set(1573.3f, 760.0f);   // 0x82056B98 0x82056B70
        maRoadSigns[15].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[15].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[15].mvTextOffset.Set(110.8f, -62.2f);   // 0x82056B74 0x82056D60
        maRoadSigns[15].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[15].mapcText[0] = "SULLIVAN";
        maRoadSigns[15].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[15].mavIndividualTextOffsets[0].Set(-146.7f, -25.5f);   // 0x82056B58 0x82056D7C
        maRoadSigns[15].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[15].mapcText[1] = "AV";
        maRoadSigns[15].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[15].mavIndividualTextOffsets[1].Set(20.1f, -24.5f);   // 0x82056B4C 0x82056D74
        maRoadSigns[15].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[16].mpcRoadId = "395952";
        maRoadSigns[16].mvCoords.Set(1433.4f, 760.5f);   // 0x82056B3C 0x82056B38
        maRoadSigns[16].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[16].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[16].mvTextOffset.Set(40.2f, -69.9f);   // 0x82056B30 0x82056DCC
        maRoadSigns[16].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[16].mapcText[0] = "9th";
        maRoadSigns[16].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[16].mavIndividualTextOffsets[0].Set(-133.6f, -18.0f);   // 0x82056B2C 0x82054368
        maRoadSigns[16].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[16].mapcText[1] = "ST";
        maRoadSigns[16].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[16].mavIndividualTextOffsets[1].Set(8.5f, -16.8f);   // 0x82056DE0 0x82056B28
        maRoadSigns[16].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[17].mpcRoadId = "394273";
        maRoadSigns[17].mvCoords.Set(970.0f, 799.3f);   // 0x82056B20 0x82056B24
        maRoadSigns[17].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[17].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[17].mvTextOffset.Set(67.5f, -70.1f);   // 0x82056B50 0x82056B0C
        maRoadSigns[17].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[17].mapcText[0] = "ROSS";
        maRoadSigns[17].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[17].mavIndividualTextOffsets[0].Set(-128.3f, -18.0f);   // 0x82056B08 0x82054368
        maRoadSigns[17].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[17].mapcText[1] = "DR";
        maRoadSigns[17].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[17].mavIndividualTextOffsets[1].Set(13.2f, -17.0f);   // 0x82056AFC 0x82056DD8
        maRoadSigns[17].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[18].mpcRoadId = "387078";
        maRoadSigns[18].mvCoords.Set(1791.1f, 806.0f);   // 0x82056AF8 0x82056AE8
        maRoadSigns[18].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[18].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[18].mvTextOffset.Set(133.0f, -62.4f);   // 0x82056AE4 0x82056D98
        maRoadSigns[18].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[18].mapcText[0] = "PATTERSON";
        maRoadSigns[18].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[18].mavIndividualTextOffsets[0].Set(-155.9f, -25.5f);   // 0x82056AE0 0x82056D7C
        maRoadSigns[18].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[18].mapcText[1] = "AV";
        maRoadSigns[18].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[18].mavIndividualTextOffsets[1].Set(11.8f, -24.5f);   // 0x82056AD8 0x82056D74
        maRoadSigns[18].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[19].mpcRoadId = "535196";
        maRoadSigns[19].mvCoords.Set(1147.7f, 826.7f);   // 0x82056AF4 0x82056ADC
        maRoadSigns[19].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[19].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[19].mvTextOffset.Set(101.8f, -69.8f);   // 0x82056AC4 0x82056C60
        maRoadSigns[19].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[19].mapcText[0] = "LAWRENCE";
        maRoadSigns[19].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[19].mavIndividualTextOffsets[0].Set(-141.7f, -18.0f);   // 0x82056AB0 0x82054368
        maRoadSigns[19].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 177.7f, 38.0f);   // 0x82056CF4 0x82056DEC
        maRoadSigns[19].mapcText[1] = "RD";
        maRoadSigns[19].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[19].mavIndividualTextOffsets[1].Set(40.6f, -15.0f);   // 0x82056AC8 0x82013FB4
        maRoadSigns[19].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[20].mpcRoadId = "395917";
        maRoadSigns[20].mvCoords.Set(1494.7f, 835.1f);   // 0x82056AB4 0x82056AAC
        maRoadSigns[20].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[20].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[20].mvTextOffset.Set(40.2f, -69.8f);   // 0x82056B30 0x82056C60
        maRoadSigns[20].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[20].mapcText[0] = "7th";
        maRoadSigns[20].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[20].mavIndividualTextOffsets[0].Set(-133.6f, -18.0f);   // 0x82056B2C 0x82054368
        maRoadSigns[20].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[20].mapcText[1] = "ST";
        maRoadSigns[20].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[20].mavIndividualTextOffsets[1].Set(8.5f, -16.9f);   // 0x82056DE0 0x82056A94
        maRoadSigns[20].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[21].mpcRoadId = "385737";
        maRoadSigns[21].mvCoords.Set(1942.9f, 845.1f);   // 0x82056A98 0x82056A7C
        maRoadSigns[21].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[21].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[21].mvTextOffset.Set(46.6f, -69.8f);   // 0x82056A90 0x82056C60
        maRoadSigns[21].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[21].mapcText[0] = "WATT";
        maRoadSigns[21].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[21].mavIndividualTextOffsets[0].Set(-132.1f, -18.0f);   // 0x82056A78 0x82054368
        maRoadSigns[21].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[21].mapcText[1] = "ST";
        maRoadSigns[21].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[21].mavIndividualTextOffsets[1].Set(7.3f, -16.9f);   // 0x82056A74 0x82056A94
        maRoadSigns[21].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[22].mpcRoadId = "392589";
        maRoadSigns[22].mvCoords.Set(1653.1f, 891.9f);   // 0x82056A70 0x82056A68
        maRoadSigns[22].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[22].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[22].mvTextOffset.Set(95.0f, -62.3f);   // 0x8200A030 0x82056A6C
        maRoadSigns[22].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[22].mapcText[0] = "PARADISE";
        maRoadSigns[22].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[22].mavIndividualTextOffsets[0].Set(-149.1f, -25.5f);   // 0x82056A50 0x82056D7C
        maRoadSigns[22].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[22].mapcText[1] = "AV";
        maRoadSigns[22].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[22].mavIndividualTextOffsets[1].Set(14.8f, -24.5f);   // 0x82056A40 0x82056D74
        maRoadSigns[22].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[23].mpcRoadId = "393198";
        maRoadSigns[23].mvCoords.Set(1469.0f, 898.2f);   // 0x82056A4C 0x82056A3C
        maRoadSigns[23].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[23].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[23].mvTextOffset.Set(118.8f, -62.4f);   // 0x82056A14 0x82056D98
        maRoadSigns[23].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[23].mapcText[0] = "HAMILTON";
        maRoadSigns[23].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[23].mavIndividualTextOffsets[0].Set(-147.4f, -25.5f);   // 0x82056A1C 0x82056D7C
        maRoadSigns[23].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[23].mapcText[1] = "AV";
        maRoadSigns[23].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[23].mavIndividualTextOffsets[1].Set(19.6f, -24.5f);   // 0x82056D9C 0x82056D74
        maRoadSigns[23].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[24].mpcRoadId = "561416";
        maRoadSigns[24].mvCoords.Set(880.4f, 900.1f);   // 0x82056A10 0x82056A18
        maRoadSigns[24].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[24].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[24].mvTextOffset.Set(87.5f, -62.2f);   // 0x82056A00 0x82056D60
        maRoadSigns[24].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[24].mapcText[0] = "E. LAKE";
        maRoadSigns[24].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[24].mavIndividualTextOffsets[0].Set(-127.9f, -25.5f);   // 0x820569F4 0x82056D7C
        maRoadSigns[24].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[24].mapcText[1] = "DR";
        maRoadSigns[24].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[24].mavIndividualTextOffsets[1].Set(11.8f, -24.5f);   // 0x82056AD8 0x82056D74
        maRoadSigns[24].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[25].mpcRoadId = "396988";
        maRoadSigns[25].mvCoords.Set(1860.3f, 906.0f);   // 0x820569FC 0x820569F8
        maRoadSigns[25].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[25].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[25].mvTextOffset.Set(109.3f, -62.5f);   // 0x82056A04 0x82056CA8
        maRoadSigns[25].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[25].mapcText[0] = "WEBSTER";
        maRoadSigns[25].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[25].mavIndividualTextOffsets[0].Set(-149.7f, -25.5f);   // 0x820569E8 0x82056D7C
        maRoadSigns[25].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[25].mapcText[1] = "AV";
        maRoadSigns[25].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[25].mavIndividualTextOffsets[1].Set(18.6f, -24.5f);   // 0x820569E4 0x82056D74
        maRoadSigns[25].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[26].mpcRoadId = "392373";
        maRoadSigns[26].mvCoords.Set(1591.8f, 931.6f);   // 0x820569E0 0x820569DC
        maRoadSigns[26].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[26].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[26].mvTextOffset.Set(40.2f, -69.8f);   // 0x82056B30 0x82056C60
        maRoadSigns[26].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[26].mapcText[0] = "6th";
        maRoadSigns[26].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[26].mavIndividualTextOffsets[0].Set(-131.6f, -18.0f);   // 0x820569D0 0x82054368
        maRoadSigns[26].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[26].mapcText[1] = "ST";
        maRoadSigns[26].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[26].mavIndividualTextOffsets[1].Set(10.5f, -16.9f);   // 0x820569C0 0x82056A94
        maRoadSigns[26].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[27].mpcRoadId = "387198";
        maRoadSigns[27].mvCoords.Set(1751.2f, 948.3f);   // 0x820569BC 0x820569B0
        maRoadSigns[27].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[27].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[27].mvTextOffset.Set(120.8f, -62.2f);   // 0x8205699C 0x82056D60
        maRoadSigns[27].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[27].mapcText[0] = "RIVERSIDE";
        maRoadSigns[27].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[27].mavIndividualTextOffsets[0].Set(-148.4f, -25.5f);   // 0x82056998 0x82056D7C
        maRoadSigns[27].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[27].mapcText[1] = "AV";
        maRoadSigns[27].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[27].mavIndividualTextOffsets[1].Set(18.8f, -24.5f);   // 0x8205698C 0x82056D74
        maRoadSigns[27].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[28].mpcRoadId = "394474";
        maRoadSigns[28].mvCoords.Set(1048.7f, 951.3f);   // 0x82056988 0x820569A0
        maRoadSigns[28].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[28].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[28].mvTextOffset.Set(64.6f, -69.9f);   // 0x82056980 0x82056DCC
        maRoadSigns[28].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[28].mapcText[0] = "RACK";
        maRoadSigns[28].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[28].mavIndividualTextOffsets[0].Set(-133.9f, -18.0f);   // 0x82056DC4 0x82054368
        maRoadSigns[28].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[28].mapcText[1] = "WAY";
        maRoadSigns[28].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[28].mavIndividualTextOffsets[1].Set(7.3f, -17.0f);   // 0x82056A74 0x82056DD8
        maRoadSigns[28].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[29].mpcRoadId = "383595";
        maRoadSigns[29].mvCoords.Set(1933.9f, 968.7f);   // 0x82056984 0x8205697C
        maRoadSigns[29].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[29].mvSignOffset.Set(59.9f, -72.3f);   // 0x82056970 0x8205696C
        maRoadSigns[29].mvTextOffset.Set(67.9f, -70.1f);   // 0x82056960 0x82056B0C
        maRoadSigns[29].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[29].mapcText[0] = "ANGUS";
        maRoadSigns[29].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[29].mavIndividualTextOffsets[0].Set(-133.1f, -18.0f);   // 0x8205695C 0x82054368
        maRoadSigns[29].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[29].mapcText[1] = "WHARF";
        maRoadSigns[29].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[29].mavIndividualTextOffsets[1].Set(8.3f, -16.9f);   // 0x82056950 0x82056A94
        maRoadSigns[29].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[30].mpcRoadId = "393911";
        maRoadSigns[30].mvCoords.Set(616.0f, 973.9f);   // 0x8205693C 0x82056938
        maRoadSigns[30].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[30].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[30].mvTextOffset.Set(85.0f, -62.2f);   // 0x8200A038 0x82056D60
        maRoadSigns[30].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[30].mapcText[0] = "CHUBB";
        maRoadSigns[30].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[30].mavIndividualTextOffsets[0].Set(-131.6f, -25.5f);   // 0x820569D0 0x82056D7C
        maRoadSigns[30].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[30].mapcText[1] = "LN";
        maRoadSigns[30].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[30].mavIndividualTextOffsets[1].Set(8.0f, -24.5f);   // 0x82004C88 0x82056D74
        maRoadSigns[30].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[31].mpcRoadId = "385860";
        maRoadSigns[31].mvCoords.Set(1837.8f, 985.4f);   // 0x82056934 0x82056928
        maRoadSigns[31].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[31].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[31].mvTextOffset.Set(40.2f, -69.8f);   // 0x82056B30 0x82056C60
        maRoadSigns[31].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[31].mapcText[0] = "4th";
        maRoadSigns[31].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[31].mavIndividualTextOffsets[0].Set(-130.4f, -18.0f);   // 0x82056914 0x82054368
        maRoadSigns[31].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[31].mapcText[1] = "ST";
        maRoadSigns[31].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[31].mavIndividualTextOffsets[1].Set(10.5f, -16.9f);   // 0x820569C0 0x82056A94
        maRoadSigns[31].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[32].mpcRoadId = "393062";
        maRoadSigns[32].mvCoords.Set(1497.7f, 989.0f);   // 0x82056910 0x82056918
        maRoadSigns[32].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[32].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[32].mvTextOffset.Set(76.2f, -62.6f);   // 0x820568F0 0x82056900
        maRoadSigns[32].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[32].mapcText[0] = "YOUNG";
        maRoadSigns[32].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[32].mavIndividualTextOffsets[0].Set(-135.0f, -25.5f);   // 0x82056D14 0x82056D7C
        maRoadSigns[32].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[32].mapcText[1] = "AV";
        maRoadSigns[32].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[32].mavIndividualTextOffsets[1].Set(5.4f, -24.5f);   // 0x820568EC 0x82056D74
        maRoadSigns[32].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[33].mpcRoadId = "392323";
        maRoadSigns[33].mvCoords.Set(1623.9f, 989.6f);   // 0x820568E4 0x820568FC
        maRoadSigns[33].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[33].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[33].mvTextOffset.Set(40.2f, -69.8f);   // 0x82056B30 0x82056C60
        maRoadSigns[33].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[33].mapcText[0] = "5th";
        maRoadSigns[33].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[33].mavIndividualTextOffsets[0].Set(-130.6f, -18.0f);   // 0x820568E0 0x82054368
        maRoadSigns[33].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[33].mapcText[1] = "ST";
        maRoadSigns[33].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[33].mavIndividualTextOffsets[1].Set(11.5f, -16.9f);   // 0x820568D8 0x82056A94
        maRoadSigns[33].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[34].mpcRoadId = "386215";
        maRoadSigns[34].mvCoords.Set(1382.9f, 1005.9f);   // 0x820568E8 0x820568D4
        maRoadSigns[34].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[34].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[34].mvTextOffset.Set(40.2f, -69.8f);   // 0x82056B30 0x82056C60
        maRoadSigns[34].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[34].mapcText[0] = "3rd";
        maRoadSigns[34].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[34].mavIndividualTextOffsets[0].Set(-132.1f, -18.0f);   // 0x82056A78 0x82054368
        maRoadSigns[34].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[34].mapcText[1] = "ST";
        maRoadSigns[34].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[34].mavIndividualTextOffsets[1].Set(9.5f, -16.9f);   // 0x820568C0 0x82056A94
        maRoadSigns[34].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[35].mpcRoadId = "397165";
        maRoadSigns[35].mvCoords.Set(1183.8f, 1016.5f);   // 0x820568A0 0x820568BC
        maRoadSigns[35].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[35].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[35].mvTextOffset.Set(75.9f, -69.8f);   // 0x82056B94 0x82056C60
        maRoadSigns[35].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[35].mapcText[0] = "I-88";
        maRoadSigns[35].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[35].mavIndividualTextOffsets[0].Set(-133.0f, -18.0f);   // 0x82056B90 0x82054368
        maRoadSigns[35].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[35].mapcText[1] = "SECTION 3";
        maRoadSigns[35].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[35].mavIndividualTextOffsets[1].Set(7.9f, -17.0f);   // 0x82056B84 0x82056DD8
        maRoadSigns[35].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[36].mpcRoadId = "394487";
        maRoadSigns[36].mvCoords.Set(336.7f, 1018.5f);   // 0x8205689C 0x82056890
        maRoadSigns[36].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[36].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[36].mvTextOffset.Set(110.8f, -62.2f);   // 0x82056B74 0x82056D60
        maRoadSigns[36].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[36].mapcText[0] = "SCHEMBRI";
        maRoadSigns[36].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[36].mavIndividualTextOffsets[0].Set(-147.9f, -25.5f);   // 0x8205688C 0x82056D7C
        maRoadSigns[36].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[36].mapcText[1] = "PASS";
        maRoadSigns[36].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[36].mavIndividualTextOffsets[1].Set(19.8f, -24.5f);   // 0x82056888 0x82056D74
        maRoadSigns[36].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[37].mpcRoadId = "505312";
        maRoadSigns[37].mvCoords.Set(1911.0f, 1044.7f);   // 0x820568A4 0x82056878
        maRoadSigns[37].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[37].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[37].mvTextOffset.Set(130.7f, -69.9f);   // 0x8205686C 0x82056DCC
        maRoadSigns[37].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[37].mapcText[0] = "ANDERSEN";
        maRoadSigns[37].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[37].mavIndividualTextOffsets[0].Set(-132.1f, -18.0f);   // 0x82056A78 0x82054368
        maRoadSigns[37].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[37].mapcText[1] = "ST";
        maRoadSigns[37].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[37].mavIndividualTextOffsets[1].Set(9.8f, -17.0f);   // 0x82056860 0x82056DD8
        maRoadSigns[37].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[38].mpcRoadId = "393166";
        maRoadSigns[38].mvCoords.Set(1629.3f, 1049.0f);   // 0x82056870 0x82056874
        maRoadSigns[38].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[38].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[38].mvTextOffset.Set(96.5f, -62.5f);   // 0x82056BE4 0x82056CA8
        maRoadSigns[38].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[38].mapcText[0] = "FRANKE";
        maRoadSigns[38].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[38].mavIndividualTextOffsets[0].Set(-136.6f, -25.5f);   // 0x82056850 0x82056D7C
        maRoadSigns[38].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[38].mapcText[1] = "AV";
        maRoadSigns[38].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[38].mavIndividualTextOffsets[1].Set(4.0f, -24.5f);   // 0x82004EF4 0x82056D74
        maRoadSigns[38].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[39].mpcRoadId = "506519";
        maRoadSigns[39].mvCoords.Set(1727.8f, 1063.4f);   // 0x82056838 0x82056844
        maRoadSigns[39].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[39].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[39].mvTextOffset.Set(72.2f, -70.0f);   // 0x82056834 0x82009D54
        maRoadSigns[39].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[39].mapcText[0] = "ROOT";
        maRoadSigns[39].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[39].mavIndividualTextOffsets[0].Set(-139.6f, -18.0f);   // 0x82056828 0x82054368
        maRoadSigns[39].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[39].mapcText[1] = "AV";
        maRoadSigns[39].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[39].mavIndividualTextOffsets[1].Set(2.5f, -17.0f);   // 0x82005548 0x82056DD8
        maRoadSigns[39].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[40].mpcRoadId = "506394";
        maRoadSigns[40].mvCoords.Set(1535.8f, 1097.8f);   // 0x82056824 0x82056818
        maRoadSigns[40].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[40].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[40].mvTextOffset.Set(80.4f, -70.0f);   // 0x82056814 0x82009D54
        maRoadSigns[40].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[40].mapcText[0] = "EVANS";
        maRoadSigns[40].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[40].mavIndividualTextOffsets[0].Set(-135.4f, -18.0f);   // 0x820567F8 0x82054368
        maRoadSigns[40].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[40].mapcText[1] = "BLVD";
        maRoadSigns[40].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[40].mavIndividualTextOffsets[1].Set(9.1f, -17.0f);   // 0x82056820 0x82056DD8
        maRoadSigns[40].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[41].mpcRoadId = "392532";
        maRoadSigns[41].mvCoords.Set(1625.0f, 1127.6f);   // 0x8205681C 0x820567EC
        maRoadSigns[41].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[41].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[41].mvTextOffset.Set(40.2f, -69.8f);   // 0x82056B30 0x82056C60
        maRoadSigns[41].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[41].mapcText[0] = "FRY";
        maRoadSigns[41].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[41].mavIndividualTextOffsets[0].Set(-133.6f, -18.0f);   // 0x82056B2C 0x82054368
        maRoadSigns[41].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[41].mapcText[1] = "AV";
        maRoadSigns[41].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[41].mavIndividualTextOffsets[1].Set(6.5f, -17.0f);   // 0x82054378 0x82056DD8
        maRoadSigns[41].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[42].mpcRoadId = "386734";
        maRoadSigns[42].mvCoords.Set(1447.4f, 1129.6f);   // 0x820567D4 0x820567D8
        maRoadSigns[42].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[42].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[42].mvTextOffset.Set(40.2f, -69.8f);   // 0x82056B30 0x82056C60
        maRoadSigns[42].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[42].mapcText[0] = "2nd";
        maRoadSigns[42].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[42].mavIndividualTextOffsets[0].Set(-134.9f, -18.0f);   // 0x820567D0 0x82054368
        maRoadSigns[42].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[42].mapcText[1] = "ST";
        maRoadSigns[42].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[42].mavIndividualTextOffsets[1].Set(6.5f, -16.9f);   // 0x82054378 0x82056A94
        maRoadSigns[42].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[43].mpcRoadId = "387153";
        maRoadSigns[43].mvCoords.Set(1822.2f, 1149.1f);   // 0x820567CC 0x820567C8
        maRoadSigns[43].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[43].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[43].mvTextOffset.Set(113.2f, -62.5f);   // 0x820567BC 0x82056CA8
        maRoadSigns[43].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[43].mapcText[0] = "GLANCEY";
        maRoadSigns[43].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[43].mavIndividualTextOffsets[0].Set(-149.8f, -25.5f);   // 0x820567B0 0x82056D7C
        maRoadSigns[43].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[43].mapcText[1] = "AV";
        maRoadSigns[43].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[43].mavIndividualTextOffsets[1].Set(19.2f, -24.5f);   // 0x820567AC 0x82056D74
        maRoadSigns[43].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[44].mpcRoadId = "561415";
        maRoadSigns[44].mvCoords.Set(653.9f, 1173.7f);   // 0x8205679C 0x820567A4
        maRoadSigns[44].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[44].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[44].mvTextOffset.Set(91.0f, -62.5f);   // 0x820567A0 0x82056CA8
        maRoadSigns[44].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[44].mapcText[0] = "W. LAKE";
        maRoadSigns[44].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[44].mavIndividualTextOffsets[0].Set(-133.9f, -25.5f);   // 0x82056DC4 0x82056D7C
        maRoadSigns[44].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[44].mapcText[1] = "DR";
        maRoadSigns[44].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[44].mavIndividualTextOffsets[1].Set(6.3f, -24.5f);   // 0x820567A8 0x82056D74
        maRoadSigns[44].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[45].mpcRoadId = "396742";
        maRoadSigns[45].mvCoords.Set(1310.8f, 1202.5f);   // 0x82056780 0x8205677C
        maRoadSigns[45].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[45].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[45].mvTextOffset.Set(141.0f, -62.5f);   // 0x82056774 0x82056CA8
        maRoadSigns[45].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[45].mapcText[0] = "HUBBARD";
        maRoadSigns[45].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[45].mavIndividualTextOffsets[0].Set(-160.6f, -25.5f);   // 0x82056770 0x82056D7C
        maRoadSigns[45].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 149.9f, 45.0f);   // 0x82056778 0x82009B80
        maRoadSigns[45].mapcText[1] = "AV";
        maRoadSigns[45].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[45].mavIndividualTextOffsets[1].Set(-5.5f, -24.5f);   // 0x8205676C 0x82056D74
        maRoadSigns[45].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[46].mpcRoadId = "393120";
        maRoadSigns[46].mvCoords.Set(1567.5f, 1207.5f);   // 0x82056758 0x82056754
        maRoadSigns[46].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[46].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[46].mvTextOffset.Set(47.7f, -70.0f);   // 0x8205674C 0x82009D54
        maRoadSigns[46].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[46].mapcText[0] = "KING";
        maRoadSigns[46].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[46].mavIndividualTextOffsets[0].Set(-133.5f, -18.0f);   // 0x82056744 0x82054368
        maRoadSigns[46].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[46].mapcText[1] = "AV";
        maRoadSigns[46].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[46].mavIndividualTextOffsets[1].Set(4.9f, -17.0f);   // 0x82056748 0x82056DD8
        maRoadSigns[46].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[47].mpcRoadId = "395490";
        maRoadSigns[47].mvCoords.Set(1135.2f, 1213.7f);   // 0x82056750 0x82056738
        maRoadSigns[47].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[47].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[47].mvTextOffset.Set(108.3f, -62.4f);   // 0x82056734 0x82056D98
        maRoadSigns[47].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[47].mapcText[0] = "S. ROUSE";
        maRoadSigns[47].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[47].mavIndividualTextOffsets[0].Set(-147.4f, -25.5f);   // 0x82056A1C 0x82056D7C
        maRoadSigns[47].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[47].mapcText[1] = "DR";
        maRoadSigns[47].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[47].mavIndividualTextOffsets[1].Set(19.3f, -24.5f);   // 0x8205671C 0x82056D74
        maRoadSigns[47].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[48].mpcRoadId = "390723";
        maRoadSigns[48].mvCoords.Set(1749.9f, 1221.4f);   // 0x82056718 0x82056708
        maRoadSigns[48].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[48].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[48].mvTextOffset.Set(40.2f, -69.7f);   // 0x82056B30 0x82056704
        maRoadSigns[48].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[48].mapcText[0] = "1st";
        maRoadSigns[48].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[48].mavIndividualTextOffsets[0].Set(-135.9f, -18.0f);   // 0x82056700 0x82054368
        maRoadSigns[48].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[48].mapcText[1] = "ST";
        maRoadSigns[48].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[48].mavIndividualTextOffsets[1].Set(6.5f, -17.0f);   // 0x82054378 0x82056DD8
        maRoadSigns[48].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[49].mpcRoadId = "397455";
        maRoadSigns[49].mvCoords.Set(1877.6f, 1227.7f);   // 0x820566F4 0x820566F0
        maRoadSigns[49].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[49].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[49].mvTextOffset.Set(75.9f, -69.8f);   // 0x82056B94 0x82056C60
        maRoadSigns[49].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[49].mapcText[0] = "I-88";
        maRoadSigns[49].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[49].mavIndividualTextOffsets[0].Set(-133.0f, -18.0f);   // 0x82056B90 0x82054368
        maRoadSigns[49].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[49].mapcText[1] = "SECTION 1";
        maRoadSigns[49].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[49].mavIndividualTextOffsets[1].Set(7.9f, -17.0f);   // 0x82056B84 0x82056DD8
        maRoadSigns[49].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[50].mpcRoadId = "395197";
        maRoadSigns[50].mvCoords.Set(435.3f, 1257.1f);   // 0x820566E4 0x820566D4
        maRoadSigns[50].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[50].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[50].mvTextOffset.Set(74.2f, -69.9f);   // 0x820566D0 0x82056DCC
        maRoadSigns[50].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[50].mapcText[0] = "LUCAS";
        maRoadSigns[50].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[50].mavIndividualTextOffsets[0].Set(-133.9f, -18.0f);   // 0x82056DC4 0x82054368
        maRoadSigns[50].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[50].mapcText[1] = "WAY";
        maRoadSigns[50].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[50].mavIndividualTextOffsets[1].Set(4.5f, -17.0f);   // 0x820139F0 0x82056DD8
        maRoadSigns[50].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[51].mpcRoadId = "397348";
        maRoadSigns[51].mvCoords.Set(1636.1f, 1261.8f);   // 0x820566CC 0x820566B0
        maRoadSigns[51].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[51].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[51].mvTextOffset.Set(96.0f, -62.4f);   // 0x820271F0 0x82056D98
        maRoadSigns[51].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[51].mapcText[0] = "HARBER";
        maRoadSigns[51].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[51].mavIndividualTextOffsets[0].Set(-132.9f, -25.5f);   // 0x82056BD8 0x82056D7C
        maRoadSigns[51].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[51].mapcText[1] = "ST";
        maRoadSigns[51].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[51].mavIndividualTextOffsets[1].Set(6.8f, -24.5f);   // 0x820566AC 0x82056D74
        maRoadSigns[51].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[52].mpcRoadId = "395656";
        maRoadSigns[52].mvCoords.Set(1153.2f, 1307.7f);   // 0x820566A8 0x82056694
        maRoadSigns[52].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[52].mvSignOffset.Set(31.6f, -72.0f);   // 0x82056B54 0x82056DDC
        maRoadSigns[52].mvTextOffset.Set(46.4f, -69.8f);   // 0x82056690 0x82056C60
        maRoadSigns[52].meSignSize = RoadSign::E_SIGNSIZE_SMALL;
        maRoadSigns[52].mapcText[0] = "HALL";
        maRoadSigns[52].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[52].mavIndividualTextOffsets[0].Set(-133.3f, -18.0f);   // 0x8205668C 0x82054368
        maRoadSigns[52].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[52].mapcText[1] = "AV";
        maRoadSigns[52].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[52].mavIndividualTextOffsets[1].Set(7.2f, -17.0f);   // 0x82056688 0x82056DD8
        maRoadSigns[52].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[53].mpcRoadId = "397409";
        maRoadSigns[53].mvCoords.Set(1524.3f, 1311.1f);   // 0x82056674 0x8205667C
        maRoadSigns[53].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[53].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[53].mvTextOffset.Set(141.0f, -62.5f);   // 0x82056774 0x82056CA8
        maRoadSigns[53].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[53].mapcText[0] = "MANNERS";
        maRoadSigns[53].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[53].mavIndividualTextOffsets[0].Set(-163.4f, -25.5f);   // 0x82056678 0x82056D7C
        maRoadSigns[53].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 149.9f, 45.0f);   // 0x82056778 0x82009B80
        maRoadSigns[53].mapcText[1] = "AV";
        maRoadSigns[53].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[53].mavIndividualTextOffsets[1].Set(-6.3f, -24.5f);   // 0x82056660 0x82056D74
        maRoadSigns[53].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[54].mpcRoadId = "396706";
        maRoadSigns[54].mvCoords.Set(1229.2f, 1344.4f);   // 0x82056658 0x8205664C
        maRoadSigns[54].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[54].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[54].mvTextOffset.Set(95.5f, -69.7f);   // 0x82056648 0x82056704
        maRoadSigns[54].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[54].mapcText[0] = "LAMBERT";
        maRoadSigns[54].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[54].mavIndividualTextOffsets[0].Set(-154.2f, -18.0f);   // 0x82056644 0x82054368
        maRoadSigns[54].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 177.7f, 38.0f);   // 0x82056CF4 0x82056DEC
        maRoadSigns[54].mapcText[1] = "PKWY";
        maRoadSigns[54].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[54].mavIndividualTextOffsets[1].Set(29.1f, -17.0f);   // 0x8205665C 0x82056DD8
        maRoadSigns[54].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[55].mpcRoadId = "394965";
        maRoadSigns[55].mvCoords.Set(495.8f, 1347.7f);   // 0x82056630 0x8205662C
        maRoadSigns[55].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[55].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[55].mvTextOffset.Set(66.7f, -69.8f);   // 0x82056628 0x82056C60
        maRoadSigns[55].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[55].mapcText[0] = "HANS";
        maRoadSigns[55].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[55].mavIndividualTextOffsets[0].Set(-132.1f, -18.0f);   // 0x82056A78 0x82054368
        maRoadSigns[55].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[55].mapcText[1] = "WAY";
        maRoadSigns[55].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[55].mavIndividualTextOffsets[1].Set(7.0f, -17.0f);   // 0x820054D0 0x82056DD8
        maRoadSigns[55].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[56].mpcRoadId = "561413";
        maRoadSigns[56].mvCoords.Set(826.0f, 1348.4f);   // 0x82056624 0x82056618
        maRoadSigns[56].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[56].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[56].mvTextOffset.Set(100.8f, -69.8f);   // 0x82056614 0x82056C60
        maRoadSigns[56].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[56].mapcText[0] = "GELDARD";
        maRoadSigns[56].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[56].mavIndividualTextOffsets[0].Set(-177.0f, -18.0f);   // 0x82056608 0x82054368
        maRoadSigns[56].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 177.7f, 38.0f);   // 0x82056CF4 0x82056DEC
        maRoadSigns[56].mapcText[1] = "DR";
        maRoadSigns[56].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[56].mavIndividualTextOffsets[1].Set(6.4f, -17.0f);   // 0x82056D10 0x82056DD8
        maRoadSigns[56].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[57].mpcRoadId = "392997";
        maRoadSigns[57].mvCoords.Set(1438.3f, 1367.8f);   // 0x820565EC 0x820565E8
        maRoadSigns[57].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[57].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[57].mvTextOffset.Set(95.0f, -62.4f);   // 0x8200A030 0x82056D98
        maRoadSigns[57].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[57].mapcText[0] = "WARREN";
        maRoadSigns[57].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[57].mavIndividualTextOffsets[0].Set(-132.4f, -25.5f);   // 0x820565E4 0x82056D7C
        maRoadSigns[57].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[57].mapcText[1] = "AV";
        maRoadSigns[57].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[57].mavIndividualTextOffsets[1].Set(7.3f, -24.5f);   // 0x82056A74 0x82056D74
        maRoadSigns[57].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[58].mpcRoadId = "396718";
        maRoadSigns[58].mvCoords.Set(1273.1f, 1403.1f);   // 0x820565E0 0x820565DC
        maRoadSigns[58].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[58].mvSignOffset.Set(51.6f, -72.0f);   // 0x82056DE4 0x82056DDC
        maRoadSigns[58].mvTextOffset.Set(72.7f, -69.8f);   // 0x820565D8 0x82056C60
        maRoadSigns[58].meSignSize = RoadSign::E_SIGNSIZE_MID_1;
        maRoadSigns[58].mapcText[0] = "PARR";
        maRoadSigns[58].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[58].mavIndividualTextOffsets[0].Set(-133.3f, -18.0f);   // 0x8205668C 0x82054368
        maRoadSigns[58].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[58].mapcText[1] = "AV";
        maRoadSigns[58].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[58].mavIndividualTextOffsets[1].Set(8.0f, -17.0f);   // 0x82004C88 0x82056DD8
        maRoadSigns[58].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[59].mpcRoadId = "397201";
        maRoadSigns[59].mvCoords.Set(1030.5f, 1415.7f);   // 0x820565BC 0x820565B8
        maRoadSigns[59].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[59].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[59].mvTextOffset.Set(75.9f, -69.8f);   // 0x82056B94 0x82056C60
        maRoadSigns[59].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[59].mapcText[0] = "I-88";
        maRoadSigns[59].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[59].mavIndividualTextOffsets[0].Set(-133.0f, -18.0f);   // 0x82056B90 0x82054368
        maRoadSigns[59].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[59].mapcText[1] = "SECTION 4";
        maRoadSigns[59].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[59].mavIndividualTextOffsets[1].Set(7.9f, -17.0f);   // 0x82056B84 0x82056DD8
        maRoadSigns[59].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[60].mpcRoadId = "561121";
        maRoadSigns[60].mvCoords.Set(782.5f, 1416.8f);   // 0x82056598 0x82056594
        maRoadSigns[60].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[60].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[60].mvTextOffset.Set(80.0f, -69.7f);   // 0x82004A18 0x82056704
        maRoadSigns[60].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[60].mapcText[0] = "CASEY";
        maRoadSigns[60].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[60].mavIndividualTextOffsets[0].Set(-133.9f, -19.0f);   // 0x82056DC4 0x82056590
        maRoadSigns[60].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[60].mapcText[1] = "PASS";
        maRoadSigns[60].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[60].mavIndividualTextOffsets[1].Set(8.3f, -16.0f);   // 0x82056950 0x8205657C
        maRoadSigns[60].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[61].mpcRoadId = "392688";
        maRoadSigns[61].mvCoords.Set(1401.8f, 1429.7f);   // 0x82056580 0x82056578
        maRoadSigns[61].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[61].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[61].mvTextOffset.Set(113.3f, -62.2f);   // 0x8205656C 0x82056D60
        maRoadSigns[61].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[61].mapcText[0] = "SHEPHERD";
        maRoadSigns[61].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[61].mavIndividualTextOffsets[0].Set(-143.2f, -25.5f);   // 0x82056568 0x82056D7C
        maRoadSigns[61].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 161.0f, 38.0f);   // 0x82056DA0 0x82056DEC
        maRoadSigns[61].mapcText[1] = "AV";
        maRoadSigns[61].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[61].mavIndividualTextOffsets[1].Set(23.6f, -24.5f);   // 0x82056560 0x82056D74
        maRoadSigns[61].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[62].mpcRoadId = "392684";
        maRoadSigns[62].mvCoords.Set(1355.1f, 1484.3f);   // 0x82056558 0x8205655C
        maRoadSigns[62].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[62].mvSignOffset.Set(61.6f, -72.0f);   // 0x82056D78 0x82056DDC
        maRoadSigns[62].mvTextOffset.Set(100.0f, -62.2f);   // 0x820049E0 0x82056D60
        maRoadSigns[62].meSignSize = RoadSign::E_SIGNSIZE_MID_2;
        maRoadSigns[62].mapcText[0] = "GABRIEL";
        maRoadSigns[62].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[62].mavIndividualTextOffsets[0].Set(-133.1f, -25.5f);   // 0x8205695C 0x82056D7C
        maRoadSigns[62].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 135.3f, 38.0f);   // 0x82056DF4 0x82056DEC
        maRoadSigns[62].mapcText[1] = "AV";
        maRoadSigns[62].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[62].mavIndividualTextOffsets[1].Set(4.3f, -24.5f);   // 0x82056564 0x82056D74
        maRoadSigns[62].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 51.9f);   // 0x82056DD0 0x82056DA4
        maRoadSigns[63].mpcRoadId = "394853";
        maRoadSigns[63].mvCoords.Set(480.5f, 1487.0f);   // 0x8205653C 0x8205652C
        maRoadSigns[63].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[63].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[63].mvTextOffset.Set(126.6f, -69.9f);   // 0x82056D48 0x82056DCC
        maRoadSigns[63].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[63].mapcText[0] = "S. MOUNTAIN";
        maRoadSigns[63].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[63].mavIndividualTextOffsets[0].Set(-156.9f, -18.0f);   // 0x82056524 0x82054368
        maRoadSigns[63].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 177.7f, 38.0f);   // 0x82056CF4 0x82056DEC
        maRoadSigns[63].mapcText[1] = "DR";
        maRoadSigns[63].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[63].mavIndividualTextOffsets[1].Set(25.4f, -17.0f);   // 0x82056538 0x82056DD8
        maRoadSigns[63].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
        maRoadSigns[64].mpcRoadId = "397134";
        maRoadSigns[64].mvCoords.Set(1216.5f, 1517.0f);   // 0x82056528 0x82056514
        maRoadSigns[64].mvPoleOffset.Set(15.3f, -50.2f);   // 0x82056DF0 0x82056DE8
        maRoadSigns[64].mvSignOffset.Set(81.6f, -72.0f);   // 0x82056DB4 0x82056DDC
        maRoadSigns[64].mvTextOffset.Set(92.8f, -69.8f);   // 0x82056510 0x82056C60
        maRoadSigns[64].meSignSize = RoadSign::E_SIGNSIZE_LARGE;
        maRoadSigns[64].mapcText[0] = "SOUTH BAY";
        maRoadSigns[64].mafFontSize[0] = 30.0f;   // 0x82004F5C
        maRoadSigns[64].mavIndividualTextOffsets[0].Set(-150.2f, -18.0f);   // 0x8205650C 0x82054368
        maRoadSigns[64].mavTextBoxBounds[0].Set(-2.0f, -2.0f, 177.7f, 38.0f);   // 0x82056CF4 0x82056DEC
        maRoadSigns[64].mapcText[1] = "EXPWY";
        maRoadSigns[64].mafFontSize[1] = 20.0f;   // 0x820054CC
        maRoadSigns[64].mavIndividualTextOffsets[1].Set(32.1f, -17.0f);   // 0x820564F4 0x82056DD8
        maRoadSigns[64].mavTextBoxBounds[1].Set(-2.0f, -2.0f, 122.1f, 32.0f);   // 0x82056DD0 0x82013FA8
    }
}
