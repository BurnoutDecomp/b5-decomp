// ICE menu construction and refresh. The per-state content tables are separate
// from the menu styles and startup geometry.

#include "SDKs/Packages/ICE/ICEController.hpp"                 // ICE::ICEController layout + widget members
#include "SDKs/Packages/ICE/ICEAuthor.hpp"                     // ICE::ICEAuthor (the take-authoring base)
#include "SDKs/Packages/ICE/ICEData.hpp"                       // ICE::ICETake value/interval queries
#include "SDKs/Packages/ICE/ICEDataEnums.hpp"                  // ICE::ICEElementDescriptions[] (the element schema)
#include "SDKs/Packages/ICE/ICEMemory.hpp"                     // ICE::ICEMemory::GetMemory / FreeMemory
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetMenu.hpp"       // ICE::ICEWidgetMenu (the seven menu widgets)
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetMenuItem.hpp"   // ICE::ICEWidgetMenuItem (the menu rows / cells)
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetTimeBar.hpp"    // ICE::ICEWidgetTimeBar (the two time bars)
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetInfoList.hpp"   // ICE::ICEWidgetInfoList (the read-out list)
#include "SDKs/Packages/ICE/ICEWidget/ICEWidgetIcon.hpp"       // ICE::ICEWidgetIcon (the icon-menu cell)
#include "GameShared/GameClasses/Core/CgsAssert.h"             // CGS_ASSERT
#include "rw/core/stdc/stdc.h"                                 // rw::core::stdc string wrappers

