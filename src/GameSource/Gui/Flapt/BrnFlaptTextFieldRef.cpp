#include "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flapt\\BrnFlaptTextFieldRef.h"
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldInstance.h"       // BrnFlapt::TextFieldInstance (SetText)
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"   // CgsLanguage::LanguageManager (FormatText / Obsolete_FormatTextByArray)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"                // CGS_ASSERT
#include <cstdarg>                                                // va_list (the varargs SetLocalisedText)
#define CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptTextFieldRef.cpp"
// BrnFlapt::TextFieldRef member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU (class:BrnFlapt::TextFieldRef) bodies:
//
//   Construct                                  @ 0x8246AFF0
//   SetText                                    @ 0x8246CC48
//   ClearText                                  @ 0x8246CBD8   [H1 wave]
//   SetLocalisedText(id, type)                 @ 0x8246CD00
//   SetLocalisedText(id, type, n, params, fmts) @ 0x8246D158
//   SetLocalisedText(id, type, n, ...)          @ 0x8246CFF0   [H1 wave]
//   SetLocalisedText(id, type, f32, valueFmt)   @ 0x8246D398   [H1 wave]
//   SetLocalisedText(id, type, s32, valueFmt)   @ 0x8246D2B0   [baseline 2026-08-26]
//
// (GetLanguageManager @0x8246CB40 belongs to this TU too, but is bodied in
// CgsAptAux.cpp: it walks the AptAux singleton -> render handler, whose header
// carries the opaque CgsAptString pool stand-in that clashes with the REAL
// CgsAptString this TU pulls in through the text-field instance.)
//
// Construct's X360 body: asserts each of the three incoming pointers is non-null
//   ("lpTextFieldInst", "lpParentMovie", "lpTransform")
// then stores them into the ref (stw at +0x00, +0x04, +0x08) and returns the ref.
// The X360-baked BrnFlaptTextFieldRef.h file/line cites are discarded per project
// convention.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptTextFieldRef.cpp".

