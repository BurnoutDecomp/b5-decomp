#pragma once

// ===================================================================================
// BrnGui::TextField  -- owning header
//   b5-decomp/src/GameSource/Gui/BrnGuiTextField.h
//   class:BrnGui::TextField   (canonical primary_file GameSource/Gui/Flow/Shared/Components/BrnTextField.cpp)
//
// A GUI text field component: a renderable string slot driven through the apt view-state
// machinery, with a colour, a small colour-string scratch buffer, a scroll cursor and per-
// field flags. Embedded by value inside map-icon / panel GUI elements (e.g.
// CrashNavMapIcon::mIconText copied via operator=, DriveThruMapPanel::maTextfields[2]).
//
// CLASS SHAPE (DecFIGS DWARF GameSource/Gui/Flow/Shared/Components/BrnTextField.h:45,
// X360-attested per the ledger):
//   * TextField : public CgsGui::GuiComponent -- so the field IS a component: it carries
//     the base vptr @+0x00, macName[128] @+0x04, muHashedName @+0x84 (GetNameHash()) and
//     mpStateInterface @+0x88 from the base, and overrides the base virtual Construct.
//     This is why the X360 reads a TextField's apt-component hash at field+0x84 and calls
//     Construct on it virtually -- see DriveThruMapPanel.
//
// Layout proven from BURNOUT_X360_ARTIST.XEX (guest 32-bit byte offsets; the gate compiles
// 64-bit so members are accessed BY NAME, not raw offsets):
//   * SetColour @0x82481E48 - stores the colour word @+0x8C (muTextColour), formats it as
//       "%u" (max 15 chars) into the 16-byte colour buffer @+0x94 (macColour), clears that
//       buffer's last byte @+0xA3, and raises the dirty/use-colour flag @+0x124 (mbUseColour).
//   * operator= @0x824470F0 - copies the field byte-for-byte EXCEPT the leading 4 bytes
//       (copy anchor this+0x04): the +0x00 word is the vtable slot, intentionally not
//       assigned (matching C++ copy-assign of a polymorphic object). Everything from +0x04
//       onward is the base name region + the field's own members.
//
// Member names/types follow the DWARF (muTextColour / miScroll / macColour / macText /
// mbUseColour / mbResetScroll / mbAutosize). sizeof == 0x128 (last touched byte +0x126,
// word-aligned). All access is by name; the fixed string regions are named char buffers.
//
// Only the X360-ATTESTED methods are declared (Construct / SetText / SetColour /
// SetLocalisedText / SetDatabaseText / OutputAptData / operator=, per the X360 ledger --
// SetDatabaseText @0x824E5020 IS X360-emitted; an earlier revision of this note wrongly
// listed it as PS3-only). The remaining PS3-DWARF-only helpers (GetText(non-inline) /
// RefreshText / Scroll* / ResetScroll / SetAutoSize) stay omitted.
// ===================================================================================

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"          // CgsCore::SPrintf (SetColour)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h" // CgsGui::GuiComponent (base)
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"   // CgsLanguage::LanguageManager::ParameterFormatType

namespace BrnGui
{
    class TextField : public CgsGui::GuiComponent
    {
    public:
        // BrnTextField.h:48 -- primary text capacity.
        static const u32 KU_MAX_TEXTFIELD_LEN = 128;
        // BrnTextField.h:49 -- colour scratch-buffer size (SetColour passes 15 as the SPrintf
        // capacity and clears index 15, the last byte, so the buffer is 16 bytes).
        static const u32 KU_MAX_COLOUR_LEN = 16;

        // @0x824E4FA8 (BrnTextField.cpp:56) -- run the base component Construct then prime the
        // field's apt binding. Virtual: vtable slot 0 (overrides GuiComponent::Construct); the
        // X360 dispatches it through the vtable (e.g. DriveThruMapPanel::Construct). Body links
        // from the BrnTextField TU.
        virtual void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                               const char* lpacParentName);

        // @0x824E7240 (BrnTextField.cpp:84) -- set the field's text and refresh its apt output.
        // Body links from the BrnTextField TU.
        void SetText(const char* lpacText);

        // @0x82481E48 - set the field's colour and refresh its displayed value. Stores
        // luColour, formats it as an unsigned decimal string into the colour buffer, clears
        // the buffer's last byte and marks the field as using a colour.
        void SetColour(u32 luColour);

