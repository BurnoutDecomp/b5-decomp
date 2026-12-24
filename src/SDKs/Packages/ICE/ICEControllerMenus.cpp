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

// ARTIST 82531F80..825320C0 loads these initial menu origins into f1/f2.

static const f32 KF_ICE_MENU_CANCEL_X = 32.0f;
static const f32 KF_ICE_MENU_CANCEL_Y = 32.0f;
static const f32 KF_ICE_MENU_ICON_X   = 50.0f;


// ARTIST 82004FD8 supplies both the copy-menu offset and info-list inset.


// ARTIST 825320C8/825320EC seed r7 after the three float arguments.
static const u8  KU_ICE_TIMEBAR_FLAG_MAIN = 0;
static const u8  KU_ICE_TIMEBAR_FLAG_2    = 1;

// Native data loaded at 825320D0..E4: 82F28848=32, 82F2884C=418,
// 8207B5FC=560. The second origin adds f31=32 (loaded at 82532088).
static f32 KF_ICE_TIMEBAR_X             = 32.0f;    // .data 0x82F28848: read from memory, so not a literal const
static f32 KF_ICE_TIMEBAR_Y             = 418.0f;   // .data 0x82F2884C

static const f32 KF_ICE_TIMEBAR2_Y_STEP = 32.0f;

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

    // Position the copy menu to the right of the interval-main menu: its left edge =
    // interval-main left + interval-main width, and its top = interval-main top + a
    // fixed vertical offset. The width comes from the just-built interval-main menu;
    // the mfX/mfY stores (+0x34/+0x38 == +52/+56) are the copy menu's screen position.
    const f32 lfY = mpMenuIntervalMain->mfY + 25.0f;
    const f32 lfX = mpMenuIntervalMain->GetWidth() + mpMenuIntervalMain->mfX;
    mpMenuCopy->mfY = lfY;
    mpMenuCopy->mfX = lfX;

    mpMenuMain = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuMain->Construct(mpMenuC, KI_ICE_MENU_STYLE_MAIN, 130.0f, 235.0f);

    mpMenuAssembly = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuAssembly->Construct(mpMenuC, KI_ICE_MENU_STYLE_ASSEMBLY, 130.0f, 235.0f);

    mpMenuCommit = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuCommit->Construct(mpMenuC, KI_ICE_MENU_STYLE_COMMIT,
                            220.0f, 130.0f);   // 0x82013FB8, 0x8200544C

    mpMenuCancel = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuCancel->Construct(mpMenuC, KI_ICE_MENU_STYLE_CANCEL,
                            KF_ICE_MENU_CANCEL_X, KF_ICE_MENU_CANCEL_Y);

    mpMenuIcon = static_cast<ICEWidgetMenu*>(mpMenuC->GetMemory(64));
    mpMenuIcon->Construct(mpMenuC, KI_ICE_MENU_STYLE_ICON,
                          KF_ICE_MENU_ICON_X, 10.0f);

    // The two embedded time bars (built in place, NOT heap-allocated -- they live by
    // value inside the controller). The main bar takes the fixed HUD origin + start;
    // the second bar is offset +32 vertically below it. The trailing Construct flag is
    // 0 for the main bar and 1 for the second bar (the recovered per-bar immediate).
    // The trailing byte occupies r7 after the three float arguments (ARTIST
    // 825320C8 and 825320EC); there are no intervening integer arguments.
    mTimeBar.Construct(KF_ICE_TIMEBAR_X, KF_ICE_TIMEBAR_Y, 560.0f,
                       KU_ICE_TIMEBAR_FLAG_MAIN);
    mTimeBar2.Construct(KF_ICE_TIMEBAR_X, KF_ICE_TIMEBAR_Y + KF_ICE_TIMEBAR2_Y_STEP,
                        560.0f, KU_ICE_TIMEBAR_FLAG_2);

    // ARTIST 82532108/1C/20 initializes the info-list fields.
    mInfoList.mfFirstLineY = KF_ICE_TIMEBAR_Y - 25.0f;
    mInfoList.miItemCount = 0;
    mInfoList.mfX = KF_ICE_TIMEBAR_X + 415.0f;

    // ARTIST 82532124..8253216C: the contained color picker at7144.
    // Its X / Y are 82FB6910 / 82FB643C, filled at start-up (slots 82CD1128 / 82CD112C, initialisers 82C57208 / 82C57228) with
    // 32 + 500 (8207AB8C) and 418 - 60 (82004C6C). The PS3 build passes 532 and 358 too; no dump or symbol table names them.
    mColorPicker.Construct(532.0f, 358.0f, 50.0f);   // 50: 8207AC98

    // ARTIST 82532170-AC constructs the four-float HUD rectangle.
    mfHudRectX = 0.0f;
    mfHudRectY = 0.0f;
    mfHudRectWidth = 0.0f;
    mfHudRectHeight = 0.0f;
    mfHudRectX = KF_ICE_TIMEBAR_X + 2.0f;
    mfHudRectY = KF_ICE_TIMEBAR_Y - 34.0f;
    mfHudRectWidth = 28.0f;
    mfHudRectHeight = 28.0f;

    // ARTIST 825321B0..B8 starts the logo at its fixed origin and phase.
    mLogo.miTimer = 0;
    mLogo.mfX = 600.0f;
    mLogo.mfY = -85.0f;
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