namespace BrnFlapt
{

// ---- Construct @ 0x8246AFF0 ----------------------------------------------
void TextFieldRef::Construct(void* lpTextFieldInstance,
                                      void* lpParentMovie,
                                      void* lpTransform)
{
    CGS_ASSERT_AT(lpTextFieldInstance != 0, "lpTextFieldInst", CGS_ARTIST_FILE, 210 /* ARTIST 0x8246B030 */);
    CGS_ASSERT_AT(lpParentMovie != 0, "lpParentMovie", CGS_ARTIST_FILE, 211 /* ARTIST 0x8246B054 */);
    CGS_ASSERT_AT(lpTransform != 0, "lpTransform", CGS_ARTIST_FILE, 212 /* ARTIST 0x8246B078 */);

    mpTextFieldInst = lpTextFieldInstance;
    mpParentMovie       = lpParentMovie;
    mpTransform         = lpTransform;

}

// ---- SetText @ 0x8246CC48 -------------------------------------------------
// Assert the text and the handle, then hand the text to the referenced instance
// (whose header-inline SetText -- the h:120 "lpNewText" tripwire the X360 carries
// inlined here -- re-points + re-measures the embedded apt string into the
// instance's own persistent buffer).
void TextFieldRef::SetText(const char* lpacNewText, bool lbAlreadyLocalised)
{
    CGS_ASSERT_AT(lpacNewText != 0,
        "lpacNewText", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 76 /* ARTIST 0x8246CC84 */);
    CGS_ASSERT_AT(mpTextFieldInst != 0,
        "mpTextFieldInst", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 77 /* ARTIST 0x8246CCAC */);

    static_cast<TextFieldInstance*>(mpTextFieldInst)->ChangeText(
        reinterpret_cast<const CgsUnicode::CgsUtf8*>(lpacNewText), lbAlreadyLocalised);
}

// ---- SetAutoSize @ 0x8246D488 --------------------------------------------
void TextFieldRef::SetAutoSize(bool lbAutoSize)
{
    CGS_ASSERT_STREAM_AT(mpTextFieldInst != 0,
    "Textfield must be constructed before we can set it to autosize", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 462);
    static_cast<TextFieldInstance*>(mpTextFieldInst)->SetAutoSize(lbAutoSize);
}

// ---- ClearText @ 0x8246CBD8 ------------------------------------------------
// [H1 wave 2026-08-25] Assert the handle, then blank the instance's text: the X360
// body calls the embedded apt string's SetText with the empty string (the same
// CgsAptString::SetText the instance-level SetText rides), not-already-localised.
// The old header note said "bodied in its own sibling TU" -- no such TU existed;
// the link found it the moment JunctionInfoComponent::SetEventNameText mounted.
void TextFieldRef::ClearText()
{
    CGS_ASSERT_AT(mpTextFieldInst != 0,
        "mpTextFieldInst", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 61 /* ARTIST 0x8246CC00 */);
    static_cast<TextFieldInstance*>(mpTextFieldInst)->ChangeText(
        reinterpret_cast<const CgsUnicode::CgsUtf8*>(""), false);
}

// ---- SetLocalisedText(id, type, numParams, ...) @ 0x8246CFF0 ----------------
// [H1 wave 2026-08-25] The varargs positional-parameter form: the X360 body spills
// the (const char* text, ParameterFormatType) pairs and forwards the va_list into
// LanguageManager::FormatTextV (@0x828651E8), then sets the resolved text
// (already localised) and returns 1 unconditionally. Asserts cpp:179/180.
bool TextFieldRef::SetLocalisedText(const char* lpcStringId, s32 liStringIdType,
                                    s32 liNumParams, ...)
{
    // ARTIST 0x8246D034..0x8246D0AC: the two streamed asserts (lines 179 / 180 = 0xB3 / 0xB4), `< 4` tested before `> 0`;
    // the va_list is started and the buffer address formed before the GetLanguageManager call (no language-manager local).
    CGS_ASSERT_STREAM_AT(lpcStringId != 0, "Text field is invalid in TextField::SetLocalisedText",
                         CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 179);
    CGS_ASSERT_STREAM_AT(liNumParams < 4 && liNumParams > 0, "Wrong number of Parameters int SetLocalisedText",
                         CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 180);

    va_list lArguments;
    va_start(lArguments, liNumParams);
    char lacBuffer[1024];
    GetLanguageManager()->FormatTextV(
        lacBuffer, 1024, lpcStringId,
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(liStringIdType),
        liNumParams, lArguments);
    va_end(lArguments);

    SetText(lacBuffer, true);
    return true;
}

// ---- SetLocalisedText(id, type) @ 0x8246CD00 -------------------------------
// Look the string id up / format it through the language manager into a 1KB local,
// then set the resolved text (already localised). The X360 body asserts the id
// pointer with the "Text field is invalid..." message (cpp:91 -- original-source
// quirk, reproduced) and range-checks the format type (cpp:92); both stream extra
// context on the console, folded static per convention.
bool TextFieldRef::SetLocalisedText(const char* lpcStringId, s32 liStringIdType)
{
    CGS_ASSERT_STREAM_AT(lpcStringId != 0, "Text field is invalid in TextField::SetLocalisedText", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 91);
    CGS_ASSERT_STREAM_AT(liStringIdType < 21, "Invalid Localisation Format supplied to TextField::SetLocalisedText", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 92);

    // DWARF (BrnFlaptTextFieldRef.h:42) `bool`, one local `char lBuffer[1024]` (cpp:94) and no language-manager local:
    // ARTIST computes the buffer address before the GetLanguageManager call (0x8246CE00) and ends `li r3,1` (0x8246CE2C).
    char lacBuffer[1024];
    GetLanguageManager()->FormatText(
        lacBuffer, 1024, lpcStringId,
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(liStringIdType));

    SetText(lacBuffer, true);
    return true;
}

// ---- SetLocalisedText(id, type, s32 value, valueFormat) @ 0x8246D2B0 --------
// [aimodule wave 2026-08-26] The single-INTEGER-parameter form, and the float form
// directly below is its line-for-line twin. The header already declared it (ADDITIVE
// GROW, "bodied in its own sibling TU") -- that TU never existed, so the declaration
// was a promise no compiler could keep and only the LINK could find it:
// BrnBoostMessageItem::SetText @0x82411B00 is its caller, and mounting that TU turned
// the promise into LNK2019. Reconstructed from the ARTIST body (an export HOLE --
// exported as sub_8246D2B0, identified by its baked assert path
// "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.cpp" line 254, which is why it sits HERE,
// ahead of the float sibling's 282).
//   assert the id (cpp:254) -> GetLanguageManager -> FormatTextFromInt(buf, 1024, id,
//   type, value, valueFormat) -> SetText(buf, /*already localised*/ true) -> return 1.
// ⚠️ The 1024 is the CONSOLE's: its stack slot is 1104 bytes but it passes 1024 as the
// cap, exactly as FormatTextFromFloat's caller does. Reproduced, not "fixed".
bool TextFieldRef::SetLocalisedText(const char* lpcStringId, s32 liStringIdType,
                                    s32 liValue, s32 liValueFormatType)
{
    // ARTIST 0x8246D2D0: the streamed assert (path and line 254 = 0xFE) and no language-manager local: the buffer
    // address is formed before the GetLanguageManager call, as in the (id, type) overload.
    CGS_ASSERT_STREAM_AT(lpcStringId != 0, "Text field is invalid in TextField::SetLocalisedText",
                         CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 254);

    char lacBuffer[1024];
    GetLanguageManager()->FormatTextFromInt(
        lacBuffer, 1024, lpcStringId,
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(liStringIdType),
        liValue,
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(liValueFormatType));

    SetText(lacBuffer, true);
    return true;
}

// ---- SetLocalisedText(id, type, f32 value, valueFormat) @ 0x8246D398 --------
// [H1 wave 2026-08-25] The single-float-parameter form (the odometer's mileage
// readout path): assert the id (cpp:282), resolve + format through
// LanguageManager::FormatTextFromFloat (@0x82865878), set the resolved text
// (already localised), return 1 unconditionally.
bool TextFieldRef::SetLocalisedText(const char* lpcStringId, s32 liStringIdType,
                                    f32 lfValue, s32 liValueFormatType)
{
    // ARTIST 0x8246D3BC: the same, line 282 (0x11A).
    CGS_ASSERT_STREAM_AT(lpcStringId != 0, "Text field is invalid in TextField::SetLocalisedText",
                         CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 282);

    char lacBuffer[1024];
    GetLanguageManager()->FormatTextFromFloat(
        lacBuffer, 1024, lpcStringId,
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(liStringIdType),
        lfValue,
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(liValueFormatType));

    SetText(lacBuffer, true);
    return true;
}

// (The s32 SetLocalisedText overload @0x8246D2B0 was independently reconstructed by two
// sessions on 2026-08-26; the rebase kept the aimodule-wave copy above -- identical body,
// its banner carries the export-hole identification.)

// ---- SetLocalisedText(id, type, n, params, formats) @ 0x8246D158 ------------
// The positional-parameter array form: resolve + format the id with liNumParams
// (1..3) parameters through the language manager's array formatter, then set the
// resolved text (already localised). Asserts per the X360 (cpp:221/222; streamed
// context folded static). Always returns true (the X360 returns 1 regardless of
// the formatter's own result).
bool TextFieldRef::SetLocalisedText(const char* lpcStringId, s32 liStringIdType,
                                    s32 liNumParams, const char* const* lppcParams,
                                    const s32* lpeParamFormatTypes)
{
    CGS_ASSERT_STREAM_AT(lpcStringId != 0, "Text field is invalid in TextField::SetLocalisedText", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 221);
    // ARTIST 0x8246D200 tests `< 4` before `> 0` (`cmpwi 4 ; bge`, then `bgt`), and forms the buffer address before the
    // GetLanguageManager call (0x8246D26C), so there is no language-manager local.
    CGS_ASSERT_STREAM_AT(liNumParams < 4 && liNumParams > 0, "Wrong number of Parameters int SetLocalisedText", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 222);

    char lacBuffer[1024];
    GetLanguageManager()->Obsolete_FormatTextByArray(
        lacBuffer, 1024, lpcStringId,
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(liStringIdType),
        liNumParams, lppcParams,
        reinterpret_cast<const CgsLanguage::LanguageManager::ParameterFormatType*>(lpeParamFormatTypes));

    SetText(lacBuffer, true);
    return true;
}

// ---- SetLocalisedText(f32 value, format) @ 0x8246CE38 -----------------------
// [H2 wave 2026-08-25] The bare-value float form (the timer field's readout path,
// format 2 == the timer format; RoadRuleComponent::RefreshBestData's best-time
// readout): range-check the format (cpp:114), render the value through the language
// manager's f32 formatter into a 64-cap stack buffer, set the resolved text
// (already localised), return 1 unconditionally.
bool TextFieldRef::SetLocalisedText(f32 lfValue, s32 liFormatType)
{
    CGS_ASSERT_STREAM_AT(liFormatType < 21,
        "Invalid Localisation Format supplied to TextField::SetLocalisedText",
            "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptTextFieldRef.cpp", 114);

    char lacBuffer[64];
    GetLanguageManager()->FormatText(
        lacBuffer, 64, lfValue,
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(liFormatType));

    SetText(lacBuffer, true);
    return true;
}

// ---- SetLocalisedText(s32 value, format) @ 0x8246CF18 -----------------------
// [H2 wave 2026-08-25] The bare-value integer sibling (RoadRuleComponent::
// RefreshBestData's best-crash readout, format 14 == the money format): same shape
// as the float form over the s32 formatter (cpp:137 assert).
bool TextFieldRef::SetLocalisedText(s32 liValue, s32 liFormatType)
{
    CGS_ASSERT_STREAM_AT(liFormatType < 21,
        "Invalid Localisation Format supplied to TextField::SetLocalisedText",
            "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptTextFieldRef.cpp", 137);

    char lacBuffer[64];
    GetLanguageManager()->FormatText(
        lacBuffer, 64, liValue,
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(liFormatType));

    SetText(lacBuffer, true);
    return true;
}

// ---- SetColour(Vector4) @ 0x8246E120 ----------------------------------------
// [H2 wave 2026-08-25] Repack the colour's RGB lanes (each lane * 255, truncated --
// the X360 fctidz chain) into the field instance's packed text colour
// (mAptString.mTextObject.mTextColour @ instance+0x14), leaving the ALPHA byte as it
// stands (the X360 never touches the top byte). The w lane is ignored.
void TextFieldRef::SetColour(Vector4 lv4Colour)
{
    CGS_ASSERT_AT(mpTextFieldInst != 0, "mpTextFieldInst", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 423);   // cpp:423 (non-gating)

    // DWARF (BrnFlaptTextFieldRef.cpp:426..:428) names the three bytes luNewR / luNewG / luNewB (uint8_t) and calls the
    // vector `operator*<VectorAxisX|Y|Z>` and VecFloat::operator float once per channel (the VMX forms, D16).
    const u8 luNewR = static_cast<u8>(static_cast<f32>(lv4Colour.GetX() * 255.0f));
    const u8 luNewG = static_cast<u8>(static_cast<f32>(lv4Colour.GetY() * 255.0f));
    const u8 luNewB = static_cast<u8>(static_cast<f32>(lv4Colour.GetZ() * 255.0f));

    // The alpha byte stays. ARTIST reloads the instance pointer for each channel (lwz r?,0(r31) at 0x8246E18C /
    // 0x8246E250 / 0x8246E26C), so the colour is reached through the field's instance at each store.
    static_cast<TextFieldInstance*>(mpTextFieldInst)->GetTextObject().mTextColour.SetRed(luNewR);
    static_cast<TextFieldInstance*>(mpTextFieldInst)->GetTextObject().mTextColour.SetGreen(luNewG);
    static_cast<TextFieldInstance*>(mpTextFieldInst)->GetTextObject().mTextColour.SetBlue(luNewB);
}

// ---- GetText @ 0x8246E0C0 ---------------------------------------------------
// [stunt-readout wave A8 2026-08-27] Read the field's current text back. Three
// instructions of body: assert the handle (cpp:408) and tail-call
// CgsGui::CgsAptString::GetText @0x8246D9A0 on it.
//
// The console passes the INSTANCE pointer straight into the apt-string accessor
// (`lwz r3, 0(r31)` then `bl`), which is legal there only because TextFieldInstance
// embeds its CgsAptString at +0x00. On the host the two are distinct types, so the
// identity is spelled out through TextFieldInstance::GetAptString().
//
// The apt string hands back its cached UTF-8 buffer (mTextObject.mpUtf8String, X360
// +0x74); this Ref's declared return type is the plain `const char*` its callers
// (EventInfoComponent::UpdateStuntAttack @0x82429C08's stunt-name hand-off,
// InGameMessagesComponent::RefreshString, the FriendsList branch handlers) feed
// straight into SetText / PlayerName::Construct, so the code-unit pointer is
// re-spelled -- no conversion happens on the console either.
const char* TextFieldRef::GetText() const
{
    CGS_ASSERT_AT(mpTextFieldInst != 0,
        "mpTextFieldInst", CGS_ARTIST_BRNFLAPTTEXTFIELDREF_FILE, 408 /* ARTIST 0x8246E0E8 */);   // cpp:408 (non-gating)

    return reinterpret_cast<const char*>(
        static_cast<const TextFieldInstance*>(mpTextFieldInst)->GetAptString().GetText());
}

}

#undef CGS_ARTIST_FILE
