#include "GameSource/Gui/Flow/HUD/Components/BrnBoostMessageItem.h"
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"   // CgsLanguage::LanguageManager::E_FORMAT_INTEGER

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                   // CGS_ASSERT
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"                                    // BrnFlapt::FileRef
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponentUtils.h"    // BrnGui::AttachToTextFieldComponent
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#define CGS_ARTIST_BRNBOOSTMESSAGEITEM_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnBoostMessageItem.cpp"
// BrnGui::BoostMessageItem -- reconstructed from BURNOUT_X360_ARTIST.XEX (DWARF
// primary file GameSource/Gui/Flow/HUD/Components/BrnBoostMessageItem.cpp).
//
// Bodied here (5 ledger functions):
//   Construct @0x82411A18   Prepare @0x82420050   SetText @0x82411B00
//   SetTransition @0x82420158                     UpdateBoostType @0x82411BD0


#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnBoostMessageItem.cpp"

namespace BrnGui
{

namespace
{
    const s32 KI_STRING_ID_LOOKUP  = 9;    // the id-lookup StringIdType both SetText paths pass
}

// DWARF BrnBoostMessageItem.h:124..:129.
const char BoostMessageItem::macBoostTextFieldName[] = "MessageTextField";       // 0x8204B918
const char BoostMessageItem::macBoostTransitionIdent[] = "apt_Transition";       // 0x8204B92C
const char BoostMessageItem::macBoostTransitionType[] = "apt_TransitionType";    // 0x8204B93C
const char BoostMessageItem::macBoostBackingType[] = "apt_BackingType";          // 0x8204B950

const char* BoostMessageItem::KAPC_TRANSITION_FRAMES[3] =
{
    "TransitionIn", "TransitionOut", "Reset",             // XEX .data @0x82F24988
};
const char* BoostMessageItem::KAPC_BOOST_TYPE_FRAMES[3] =
{
    "danger", "aggression", "stunt",                      // XEX .data @0x82F24994
};





























// (layout: the next definition sits on its DecFIGS line, BrnBoostMessageItem.cpp:67)
// @ 0x82411A18 -- cpp:69. The streamed "Invalid state interface" tripwire fires
// ahead of the base Construct's own h:113 one (both non-gating on the X360);
// then the field/backing invalidations and the latch seeds.
void BoostMessageItem::Construct(const char* /*lpacName*/, CgsGui::StateInterface* lpStateInterface,
                                 const char* /*lpacParentName*/)
{
    CGS_ASSERT_STREAM_AT(lpStateInterface != 0, "Invalid state interface", CGS_ARTIST_BRNBOOSTMESSAGEITEM_FILE, 69);   // :69 (streamed; folded)
    BrnFlaptComponent::Construct(lpStateInterface);                 // the h:113 tripwire + iface store + clip clear
    mMessageText.SetInvalid();
    mBackingRef.SetInvalid();
    mbInTransition = false;
    meCurrentBoostType     = -1;
}




















// (layout: the next definition sits on its DecFIGS line, BrnBoostMessageItem.cpp:101)
// @ 0x82420050 -- the base Prepare (find + bind + the MovieClipRef.h:272 tripwire
// + timeline reset; no parent prefix), then the text field under
// "MessageTextField" within this component's name and the "backing_mc" child.
void BoostMessageItem::Prepare(const char* lpacName, const BrnFlapt::FileRef& lrFile)
{
    BrnFlaptComponent::Prepare(lpacName, lrFile, 0);   // inlined on the X360

    mMessageText = AttachToTextFieldComponent(
        "BoostMessage_text", macBoostTextFieldName, lpacName, lrFile);

    mBackingRef = mAptRef.FindChildMovieClip("backing_mc");
}






























































// (layout: the next definition sits on its DecFIGS line, BrnBoostMessageItem.cpp:177)
// @ 0x82411B00 -- cpp:179. Localised text with the boost amount as the single
// integer parameter when non-negative, else the plain id lookup.
void BoostMessageItem::SetText(const char* lpcText, s32 liBoostAmount)
{
    CGS_ASSERT_STREAM_AT(lpcText != 0, "Invalid text pointer", CGS_ARTIST_BRNBOOSTMESSAGEITEM_FILE, 179);   // :179 (streamed; folded)

    if (liBoostAmount < 0)
        mMessageText.SetLocalisedText(lpcText, KI_STRING_ID_LOOKUP);
    else
        mMessageText.SetLocalisedText(lpcText, KI_STRING_ID_LOOKUP,
                                           liBoostAmount, CgsLanguage::LanguageManager::E_FORMAT_INTEGER);   // @0x8246D2B0
}

















// (layout: the next definition sits on its DecFIGS line, BrnBoostMessageItem.cpp:208)
// @ 0x82420158 -- cpp:211/:213. Both tripwires streamed on the X360 (folded
// static, non-gating -- the transition still plays); then the latch + the frame
// + the backing refresh.
void BoostMessageItem::SetTransition(ETransition leTransition, s32 leBoostType)
{
    // The parameter is the DWARF enum (signed): ARTIST tests `>= 0` and `< 3` (0x82420188 / 0x8242019C).
    CGS_ASSERT_STREAM_AT(leTransition >= E_TRANSITION_ON && leTransition < E_TRANSITION_MAX, "Unrecognised transition type", CGS_ARTIST_BRNBOOSTMESSAGEITEM_FILE, 211);                            // :211
    CGS_ASSERT_STREAM_AT(!mbInTransition,
    "Should not transition when transition already in progress", CGS_ARTIST_BRNBOOSTMESSAGEITEM_FILE, 213);                  // :213

    mbInTransition = true;
    mAptRef.GotoAndPlayLabel(KAPC_TRANSITION_FRAMES[leTransition]);   // @0x8246F3E8
    UpdateBoostType(leBoostType);
}













































// (layout: the next definition sits on its DecFIGS line, BrnBoostMessageItem.cpp:266)
// @ 0x82411BD0 -- cpp:268/:269. The bounds asserts keep the original BrnWorld
// enum spelling; -1 leaves the backing untouched.
void BoostMessageItem::UpdateBoostType(s32 leBoostType)
{
    CGS_ASSERT_AT(leBoostType >= -1,
        "leBoostType >= BrnWorld::E_BOOST_TYPE_NONE", CGS_ARTIST_FILE, 268 /* ARTIST 0x82411BFC */);   // :268 (non-gating)

    CGS_ASSERT_AT(leBoostType < 3,
        "leBoostType < BrnWorld::E_BOOST_TYPE_COUNT", CGS_ARTIST_FILE, 269 /* ARTIST 0x82411C20 */);   // :269 (non-gating)


    if (leBoostType != -1 && leBoostType != meCurrentBoostType)
    {
        meCurrentBoostType = leBoostType;
        mBackingRef.GotoAndStopLabel(KAPC_BOOST_TYPE_FRAMES[leBoostType]);   // @0x8246F498
    }
}

}

#undef CGS_ARTIST_FILE
