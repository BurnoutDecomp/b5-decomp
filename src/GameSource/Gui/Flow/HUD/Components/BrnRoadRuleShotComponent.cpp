#include "GameSource/Gui/Flow/HUD/Components/BrnRoadRuleShotComponent.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnRoadRuleShotComponent.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                // CgsCore::SPrintf
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // StateInterface::GetAccessPointers
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                   // GuiAccessPointers::GetGuiCache
#include "GameSource/Gui/BrnGuiCache.h"                                // the road-rule-shot block + player records
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h" // InGamePlayerStatusData

// BrnGui::RoadRuleShotComponent -- reconstructed from BURNOUT_X360_ARTIST.XEX
// (DWARF primary file BrnRoadRuleShotComponent.cpp; member/constant names
// verbatim from the DecFIGS DWARF).
//
// Bodied here (6 ledger functions):
//   Construct @0x82424600   Prepare @0x82424690   SetupComponent @0x824151F0
//   Show      @0x82415598   Snap    @0x82415620   Hide           @0x82415790

namespace BrnGui
{

// DWARF cpp:23 -- the per-component-state frame names (X360 off_82F24F60;
// both strings read from the XEX).
const char* RoadRuleShotComponent::KAPC_COMPONENT_STATE_FRAME_NAMES[RoadRuleShotComponent::E_COMPONENT_STATE_COUNT] =
{
    "Ruler",   // E_COMPONENT_STATE_NEW_RULER
    "Loser",   // E_COMPONENT_STATE_OLD_LOSER
};

// DWARF cpp:29-:37 -- the template string id + the clip/textfield names.
const char RoadRuleShotComponent::KAC_TEMPLATE_ON_ROAD_STRING_ID[21]        = "HUDMESSAGE_ON_PLAYER";
const char RoadRuleShotComponent::KAC_GAMERTAG_TEXTFIELD_MOVIECLIP_NAME[12] = "gamertag_mc";
const char RoadRuleShotComponent::KAC_ROAD_NAME_TEXTFIELD_MOVIECLIP_NAME[12] = "roadName_mc";
const char RoadRuleShotComponent::KAC_RULE_STATE_TEXTFIELD_MOVIECLIP_NAME[12] = "RuleText_mc";
const char RoadRuleShotComponent::KAC_GAMERTAG_TEXTFIELD_NAME[13]           = "gamertag_txt";
const char RoadRuleShotComponent::KAC_ROAD_NAME_TEXTFIELD_NAME[13]          = "roadName_txt";
const char RoadRuleShotComponent::KAC_RULE_STATE_TEXTFIELD_NAME[13]        = "RuleText_txt";

// @ 0x82424600 -- cpp:58. The X360 re-inlines the base icon Construct (the
// BrnGuiFlaptComponent.h:113 interface tripwire + the clip clear + the
// state-hash reset); expressed as the committed base call, then the derived
// latches: no component state yet, and the three text-field refs cleared
// (the anim-clip ref is left as Construct found it, per the asm).
void RoadRuleShotComponent::Construct(const void* lpDEBUGName,
                                      CgsGui::StateInterface* lpStateInterface,
                                      const void* lpcParentName)
{
    FlaptIconComponent::Construct(lpDEBUGName, lpStateInterface, lpcParentName);
    // ARTIST 0x82424658 / 0x8242465C: the component state (+0x18) is stored before the frame-name pointer (+0x14).
    meComponentState  = E_COMPONENT_STATE_INVALID;
    mpcComponentState = 0;
    mGamertagTextfield.SetInvalid();
    mRoadNameTextfield.SetInvalid();
    mRuleStateTextfield.SetInvalid();
}

// @ 0x82424690 -- cpp:92. The base icon Prepare re-inlined verbatim (the
// BrnGuiFlaptIconComponent.cpp:65 / BrnGuiFlaptComponent.h:133 /
// BrnFlaptMovieClipRef.h:272 tripwires + the clip bind + ResetTimeline + the
// state-hash reset); the parent prefix is folded away (FindComponent gets the
// bare name), giving the DWARF's 2-param derived shape.
void RoadRuleShotComponent::Prepare(const char* lacName, const BrnFlapt::FileRef& lFile)
{
    FlaptIconComponent::Prepare(lacName, lFile, 0);
}

// @ 0x824151F0 -- cpp:148. Configure the shot for a rule change: validate the
// player state (validated ONLY -- the body never reads it again, faithful),
// format the road id, latch the Ruler/Loser frame from the ruler flag and jump
// the icon clip to it, then resolve the anim clip's three text-field wells
// (each: find the "<x>_mc" marker recursively, hide it, and bind the "<x>_txt"
// field beside it in its parent) and fill the three lines.
void RoadRuleShotComponent::SetupComponent(EPlayerState lePlayerState,
                                           bool lbLocalPlayerNewRuler,
                                           const char* lpcGamertag,
                                           CgsID lRoadId, bool lbTimeRule)
{
    // ARTIST 0x82415264 and 0x8241528C stream the message and the state value.
    CGS_ASSERT_STREAM_AT(lePlayerState < E_PLAYER_STATE_COUNT,
                         "Invalid EPlayerState : " << lePlayerState, CGS_ARTIST_FILE, 150);

    char lacRoadId[13];
    CgsCore::SPrintf(lacRoadId, 12, "%llu", lRoadId);
    lacRoadId[12] = 0;

    const char* lpcRuleStateStringId;
    if (lbLocalPlayerNewRuler)
    {
        meComponentState    = E_COMPONENT_STATE_NEW_RULER;
        lpcRuleStateStringId = lbTimeRule ? "SMUG_SHOT_YOU_WON_TIME"
                                          : "SMUG_SHOT_YOU_WON_CRASH";
    }
    else
    {
        meComponentState    = E_COMPONENT_STATE_OLD_LOSER;
        lpcRuleStateStringId = lbTimeRule ? "SMUG_SHOT_YOU_LOST_TIME"
                                          : "SMUG_SHOT_YOU_LOST_CRASH";
    }

    mpcComponentState = KAPC_COMPONENT_STATE_FRAME_NAMES[meComponentState];
    SetState(mpcComponentState);   // the live vtable dispatch (slot 3)

    mAnimationMovieClip = mAptRef.FindChildMovieClipOnFrame("anim_mc");

    // ---- the gamertag well ----
    BrnFlapt::MovieClipRef lTextFieldComponent;
    BrnFlapt::MovieClipRef lParent;
    CGS_ASSERT_AT(mAnimationMovieClip.TryFindChildComponentRecursively(
                   KAC_GAMERTAG_TEXTFIELD_MOVIECLIP_NAME, &lTextFieldComponent),
               "mAnimationMovieClip.TryFindChildComponentRecursively( KAC_GAMERTAG_TEXTFIELD_MOVIECLIP_NAME, &lTextFieldComponent )", CGS_ARTIST_FILE, 197);   // :197 (non-gating)
    lTextFieldComponent.SetVisible(false);
    lParent = lTextFieldComponent.GetParent();
    mGamertagTextfield = lParent.FindChildTextField(KAC_GAMERTAG_TEXTFIELD_NAME);

    // ---- the road-name well ----
    CGS_ASSERT_AT(mAnimationMovieClip.TryFindChildComponentRecursively(
                   KAC_ROAD_NAME_TEXTFIELD_MOVIECLIP_NAME, &lTextFieldComponent),
               "mAnimationMovieClip.TryFindChildComponentRecursively( KAC_ROAD_NAME_TEXTFIELD_MOVIECLIP_NAME, &lTextFieldComponent )", CGS_ARTIST_FILE, 202);   // :202 (non-gating)
    lTextFieldComponent.SetVisible(false);
    lParent = lTextFieldComponent.GetParent();
    mRoadNameTextfield = lParent.FindChildTextField(KAC_ROAD_NAME_TEXTFIELD_NAME);

    // ---- the rule-state well ----
    CGS_ASSERT_AT(mAnimationMovieClip.TryFindChildComponentRecursively(
                   KAC_RULE_STATE_TEXTFIELD_MOVIECLIP_NAME, &lTextFieldComponent),
               "mAnimationMovieClip.TryFindChildComponentRecursively( KAC_RULE_STATE_TEXTFIELD_MOVIECLIP_NAME, &lTextFieldComponent )", CGS_ARTIST_FILE, 207);   // :207 (non-gating)
    lTextFieldComponent.SetVisible(false);
    lParent = lTextFieldComponent.GetParent();
    mRuleStateTextfield = lParent.FindChildTextField(KAC_RULE_STATE_TEXTFIELD_NAME);

    // ---- the three lines (the varargs SetLocalisedText, one (value, format)
    // pair each; the rule-state line is the plain id form) ----
    if (lbLocalPlayerNewRuler)
    {
        mGamertagTextfield.SetLocalisedText("STRIKE_A_POSE", 9, 1, lpcGamertag, 0);
    }
    else
    {
        mGamertagTextfield.SetLocalisedText("HUDMESSAGE_YELLOW_STRING", 9, 1, lpcGamertag, 0);
    }
    mRoadNameTextfield.SetLocalisedText(KAC_TEMPLATE_ON_ROAD_STRING_ID,
                                        9, 1, lacRoadId, 9);
    mRuleStateTextfield.SetLocalisedText(lpcRuleStateStringId, 9);
}

// @ 0x82415598 -- cpp:253.
void RoadRuleShotComponent::Show(bool lbPose)
{
    CGS_ASSERT_AT(0 != mpcComponentState, "NULL != mpcComponentState", CGS_ARTIST_FILE, 255);   // :255 (non-gating)
    // One call per arm (tail-merged: &mAnimationMovieClip formed once @0x824155E4).
    if (lbPose)
        mAnimationMovieClip.GotoAndPlayLabel("pose");
    else
        mAnimationMovieClip.GotoAndPlayLabel("transin");
}

// @ 0x82415620 -- cpp:295. Jump the anim clip to "showing"/"snap", then -- when
// the cache's captured-line gate is set -- scan the eight online player records
// for the shot opponent's race car and fill the gamertag line with
// "CAPTURED_FOR <that record's player name>".
void RoadRuleShotComponent::Snap(bool lbImmediately)
{
    CGS_ASSERT_AT(0 != mpcComponentState, "NULL != mpcComponentState", CGS_ARTIST_FILE, 297);   // :297 (non-gating)

    // One call per arm (PS3 line table :313 test, :315 / :319 the two GotoAndPlayLabel calls).
    if (lbImmediately)
        mAnimationMovieClip.GotoAndPlayLabel("showing");
    else
        mAnimationMovieClip.GotoAndPlayLabel("snap");

    // The asserting access chain (CgsGuiStateInterface.h:344 "mpAccessPointers
    // != NULL" / CgsGuiShared.h:186 "mpGuiCache", both non-gating); DWARF local lpGuiCache (:324).
    GuiCache* lpGuiCache = mpStateInterface->GetAccessPointers()->GetGuiCache();

    if (lpGuiCache->GetRoadRuleShotCapturedLineGate())   // :326
    {
        // DWARF's call list: GetRoadRuleShotOpponentARCI, then the header-inline GetOnlinePlayerInfo(EActiveRaceCarIndex)
        // (the eight-slot scan, BrnGuiCache.h:3432..3436, no index asserts).
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpInfo =
            lpGuiCache->GetOnlinePlayerInfo(static_cast<EActiveRaceCarIndex>(lpGuiCache->GetRoadRuleShotOpponentARCI()));

        // FAITHFUL QUIRK: the X360 offsets to the record's player name (+256)
        // with NO null guard -- a missed scan hands SetLocalisedText the bare
        // +0x100 offset as the text pointer. Reproduced verbatim.
        const char* lpcRulerName = reinterpret_cast<const char*>(
            reinterpret_cast<const u8*>(lpInfo) + 256);
        mGamertagTextfield.SetLocalisedText("CAPTURED_FOR", 9, 1, lpcRulerName, 0);   // :334
    }
}

// @ 0x82415790 -- cpp:349.
void RoadRuleShotComponent::Hide()
{
    if (meComponentState != E_COMPONENT_STATE_INVALID)
        mAnimationMovieClip.GotoAndPlayLabel("transout");
}

}