        // @0x824E7418 (BrnTextField.cpp:154) -- look up / format luText under leFormat and push
        // it as the field's text. For E_FORMAT_ID_LOOKUP the string is treated as a localisation
        // database id. Returns whether the lookup succeeded. Body links from the BrnTextField TU.
        bool SetLocalisedText(const char* lpacText,
                              CgsLanguage::LanguageManager::ParameterFormatType leFormat);

        // @0x824E7708 (BrnTextField.cpp:224) -- the INTEGER variant (the ledger carries
        // it un-named as sub_824E7708): format liValue under leFormat straight into
        // macText (128 cap, the language manager's integer formatter) and push the apt
        // data. Always reports success (the X360 returns 1). Body links from the
        // BrnTextField TU (which also carries the ledger-named free forwarder the
        // ShowtimeInstantResults consumer declared and links against).
        bool SetLocalisedText(s32 liValue,
                              CgsLanguage::LanguageManager::ParameterFormatType leFormat);

        // @0x824E7608 (BrnTextField.cpp:194) -- the FLOAT variant (ledger-unnamed
        // sub_824E7608, the sibling of the integer one above): format lfValue under
        // leFormat into macText (128 cap) through the language manager's float formatter
        // and push the apt data. Always reports success (the X360 returns 1).
        // ⚠️ THE ARGUMENT IS AN f32 AND THAT IS ASM-PINNED, NOT INFERRED. The value
        // arrives in f1 and the format in r5 -- the float consumes the r4 GPR slot, which
        // is exactly the documented Hex-Rays phantom-parameter shape (its listing shows a
        // spurious `int a3`). CrashNavDriverDetails::HandleStatData @0x824B8618 converts
        // its integer stat words up with `extsw/std/lfd/fcfid/frsp` before every call,
        // which is only meaningful if the callee takes a float.
        // ⛔ THIS OVERLOAD MATTERS FOR CORRECTNESS, not just for linking: without it an
        // `f32` argument silently narrows into the s32 overload above and the value is
        // formatted by the INTEGER formatter (so an AUTO_DISTANCE mileage would print as
        // a bare count). Declared before the first caller landed for that reason.
        bool SetLocalisedText(f32 lfValue,
                              CgsLanguage::LanguageManager::ParameterFormatType leFormat);

        // @0x824E7C30 (BrnTextField.cpp:356) -- the ONE-INTEGER-PARAMETER variant
        // (ledger-unnamed sub_824E7C30): resolve lpacText under leFormat with liValue
        // substituted as its single parameter under leValueFormat, through
        // LanguageManager::FormatTextFromInt (1024-byte scratch), then adopt the result
        // with SetDatabaseText. Asserts a non-null, <127-character source string
        // (BrnTextField.cpp:356/:357). Always reports success (the X360 returns 1).
        // ⚠️ Distinct from the variadic form below, whose third argument is a PARAMETER
        // COUNT -- a 4-argument call binds here, and must, or the value would be read as
        // a count.
        bool SetLocalisedText(const char* lpacText,
                              CgsLanguage::LanguageManager::ParameterFormatType leFormat,
                              s32 liValue,
                              CgsLanguage::LanguageManager::ParameterFormatType leValueFormat);

        // @0x824E7DD0 (BrnTextField.cpp:386/:387) -- the ONE-FLOAT-PARAMETER variant
        // (ledger-unnamed sub_824E7DD0), the exact sibling of the integer form above with
        // LanguageManager::FormatTextFromFloat in place of FormatTextFromInt. Same two
        // asserts, same 1024-byte scratch, same SetDatabaseText + OutputAptData tail, same
        // constant 1 return.
        // ⚠️ THE VALUE ARGUMENT IS AN f32 AND THAT IS ASM-PINNED. At the one call site in
        // the tree (ShowtimeInstantResultsState::UpdateScoreTotalling @0x824C6138) the X360
        // sets r3/r4/r5/r7 and `lfs f1` -- and NEVER r6. That missing r6 is the documented
        // f32-eats-a-GPR-slot shape, so the value rides in f1 and leValueFormat is the r7
        // argument. Hex-Rays renders it as the phantom `(…, double a4, int a5, int a6, int a7)`.
        bool SetLocalisedText(const char* lpacText,
                              CgsLanguage::LanguageManager::ParameterFormatType leFormat,
                              f32 lfValue,
                              CgsLanguage::LanguageManager::ParameterFormatType leValueFormat);