// The info-list read-out formats, ARTIST .data 0x82F27FD0..0x82F28018 (19 entries; no DWARF names this table, ICEController
// has no dump). Entries 4, 5, 6 and 9 ('Near', the two 'f /' lines, 'Tag') are not read by RefreshInfoList.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82F27FD0.
const char* gapcICEInfoFormats[19] =
{
    "Look  %.1f, %.1f, %.1f",              // 0  0x8207A8C8
    "Eye   %.2f, %.2f, %.2f",              // 1  0x8207A8B0
    "Dutch  %.1f",                         // 2  0x8207A8A4
    "Lens %.1fmm",                         // 3  0x8207A898
    "Near  %.2f",                          // 4  0x8207A88C
    "f / %.0f  %.1fm",                     // 5  0x8207A87C
    "f / %.1f  %.1fm",                     // 6  0x8207A86C
    "Near    %.1f   Far       %.1f",       // 7  0x8207A84C
    "Falloff %.2f   Intensity %.2f",       // 8  0x8207A82C
    "Tag  %s",                             // 9  0x8207A824
    "PostFX %d",                           // 10 0x8207A818
    "Overlay  %s",                         // 11 0x8207A80C
    "Shake  %s",                           // 12 0x8207A800
    "Ampl  %.2f",                          // 13 0x8207A7F4
    "Freq  %.2f",                          // 14 0x8207A7E8
    "lBox  %d",                            // 15 0x8207A7DC
    "Sim  %d",                             // 16 0x8207A7D4
    "Fade  %d",                            // 17 0x8207A7C8
    "MODE: %s"                             // 18 0x8207A7BC
};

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
    mInfoList.AddFormattedItem(gapcICEInfoFormats[18], lpcStateName);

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
            mInfoList.AddFormattedItem(gapcICEInfoFormats[0],
                                       lpAuthor->GetValueFloat(3), lpAuthor->GetValueFloat(4), lpAuthor->GetValueFloat(5));
            mInfoList.AddFormattedItem(gapcICEInfoFormats[1], lfEyeX, lfEyeY, lfEyeZ);

            // Element 6 is the dutch angle in turns (ARTIST scales it by 360.0f from 0x8207A938), element 9 the lens.
            mInfoList.AddFormattedItem(gapcICEInfoFormats[2], lpAuthor->GetValueFloat(6) * 360.0f);
            mInfoList.AddFormattedItem(gapcICEInfoFormats[3], lpAuthor->GetValueFloat(9));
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
            mInfoList.AddFormattedItem(gapcICEInfoFormats[7], lpAuthor->GetValueFloat(12), lpAuthor->GetValueFloat(13));
            mInfoList.AddFormattedItem(gapcICEInfoFormats[8], lpAuthor->GetValueFloat(14), lpAuthor->GetValueFloat(15));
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
                mInfoList.AddFormattedItem(gapcICEInfoFormats[12], ICEShakeTypeNames[luShake]);
            mInfoList.AddFormattedItem(gapcICEInfoFormats[13], lfAmplitude);
            mInfoList.AddFormattedItem(gapcICEInfoFormats[14], lfFrequency);
            break;
        }
        case 4:
        {
            // Simulation flag (element 19).
            mInfoList.AddFormattedItem(gapcICEInfoFormats[16], mEditTake.GetValueInt(19));
            break;
        }
        case 6:
        {
            // Overlay (element 42): one of the three named overlays; a larger value prints the first.
            const u32 luOverlay = static_cast<u32>(mEditTake.GetValueInt(42));
            const char* lpcOverlay = (luOverlay <= 2u) ? gacICEOverlayNames[luOverlay] : gacICEOverlayNames[0];
            mInfoList.AddFormattedItem(gapcICEInfoFormats[11], lpcOverlay);
            break;
        }
        case 7:
        {
            // Letterbox (element 20).
            mInfoList.AddFormattedItem(gapcICEInfoFormats[15], mEditTake.GetValueInt(20));
            break;
        }
        case 8:
        {
            // Fade (element 21).
            mInfoList.AddFormattedItem(gapcICEInfoFormats[17], mEditTake.GetValueInt(21));
            break;
        }
        case 9:
        {
            // Post effect (element 44).
            mInfoList.AddFormattedItem(gapcICEInfoFormats[10], mEditTake.GetValueInt(44));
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
                        switch (liElement)
                        {
                            case 32:   // the avatars and the event tag show no value
                            case 33:
                            case 41:
                                break;
                            case 42:   // the overlay has no tokens, its pictures' names instead
                                lpMenu->SetValueAt(liLine, 1, luValue <= 2 ? gacICEOverlayNames[luValue] : gacICEOverlayNames[0]);
                                break;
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
            const s32 liLine = mbAssemblyMode ? 5 : 3;
            lpMenu->mfX = mpMenuMain->GetWidth() + mpMenuMain->mfX;
            lpMenu->mfY = (f32)liLine * 20.0f + mpMenuMain->mfY + 5.0f;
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
