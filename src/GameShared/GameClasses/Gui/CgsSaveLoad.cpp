// CgsSaveLoad.cpp
// Home for the two on-screen-keyboard listener completion handlers the X360 ARTIST build
// folds into this TU because they call CgsGui::ConvertWideCharToAsciiSafe (declared in
// CgsSaveLoad.h):
//
//   BrnGui::CrashNavMapEventKeyboardListener::KeyboardClosed     @ 0x824C1820
//   BrnGui::CrashNavProductCodeKeyboardListener::KeyboardClosed  @ 0x824C1850
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX. Both listeners derive from
// CgsGui::GuiKeyboardListener (vptr @0); only the members each KeyboardClosed touches are
// modelled here, at their X360-proven store displacements. The owning CrashNav screen
// states (BrnCrashNavMapEvent / BrnCrashNavSettings) are out of this TU's scope -- these
// listeners are small standalone helper classes whose only in-scope member is the
// KeyboardClosed override.

#include "GameShared/GameClasses/Gui/CgsSaveLoad.h"        // CgsGui::ConvertWideCharToAsciiSafe
#include "GameShared/GameClasses/Gui/CgsGuiKeyboard.h"     // CgsGui::GuiKeyboardListener, CgsUtf16
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavSettings.h"   // BrnGui::CrashNavProductCodeKeyboardListener (its real home)
#include "GameShared/GameClasses/Core/CgsAssert.h"         // CGS_ASSERT
#include <algorithm>                                       // std::find (KeyboardClosed's terminator scan)
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavMapEvent.h"   // BrnGui::CrashNavMapEventKeyboardListener (its real home)

namespace BrnGui
{
    // =================================================================================
    // The header above is the single definition of both BrnGui::CrashNavMapEvent and
    // this listener. Only the KeyboardClosed body lives here, because the console folds
    // that body into THIS TU (it calls CgsGui::ConvertWideCharToAsciiSafe).
    // =================================================================================
    // @ 0x824C1820 -- mark the dialog closed; if a result was returned, flag new data and
    // copy it (up to 32 chars) into macKeyboardString. With no result, just clear mbNewData.
    void CrashNavMapEventKeyboardListener::KeyboardClosed(const CgsGui::CgsUtf16* lpResultText)
    {
        // ARTIST 0x824C1830 branches to the non-null arm (bne); the null arm falls through, as in the
        // product-code listener above.
        mbKeyboardClosed = true;                       // stb 1, 0x24
        if (lpResultText == 0)
        {
            mbNewData = false;                         // stb 0, 0x25
        }
        else
        {
            mbNewData = true;                          // stb 1, 0x25
            CgsGui::ConvertWideCharToAsciiSafe(
                macKeyboardString,
                reinterpret_cast<const wchar_t*>(lpResultText),
                32);
        }
    }

    // ---- BrnCrashNavSettings.h:65..69 ----
    // ⭐ NO LOCAL RE-DECLARATION ANY MORE (2026-08-29). CrashNavProductCodeKeyboardListener
    // has a real home -- GameSource/Gui/Flow/Screen/States/BrnCrashNavSettings.h, included
    // above -- and that home landed with the CrashNavSettings TU. The copy that used to sit
    // here declared the same BrnGui:: qualified name with its own layout, i.e. an ODR fork
    // that no compile gate can see and only a link (or a layout drift) would ever surface.
    // KI_PRODUCT_CODE_LENGTH = 20; macKeyboardString[20] @+0x04, mbKeyboardClosed @+0x18,
    // mbNewData @+0x19 (vptr @0) -- all still X360-proven, now stated once.

    // @ 0x824C1850 -- mark the dialog closed; if a result was returned, scan the first 20
    // UTF-16 code units for a terminator. Only when a terminator is found within those 20
    // units (the code fits) is new data flagged and converted (20 chars) into
    // macKeyboardString; otherwise mbNewData stays clear and no conversion happens.
    // DWARF BrnCrashNavSettings.cpp:1154 lists lpwcEnterText (the std::find<const wchar_t*, wchar_t> result) as the
    // only local; ARTIST 0x824C1860 branches to the non-null arm (the null arm falls through).
    void CrashNavProductCodeKeyboardListener::KeyboardClosed(const CgsGui::CgsUtf16* lpEnteredText)
    {
        mbKeyboardClosed = true;                       // stb 1, 0x18
        if (lpEnteredText == 0)
        {
            mbNewData = false;                         // stb 0, 0x19
        }
        else
        {
            mbNewData = false;                         // stb 0, 0x19 (cleared before the scan)

            // Evidence for the CgsUtf16 -> wchar_t conversions below: DWARF's std::find<const wchar_t*, wchar_t> and
            // ConvertWideCharToAsciiSafe(const wchar_t*, ...) take the keyboard's UTF-16 text as wchar_t (the
            // X360 wchar_t is the same 16-bit unit; ARTIST 0x824C1888 lhz scan, 0x824C18B4 tail call).
            const wchar_t* lpwcEnterText = std::find(reinterpret_cast<const wchar_t*>(lpEnteredText), // ARTIST 0x824C1874..0x824C189C
                reinterpret_cast<const wchar_t*>(lpEnteredText) + KI_PRODUCT_CODE_LENGTH, L'\0'); // ARTIST 0x824C1874 addi r10,r4,0x28
            // The same conversion for the end-of-text compare (ARTIST 0x824C18A0 cmplw r11,r10).
            if (lpwcEnterText != reinterpret_cast<const wchar_t*>(lpEnteredText) + KI_PRODUCT_CODE_LENGTH)
            {
                mbNewData = true;                      // stb 1, 0x19
                // Same conversion for the callee's wchar_t parameter (ARTIST 0x824C18B4 b ConvertWideCharToAsciiSafe).
                CgsGui::ConvertWideCharToAsciiSafe(
                    macKeyboardString,
                    reinterpret_cast<const wchar_t*>(lpEnteredText),
                    KI_PRODUCT_CODE_LENGTH);
            }
        }
    }
}