        // @0x824E7F78 (BrnTextField.cpp:416, asserts :418/:419; ledger-unnamed sub_824E7F78) -- the TWO-INTEGER-PARAMETER
        // variant: both values go through LanguageManager::FormatTextFromInt's two-value overload (0x828659E8).
        // Same arguments in registers as the one-integer form plus (value2, format2): r3 this, r4 text, r5 format,
        // r6 value1, r7 format1, r8 value2, r9 format2. Always reports success (the X360 returns 1).
        bool SetLocalisedText(const char* lpacText,
                              CgsLanguage::LanguageManager::ParameterFormatType leFormat,
                              s32 liValue1,
                              CgsLanguage::LanguageManager::ParameterFormatType leValueFormat1,
                              s32 liValue2,
                              CgsLanguage::LanguageManager::ParameterFormatType leValueFormat2);

        // @0x824E7800 (BrnTextField.cpp:264/:265/:266) -- the POSITIONAL-PARAMETER variant
        // (ledger-unnamed sub_824E7800). liNumParams (1..3) `(const char* text, u32 format)`
        // pairs follow in the varargs; the source id and every parameter are resolved through
        // LanguageManager::FormatTextV, and the result is adopted with SetDatabaseText.
        // Always reports success (the X360 returns 1). Body links from the BrnTextField TU.
        bool SetLocalisedText(const char* lpacText,
                              CgsLanguage::LanguageManager::ParameterFormatType leFormat,
                              s32 liNumParams, ...);

        // @0x824E7A20 (BrnTextField.cpp:314/:315/:316) -- the ARRAY form of the above
        // (ledger-unnamed sub_824E7A20): the parameter texts and their format types arrive as
        // two parallel arrays and are resolved through
        // LanguageManager::Obsolete_FormatTextByArray. Body links from the BrnTextField TU.
        bool SetLocalisedText(const char* lpacText,
                              CgsLanguage::LanguageManager::ParameterFormatType leFormat,
                              s32 liNumParams, const char* const* lppacParams,
                              const CgsLanguage::LanguageManager::ParameterFormatType* lpeParamFormats);

        // @0x824E5020 (BrnTextField.cpp:100, DWARF h:191) -- adopt already-resolved text:
        // strings that fit go straight into macText; over-long strings are registered in
        // the localisation database under this component's name and displayed as the
        // "$<name>" database key. Body links from the BrnTextField TU.
        void SetDatabaseText(const char* lpcActualText);

        // @0x824E52B8 (BrnTextField.cpp:511) -- push the field's current contents to its bound
        // apt clip. Body links from the BrnTextField TU. DWARF declares it PRIVATE; it stays public
        // only for BootProfile's ProfileMessageComponent::ResendMessageToApt, which composes the
        // two-integer SetLocalisedText (ARTIST 0x824E7F78, unnamed, DWARF cpp:416) by hand.
        void OutputAptData();

        // ADDITIVE GROW (ImageGalleryCarouselItem::HandleLoadNotifications @0x82419BF8):
        // the field's current text. The X360 caller reads macText's address directly
        // (field+0xA4) to re-push the stored text through SetText after a load
        // notification; exposed by name so that caller stays off the raw offset.
        const char* GetText() const { return macText; }

        // DWARF BrnTextField.h:215 -- re-push the stored text. Header-inline: no ARTIST or
        // PS3 out-of-line copy; inlined callers take the text from the field's own address
        // (`addi r3, this, <field>` then `addi r4, r3, 0xA4` before SetText, e.g.
        // ShowtimeInstantResultsState::HandleAptTriggers @0x824B4ADC and
        // OnlinePreEventMessages::HandleLoadNotification @0x8241A490).
        void RefreshText() { SetText(GetText()); }

        // DWARF BrnTextField.h:230: blank the field and output it. ARTIST inlines it as
        // `stb 0,0xA4(field)` relative to the field pointer followed by bl OutputAptData at
        // every caller (CrashNavPanel::ShowBlank @0x8243A84C, ReplayHudMessageComponent::
        // HideMessage, RivalMapPanel::SetRivalData, ...); DecFIGS ShowBlank calls only
        // ClearText twice.
        void ClearText() { macText[0] = 0; OutputAptData(); }