namespace ICE
{

// ---------------------------------------------------------------------------
// File-local constants + placeholder menu-content tables (owned by THIS group).
// ---------------------------------------------------------------------------

// The per-widget menu-style index ConstructMenus seeds each widget with (the key into
// ICEWidgetMenu's per-style geometry tables). Each is a per-widget inline immediate in
// the Construct calls, recovered per slot:
//   mpMenuMain (0xF80) -> 0, mpMenuIntervalMain (0xF84) -> 1, mpMenuCopy (0xF88) -> 2,
//   mpMenuCommit (0xF8C) -> 3, mpMenuAssembly (0xF90) -> 4, mpMenuCancel (0xF94) -> 5,
//   mpMenuIcon (0xF98) -> 6.
static const s32 KI_ICE_MENU_STYLE_MAIN          = 0;   // 0xF80
static const s32 KI_ICE_MENU_STYLE_INTERVAL_MAIN = 1;   // 0xF84
static const s32 KI_ICE_MENU_STYLE_COPY          = 2;   // 0xF88
static const s32 KI_ICE_MENU_STYLE_COMMIT        = 3;   // 0xF8C
static const s32 KI_ICE_MENU_STYLE_ASSEMBLY      = 4;   // 0xF90
static const s32 KI_ICE_MENU_STYLE_CANCEL        = 5;   // 0xF94
static const s32 KI_ICE_MENU_STYLE_ICON          = 6;   // 0xF98

// ARTIST 825320C8/825320EC seed r7 after the three float arguments.
static const u8  KU_ICE_TIMEBAR_FLAG_MAIN = 0;
static const u8  KU_ICE_TIMEBAR_FLAG_2    = 1;

// The logo's start, after the bubble's limits (ICEControllerInput.cpp). PROVISIONAL NAMES: no DWARF/PS3/SDK name found.
static const f32 KF_ICE_LOGO_X = 600.0f;   // 0x8207ACC4
static const f32 KF_ICE_LOGO_Y = -85.0f;   // 0x8207ACC8

// Four positions computed from that origin at start-up: ARTIST's _cinit slots 0x82CD1120..0x82CD112C, just before
// BAR_OUTLINE_DEFAULT_COLOR (initialisers 0x82C571D0 / E8 / 0x82C57208 / 28, .bss 0x82FB6710 / 6438 / 6910 / 643C). No function
// reads the first pair; ConstructMenus reads the second.
// PROVISIONAL NAMES: no DWARF/PS3/SDK name found.
static const f32 KF_ICE_TIMEBAR2_X    = KF_ICE_TIMEBAR_X;
static const f32 KF_ICE_TIMEBAR2_Y    = KF_ICE_TIMEBAR_Y + 32.0f;    // 0x8207ACE0
static const f32 KF_ICE_COLORPICKER_X = KF_ICE_TIMEBAR_X + 500.0f;   // 0x8207AB8C
static const f32 KF_ICE_COLORPICKER_Y = KF_ICE_TIMEBAR_Y - 60.0f;    // 0x82004C6C

// The menu-string clamp diagnostic KPC_ICE_MENU_TOO_LONG (ICEWidgetMenu.hpp): RefreshMenu substitutes it for any candidate
// label whose length exceeds the cell stride (kept faithful to the body's guard).

// ---------------------------------------------------------------------------
// ConstructMenus
//
// Allocate the editor's seven menu widgets from the ICE memory manager and build
// each with its per-widget style and origin (mpMenuIntervalMain + mpMenuCopy
// share one origin; mpMenuMain + mpMenuAssembly share another), build the two
// embedded time bars (trailing flag 0 then 1), then seed the logo / wide-screen-marker
// / info-list geometry the editor HUD draws.
//
// Each widget is heap-allocated through the ICE memory manager's edit heap
// (mpMenuC->GetMemory(64)) and then Construct()ed in place. The committed widget
// Construct takes the edit-heap pointer + a style index (the per-style geometry key) +
// the screen origin.
// ---------------------------------------------------------------------------
void ICEController::ConstructMenus()
{
    // The seven menu widgets, allocated from the ICE memory manager's edit heap and
    // built in place, in the order the body constructs them: interval-main (0xF84),
    // copy (0xF88), main (0xF80), assembly (0xF90), commit (0xF8C), cancel (0xF94),
    // icon (0xF98). Each call threads mpMenuC + the per-widget style index + the
    // screen origin. mpMenuIntervalMain + mpMenuCopy share PAIR_A; mpMenuMain
    // + mpMenuAssembly share PAIR_B.
    mpMenuIntervalMain = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuIntervalMain->Construct(mpMenuC, KI_ICE_MENU_STYLE_INTERVAL_MAIN, 150.0f, 195.0f);

    mpMenuCopy = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuCopy->Construct(mpMenuC, KI_ICE_MENU_STYLE_COPY, 150.0f, 195.0f);

    // The copy menu opens to the right of the interval menu, 25 (0x82004FD8) below its top.
    const f32 lfY = mpMenuIntervalMain->mfY + 25.0f;
    ICEWidgetMenu* lpMenu = mpMenuCopy;
    lpMenu->mfX = mpMenuIntervalMain->GetWidth() + mpMenuIntervalMain->mfX;
    lpMenu->mfY = lfY;

    mpMenuMain = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuMain->Construct(mpMenuC, KI_ICE_MENU_STYLE_MAIN, 130.0f, 235.0f);

    mpMenuAssembly = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuAssembly->Construct(mpMenuC, KI_ICE_MENU_STYLE_ASSEMBLY, 130.0f, 235.0f);

    mpMenuCommit = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuCommit->Construct(mpMenuC, KI_ICE_MENU_STYLE_COMMIT,
                            220.0f, 130.0f);   // 0x82013FB8, 0x8200544C

    mpMenuCancel = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuCancel->Construct(mpMenuC, KI_ICE_MENU_STYLE_CANCEL, 32.0f, 32.0f);

    mpMenuIcon = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuIcon->Construct(mpMenuC, KI_ICE_MENU_STYLE_ICON, 50.0f, 10.0f);

    // The two embedded time bars (built in place, NOT heap-allocated -- they live by
    // value inside the controller). The main bar takes the fixed HUD origin + start;
    // the second bar is offset +32 vertically below it. The trailing Construct flag is
    // 0 for the main bar and 1 for the second bar (the recovered per-bar immediate).
    // The trailing byte occupies r7 after the three float arguments (ARTIST
    // 825320C8 and 825320EC); there are no intervening integer arguments.
    const f32 lfBarX = KF_ICE_TIMEBAR_X;
    const f32 lfBarY = KF_ICE_TIMEBAR_Y;
    mTimeBar.Construct(lfBarX, lfBarY, 560.0f,
                       KU_ICE_TIMEBAR_FLAG_MAIN);
    mTimeBar2.Construct(lfBarX, lfBarY + 32.0f,
                        560.0f, KU_ICE_TIMEBAR_FLAG_2);

    // ARTIST 82532108/1C/20 initializes the info-list fields.
    mInfoList.mfFirstLineY = lfBarY - 25.0f;
    mInfoList.miItemCount = 0;
    mInfoList.mfX = lfBarX + 415.0f;

    // ARTIST 82532124..8253216C: the contained color picker at7144.
    mColorPicker.Construct(KF_ICE_COLORPICKER_X, KF_ICE_COLORPICKER_Y, 50.0f);   // 50: 8207AC98

    // ARTIST 82532170-AC constructs the four-float HUD rectangle.
    mfHudRectX = 0.0f;
    mfHudRectY = 0.0f;
    mfHudRectWidth = 0.0f;
    mfHudRectHeight = 0.0f;
    mfHudRectX = lfBarX + 2.0f;
    mfHudRectY = lfBarY - 34.0f;
    mfHudRectWidth = 28.0f;
    mfHudRectHeight = 28.0f;

    // ARTIST 825321B0..B8 starts the logo at its fixed origin and phase.
    mLogo.miTimer = 0;
    mLogo.mfX = KF_ICE_LOGO_X;
    mLogo.mfY = KF_ICE_LOGO_Y;
}

// ---------------------------------------------------------------------------
// RefreshInfoList
//
// Rebuild the editor's read-out lines from the author's live state: the first line is the current state
// ("MODE: <state>"); the others depend on the editor's current channel (miCurrentChannel): the camera channel
// prints the Eye / Look / Dutch / Lens read-outs, the blend channel the blend and lag percentages, the focus
// channel its near / far and falloff / intensity pairs, and so on. Each line is one AddFormattedItem call (the info
// list formats into its next free row).
//
// The format strings are ARTIST's: it loads each from a table of `char *` in .data (0x82F27FD0..0x82F28018, one
// load per use) except the two blend-channel lines, which are plain literals. The author state queries are reached
// through `this` as an ICEAuthor* (a controller is-an author); the integer element values come from the embedded
// edit take.
// ---------------------------------------------------------------------------

// The info-list read-out formats: 19 pointers in ARTIST .data 0x82F27FD0..0x82F28018, each its own object (RefreshInfoList forms the
// address of each from its own symbol, 0x8252EA70, 0x8252EB44, 0x8252EB78). NEAR, FSTOP0, FSTOP1 and TAG are not read here.
// PROVISIONAL NAMES: no DWARF/PS3/SDK name found (ICEController has no dump).
const char* KPC_ICE_INFO_LOOK = "Look  %.1f, %.1f, %.1f";   // 0x82F27FD0 -> 0x8207A8C8
const char* KPC_ICE_INFO_EYE = "Eye   %.2f, %.2f, %.2f";   // 0x82F27FD4 -> 0x8207A8B0
const char* KPC_ICE_INFO_DUTCH = "Dutch  %.1f";   // 0x82F27FD8 -> 0x8207A8A4
const char* KPC_ICE_INFO_LENS = "Lens %.1fmm";   // 0x82F27FDC -> 0x8207A898
const char* KPC_ICE_INFO_NEAR = "Near  %.2f";   // 0x82F27FE0 -> 0x8207A88C
const char* KPC_ICE_INFO_FSTOP0 = "f / %.0f  %.1fm";   // 0x82F27FE4 -> 0x8207A87C
const char* KPC_ICE_INFO_FSTOP1 = "f / %.1f  %.1fm";   // 0x82F27FE8 -> 0x8207A86C
const char* KPC_ICE_INFO_NEAR_FAR = "Near    %.1f   Far       %.1f";   // 0x82F27FEC -> 0x8207A84C
const char* KPC_ICE_INFO_FALLOFF = "Falloff %.2f   Intensity %.2f";   // 0x82F27FF0 -> 0x8207A82C
const char* KPC_ICE_INFO_TAG = "Tag  %s";   // 0x82F27FF4 -> 0x8207A824
const char* KPC_ICE_INFO_POSTFX = "PostFX %d";   // 0x82F27FF8 -> 0x8207A818
const char* KPC_ICE_INFO_OVERLAY = "Overlay  %s";   // 0x82F27FFC -> 0x8207A80C
const char* KPC_ICE_INFO_SHAKE = "Shake  %s";   // 0x82F28000 -> 0x8207A800
const char* KPC_ICE_INFO_AMPL = "Ampl  %.2f";   // 0x82F28004 -> 0x8207A7F4
const char* KPC_ICE_INFO_FREQ = "Freq  %.2f";   // 0x82F28008 -> 0x8207A7E8
const char* KPC_ICE_INFO_LETTERBOX = "lBox  %d";   // 0x82F2800C -> 0x8207A7DC
const char* KPC_ICE_INFO_SIM = "Sim  %d";   // 0x82F28010 -> 0x8207A7D4
const char* KPC_ICE_INFO_FADE = "Fade  %d";   // 0x82F28014 -> 0x8207A7C8
const char* KPC_ICE_INFO_MODE = "MODE: %s";   // 0x82F28018 -> 0x8207A7BC

// The overlay names the overlay read-out prints: three 40-byte rows in .data at ARTIST 0x82F286A0 (the same row
// size as the info list's text cells). PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82F286A0.
char gacICEOverlayNames[3][40] = { "None", "Red Tint", "Blue Tint" };

void ICEController::RefreshInfoList()
{
    // FLAG (ICEAuthor base): the controller is-an author; the state read-outs call
    // ICEAuthor methods on this same `this`.
    ICEAuthor* lpAuthor = static_cast<ICEAuthor*>(this);

    // Reset the list (the source spine zeroes the row count before re-filling).
    mInfoList.miItemCount = 0;

    // Line 0: the current editor state name.
    const char* lpcStateName = lpAuthor->GetStateName(miState);
    mInfoList.AddFormattedItem(KPC_ICE_INFO_MODE, lpcStateName);

    // The remaining read-out lines depend on the current channel/value group.
    switch (miCurrentChannel)
    {
        case 0:
        {
            // Camera channel. ARTIST reads the eye position (elements 0..2) into locals first, then evaluates the
            // look-at call's arguments right to left (elements 5, 4, 3).
            const f32 lfEyeX = lpAuthor->GetValueFloat(0);
            const f32 lfEyeY = lpAuthor->GetValueFloat(1);
            const f32 lfEyeZ = lpAuthor->GetValueFloat(2);
            mInfoList.AddFormattedItem(KPC_ICE_INFO_LOOK,
                                       lpAuthor->GetValueFloat(3), lpAuthor->GetValueFloat(4), lpAuthor->GetValueFloat(5));
            mInfoList.AddFormattedItem(KPC_ICE_INFO_EYE, lfEyeX, lfEyeY, lfEyeZ);

            // Element 6 is the dutch angle in turns (ARTIST scales it by 360.0f from 0x8207A938), element 9 the lens.
            mInfoList.AddFormattedItem(KPC_ICE_INFO_DUTCH, lpAuthor->GetValueFloat(6) * 360.0f);
            mInfoList.AddFormattedItem(KPC_ICE_INFO_LENS, lpAuthor->GetValueFloat(9));
            break;
        }
        case 1:
        {
            // Blend channel: the blend + lag percentages (plain literals in ARTIST, 0x8207B210 / 0x8207B1FC).
            const s32 liLag   = mEditTake.GetValueInt(11);
            const s32 liBlend = mEditTake.GetValueInt(10);
            mInfoList.AddFormattedItem("Camera Blend   %d %%", liBlend);
            mInfoList.AddFormattedItem("Camera Lag   %d %%", liLag);
            break;
        }
        case 2:
        {
            // Two pairs of focus read-outs: near / far (elements 12, 13) and falloff / intensity (14, 15).
            mInfoList.AddFormattedItem(KPC_ICE_INFO_NEAR_FAR, lpAuthor->GetValueFloat(12), lpAuthor->GetValueFloat(13));
            mInfoList.AddFormattedItem(KPC_ICE_INFO_FALLOFF, lpAuthor->GetValueFloat(14), lpAuthor->GetValueFloat(15));
            break;
        }
        case 3:
        {
            // Shake channel: the shake type name (element 40, one of the six ICEShakeTypeNames; a larger value
            // prints no line), then the amplitude (element 17) and frequency (element 18).
            const f32 lfAmplitude = lpAuthor->GetValueFloat(17);
            const f32 lfFrequency = lpAuthor->GetValueFloat(18);
            const u32 luShake = static_cast<u32>(mEditTake.GetValueInt(40));
            if (luShake <= 5)
                mInfoList.AddFormattedItem(KPC_ICE_INFO_SHAKE, ICEShakeTypeNames[luShake]);
            mInfoList.AddFormattedItem(KPC_ICE_INFO_AMPL, lfAmplitude);
            mInfoList.AddFormattedItem(KPC_ICE_INFO_FREQ, lfFrequency);
            break;
        }
        case 4:
        {
            // Simulation flag (element 19).
            mInfoList.AddFormattedItem(KPC_ICE_INFO_SIM, mEditTake.GetValueInt(19));
            break;
        }
        case 6:
        {
            // Overlay (element 42): one of the three named overlays; a larger value prints the first.
            const u32 luOverlay = static_cast<u32>(mEditTake.GetValueInt(42));
            const char* lpcOverlay = (luOverlay <= 2u) ? gacICEOverlayNames[luOverlay] : gacICEOverlayNames[0];
            mInfoList.AddFormattedItem(KPC_ICE_INFO_OVERLAY, lpcOverlay);
            break;
        }
        case 8:
        {
            // Fade (element 21).
            mInfoList.AddFormattedItem(KPC_ICE_INFO_FADE, mEditTake.GetValueInt(21));
            break;
        }
        case 7:
        {
            // Letterbox (element 20).
            mInfoList.AddFormattedItem(KPC_ICE_INFO_LETTERBOX, mEditTake.GetValueInt(20));
            break;
        }
        case 9:
        {
            // Post effect (element 44).
            mInfoList.AddFormattedItem(KPC_ICE_INFO_POSTFX, mEditTake.GetValueInt(44));
            break;
        }
        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// RefreshMenu
//
// Repopulate one menu's text cells for the current editor state. liMenuKind selects
// which menu to fill:
//   1 -> the main state menu (walked from the per-state MENU-CONTENT plan table; each
//        matching row prints its label and, where it has a token table, the token
//        selected by the row element's current take value).
//   3 -> the copy-elements menu (per-channel element rows + a trailing "Copy Checked
//        Elements" action).
//   4 -> the commit menu ("Commit Changes" / "Discard Changes" / "Reset Take").
//   5 -> the cancel menu ("Cancel" / "Delete").
// After the table-driven fill (kinds 1 and 3) the menu falls back to a single
// "No data" row when every cell is still empty.
// ---------------------------------------------------------------------------
void ICEController::RefreshMenu(s32 liMenuKind)
{
    switch (liMenuKind)
    {
        case 1:
        {
            // The interval menu: a line for each interval element of the current channel, its name and its token.
            ICEWidgetMenu* lpMenu = mpMenuIntervalMain;
            lpMenu->ClearMenuContent();

            s32 liLine = 0;
            for (s32 liInterval = 0; liInterval < eICE_NUM_ELEMENTS - KI_ICE_AUTHOR_ELEMENTS; ++liInterval)
            {
                const s32 liElement = KI_ICE_AUTHOR_ELEMENTS + liInterval;
                const ICEElementDescription& lrDescription = ICEElementDescriptions[liElement];
                if (lrDescription.miChannelNumber == miCurrentChannel)
                {
                    lpMenu->SetValueAt(liLine, 0, lrDescription.mpDisplayName);

                    const u32 luValue = mEditTake.GetValueInt(liElement);
                    if (lrDescription.mpTokens != 0)
                    {
                        lpMenu->SetValueAt(liLine, 1, lrDescription.mpTokens[luValue]);
                    }
                    else
                    {
                        // ARTIST tests each of the four (0x82532320..0x8253233C): the avatars (32, 33) and the event tag (41) show no value,
                        // the overlay (42) has no tokens and shows its picture's name.
                        if (liElement != 32 && liElement != 33 && liElement != 41)
                        {
                            if (liElement == 42)
                            {
                                lpMenu->SetValueAt(liLine, 1, luValue <= 2 ? gacICEOverlayNames[luValue] : gacICEOverlayNames[0]);
                            }
                        }
                    }
                    ++liLine;
                }
            }

            if (lpMenu->GetNumNonEmptyItems() == 0)
                lpMenu->SetValueAt(0, 0, "No data");
            break;
        }

        case 3:
        {
            // The copy menu: the current channel's key elements, then the action.
            ICEWidgetMenu* lpMenu = mpMenuCommit;
            lpMenu->ClearMenuContent();

            const ICEElementChannel& lrChannel = gaICEElementChannels[miCurrentChannel];
            const s32 liNumKeyElements = lrChannel.miNumKeyElements;
            for (s32 liLine = 0; liLine < liNumKeyElements; ++liLine)
                lpMenu->SetValueAt(liLine, 0, ICEElementDescriptions[lrChannel.maiKeyElements[liLine]].mpDisplayName);
            lpMenu->SetValueAt(liNumKeyElements, 0, "Copy Checked Elements");
            break;
        }

        case 4:
        {
            ICEWidgetMenu* lpMenu = mpMenuAssembly;
            lpMenu->SetValueAt(0, 0, "Commit Changes");
            lpMenu->SetValueAt(1, 0, "Discard Changes");
            lpMenu->SetValueAt(2, 0, "Reset Take");
            break;
        }

        case 5:
        {
            // The cancel menu opens beside its line of the main menu: the sixth in assembly mode, the fourth otherwise
            // (0x82532620..0x82532678; a line is 20 high, 0x820054CC, and the first one 5 down, 0x8207ABAC).
            ICEWidgetMenu* lpMenu = mpMenuCancel;
            mpMenuMain->SetSubMenuPosition(lpMenu, mbAssemblyMode ? 5 : 3);
            lpMenu->SetValueAt(0, 0, "Cancel");
            lpMenu->SetValueAt(1, 0, "Delete");
            break;
        }
    }
}

} // namespace ICE

// ============================================================================
// FOLDED FROM ICEControllerMenus_wG_11.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// ICE::ICEController::DestructMenus, split out of
// SDKs/Packages/ICE/ICEControllerMenus.cpp: that TU's other bodies (ConstructMenus,
// RefreshMenu, RefreshInfoList) need the widget construct/query API and the author
// state read-outs, none of which has a definition in the tree.
// DELETE-WHEN: ICEControllerMenus.cpp can mount -- then move this body back into it.
// ============================================================================


namespace ICE
{

// ---------------------------------------------------------------------------
// DestructMenus
//
// Free the editor menu widgets back to the ICE memory manager's edit heap. The loop
// walks the seven-slot menu-pointer block (KI_ICE_NUM_MENU_WIDGETS) starting at
// mpMenuMain (+0xF80); for each non-null slot it frees the widget's row buffer
// (mpRows, the widget's +0x30) and then a second block.
//
// The recorded code frees through HeapMalloc::Free(&mpMenuC->mEditHeap, block) --
// the committed ICEMemory::FreeMemory frees to that same edit heap, so each free is
// expressed as mpMenuC->FreeMemory(block).
//
// FAITHFUL ODDITY: the second free is handed the ADDRESS OF THE BLOCK's first slot,
// not the widget the iteration is on -- the recorded code computes the block base
// once before the loop and passes that same value on every pass, while only the
// read cursor advances. It is kept as recorded. Nothing constructs the editor menus
// in this build, so all seven slots are null and the loop body never runs.
// ---------------------------------------------------------------------------
void ICEController::DestructMenus()
{
    // The seven menu-widget pointers occupy a contiguous block starting at mpMenuMain.
    ICEWidgetMenu** lppMenus = &mpMenuMain;

    for (s32 li = 0; li < KI_ICE_NUM_MENU_WIDGETS; ++li)
    {
        ICEWidgetMenu* lpMenu = lppMenus[li];
        if (lpMenu)
        {
            mpMenuC->FreeMemory(lpMenu->mpRows);
            mpMenuC->FreeMemory(lppMenus);
        }
    }
}

// ---------------------------------------------------------------------------
// Destruct
//
// The controller's own teardown: the menus first, then the three editor pointers it owns (+0xF74, +0xF70, +0xF78, each a
// guarded `if (p) p = 0;`). The Oct-2007 PS3 symbol table lists ICEController::Destruct() (104 B, placed right after
// DestructMenus 136 B and before ICEManager::Destruct); ARTIST has no out-of-line copy and ICEManager::Destruct 0x825333F0
// carries this body inline, working through the controller's address.
// ---------------------------------------------------------------------------
void ICEController::Destruct()
{
    DestructMenus();

    if (mpMenuA)
        mpMenuA = 0;   // +0xF74
    if (mpMenuB)
        mpMenuB = 0;   // +0xF70
    if (mpMenuC)
        mpMenuC = 0;   // +0xF78
}

} // namespace ICE
