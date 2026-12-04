// ===================================================================================
// BrnGui::FlaptHelpItem  -- apt help line (text + two button icons)
//   GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptHelpItem.cpp
//
//   Construct @ 0x8241D198
//   Prepare   @ 0x82428070
//   SetItem   @ 0x8241D338
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. All are non-static members (asm:
// r3 = this). Member access is BY NAME throughout; the X360 Begin/StrStream/Fire/End
// dev-assert sequences fold into CGS_ASSERT(cond,"msg") per the module house style.
//
// The X360 inlined the per-icon base init (state interface + invalidate the movie-clip
// handle) into Construct, and inlined the per-button "set glyph" (store the button enum
// + goto-and-stop the glyph clip on maButtonIdentifiers[button]) into SetItem; both are
// reconstructed here as direct named member access on the embedded button icons (the
// access HelpItem is granted via the friend declaration in BrnFlaptButtonIcon.h).
// ===================================================================================
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptHelpItem.h"

#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"             // BrnFlapt::FileRef
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CGS_ASSERT_STREAM_AT

#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptHelpItem.cpp"

namespace BrnGui
{
    // @ 0x8241D198 -- bind the state interface into the help item and both embedded
    // button icons, and invalidate every clip/text handle.
    void FlaptHelpItem::Construct(const char* lacName,
                                  CgsGui::StateInterface* lpStateInterface,
                                  const char* /*lpcParentName*/)
    {
        CGS_ASSERT_STREAM_AT(lacName != NULL, "Invalid name", CGS_ARTIST_FILE, 45);
        CGS_ASSERT_STREAM_AT(lpStateInterface != NULL, "Invalid state interface", CGS_ARTIST_FILE, 46);

        // Help item's own base (BrnGuiFlaptComponent.h:113 assert, interface, clip cleared).
        BrnFlaptComponent::Construct(lpStateInterface);

        // Construct both flanking button icons (X360 inlined their base init here).
        mIconLeft.Construct(lacName, lpStateInterface, 0);
        mIconRight.Construct(lacName, lpStateInterface, 0);

        // Invalidate the text-field handle.
        mTextField.SetInvalid();
    }

    // @ 0x82428070 -- bind the help item's own clip, prepare + set up both button
    // icons, then bind the "TextField" child text field.
    void FlaptHelpItem::Prepare(const char* lacName, const BrnFlapt::FileRef& lFlaptFile)
    {
        // Bind + reset this help item's own movie clip (bare-name lookup, no parent).
        BrnFlaptComponent::Prepare(lacName, lFlaptFile, 0);

        // Prepare and initialise the two flanking button icons as named child
        // components ("<lacName>_ButtonLeft" / "<lacName>_ButtonRight").
        mIconLeft.BrnFlaptComponent::Prepare("ButtonLeft", lFlaptFile, lacName);
        mIconLeft.Setup();

        mIconRight.BrnFlaptComponent::Prepare("ButtonRight", lFlaptFile, lacName);
        mIconRight.Setup();

        // Bind the help item's "TextField" child text field.
        mTextField = mAptRef.FindChildTextField("TextField");
    }

    // The child button-icon component names (the @0x82428188 assert text names the
    // original KAC_ constants; the Prepare(name,file) overload above binds the same
    // children as "<name>_ButtonLeft"/"<name>_ButtonRight" composites).
    static const char* const KAC_ICONLEFT  = "ButtonLeft";
    static const char* const KAC_ICONRIGHT = "ButtonRight";

    // @ 0x82428188 -- rebind the help item onto an already-located movie clip:
    // adopt lpMovieClipRef as this item's own clip (the base Prepare, with its
    // NULL + timeline-reset asserts), recursively locate the two child button-icon
    // clips under it, adopt + set up both icons, then bind the "TextField" child.
    void FlaptHelpItem::Prepare(const BrnFlapt::MovieClipRef* lpMovieClipRef)
    {
        BrnFlaptComponent::Prepare(lpMovieClipRef);

        // The finds sit inside the asserts (ARTIST 0x824281B8 / 0x824281FC `cmplwi r11,1 ; beq`: `true == call`), whose
        // baked lines are 93 / 94 (li r5,0x5D / 0x5E); a failed find does not stop the binding.
        BrnFlapt::MovieClipRef lLeftButtonMovieClipRef;
        CGS_ASSERT_AT(true == lpMovieClipRef->TryFindChildComponentRecursively(KAC_ICONLEFT, &lLeftButtonMovieClipRef),
                   "true == lpMovieClipRef->TryFindChildComponentRecursively( KAC_ICONLEFT, &lLeftButtonMovieClipRef )",
                   CGS_ARTIST_FILE, 93);

        BrnFlapt::MovieClipRef lRightButtonMovieClipRef;
        CGS_ASSERT_AT(true == lpMovieClipRef->TryFindChildComponentRecursively(KAC_ICONRIGHT, &lRightButtonMovieClipRef),
                   "true == lpMovieClipRef->TryFindChildComponentRecursively( KAC_ICONRIGHT, &lRightButtonMovieClipRef )",
                   CGS_ARTIST_FILE, 94);

        mIconLeft.BrnFlaptComponent::Prepare(&lLeftButtonMovieClipRef);
        mIconLeft.Setup();

        mIconRight.BrnFlaptComponent::Prepare(&lRightButtonMovieClipRef);
        mIconRight.Setup();

        mTextField = mAptRef.FindChildTextField("TextField");
    }

    // @ 0x8241D338 -- set the help text and both flanking button glyphs.
    void FlaptHelpItem::SetItem(const char* lpText,
                                FlaptButtonIconComponent::EPadButton leButtonLeft,
                                FlaptButtonIconComponent::EPadButton leButtonRight,
                                bool /*lbRemapButtons*/)
    {
        CGS_ASSERT_STREAM_AT(lpText != NULL, "Invalid text string", CGS_ARTIST_FILE, 117);
        // NOTE: matches the X360 asm exactly (0x8241D3DC-0x8241D3EC): the first
        // range check mixes leButtonLeft's sign test with leButtonRight's upper
        // bound (no upper-bound test on leButtonLeft here); the second check
        // below re-tests leButtonRight fully. This looks like an original-source
        // quirk, not a decompiler artifact -- reproduced verbatim.
        CGS_ASSERT_STREAM_AT(leButtonLeft >= 0 && leButtonRight < FlaptButtonIconComponent::E_PADBUTTON_COUNT,
                             "Invalid button state", CGS_ARTIST_FILE, 118);
        CGS_ASSERT_STREAM_AT(leButtonRight >= 0 && leButtonRight < FlaptButtonIconComponent::E_PADBUTTON_COUNT,
                             "Invalid button state", CGS_ARTIST_FILE, 119);

        // Left glyph: remember the button and stop its clip on the matching label.
        mIconLeft.meButton = leButtonLeft;
        mIconLeft.mAptButtonRef.GotoAndStopLabel(
            FlaptButtonIconComponent::maButtonIdentifiers[leButtonLeft]);

        // Right glyph.
        mIconRight.meButton = leButtonRight;
        mIconRight.mAptButtonRef.GotoAndStopLabel(
            FlaptButtonIconComponent::maButtonIdentifiers[leButtonRight]);

        // The help text (literal, not localised here).
        mTextField.SetText(lpText, false);
    }
}