        // ADDITIVE GROW (BrnGui::TextSelection::Construct @0x824E8128): raise the field's
        // autosize flag. DWARF names the helper SetAutoSize (BrnTextField.h); the X360
        // inlines it to the single `li 1 / stb r11, +0x126(field)` store that closes
        // TextSelection::Construct (asm 0x824E8264..0x824E8268, i.e. this+0xCBE with the
        // field at this+0xB98). Faithful 1-store accessor (mbAutosize is private).
        void SetAutoSize(bool lbAutosize) { mbAutosize = lbAutosize; }

        // DWARF BrnTextField.h:295 (`void ResetScroll();`, header-inline, listed as the inlined callee
        // of OnlineNews::ShowText and CrashNavEnterOnlineBase::ShowTOS / ShowCreateAccount /
        // ShowOpenAccountInUS): raise the reset-scroll flag, then push the field to apt. The
        // body ends in the call to OutputAptData, which DWARF declares PRIVATE (cpp:511), so
        // no caller outside the class can have written it: ARTIST inlines `li r11,1 ; stb r11,
        // 0x125(field) ; bl OutputAptData` with the field address held in one register
        // (ShowText 0x824A04C4..0x824A04D0). The :295 member takes the same 15-line span as
        // ClearText (:230), ScrollUp (:267) and ScrollDown (:281), each ending the same way.
        // (An earlier draft proposed a SetResetScroll(bool) accessor -- that spelling appears
        // nowhere in the DWARF; do not reintroduce it.)
        void ResetScroll() { mbResetScroll = true; OutputAptData(); }

        // DWARF BrnTextField.h:267 / :281 (`void ScrollUp(); void ScrollDown();`, header-inline), the
        // TOS-scroll kernels (CrashNavAccountManagement's event-26 arm of UpdatePermanent
        // @0x824DE948, CrashNavEnterOnlineBase::Update, OnlineNews::Update): step the field's scroll
        // by one line. The X360 inlines each to a single `stw <+/-1>, 0x90(field)` followed by
        // the call to OutputAptData (private in DWARF, so the call belongs to the member, as in
        // ResetScroll and ClearText). NO-ARG per the DecFIGS DWARF, which lists exactly these two
        // names beside ResetScroll -- and miScroll is the only member either could touch.
        //
        // [FLAG] WHICH NAME CARRIES WHICH SIGN IS INFERRED, NOT ATTESTED. Both bodies are
        // inlined at every call site, so neither has a ledger entry to read. The mapping
        // below rests on one premise: the X360 left-stick Y axis is POSITIVE UP, so the
        // account-management kernel -- which stores +1 when its integrated axis goes
        // NEGATIVE past -0.2 and -1 when it goes positive past +0.2 -- is scrolling DOWN
        // on a stick pushed down. If the input layer ever pins that axis sign the other
        // way, swap these two bodies; nothing else changes, because the caller invokes
        // them in the console's own order and the queued bytes are identical either way.
        void ScrollDown() { miScroll = 1; OutputAptData(); }
        void ScrollUp()   { miScroll = -1; OutputAptData(); }

    private:
        u32  muTextColour;          // +0x8C  (set by SetColour)
        s32  miScroll;              // +0x90
        char macColour[KU_MAX_COLOUR_LEN];   // +0x94 .. +0xA3 (formatted colour scratch buffer)
        char macText[KU_MAX_TEXTFIELD_LEN];  // +0xA4 .. +0x123 (primary text region)
        bool mbUseColour;           // +0x124 (raised by SetColour)
        bool mbResetScroll;         // +0x125
        bool mbAutosize;            // +0x126
    };
}


namespace BrnGui {
    // @0x82481E48
    inline void TextField::SetColour(u32 luColour)
    {
        // Store the colour word (X360 stw r6, 0x8C(r31)).
        muTextColour = luColour;

        // Format the colour as an unsigned decimal string into the colour buffer. The X360
        // passes 15 as the SPrintf length (one less than the 16-byte buffer) and the format
        // string "%u" (CgsCore::SPrintf @ this+0x94).
        CgsCore::SPrintf(macColour, KU_MAX_COLOUR_LEN - 1, "%u", luColour);

        // Clear the buffer's final byte (X360 stb r11=0, 0xA3(r31)) and flag the field as
        // using a colour (X360 stb r10=1, 0x124(r31)).
        macColour[KU_MAX_COLOUR_LEN - 1] = 0;
        mbUseColour                      = true;
    }
}
