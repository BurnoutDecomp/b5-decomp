#include "GameSource/Gui/Flow/HUD/Components/BrnRoadRuleComponent.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/hud/Components/BrnRoadRuleComponent.cpp"
#define CGS_ARTIST_FILE_BRNFLAPTMOVIECLIPREF_H "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipRef.h"
#include <cmath>                                                       // std::sqrt (the VMX rsqrt chain)
#include <cstring>                                                     // strncpy / strlen (X360 inlined copies)
#include <cstdlib>
#include <cstddef>

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"                    // CGS_ASSERT_STREAM_AT (streamed rule-type messages)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                // CgsCore::SPrintf
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"        // FormatCurrencyString
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEventWrapper
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // StateInterface (OutputGuiEvent / GetLanguageManager)
#include "GameSource/Gui/BrnGuiCache.h"                                // GuiCache (mode / score-mode / in-event gate / player name)
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                  // GuiEventRequestTraining (id 572)
#include "GameSource/GameState/BrnGameStateSharedIO.h"                 // GsmIO::EGameModeType (in-event colouring gate)
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"                      // BrnFlapt::FileRef::FindComponent
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"            // MovieClipInstance::ResetTimeline
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponentUtils.h" // AttachToTextFieldComponent
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptRoadSignIconComponent.h" // FlaptRoadSignIconComponent
#include "SharedClasses/StreetData/BrnStreetData.h"                    // KI_INVALID_ROAD_INDEX (dword_820A766C)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"                  // GetVecFloat_One / GetVecFloat_NegativeOne

// ============================================================================
#define CGS_ARTIST_BRNROADRULECOMPONENT_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnRoadRuleComponent.h"
#define CGS_ARTIST_FILE_BRNGUIFLAPTCOMPONENT_H "..\\..\\..\\GameSource\\Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponent.h"
// BrnGui::RoadRuleComponent -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// HUD H2 (2026-08-25): the FULL lifecycle/handler set, written from the banked
// decompile+asm of all 28 ledger functions (scratch h2_roadrule_dump.txt) plus the
// closure reads (h2_dump2..8.txt). Bodied here:
//   Construct                 @0x8242ABD0    Prepare                @0x82442170
//   Update                    @0x824356C8    UpdateCurrentTime      @0x8243F540
//   UpdateRoadSignDistances   @0x8242FFE0    UpdateRoadSignDistance @0x8242AFF8
//   HandleEnterRoadEvent      @0x82413DD0    HandleRoadRuleTargetUpdate @0x824355A0
//   HandleRoadRuleBegin       @0x8243EDB8    HandleRoadRuleEnd      @0x8243F098
//   SwitchModes               @0x8243F2D0    InitialiseMode         @0x8243F890
//   EndTimers                 @0x82438078    TransitionComplete     @0x82441550
//   TransitionCompleteCallback @0x82441778   ShowRoadRules          @0x8243F8B8
//   ShowUpcomingRoads         @0x8243FAD8    UpdateUpcomingRoadSign @0x8243FC88
//   GetNameOfRule             @0x82413FF8    GetSignOffsetSizeAdjustment @0x824140F8
//   RefreshBestData           @0x824226B0    GetRoadSignColour      @0x82422918
//   RefreshSignColours        @0x82430050    AnimateCurrentTime     @0x82438298
//   SetUpcomingRoadAnimation  @0x82438598
// plus the earlier slice (IsSameAsCurrentRoad @0x82410458, ShouldUseInEventColouring
// @0x82410568, SetCurrentSignState @0x82410640, UpdateUpcomingRoadLeaders @0x82410720,
// SetCachePointer @0x82473520) and the X360-inlined helpers AnimateCurrentCrash /
// IsCurrentTimeLeaving / IsRoadRuleTime / IsRoadRuleCrash (each inline is attested at
// its call sites -- the DWARF declares all four).
//
// H2 CORRECTION (attested twice): the old SetCurrentSignState slot-mapping FLAG is
// resolved. Prepare binds this+0x0C = "animatedRoadSign_mc" (mRoadSignAnimationsMC),
// +0x14 = "rulesCpts" (mSubComponentPositionsMC); SetCurrentSignState PLAYS the state
// frame on +0x0C and STOPS the size frame on +0x04 (the base mAptRef -- the component
// root clip) and +0x14. HandleEnterRoadEvent @0x82413F68 repeats the same trio. The
// previous body played on mSubComponentPositionsMC and stopped mRoadSignAnimationsMC /
// mLeftSignAlignmentsMC -- fixed to the attested targets.
//
// X360-pinned RoadRuleComponent members these bodies touch (this-relative byte
// offsets from the asm): the four leading clips @+0x0C/+0x14/+0x1C/+0x24 (Prepare's
// binding order), mRoadSign @+0x30, mCentralArrowAnimator @+0x80, mRoadSignLefty
// @+0xC0, mRoadSignRighty @+0x110, mLeftRoadAnimator @+0x160, mRightRoadAnimator
// @+0x198, maRoadWorldPosition @+0x1D0, meCurrentSignState @+0x1F0, the six best
// textfields @+0x1F4..+0x23B, mTimeAnimator @+0x23C, mCrashAnimator @+0x274,
// mTimeLeaderIcon @+0x2AC, mCrashLeaderIcon @+0x2C0, mCurrentTimerField @+0x2E0,
// mCurrentCrashTextField @+0x360, mCurrentTimeAnimator @+0x36C, mCurrentCrashAnimator
// @+0x3A4, meCurrentTimerAnimState @+0x3DC, meCurrentCrashAnimState @+0x3E0,
// mTransitionData @+0x3E8, mUpcomingRoadData @+0x460, mCurrentRunningRoadID @+0x4E0,
// mabRuleActive @+0x4E8, mabRulePending @+0x4EA, mTargetTimeMC @+0x4EC, mTargetCrashMC
// @+0x4F4, mbTimeTargetVisible @+0x4FC, mbCrashTargetVisible @+0x4FD,
// meCurrentlyActiveRule @+0x500, mePreviousActiveRule @+0x504, mpGuiCache @+0x508,
// mbInShowTime @+0x50C, mRoadRulePlayerNameFormatType @+0x510, miParentAptLayerIndex
// @+0x514, mbRoadRulesVisible @+0x518, mbUpcomingRoadsVisible @+0x519,
// mfTargetCrashScore @+0x51C, mfCurrentCrashScore @+0x520, miCrashMultiplier @+0x524.
// ============================================================================

namespace BrnGui
{

namespace
{
    // The native event-22 payload has no GuiEvent<22> header: ARTIST copies these 100 bytes
    // directly, then wraps them as {100, 22, 12} on channel 40. The host GuiEventSoundTrigger
    // type includes its 12-byte PC header, so do not pass that type to OutputGuiEvent.
    struct GuiEventSoundTriggerPayload22
    {
        char macTypeName[32];
        char macActionName[32];
        char macLabel[32];
        s32 miLayer;

        s32 GetEventType() const { return 22; }
    };
    // OutputGuiEvent boxes it in a GuiEventOut: {100, 22, 12} + 100 bytes.
    CGS_STATIC_ASSERT((sizeof(GuiEventSoundTriggerPayload22) == 100),
                  "ARTIST event 22 copies three 32-byte strings and the layer word");
    CGS_STATIC_ASSERT((offsetof(GuiEventSoundTriggerPayload22, miLayer) == 96),
                  "ARTIST GuiModule::Update reads the event-22 layer at payload +96");
    CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventSoundTriggerPayload22>) == 112),
                  "ARTIST event-22 channel-40 record is {100,22,12}+100");


    CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleFail) == 48), "ARTIST event 337 payload is 48 bytes");
    CGS_STATIC_ASSERT((__alignof(GuiEventRoadRuleFail) == 8), "ARTIST event 337 payload is 8-aligned");
    CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleFail, mRoadID) == 0 &&
                  offsetof(GuiEventRoadRuleFail, meRuleType) == 8 &&
                  offsetof(GuiEventRoadRuleFail, macCurrentRulerName) == 12 &&
                  offsetof(GuiEventRoadRuleFail, mbRoadRuledByLocalPlayer) == 44 &&
                  offsetof(GuiEventRoadRuleFail, mbRoadRuledByAI) == 45),
                  "event 337 payload fields retain ARTIST/DWARF offsets");
    CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventRoadRuleFail>) == 64),
                  "ARTIST event 337 channel-40 record is {48,337,16}+48");


    CGS_STATIC_ASSERT((sizeof(GuiEventRequestTraining) == 4 &&
                  offsetof(GuiEventRequestTraining, meTrainingType) == 0),
                  "ARTIST event 572 payload is one word at offset 0");
    CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventRequestTraining>) == 16),
                  "ARTIST event 572 channel-40 record is {4,572,12}+4");


    // --- the road-rule sound triggers (X360 table off_82F277A8; only the two entries
    //     this TU reads are named -- [1] and [7] of the shared 8-name apt-trigger set).
    const char* const KPC_SOUND_COMPONENT  = "B5RoadRuleComponent";
    const char* const KPC_SOUND_ON_LEAVE   = "ON_LEAVE";    // off_82F277A8[1] @0x8206ECF0
    const char* const KPC_SOUND_ON_CHANGE  = "ON_CHANGE";   // off_82F277A8[7] @0x8206ECA8
    const char* const KPC_SOUND_LABEL      = "uninitialised";

    // --- UpdateRoadSignDistance / GetSignOffsetSizeAdjustment constants. The X360
    //     keeps these in .data vectors that are ZERO in the image and filled by the
    //     0x82C50xxx static-init thunks -- values recovered from those thunks
    //     2026-08-25 (h2_dump4/5.txt). All are lane-splat vectors; the scalar is the
    //     whole truth.
    // Names, shapes and declaration order from DecFIGS DWARF (BrnRoadRuleComponent.cpp:104..127, namespace BrnGui;
    // PS3 symbols KAAVF_ROAD_SIGN_SIDE_OFFSETS 128 B, KVF_ROAD_SIGN_CLOSE_OFFSET 32 B). ARTIST runs their
    // static-init thunks in this same order (0x82C50548, 0x82C50640, 0x82C50728, 0x82C50750, 0x82C50798, 0x82C507C0, 0x82C507E8,
    // 0x82C50830). PS3 GetSignOffsetSizeAdjustment (0x3A0748) indexes SIDE by the turning road's sign size and CENTRE
    // by the current road's. Every row is a 16-byte splat (lvx128 at ARTIST 0x8241426C / 0x82414274 and
    // 0x8242B0BC..0x8242B158); the .data rows are zero in the image, the values are the thunks' .rdata scalars.
    const VecFloat KAAVF_ROAD_SIGN_SIDE_OFFSETS[4][2] = {                    // :104, unk_82FB2A10 (thunk 0x82C50548)
        { VecFloat(92.0f), VecFloat(0.0f) },     // 0x82054374, 0x82001CC0
        { VecFloat(56.0f), VecFloat(-2.0f) },    // 0x82054370, 0x82006D70
        { VecFloat(33.0f), VecFloat(0.0f) },     // 0x8205436C, 0x82001CC0
        { VecFloat(-18.0f), VecFloat(0.0f) } };  // 0x82054368, 0x82001CC0
    const VecFloat KAAVF_ROAD_SIGN_CENTRE_OFFSETS[4][2] = {                  // :112, unk_82FB2920 (thunk 0x82C50640)
        { VecFloat(0.0f), VecFloat(0.0f) },      // 0x82001CC0
        { VecFloat(0.0f), VecFloat(0.0f) },      // 0x82001CC0
        { VecFloat(4.0f), VecFloat(4.0f) },      // 0x82052E64
        { VecFloat(5.0f), VecFloat(6.5f) } };    // 0x8204C54C, 0x82054378
    const VecFloat KVF_MAX_ROAD_SIGN_SCREEN_RANGE(300.0f);                   // :121, unk_82FB2CF0 (thunk 0x82C50728: 0x8201A258 = 300)
    const VecFloat KVF_ROAD_SIGN_CLOSE_OFFSET[2] = { VecFloat(0.0f), VecFloat(-160.0f) };   // :123, unk_82FB2AA0 (thunk 0x82C50750: 0x82001CC0, 0x8205437C)
    const VecFloat KVF_MAX_ROAD_SIGN_BASE_DISTANCE(50.0f);                   // :124, unk_82FB2D10 (thunk 0x82C50798: 0x820138DC = 50)
    const VecFloat KVF_MAX_ROAD_SIGN_DISTANCE(100.0f);                       // :125, unk_82FB29F0 (thunk 0x82C507C0: 0x820049E0 = 100)
    const VecFloat KVF_MAX_ROAD_SIGN_DISTANCE_RECIP(1.0f / static_cast<f32>(KVF_MAX_ROAD_SIGN_DISTANCE));   // :126, unk_82FB2C10 (thunk 0x82C507E8: 0x82001C98 = 1 / lane of 0x82FB29F0)
    const VecFloat KVF_ROAD_SIGN_HEIGHT_OFFSET(50.0f);                       // :127, unk_82FB2AD0 (thunk 0x82C50830: 0x820138DC = 50)

    // The float-comparison epsilon the X360 loads for the "did anything move" gates
    // (flt_8204B630).
    const f32 KF_EPSILON = 1.1920928955078125e-07f;

    // The EXIT road's CgsID (the X360 builds the literal inline in GetRoadSignColour
    // @0x82422A80; same constant as the road-sign component's special case).

    // CgsStringUtils.h:55 -- the X360's inlined fixed-buffer string copy: measure,
    // assert "String too long: ", strncpy 32. Reproduced as the file-local helper the
    // three sound-trigger sites and the fail-event site share.
    void CopyFixedString32(char* lpacDest, const char* lpcSource)
    {
        CGS_ASSERT(std::strlen(lpcSource) < 32u, "String too long: ");   // CgsStringUtils.h:55 (non-gating)
        std::strncpy(lpacDest, lpcSource, 32);
    }

    // A lane-splat VecFloat (the X360 vcfsx / lvlx+vspltw idiom; VecFloat here is the
    // four-lane shim, so all lanes carry the scalar).
    VecFloat MakeVecFloatSplat(f32 lfValue)
    {
        return VecFloat(lfValue);
    }

}

// DWARF BrnRoadRuleComponent.h:276-289: private static members of RoadRuleComponent,
// defined here; each is loaded through its own symbol (SetCurrentSignState @0x82410640,
// SetUpcomingRoadAnimation @0x82438598). Contents read off the image.

// .rdata @0x8204BDA8 (66 words): the size class of each road sign.
const RoadRuleComponent::ERoadSignSizes RoadRuleComponent::KAE_ROAD_SIGN_SIZES[] =
{
    E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_SMALL, E_ROAD_SIGN_SMALL, E_ROAD_SIGN_SMALL, E_ROAD_SIGN_SMALL, E_ROAD_SIGN_LARGE,   // [0..5]
    E_ROAD_SIGN_LARGE, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_SMALL, E_ROAD_SIGN_SMALL, E_ROAD_SIGN_SMALL, E_ROAD_SIGN_MEDIUM2,   // [6..11]
    E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_MEDIUM1, E_ROAD_SIGN_SMALL, E_ROAD_SIGN_MEDIUM2,   // [12..17]
    E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM1, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_MEDIUM1,   // [18..23]
    E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_MEDIUM1, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM1, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_LARGE,   // [24..29]
    E_ROAD_SIGN_MEDIUM1, E_ROAD_SIGN_MEDIUM1, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_SMALL, E_ROAD_SIGN_SMALL,   // [30..35]
    E_ROAD_SIGN_SMALL, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM1,   // [36..41]
    E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM1, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_LARGE,   // [42..47]
    E_ROAD_SIGN_LARGE, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_LARGE,   // [48..53]
    E_ROAD_SIGN_LARGE, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_MEDIUM1, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_LARGE,   // [54..59]
    E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_LARGE, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_MEDIUM2, E_ROAD_SIGN_MEDIUM2,   // [60..65]
};

// The miRoadIndex bound the asserts test (cmpwi 0x42).
const s32 RoadRuleComponent::KI_MAX_ROAD_INDEX = 66;

// .data @0x82F24CF8, indexed by ERoadSignSizes.
const char* RoadRuleComponent::KAAC_ROADSIGN_SIZE_FRAME_LABELS[] =
{
    "small",     // [0] E_ROAD_SIGN_SMALL
    "medium1",   // [1]
    "medium2",   // [2]
    "large",     // [3]
};

// .data @0x82F24D08, indexed by EAnimationState.
const char* RoadRuleComponent::KAPC_ANIMATION_FRAMES[RoadRuleComponent::E_ANIMATION_STATE_ADVANCED_COUNT] =
{
    "invisible",        // [0] E_ANIMATION_STATE_INVISIBLE
    "transin",          // [1]
    "idle",             // [2]
    "transout",         // [3]
    "idleFailed",       // [4]
    "transoutFailed",   // [5]
};

// .data @0x82F24D20 / @0x82F24D30, indexed by EUpcomingRoadAnimState.
const char* RoadRuleComponent::KAPC_UPCOMING_ROAD_ANIMATIONS[] =
{
    "invisible",      // [0] E_UPCOMING_ROAD_ANIM_INVISIBLE
    "transin",        // [1] E_UPCOMING_ROAD_ANIM_TRANS_IN
    "transout",       // [2] E_UPCOMING_ROAD_ANIM_TRANS_OUT_TAKEN
    "transoutfade",   // [3] E_UPCOMING_ROAD_ANIM_TRANS_OUT_NOT_TAKEN
};
const char* RoadRuleComponent::KAPC_UPCOMING_SUGGESTED_ROAD_ANIMATIONS[] =
{
    "invisible",              // [0]
    "transinSuggested",       // [1]
    "transoutSuggested",      // [2]
    "transoutfadeSuggested",  // [3]
};

// ---------------------------------------------------------------------------
// The X360-inlined sound-event emitter shared by AnimateCurrentTime (:2018),
// EndTimers (:1550) and UpdateCurrentTime (:1357): build the 100-byte
// GuiEventSoundTrigger { "B5RoadRuleComponent", <trigger>, "uninitialised", layer }
// and push it through OutputGuiEvent (X360 AddEvent {100, 22, 12}, ch40).
// ---------------------------------------------------------------------------
static void SendRoadRuleSoundTrigger(CgsGui::StateInterface* lpStateInterface,
                                     s32 liParentAptLayerIndex,
                                     const char* lpcTrigger)
{
    CGS_ASSERT(liParentAptLayerIndex != -1,
               "Cannot send audio event - no valid flash layer supplied when constructed");   // (non-gating)

    GuiEventSoundTriggerPayload22 lSound = {};
    CopyFixedString32(lSound.macTypeName,   KPC_SOUND_COMPONENT);
    CopyFixedString32(lSound.macActionName, lpcTrigger);
    CopyFixedString32(lSound.macLabel,      KPC_SOUND_LABEL);
    lSound.miLayer = liParentAptLayerIndex;

    lpStateInterface->OutputGuiEvent(lSound);
}

// ---------------------------------------------------------------------------
// X360-inlined rule-family classifiers (DWARF :570/:574; every call site inlines
// the same {1,2} / {3,4} pair -- e.g. SwitchModes @0x8243F39C.., GetRoadSignColour
// @0x82422930..).
// ---------------------------------------------------------------------------
bool RoadRuleComponent::IsRoadRuleTime(BrnGameState::EActiveRoadRule leRule) const
{
    return (static_cast<s32>(leRule) == 2) || (static_cast<s32>(leRule) == 1);
}

bool RoadRuleComponent::IsRoadRuleCrash(BrnGameState::EActiveRoadRule leRule) const
{
    return (static_cast<s32>(leRule) == 4) || (static_cast<s32>(leRule) == 3);
}

// X360-inlined (DWARF :521; the {TRANSOUT, UNSUCCESSFUL_IDLE, UNSUCCESSFUL_TRANSOUT}
// test EndTimers / AnimateCurrentTime / UpdateCurrentTime / TransitionComplete share).
bool RoadRuleComponent::IsCurrentTimeLeaving()
{
    // ARTIST 0x82441570 (TransitionComplete) tests TRANSOUT, then UNSUCCESSFUL_TRANSOUT (5), then UNSUCCESSFUL_IDLE (4).
    return meCurrentTimerAnimState == E_ANIMATION_STATE_TRANSOUT
        || meCurrentTimerAnimState == E_ANIMATION_STATE_UNSUCCESSFUL_TRANSOUT
        || meCurrentTimerAnimState == E_ANIMATION_STATE_UNSUCCESSFUL_IDLE;
}

// @ 0x8242ABD0 -- construct every sub-component and reset the panel state.
void RoadRuleComponent::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                                  const char* lpacParentName, s32 liParentAptLayerIndex)
{
    (void)lpacName;
    (void)lpacParentName;

    // Base init (inlined): bind the state channel, clear the root clip and the four
    // leading child-clip handles (the X360 zeroes +0x04..+0x2B in one run).
    BrnFlaptComponent::Construct(lpStateInterface);   // header-inline, assert h:113
    mRoadSignAnimationsMC.SetInvalid();
    mSubComponentPositionsMC.SetInvalid();
    mLeftSignAlignmentsMC.SetInvalid();
    mRightSignAlignmentsMC.SetInvalid();

    // The sign / animator sub-components, in the X360 construction order.
    mRoadSign.Construct("roadSign_mc", lpStateInterface, 0);
    mCentralArrowAnimator.Construct("arrowAnim_cpt", lpStateInterface, 0);
    mRoadSignLefty.Construct("roadSignLeft_mc", lpStateInterface, 0);
    mRoadSignRighty.Construct("roadSignRight_mc", lpStateInterface, 0);
    mLeftRoadAnimator.Construct("leftyAnim_mc", lpStateInterface, 0);
    mRightRoadAnimator.Construct("rightyAnim_mc", lpStateInterface, 0);

    // meCurrentSignState + the six best-data text fields (X360 zero run +0x1F0..+0x23B).
    meCurrentSignState = E_ANIMATION_STATE_INVISIBLE;
    mBestCrashLabelTextField.SetInvalid();
    mBestCrashNameTextField.SetInvalid();
    mBestCrashValueTextField.SetInvalid();
    mBestTimeLabelTextField.SetInvalid();
    mBestTimeNameTextField.SetInvalid();
    mBestTimeValueTextField.SetInvalid();

    mTimeLeaderIcon.Construct("timeIcon_mc", lpStateInterface, 0);
    mCrashLeaderIcon.Construct("crashIcon_mc", lpStateInterface, 0);
    mTimeAnimator.Construct("TimeTarget_anim", mpStateInterface, 0);
    mCrashAnimator.Construct("CrashTarget_anim", mpStateInterface, 0);

    // The running-timer field: counting UP, then the X360 pokes its colour pair --
    // safe {1.0, 0.8, 0.0} (255,204,0 amber) and danger {0.6, 16/255, 16/255} (dark
    // red), leaving the w lanes alone.
    mCurrentTimerField.Construct("CurrentTime_mc", mpStateInterface,
                                 FlaptTimerFieldComponent::E_TIMER_MODE_COUNTING_UP, 0);
    mCurrentCrashTextField.SetInvalid();
    mCurrentTimeAnimator.Construct("CurrentTime_anim", mpStateInterface, 0);
    mCurrentCrashAnimator.Construct("CurrentCrash_anim", mpStateInterface, 0);
    meCurrentTimerAnimState = E_ANIMATION_STATE_INVISIBLE;   // X360 +0x3DC (stored ahead of the colours, 0x8242AE80)
    meCurrentCrashAnimState = E_ANIMATION_STATE_INVISIBLE;   // X360 +0x3E0
    mCurrentTimerField.SetSafeColours(255, 204, 0);
    mCurrentTimerField.SetDangerColours(153, 16, 16);

    miParentAptLayerIndex = liParentAptLayerIndex;
    mfCurrentCrashScore   = -1.0f;   // X360 +0x520
    mbInShowTime          = false;   // X360 +0x50C
    mfTargetCrashScore    = -1.0f;   // X360 +0x51C
    miCrashMultiplier     = 1;       // X360 +0x524

    mTransitionData.Construct();     // @0x824F60B8
    mUpcomingRoadData.Construct();   // @0x824F6108
    mCurrentTimerField.SetTime(0.0f);

    mCurrentRunningRoadID = 0;
    for (s32 liRule = 0; liRule < 2; ++liRule)
    {
        mabRuleActive[liRule]  = false;
        mabRulePending[liRule] = false;
    }
    mTargetTimeMC.SetInvalid();
    mTargetCrashMC.SetInvalid();
    mbTimeTargetVisible  = false;
    mbCrashTargetVisible = false;
    meCurrentlyActiveRule = static_cast<BrnGameState::EActiveRoadRule>(0);
    mePreviousActiveRule  = static_cast<BrnGameState::EActiveRoadRule>(0);
    mRoadRulePlayerNameFormatType =
        static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(9);   // X360 +0x510 := 9 (E_FORMAT_ID_LOOKUP)
    maRoadWorldPosition[0].SetZero();   // X360 stvx zero @+0x1D0
    maRoadWorldPosition[1].SetZero();   // X360 stvx zero @+0x1E0
    mbRoadRulesVisible     = false;   // X360 stb 0 @+0x518
    mbUpcomingRoadsVisible = true;    // X360 stb 1 @+0x519
}

// @ 0x82442170 -- bind the component clip tree out of the loaded flapt file. Child
// names are composed "<lacName>_<child>"; the frame-trigger callback routes the
// timeline labels back into TransitionComplete.
void RoadRuleComponent::Prepare(const char* lpacName, const BrnFlapt::FileRef& lrFile)
{
    CGS_ASSERT_AT(lpacName != 0, "lacName != NULL", CGS_ARTIST_FILE_BRNGUIFLAPTCOMPONENT_H, 133);   // BrnGuiFlaptComponent.h:133 (non-gating)

    mAptRef = lrFile.FindComponent(lpacName);
    mAptRef.ResetTimeline();   // BrnFlaptMovieClipRef.h:272 tripwire + MovieClipInstance::ResetTimeline (ARTIST 0x824421D4..0x82442204)
    mAptRef.SetFrameTriggerCallback(
        reinterpret_cast<void*>(&RoadRuleComponent::TransitionCompleteCallback), this);

    mRoadSignAnimationsMC = mAptRef.FindChildMovieClip("animatedRoadSign_mc");
    mSubComponentPositionsMC = mAptRef.FindChildMovieClip("rulesCpts");

    // The two positioning clips live under rulesCpts/upcoming{Left,Right}_mc.
    mLeftSignAlignmentsMC = mSubComponentPositionsMC.FindChildMovieClip("upcomingLeft_mc")
                                .FindChildMovieClip("leftPositions_mc");
    mRightSignAlignmentsMC = mSubComponentPositionsMC.FindChildMovieClip("upcomingRight_mc")
                                .FindChildMovieClip("rightPositions_mc");

    char lacChildName[128];
    #define BRN_RR_CHILD(lpcChild)                                              \
        CgsCore::SnPrintf(lacChildName, 128, "%s_%s", lpacName, (lpcChild))

    BRN_RR_CHILD("roadSign_mc");        mRoadSign.Prepare(lacChildName, lrFile);
    BRN_RR_CHILD("arrowAnim_cpt");      mCentralArrowAnimator.Prepare(lacChildName, lrFile, 0);
    BRN_RR_CHILD("roadSignLeft_mc");    mRoadSignLefty.Prepare(lacChildName, lrFile);
    BRN_RR_CHILD("roadSignRight_mc");   mRoadSignRighty.Prepare(lacChildName, lrFile);
    BRN_RR_CHILD("leftyAnim_mc");       mLeftRoadAnimator.Prepare(lacChildName, lrFile, 0);
    BRN_RR_CHILD("rightyAnim_mc");      mRightRoadAnimator.Prepare(lacChildName, lrFile, 0);

    mBestCrashLabelTextField = AttachToTextFieldComponent("targetCrashText_txt", "targetCrashText_cpt", lpacName, lrFile);
    mBestCrashNameTextField = AttachToTextFieldComponent( "CrashName_txt",       "CrashNameTxt_mc",     lpacName, lrFile);
    mBestCrashValueTextField = AttachToTextFieldComponent("CrashValue_txt",      "CrashValueTxt_mc",    lpacName, lrFile);
    mBestTimeLabelTextField = AttachToTextFieldComponent( "targetTimeText_txt",  "targetTimeText_cpt",  lpacName, lrFile);
    mBestTimeNameTextField = AttachToTextFieldComponent(  "TimeName_txt",        "TimeNameTxt_mc",      lpacName, lrFile);
    mBestTimeValueTextField = AttachToTextFieldComponent( "TimeValue_txt",       "TimeValueTxt_mc",     lpacName, lrFile);

    BRN_RR_CHILD("TimeTarget_anim");    mTimeAnimator.Prepare(lacChildName, lrFile, 0);
    mTimeAnimator.Run("invisible");
    BRN_RR_CHILD("CrashTarget_anim");   mCrashAnimator.Prepare(lacChildName, lrFile, 0);
    mCrashAnimator.Run("invisible");
    BRN_RR_CHILD("timeIcon_mc");        mTimeLeaderIcon.Prepare(lacChildName, lrFile, 0);
    BRN_RR_CHILD("crashIcon_mc");       mCrashLeaderIcon.Prepare(lacChildName, lrFile, 0);
    BRN_RR_CHILD("CurrentTime_mc");     mCurrentTimerField.Prepare("TimerText_txt", lacChildName, lrFile);

    mCurrentCrashTextField = AttachToTextFieldComponent("CrashText_txt", "CrashText_mc", lpacName, lrFile);

    BRN_RR_CHILD("CurrentTime_anim");   mCurrentTimeAnimator.Prepare(lacChildName, lrFile, 0);
    BRN_RR_CHILD("CurrentCrash_anim");  mCurrentCrashAnimator.Prepare(lacChildName, lrFile, 0);
    #undef BRN_RR_CHILD

    mTargetTimeMC = mSubComponentPositionsMC.FindChildMovieClip("TimeTarget_mc");
    mTargetCrashMC = mSubComponentPositionsMC.FindChildMovieClip("CrashTarget_mc");
    mTargetTimeMC.GotoAndPlayLabel("invisible");
    mTargetCrashMC.GotoAndPlayLabel("invisible");
}

// @ 0x824356C8 -- the per-frame tick: ease the shown crash score toward its target,
// refresh the crash readout, and re-derive the leader/best set when the active rule
// changed. The timestep argument arrives (the X360 passes the cache time in f1) but
// the body never reads it -- the crash-score easing is per-CALL, as shipped.
void RoadRuleComponent::Update(f32 lfTimeStep)
{
    (void)lfTimeStep;

    const f32 lfDelta = mfTargetCrashScore - mfCurrentCrashScore;
    const bool lbEqual = (std::fabs(lfDelta) <= KF_EPSILON) && (std::fabs(lfDelta) >= -KF_EPSILON);
    if (!lbEqual)
    {
        if (std::fabs(lfDelta) < 10.0f)
        {
            mfCurrentCrashScore = mfTargetCrashScore;
        }
        else if (std::fabs(lfDelta) * 0.04f /* flt_8204C034 */ < 10.0f)
        {
            mfCurrentCrashScore = mfCurrentCrashScore + 10.0f;
        }
        else
        {
            mfCurrentCrashScore = lfDelta * 0.04f + mfCurrentCrashScore;
        }

        if (mabRuleActive[BrnStreetData::E_SCORE_TYPE_CRASH])
        {
            const s32 liScore = static_cast<s32>(mfCurrentCrashScore);   // fctiwz
            char lacCurrency[64];
            CgsLanguage::LanguageManager* lpLanguageManager = mpStateInterface->GetLanguageManager();
            lpLanguageManager->FormatCurrencyString(reinterpret_cast<CgsUnicode::CgsUtf8*>(lacCurrency), liScore, 32);

            char lacText[32];
            if (miCrashMultiplier > 1)
                CgsCore::SPrintf(lacText, 31, "%s x %d", lacCurrency, miCrashMultiplier);
            else
                CgsCore::SPrintf(lacText, 31, "%s", lacCurrency);
            lacText[31] = '\0';
            mCurrentCrashTextField.SetText(lacText, false);
        }
    }

    if (mePreviousActiveRule != meCurrentlyActiveRule
        && mTransitionData.mRoadId != 0
        && mCurrentRunningRoadID != 0)
    {
        const s32 liScoreMode = mpGuiCache->GetActiveRoadRuleScoringMode();
        for (s32 liType = 0; liType < BrnStreetData::E_SCORE_TYPE_COUNT; ++liType)
        {
            CGS_ASSERT(liType <= BrnStreetData::E_SCORE_TYPE_COUNT,
                       "leEnumIndex <= E_SCORE_TYPE_COUNT");   // BrnChallengeData.h:56 (non-gating)
            if (liScoreMode == 1)   // E_ROAD_PANEL_MODE_ONLINE
            {
                mTransitionData.maiBestValues[liType]         = mTransitionData.maiBestOnlineValues[liType];
                mTransitionData.maeRoadRuleLeaderType[liType] = mTransitionData.maeOnlineRoadRuleLeaderType[liType];
            }
            else
            {
                mTransitionData.maiBestValues[liType]         = mTransitionData.maiBestOfflineValues[liType];
                mTransitionData.maeRoadRuleLeaderType[liType] = mTransitionData.maeOfflineRoadRuleLeaderType[liType];
            }
        }
        RefreshBestData();
        RefreshSignColours();
        mePreviousActiveRule = meCurrentlyActiveRule;
    }


}

// @ 0x8243F540 -- push the running rule time into the timer field and fire the
// band-crossing side effects: leaving the safe band sends the ON_CHANGE sound;
// entering the danger band emits GuiEventRoadRuleFail + the unsuccessful-idle
// animation.
void RoadRuleComponent::UpdateCurrentTime(f32 lfTime)
{
    if (!mabRuleActive[BrnStreetData::E_SCORE_TYPE_TIME])
        return;

    const bool lbWasSafe      = mCurrentTimerField.IsTimeSafe();
    const bool lbWasDangerous = mCurrentTimerField.IsTimeDangerous();
    mCurrentTimerField.SetTime(lfTime);

    if (lbWasSafe && !mCurrentTimerField.IsTimeSafe())
    {
        // :1357 -- "Cannot send audio event ..." assert + the ON_CHANGE trigger.
        SendRoadRuleSoundTrigger(mpStateInterface, miParentAptLayerIndex, KPC_SOUND_ON_CHANGE);
    }

    if (!lbWasDangerous && mCurrentTimerField.IsTimeDangerous())
    {
        GuiEventRoadRuleFail lFail;
        lFail.mRoadID    = mTransitionData.mRoadId;
        lFail.meRuleType = BrnStreetData::E_SCORE_TYPE_TIME;
        lFail.mbRoadRuledByLocalPlayer =
            (mTransitionData.maeRoadRuleLeaderType[0] == E_ROADRULELEADERTYPE_PLAYER);
        lFail.mbRoadRuledByAI =
            (mTransitionData.maeRoadRuleLeaderType[0] == E_ROADRULELEADERTYPE_AI);

        char lacRuleName[32];
        GetNameOfRule(lacRuleName, 32, &mTransitionData, BrnStreetData::E_SCORE_TYPE_TIME);
        CopyFixedString32(lFail.macCurrentRulerName, lacRuleName);
        lFail.macCurrentRulerName[31] = '\0';
        // The inlined OutputGuiEvent<GuiEventRoadRuleFail> (CgsGuiStateInterface.h:404):
        // a GuiEventOut {48, 337, 16} + the 48-byte payload, 64 bytes on channel 40.
        mpStateInterface->OutputGuiEvent(lFail);


        if (!IsCurrentTimeLeaving())
            AnimateCurrentTime(E_ANIMATION_STATE_UNSUCCESSFUL_IDLE);
    }
}

// @ 0x8242FFE0 -- reposition both upcoming signs against the camera: the RIGHT sign
// slides with a +1 lane splat, the LEFT with -1 (the X360 vcfsx(+1)/vcfsx(-1) pair).
void RoadRuleComponent::UpdateRoadSignDistances(Vector3 lv3CameraPosition)
{
    UpdateRoadSignDistance(lv3CameraPosition, GuiEventRoadRuleUpcomingRoads::E_ROAD_RIGHT,
                           rw::math::vpu::GetVecFloat_One(), &mRoadSignRighty);
    UpdateRoadSignDistance(lv3CameraPosition, GuiEventRoadRuleUpcomingRoads::E_ROAD_LEFT,
                           rw::math::vpu::GetVecFloat_NegativeOne(), &mRoadSignLefty);
}

// @ 0x8242AFF8 -- slide one upcoming sign by the camera's horizontal distance to the
// junction: t = clamp(dist - 50, 0, 100); x = sideBase + adj * (t * 0.01 * 300) +
// sizeAdjustment; the y lane is the constant 50 (the vperm splice of unk_82FB2AD0).
// A degenerate distance (|distSq| inside the epsilon band) skips the whole move.
void RoadRuleComponent::UpdateRoadSignDistance(Vector3 lv3CameraPosition,
                                               GuiEventRoadRuleUpcomingRoads::ERoadSide leSide,
                                               VecFloat lvfAdjustment,
                                               RoadRulesRoadSign* lpSign)
{
    // ARTIST 8242B038..B11C: horizontal dot product and two fused
    // reciprocal-square-root refinements. Keep the four VMX lanes intact.
    const __vector4 lvZero = __vspltisw(0);
    __vector4 lvDelta = __vsubfp(lv3CameraPosition.mV, maRoadWorldPosition[leSide].mV);
    lvDelta = __vrlimi(lvDelta, lvZero, 4, 0);
    const __vector4 lvSquared = __vmsum3fp(lvDelta, lvDelta);
    const __vector4 lvSign = __vslw(__vspltisw(-1), __vspltisw(-1));
    const __vector4 lvAbs = __vandc(lvSquared, lvSign);
    const __vector4 lvEpsilon = MakeVecFloatSplat(KF_EPSILON).mV;
    if (__vcmpgtfp(lvAbs, lvEpsilon).u[0] == 0)
        return;

    const __vector4 lvOne = __vcfsx(__vspltisw(1), 0);
    const __vector4 lvHalf = __vcfsx(__vspltisw(1), 1);
    __vector4 lvEstimate = __vrsqrtefp(lvSquared);
    for (int li = 0; li != 2; ++li)
    {
        const __vector4 lvError = __vnmsubfp(lvSquared, __vmulfp(lvEstimate, lvEstimate), lvOne);
        lvEstimate = __vmaddfp(__vmulfp(lvEstimate, lvHalf), lvError, lvEstimate);
    }
    const __vector4 lvDistance = __vsel(__vmulfp(lvSquared, lvEstimate), lvZero,
                                         __vcmpeqfp(lvZero, lvSquared));
    const __vector4 lvBand = __vminfp(MakeVecFloatSplat(100.0f).mV,
        __vmaxfp(lvZero, __vsubfp(lvDistance, MakeVecFloatSplat(50.0f).mV)));
    const VecFloat lvfSizeAdjustment = GetSignOffsetSizeAdjustment(leSide);
    if (lpSign->GetMovieClipRef().mpMovieClipInst != 0)
    {
        __vector4 lvSlide = __vmulfp(lvBand, MakeVecFloatSplat(0.01f).mV);
        lvSlide = __vmulfp(lvSlide, MakeVecFloatSplat(300.0f).mV);
        const __vector4 lvPosition = __vaddfp(
            __vmaddfp(lvSlide, lvfAdjustment.mV, MakeVecFloatSplat(KVF_ROAD_SIGN_CLOSE_OFFSET[leSide]).mV),
            lvfSizeAdjustment.mV);
        Vector2 lv2Position;
        // Original control 82CDA350 selects x, fixed y, x, x.
        lv2Position.mV = __vrlimi(lvPosition, MakeVecFloatSplat(50.0f).mV, 4, 0);
        lpSign->GetMovieClipRef().SetPosition(lv2Position);
    }
}

// @ 0x824140F8 -- the x-offset a sign picks up from its own size class plus the
// current road's size class (both through KAE_ROAD_SIGN_SIZES; a turning
// index of -2 forces size class 2, -1 zeroes the whole adjustment).
VecFloat RoadRuleComponent::GetSignOffsetSizeAdjustment(GuiEventRoadRuleUpcomingRoads::ERoadSide leSide)
{
    CGS_ASSERT_AT(leSide == GuiEventRoadRuleUpcomingRoads::E_ROAD_LEFT
                   || leSide == GuiEventRoadRuleUpcomingRoads::E_ROAD_RIGHT,
               "leRoadSide == GuiEventRoadRuleUpcomingRoads::E_ROAD_LEFT || leRoadSide == GuiEventRoadRuleUpcomingRoads::E_ROAD_RIGHT", CGS_ARTIST_FILE, 1779);   // :1779 (non-gating)

    if (mUpcomingRoadData.maiTurningRoadIndices[leSide] == BrnStreetData::KI_INVALID_ROAD_INDEX)
        return rw::math::vpu::GetVecFloat_Zero();   // DWARF call list; ARTIST 0x82414160 vspltisw v0,0

    CGS_ASSERT_AT(mUpcomingRoadData.miCurrentRoadIndex >= 0,
               "mUpcomingRoadData.miCurrentRoadIndex >= 0", CGS_ARTIST_FILE, 1787);                      // :1787 (non-gating)
    CGS_ASSERT_AT(mUpcomingRoadData.maiTurningRoadIndices[leSide] < KI_MAX_ROAD_INDEX,
               "mUpcomingRoadData.maiTurningRoadIndices[leRoadSide] < KI_MAX_ROAD_INDEX", CGS_ARTIST_FILE, 1789);   // :1789 (non-gating)
    CGS_ASSERT_AT(mUpcomingRoadData.miCurrentRoadIndex < KI_MAX_ROAD_INDEX,
               "mUpcomingRoadData.miCurrentRoadIndex < KI_MAX_ROAD_INDEX", CGS_ARTIST_FILE, 1790);       // :1790 (non-gating)

    ERoadSignSizes leSideSignSize;   // DWARF :1776
    if (mUpcomingRoadData.maiTurningRoadIndices[leSide] == -2)
    {
        leSideSignSize = E_ROAD_SIGN_MEDIUM2;
    }
    else
    {
        CGS_ASSERT_AT(mUpcomingRoadData.maiTurningRoadIndices[leSide] >= 0,
                   "mUpcomingRoadData.maiTurningRoadIndices[leRoadSide] >= 0", CGS_ARTIST_FILE, 1799);   // :1799 (non-gating)
        leSideSignSize = KAE_ROAD_SIGN_SIZES[mUpcomingRoadData.maiTurningRoadIndices[leSide]];
    }
    const ERoadSignSizes leCurrentSignSize = KAE_ROAD_SIGN_SIZES[mUpcomingRoadData.miCurrentRoadIndex];   // DWARF :1777

    return KAAVF_ROAD_SIGN_SIDE_OFFSETS[leSideSignSize][leSide]
         + KAAVF_ROAD_SIGN_CENTRE_OFFSETS[leCurrentSignSize][leSide];
}

// @ 0x82413DD0 -- adopt a freshly-entered road: copy the payload, re-derive the
// active leader/best pairs for the current scoring mode, and if a road is already
// running (and not already transitioning out) start the sign's transition-out so the
// frame trigger re-enters via TransitionComplete(1) -> EnterRoad.
void RoadRuleComponent::HandleEnterRoadEvent(const GuiEventRoadRuleEnter* lpEvent)
{
    CGS_ASSERT_AT(lpEvent != 0, "lpEvent", CGS_ARTIST_FILE, 499);   // :499 (non-gating)

    if (lpEvent->mRoadId == mTransitionData.mRoadId)
        return;

    mTransitionData = *lpEvent;   // X360 memcpy 0x70

    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 509);   // :509 (non-gating)

    if (mpGuiCache->GetActiveRoadRuleScoringMode() == GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_ONLINE)
    {
        for (BrnStreetData::ScoreType leScoreType = BrnStreetData::E_SCORE_TYPE_START;
             leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT; leScoreType++)   // DWARF local cpp:512
        {
            mTransitionData.maiBestValues[leScoreType]         = mTransitionData.maiBestOnlineValues[leScoreType];
            mTransitionData.maeRoadRuleLeaderType[leScoreType] = lpEvent->maeOnlineRoadRuleLeaderType[leScoreType];
        }
    }
    else
    {
        for (BrnStreetData::ScoreType leScoreType = BrnStreetData::E_SCORE_TYPE_START;
             leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT; leScoreType++)   // DWARF local cpp:521
        {
            mTransitionData.maiBestValues[leScoreType]         = mTransitionData.maiBestOfflineValues[leScoreType];
            mTransitionData.maeRoadRuleLeaderType[leScoreType] = lpEvent->maeOfflineRoadRuleLeaderType[leScoreType];
        }
    }

    // Unsigned greater-than test: cmpldi + ble @0x82413F58 (a != test would branch with beq).
    if (mTransitionData.mRoadId > 0)
    {
        SetCurrentSignState(E_ANIMATION_STATE_TRANSOUT);
    }
}

// @ 0x824355A0 -- adopt refreshed target scores for the running road (online scoring
// only): the active leader words, the active best values and the two 16-byte friend
// names, then re-render the best rows + colours.
void RoadRuleComponent::HandleRoadRuleTargetUpdate(const GuiEventRoadRuleUpdateTargetScores* lpEvent)
{
    CGS_ASSERT_AT(lpEvent != 0, "lpEvent", CGS_ARTIST_FILE, 550);   // :550 (non-gating)

    if (lpEvent->mRoadId == mTransitionData.mRoadId)
    {
        if (mpGuiCache->GetActiveRoadRuleScoringMode() == GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_ONLINE)
        {
            for (BrnStreetData::ScoreType leScoreType = BrnStreetData::E_SCORE_TYPE_START;
                 leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT; leScoreType++)
            {
                mTransitionData.maeRoadRuleLeaderType[leScoreType] = lpEvent->maeRoadRuleLeaderType[leScoreType];
                mTransitionData.maFriendLeader[leScoreType]        = lpEvent->maFriendLeader[leScoreType];   // 16-byte name copy
                mTransitionData.maiBestValues[leScoreType]         = lpEvent->maiBestValues[leScoreType];
            }
        }
        RefreshBestData();
        RefreshSignColours();
    }
}

// @ 0x8243EDB8 -- a rule went live. The time rule (type 0) only runs OUTSIDE
// showtime; the crash rule (type 1) only INSIDE it. With no running road the begin is
// parked in mabRulePending for EnterRoad to replay.
void RoadRuleComponent::HandleRoadRuleBegin(BrnStreetData::ScoreType leRuleType)
{
    CGS_ASSERT_STREAM_AT(leRuleType < BrnStreetData::E_SCORE_TYPE_COUNT, "Invalid rule type (" << leRuleType << ") \n", CGS_ARTIST_FILE, 589);   // :589 (non-gating); ARTIST 0x8243EDE8..0x8243EE68 streams the message

    if (mabRuleActive[leRuleType])
        return;

    switch (leRuleType)
    {
    case BrnStreetData::E_SCORE_TYPE_TIME:
    {
            if (mbInShowTime)
                return;

            if (IsRoadRuleTime(meCurrentlyActiveRule))
            {
                if (mCurrentRunningRoadID != 0)
                {
                    AnimateCurrentTime(E_ANIMATION_STATE_TRANSIN);
                    mabRuleActive[BrnStreetData::E_SCORE_TYPE_TIME] = true;
                }
                else
                {
                    mabRulePending[BrnStreetData::E_SCORE_TYPE_TIME] = true;
                }
            }
        break;
    }
    case BrnStreetData::E_SCORE_TYPE_CRASH:
    {
            if (!mbInShowTime)
                return;

            if (mCurrentRunningRoadID != 0)
            {
                AnimateCurrentCrash(E_ANIMATION_STATE_TRANSIN);
                mabRuleActive[BrnStreetData::E_SCORE_TYPE_CRASH] = true;
            }
            else
            {
                mabRulePending[BrnStreetData::E_SCORE_TYPE_CRASH] = true;
            }

            mfTargetCrashScore  = -1.0f;
            mfCurrentCrashScore = -1.0f;

            // The X360 inlines SetUpcomingRoadAnimation(state, animator,
            // TRANS_OUT_NOT_TAKEN) for both sides -- entering showtime fades the
            // upcoming signs out.
            if (mUpcomingRoadData.meRoadStates[0] != GuiEventRoadRuleUpcomingRoads::E_ROADSTATE_NORMAL)
                SetUpcomingRoadAnimation(mUpcomingRoadData.meRoadStates[0], &mLeftRoadAnimator,
                                         E_UPCOMING_ROAD_ANIM_TRANS_OUT_NOT_TAKEN);
            if (mUpcomingRoadData.meRoadStates[1] != GuiEventRoadRuleUpcomingRoads::E_ROADSTATE_NORMAL)
                SetUpcomingRoadAnimation(mUpcomingRoadData.meRoadStates[1], &mRightRoadAnimator,
                                         E_UPCOMING_ROAD_ANIM_TRANS_OUT_NOT_TAKEN);
        break;
    }
    default:
        break;
    }
}

// @ 0x8243F098 -- a rule ended. The time arm animates the result band and, on a
// successful faster run of the SAME road, adopts the new best (ms) + flips the
// leader to the player; the crash arm transitions the crash readout out. Both clear
// the active/pending flags.
void RoadRuleComponent::HandleRoadRuleEnd(const GuiEventRoadRuleEnd* lpEvent)
{
    CGS_ASSERT_AT(lpEvent != 0, "lpEvent", CGS_ARTIST_FILE, 670);   // :670 (non-gating)
    CGS_ASSERT_STREAM_AT(lpEvent->meRuleType < BrnStreetData::E_SCORE_TYPE_COUNT, "Invalid rule type (" << lpEvent->meRuleType << ") \n", CGS_ARTIST_FILE, 671);   // :671 (non-gating); ARTIST 0x8243F0E8 streams 82053F8C / 82008DBC

    if (mabRuleActive[lpEvent->meRuleType] == true)
    {
        switch (lpEvent->meRuleType)
        {
        case BrnStreetData::E_SCORE_TYPE_TIME:
            if (!mbInShowTime)
            {
                if (!mCurrentTimerField.IsTimeDangerous())
                    AnimateCurrentTime(E_ANIMATION_STATE_TRANSOUT);
                else
                    AnimateCurrentTime(E_ANIMATION_STATE_UNSUCCESSFUL_TRANSOUT);

                if (lpEvent->mbScoreAttempt)
                {
                    const f32 lfNewMs = lpEvent->mfScore * 1000.0f;
                    if (lfNewMs < static_cast<f32>(mTransitionData.maiBestValues[BrnStreetData::E_SCORE_TYPE_TIME])
                        && lpEvent->mRoadId == mTransitionData.mRoadId)
                    {
                        mTransitionData.maiBestValues[BrnStreetData::E_SCORE_TYPE_TIME] =
                            static_cast<s32>(lfNewMs);   // fctiwz
                        mTransitionData.maeRoadRuleLeaderType[BrnStreetData::E_SCORE_TYPE_TIME] =
                            E_ROADRULELEADERTYPE_PLAYER;
                        RefreshSignColours();
                        RefreshBestData();
                    }
                }
            }
            break;

        case BrnStreetData::E_SCORE_TYPE_CRASH:
            if (mbInShowTime)
                AnimateCurrentCrash(E_ANIMATION_STATE_TRANSOUT);
            break;

        default:
            return;   // ARTIST 0x8243F198: a rule type other than TIME/CRASH skips the flag clears (bne -> 0x8243F2C4)
        }

        mabRuleActive[lpEvent->meRuleType]  = false;
        mabRulePending[lpEvent->meRuleType] = false;
    }
}

// @ 0x8243F2D0 -- switch the panel between the rule families (0 none / 1,2 time /
// 3,4 crash): transition the outgoing family's target row out, clear the rule flags,
// then (with a running road) transition the incoming row in and re-colour.
void RoadRuleComponent::SwitchModes(BrnGameState::EActiveRoadRule leRule)
{
    CGS_ASSERT_STREAM_AT(static_cast<s32>(leRule) >= 0 && static_cast<s32>(leRule) < 5,
               "Invalid rule type - " << static_cast<s32>(leRule) << "\n", CGS_ARTIST_FILE, 810);   // :810 (non-gating); ARTIST 0x8243F2F8 streams 82053FA0 and 82001CC4

    if (mbRoadRulesVisible)
    {
        if (IsRoadRuleTime(meCurrentlyActiveRule))
        {
            mTimeAnimator.Run("transout");
            if (mabRuleActive[BrnStreetData::E_SCORE_TYPE_TIME] == true)
                AnimateCurrentTime(E_ANIMATION_STATE_TRANSOUT);
        }
        else if (IsRoadRuleCrash(meCurrentlyActiveRule))
        {
            mCrashAnimator.Run("transout");
            if (mabRuleActive[BrnStreetData::E_SCORE_TYPE_CRASH] == true)
                AnimateCurrentCrash(E_ANIMATION_STATE_TRANSOUT);
        }
    }

    for (s32 liRule = 0; liRule < 2; ++liRule)
    {
        mabRuleActive[liRule]  = false;
        mabRulePending[liRule] = false;
    }
    meCurrentlyActiveRule = leRule;

    if (mCurrentRunningRoadID != 0)
    {
        if (mbRoadRulesVisible)
        {
            if (IsRoadRuleTime(leRule))
                mTimeAnimator.Run("transin");
            else if (IsRoadRuleCrash(leRule))
                mCrashAnimator.Run("transin");
        }
        RefreshSignColours();
    }
}

// @ 0x8243F890 -- adopt the cache's active road rule if it differs.
void RoadRuleComponent::InitialiseMode()
{
    const s32 liActiveRule = mpGuiCache->GetActiveRoadRule();   // cache +0xAC3C
    if (liActiveRule != static_cast<s32>(meCurrentlyActiveRule))
        SwitchModes(static_cast<BrnGameState::EActiveRoadRule>(liActiveRule));
}

// @ 0x82438078 -- stop the running time rule on leave: clear its flags and send the
// ON_LEAVE sound (only when the rule was live or its animation is mid-leave).
void RoadRuleComponent::EndTimers()
{
    if (!mabRuleActive[BrnStreetData::E_SCORE_TYPE_TIME] && !IsCurrentTimeLeaving())
        return;

    mabRuleActive[BrnStreetData::E_SCORE_TYPE_TIME]  = false;
    mabRulePending[BrnStreetData::E_SCORE_TYPE_TIME] = false;

    // :1550 -- the layer assert + the inlined OutputGuiEvent<GuiEventSoundTrigger>
    // (X360 AddEvent {100, 22, 12} on ch40).
    SendRoadRuleSoundTrigger(mpStateInterface, miParentAptLayerIndex, KPC_SOUND_ON_LEAVE);
}

// @ 0x82441550 -- the frame-trigger dispatch. Label 1 re-enters the cached road;
// 4 retires a finished leave animation; 5..7 / 8..10 step the time / crash target
// row sub-animations while their rows are visible.
void RoadRuleComponent::TransitionComplete(s32 liArg)
{
    switch (liArg)
    {
    case 0:
    case 2:
    case 3:
        break;
    case 1:
        EnterRoad();
        break;
    case 4:
        if (IsCurrentTimeLeaving())
            meCurrentTimerAnimState = E_ANIMATION_STATE_INVISIBLE;
        break;
    case 5:
        if (mbTimeTargetVisible == true)
            mTargetTimeMC.GotoAndPlayLabel("transinValue");
        break;
    case 6:
        if (mbTimeTargetVisible == true)
            mTargetTimeMC.GotoAndPlayLabel("idleValue");
        break;
    case 7:
        if (mbTimeTargetVisible == true)
            mTargetTimeMC.GotoAndPlayLabel("idleNameToTime");
        break;
    case 8:
        if (mbCrashTargetVisible == true)
            mTargetCrashMC.GotoAndPlayLabel("transinValue");
        break;
    case 9:
        if (mbCrashTargetVisible == true)
            mTargetCrashMC.GotoAndPlayLabel("idleValue");
        break;
    case 10:
        if (mbCrashTargetVisible == true)
            mTargetCrashMC.GotoAndPlayLabel("nameToValue");
        break;
    default:
        CGS_FAIL_STREAM_AT("Unexpected subcomponent identifier (" << liArg << ")", CGS_ARTIST_FILE, 1507);   // :1507 (non-gating)
        break;
    }
}

// @ 0x82441778 -- the trampoline Prepare installs on the component clip.
void RoadRuleComponent::TransitionCompleteCallback(void* lpUserData, u16 lu16Label)
{
    CGS_ASSERT_AT(lpUserData != 0,
        "lpUserData",
            "..\\..\\..\\GameSource\\Gui/Flow/hud/Components/BrnRoadRuleComponent.cpp", 2231 /* ARTIST 0x824417A4 */);   // :2231 (non-gating)

    static_cast<RoadRuleComponent*>(lpUserData)->TransitionComplete(static_cast<s32>(lu16Label));
}

// @ 0x8243F8B8 -- show/hide the rules row set for the active family; the row's
// running readout follows (transin on show, transout on hide).
void RoadRuleComponent::ShowRoadRules(bool lbShow)
{
    if (lbShow == mbRoadRulesVisible)
        return;
    mbRoadRulesVisible = lbShow;

    if (lbShow == false)
    {
        if (IsRoadRuleTime(meCurrentlyActiveRule))
        {
            mTimeAnimator.Run("transout");
            if (mabRuleActive[BrnStreetData::E_SCORE_TYPE_TIME] == true)
                AnimateCurrentTime(E_ANIMATION_STATE_TRANSOUT);
        }
        else if (IsRoadRuleCrash(meCurrentlyActiveRule))
        {
            mCrashAnimator.Run("transout");
            if (mabRuleActive[BrnStreetData::E_SCORE_TYPE_CRASH] == true)
                AnimateCurrentCrash(E_ANIMATION_STATE_TRANSOUT);
        }
    }
    else
    {
        if (IsRoadRuleTime(meCurrentlyActiveRule))
        {
            mTimeAnimator.Run("transin");
            if (mabRuleActive[BrnStreetData::E_SCORE_TYPE_TIME] == true)
                AnimateCurrentTime(E_ANIMATION_STATE_TRANSIN);
        }
        else if (IsRoadRuleCrash(meCurrentlyActiveRule))
        {
            mCrashAnimator.Run("transin");
            if (mabRuleActive[BrnStreetData::E_SCORE_TYPE_CRASH] == true)
                AnimateCurrentCrash(E_ANIMATION_STATE_TRANSIN);
        }
    }
}

// @ 0x8243FAD8 -- show/hide the two upcoming junction signs. Showing re-renders each
// cached side (animation, size frame, road label, colour); hiding transitions both
// out and resets the cached payload.
void RoadRuleComponent::ShowUpcomingRoads(bool lbShow)
{
    if (lbShow == mbUpcomingRoadsVisible)
        return;
    mbUpcomingRoadsVisible = lbShow;

    if (!lbShow)
    {
        SetUpcomingRoadAnimation(mUpcomingRoadData.meRoadStates[0], &mLeftRoadAnimator,
                                 E_UPCOMING_ROAD_ANIM_INVISIBLE);
        SetUpcomingRoadAnimation(mUpcomingRoadData.meRoadStates[1], &mRightRoadAnimator,
                                 E_UPCOMING_ROAD_ANIM_INVISIBLE);
        mUpcomingRoadData.Construct();
        return;
    }

    if (mUpcomingRoadData.mRoadIds[0] != 0)
    {
        SetUpcomingRoadAnimation(mUpcomingRoadData.meRoadStates[0], &mLeftRoadAnimator,
                                 E_UPCOMING_ROAD_ANIM_TRANS_IN);
        CGS_ASSERT_AT(mUpcomingRoadData.maiTurningRoadIndices[0] < KI_MAX_ROAD_INDEX,
                   "mUpcomingRoadData.maiTurningRoadIndices[leSignSide] < KI_MAX_ROAD_INDEX", CGS_ARTIST_FILE, 2201);   // :2201 (non-gating)
        mLeftSignAlignmentsMC.GotoAndStopLabel(
            KAAC_ROADSIGN_SIZE_FRAME_LABELS[KAE_ROAD_SIGN_SIZES[mUpcomingRoadData.maiTurningRoadIndices[0]]]);
        const FlaptRoadSignIconComponent::ESignColour leColour =
            GetRoadSignColour(mUpcomingRoadData.maaeLeaderTypes[0], mUpcomingRoadData.mRoadIds[0]);
        mRoadSignLefty.DisplayRoadFromCgsID(mUpcomingRoadData.mRoadIds[0], false);
        mRoadSignLefty.SetColour(leColour);
    }
    if (mUpcomingRoadData.mRoadIds[1] != 0)
    {
        SetUpcomingRoadAnimation(mUpcomingRoadData.meRoadStates[1], &mRightRoadAnimator,
                                 E_UPCOMING_ROAD_ANIM_TRANS_IN);
        CGS_ASSERT_AT(mUpcomingRoadData.maiTurningRoadIndices[1] < KI_MAX_ROAD_INDEX,
                   "mUpcomingRoadData.maiTurningRoadIndices[leSignSide] < KI_MAX_ROAD_INDEX", CGS_ARTIST_FILE, 2201);   // :2201 (non-gating)
        mRightSignAlignmentsMC.GotoAndStopLabel(
            KAAC_ROADSIGN_SIZE_FRAME_LABELS[KAE_ROAD_SIGN_SIZES[mUpcomingRoadData.maiTurningRoadIndices[1]]]);
        const FlaptRoadSignIconComponent::ESignColour leColour =
            GetRoadSignColour(mUpcomingRoadData.maaeLeaderTypes[1], mUpcomingRoadData.mRoadIds[1]);
        mRoadSignRighty.DisplayRoadFromCgsID(mUpcomingRoadData.mRoadIds[1], false);
        mRoadSignRighty.SetColour(leColour);
    }
}

// @ 0x8243FC88 -- render one side of a freshly-arrived upcoming-roads payload
// against the cached one. A populated side that changed transitions in with its
// road/colour; an emptied side transitions the old sign out (taken vs not-taken by
// whether a road is running). No-op in showtime.
void RoadRuleComponent::UpdateUpcomingRoadSign(GuiEventRoadRuleUpcomingRoads::ERoadSide leSide,
                                               RoadRulesRoadSign* lpSign, RoadRulesAnimator* lpAnimator,
                                               const GuiEventRoadRuleUpcomingRoads* lpEvent)
{
    CGS_ASSERT_AT(leSide >= 0 && leSide < GuiEventRoadRuleUpcomingRoads::E_ROAD_COUNT,
               "(0 <= leRoadSide) && (GuiEventRoadRuleUpcomingRoads::E_ROAD_COUNT > leRoadSide)", CGS_ARTIST_FILE, 1824);   // :1824 (non-gating)
    CGS_ASSERT_AT(lpSign != 0, "NULL != lpSign", CGS_ARTIST_FILE, 1825);                 // :1825 (non-gating)
    CGS_ASSERT_AT(lpAnimator != 0, "NULL != lpSignAnimator", CGS_ARTIST_FILE, 1826);     // :1826 (non-gating)
    CGS_ASSERT_AT(lpEvent != 0, "NULL != lpEvent", CGS_ARTIST_FILE, 1827);               // :1827 (non-gating)

    if (mbInShowTime)
        return;

    if (lpEvent->mRoadIds[leSide] == 0)
    {
        if (mUpcomingRoadData.mRoadIds[leSide] > 0)
        {
            // The side emptied: the cached road's state runs its outgoing frame (ARTIST 0x8243FD94..0x8243FF5C
            // expands SetUpcomingRoadAnimation once per outgoing animation).
            if (mCurrentRunningRoadID == 0)
                SetUpcomingRoadAnimation(lpEvent->meRoadStates[leSide], lpAnimator, E_UPCOMING_ROAD_ANIM_TRANS_OUT_TAKEN);
            else
                SetUpcomingRoadAnimation(lpEvent->meRoadStates[leSide], lpAnimator, E_UPCOMING_ROAD_ANIM_TRANS_OUT_NOT_TAKEN);
        }
    }
    else
    {
        if (!IsSameAsCurrentRoad(leSide, lpEvent)
            && lpEvent->mRoadIds[leSide] != mCurrentRunningRoadID)
        {
            SetUpcomingRoadAnimation(lpEvent->meRoadStates[leSide], lpAnimator,
                                     E_UPCOMING_ROAD_ANIM_TRANS_IN);
            FlaptRoadSignIconComponent::ESignColour leRequiredColour;   // DWARF :1864
            if (ShouldUseInEventColouring() == true)
                leRequiredColour = FlaptRoadSignIconComponent::E_SIGN_COLOUR_GREEN;
            else
                leRequiredColour = GetRoadSignColour(lpEvent->maaeLeaderTypes[leSide],
                                             lpEvent->mRoadIds[leSide]);
            lpSign->DisplayRoadFromCgsID(lpEvent->mRoadIds[leSide], false);
            lpSign->SetColour(leRequiredColour);
        }
        maRoadWorldPosition[leSide] = lpEvent->maRoadEntrancePosition[leSide];
    }
}

// @ 0x82413FF8 -- format the display name of the current ruler of leRuleType on
// lpEvent's road: the local player in quotes, a friend's stored 16-byte name
// (double-quoted while a best value stands), or the road's "RULERQ_<id>" string id
// for the AI. Also picks the localisation format the caller pushes the name with.
void RoadRuleComponent::GetNameOfRule(char* lpacBuffer, s32 liBufferSize,
                                      const GuiEventRoadRuleEnter* lpEvent,
                                      BrnStreetData::ScoreType leRuleType)
{
    switch (lpEvent->maeRoadRuleLeaderType[leRuleType])
    {
    case E_ROADRULELEADERTYPE_PLAYER:
        CgsCore::SPrintf(lpacBuffer, liBufferSize, "%s", mpGuiCache->GetPlayerNameInQuotes());
        lpacBuffer[liBufferSize - 1] = '\0';
        mRoadRulePlayerNameFormatType =
            static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(9);   // E_FORMAT_ID_LOOKUP
        break;

    case E_ROADRULELEADERTYPE_FRIEND:
        if (lpEvent->maiBestValues[leRuleType] != 0)
        {
            CgsCore::SPrintf(lpacBuffer, liBufferSize, "''%s''", lpEvent->maFriendLeader[leRuleType].macName);
            lpacBuffer[liBufferSize - 1] = '\0';
            mRoadRulePlayerNameFormatType =
                static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(0);   // literal text
        }
        else
        {
            CgsCore::SPrintf(lpacBuffer, liBufferSize, "%s", lpEvent->maFriendLeader[leRuleType].macName);
            lpacBuffer[liBufferSize - 1] = '\0';
            mRoadRulePlayerNameFormatType =
                static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(9);
        }
        break;

    default:   // AI
        CgsCore::SPrintf(lpacBuffer, liBufferSize - 1, "RULERQ_%llu",
                         static_cast<unsigned long long>(lpEvent->mRoadId));
        mRoadRulePlayerNameFormatType =
            static_cast<CgsLanguage::LanguageManager::ParameterFormatType>(9);
        lpacBuffer[liBufferSize - 1] = '\0';
        break;
    }
}

// @ 0x824226B0 -- re-render the two best rows (value / name / label) for the running
// road, and re-band the running timer field around the best time.
void RoadRuleComponent::RefreshBestData()
{
    if (mTransitionData.mRoadId == 0)
        return;

    // ---- the best-time row ------------------------------------------------
    const s32 liBestTimeMs = mTransitionData.maiBestValues[BrnStreetData::E_SCORE_TYPE_TIME];
    const f32 lfBestTime   = static_cast<f32>(liBestTimeMs) * 0.001f;   // flt_82013F90
    const f32 lfSafeBoundary = (lfBestTime - 3.0f >= 0.0f) ? (lfBestTime - 3.0f) : 0.0f;   // fsel

    if (liBestTimeMs != 0)
    {
        mCurrentTimerField.SetCountingMode(FlaptTimerFieldComponent::E_TIMER_MODE_COUNTING_UP);
        mBestTimeValueTextField.SetLocalisedText(lfBestTime, 2);   // @0x8246CE38, format 2 == timer
    }
    else
    {
        mCurrentTimerField.SetCountingMode(FlaptTimerFieldComponent::E_TIMER_MODE_COUNTING_NOT_COUNTING);
        mBestTimeValueTextField.SetText("-", false);
    }
    mCurrentTimerField.SetBoundaries(lfSafeBoundary, lfBestTime);

    char lacRuleName[32];
    GetNameOfRule(lacRuleName, 32, &mTransitionData, BrnStreetData::E_SCORE_TYPE_TIME);
    mBestTimeNameTextField.SetLocalisedText(lacRuleName,
                                            static_cast<s32>(mRoadRulePlayerNameFormatType));

    if (mpGuiCache->GetActiveRoadRuleScoringMode() == GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_OFFLINE)
    {
        mBestTimeLabelTextField.SetLocalisedText("HUD_BESTTIME_OFFLINE", 9);
    }
    else
    {
        CGS_ASSERT_AT(GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_ONLINE == mpGuiCache->GetActiveRoadRuleScoringMode(),
                      "GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_ONLINE == mpGuiCache->GetActiveRoadRuleScoringMode()",
                      CGS_ARTIST_FILE, 999);
        mBestTimeLabelTextField.SetLocalisedText("HUD_BESTTIME_ONLINE", 9);
    }

    // ---- the best-crash row -----------------------------------------------
    const s32 liBestCrash = mTransitionData.maiBestValues[BrnStreetData::E_SCORE_TYPE_CRASH];
    if (liBestCrash != 0)
        mBestCrashValueTextField.SetLocalisedText(liBestCrash, 14);   // @0x8246CF18, format 14 == money
    else
        mBestCrashValueTextField.SetText("-", false);

    GetNameOfRule(lacRuleName, 32, &mTransitionData, BrnStreetData::E_SCORE_TYPE_CRASH);
    mBestCrashNameTextField.SetLocalisedText(lacRuleName,
                                             static_cast<s32>(mRoadRulePlayerNameFormatType));

    if (mpGuiCache->GetActiveRoadRuleScoringMode() == GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_OFFLINE)
    {
        mBestCrashLabelTextField.SetLocalisedText("HUD_BESTCRASH_OFFLINE", 9);
    }
    else
    {
        CGS_ASSERT_AT(GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_ONLINE == mpGuiCache->GetActiveRoadRuleScoringMode(),
                      "GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_ONLINE == mpGuiCache->GetActiveRoadRuleScoringMode()",
                      CGS_ARTIST_FILE, 1028);
        mBestCrashLabelTextField.SetLocalisedText("HUD_BESTCRASH_ONLINE", 9);
    }
}

// @ 0x82422918 -- the sign colour for a road ruled by lpLeaderTypes: GREEN with no
// active rule (or the EXIT road), GOLD when the player holds BOTH rules, SILVER when
// only the active family's, RED otherwise.
FlaptRoadSignIconComponent::ESignColour
RoadRuleComponent::GetRoadSignColour(const RoadRuleLeaderType* lpLeaderTypes, CgsID lRoadId) const
{
    s32 liTypeIndex;
    if (IsRoadRuleTime(meCurrentlyActiveRule))
        liTypeIndex = BrnStreetData::E_SCORE_TYPE_TIME;
    else if (IsRoadRuleCrash(meCurrentlyActiveRule))
        liTypeIndex = BrnStreetData::E_SCORE_TYPE_CRASH;
    else
        liTypeIndex = BrnStreetData::E_SCORE_TYPE_COUNT;

    if (meCurrentlyActiveRule == 0)
        return FlaptRoadSignIconComponent::E_SIGN_COLOUR_GREEN;

    if (lpLeaderTypes[liTypeIndex] == E_ROADRULELEADERTYPE_PLAYER)
    {
        if (IsRoadRuleTime(meCurrentlyActiveRule))
        {
            return (lpLeaderTypes[BrnStreetData::E_SCORE_TYPE_CRASH] == E_ROADRULELEADERTYPE_PLAYER)
                       ? FlaptRoadSignIconComponent::E_SIGN_COLOUR_GOLD
                       : FlaptRoadSignIconComponent::E_SIGN_COLOUR_SILVER;
        }
        CGS_ASSERT_STREAM_AT(IsRoadRuleCrash(meCurrentlyActiveRule),
                   "Active road rule (" << static_cast<s32>(meCurrentlyActiveRule) << ") should be crash if not time or none!", CGS_ARTIST_FILE, 1936);   // :1936 (non-gating); ARTIST 0x82422A04 streams 82051BF0 / 82051BC8
        return (lpLeaderTypes[BrnStreetData::E_SCORE_TYPE_TIME] == E_ROADRULELEADERTYPE_PLAYER)
                   ? FlaptRoadSignIconComponent::E_SIGN_COLOUR_GOLD
                   : FlaptRoadSignIconComponent::E_SIGN_COLOUR_SILVER;
    }

    if (lRoadId == KID_ROAD_EXIT)
        return FlaptRoadSignIconComponent::E_SIGN_COLOUR_GREEN;

    CGS_ASSERT_STREAM_AT(lpLeaderTypes[liTypeIndex] == E_ROADRULELEADERTYPE_FRIEND || lpLeaderTypes[liTypeIndex] == E_ROADRULELEADERTYPE_AI,
               "If ruler is not player, should be friend or AI (not " << static_cast<s32>(lpLeaderTypes[liTypeIndex]) << ")", CGS_ARTIST_FILE, 1958);   // :1958 (non-gating); ARTIST 0x82422AB4 streams 82051B90 / 8201DCC4
    return FlaptRoadSignIconComponent::E_SIGN_COLOUR_RED;
}

// @ 0x82430050 -- re-render the current sign + both upcoming signs from the cached
// leader data.
void RoadRuleComponent::RefreshSignColours()
{
    {
        const FlaptRoadSignIconComponent::ESignColour leColour =
            GetRoadSignColour(mTransitionData.maeRoadRuleLeaderType, mCurrentRunningRoadID);
        mRoadSign.DisplayRoadFromCgsID(mCurrentRunningRoadID, false);
        mRoadSign.SetColour(leColour);
    }
    if (mUpcomingRoadData.mRoadIds[0] != 0)
    {
        const FlaptRoadSignIconComponent::ESignColour leColour =
            GetRoadSignColour(mUpcomingRoadData.maaeLeaderTypes[0], mUpcomingRoadData.mRoadIds[0]);
        mRoadSignLefty.DisplayRoadFromCgsID(mUpcomingRoadData.mRoadIds[0], false);
        mRoadSignLefty.SetColour(leColour);
    }
    if (mUpcomingRoadData.mRoadIds[1] != 0)
    {
        const FlaptRoadSignIconComponent::ESignColour leColour =
            GetRoadSignColour(mUpcomingRoadData.maaeLeaderTypes[1], mUpcomingRoadData.mRoadIds[1]);
        mRoadSignRighty.DisplayRoadFromCgsID(mUpcomingRoadData.mRoadIds[1], false);
        mRoadSignRighty.SetColour(leColour);
    }
}

// @ 0x82438298 -- drive the running-time readout to a new animation state. Leaving
// states send the ON_LEAVE sound BEFORE the switch (the X360 reads the OLD state);
// the target-row visibility byte tracks the new state.
void RoadRuleComponent::AnimateCurrentTime(EAnimationState leState)
{
    CGS_ASSERT(leState >= E_ANIMATION_STATE_FIRST && leState < E_ANIMATION_STATE_ADVANCED_COUNT,
               "Invalid state requested ( )");   // :2013 (non-gating)

    if (IsCurrentTimeLeaving())
    {
        // :2018 -- the layer assert + ON_LEAVE.
        SendRoadRuleSoundTrigger(mpStateInterface, miParentAptLayerIndex, KPC_SOUND_ON_LEAVE);
    }

    meCurrentTimerAnimState = leState;
    mCurrentTimeAnimator.Run(KAPC_ANIMATION_FRAMES[leState]);

    switch (meCurrentTimerAnimState)
    {
    case E_ANIMATION_STATE_TRANSIN:
    case E_ANIMATION_STATE_IDLE:
        mbTimeTargetVisible = true;
        break;
    case E_ANIMATION_STATE_INVISIBLE:
    case E_ANIMATION_STATE_TRANSOUT:
    case E_ANIMATION_STATE_UNSUCCESSFUL_IDLE:
        mbTimeTargetVisible = false;
        break;
    default:
        break;
    }
}


// @ 0x82438598 -- run one upcoming-road animator to a new animation state, picking
// the suggested/normal frame table off the road state. A SUGGESTED road
// transitioning IN also posts GuiEventRequestTraining(9) -- the "follow the
// suggested road" training message (X360 AddEvent {4, 572, 12, 9} on ch40).
void RoadRuleComponent::SetUpcomingRoadAnimation(GuiEventRoadRuleUpcomingRoads::ERoadState leState,
                                                RoadRulesAnimator* lpAnimator,
                                                EUpcomingRoadAnimState leAnimState)
{
    CGS_ASSERT_AT(leState >= 0 && leState < GuiEventRoadRuleUpcomingRoads::E_ROADSTATE_COUNT,
               "(0 <= leNavigationState) && (GuiEventRoadRuleUpcomingRoads::E_ROADSTATE_COUNT > leNavigationState)", CGS_ARTIST_FILE, 2160);   // :2160 (non-gating)
    CGS_ASSERT_AT(leAnimState >= 0 && leAnimState < E_UPCOMING_ROAD_ANIM_COUNT,
               "(0 <= leNewAnim) && (E_UPCOMING_ROAD_ANIM_COUNT > leNewAnim)", CGS_ARTIST_FILE, 2161);   // :2161 (non-gating)
    CGS_ASSERT_AT(lpAnimator != 0, "NULL != lpSignAnimator", CGS_ARTIST_FILE, 2162);   // :2162 (non-gating)

    const char* const* lppcFrames;
    if (leState == GuiEventRoadRuleUpcomingRoads::E_ROADSTATE_SUGGESTED)
    {
        lppcFrames = KAPC_UPCOMING_SUGGESTED_ROAD_ANIMATIONS;
        if (leAnimState == E_UPCOMING_ROAD_ANIM_TRANS_IN)
        {
            GuiEventRequestTraining lTraining;
            lTraining.meTrainingType = 9;
            // The inlined OutputGuiEvent<GuiEventRequestTraining>: a GuiEventOut
            // {4, 572, 12} + the payload word, 16 bytes on channel 40.
            mpStateInterface->OutputGuiEvent(lTraining);

        }
    }
    else
    {
        lppcFrames = KAPC_UPCOMING_ROAD_ANIMATIONS;
    }
    lpAnimator->Run(lppcFrames[leAnimState]);
}

// @ 0x82410458 -- BrnRoadRuleComponent.h:707/:708. Is the cached upcoming-road for
// side leSide identical to the same side in lpEvent? (H2: rewritten onto the named
// X360-ordered members; the old raw-offset transcription retired with the event
// struct's reorder.)
bool RoadRuleComponent::IsSameAsCurrentRoad(GuiEventRoadRuleUpcomingRoads::ERoadSide leSide,
                                            const GuiEventRoadRuleUpcomingRoads* lpEvent) const
{
    CGS_ASSERT_AT((0 <= leSide) && (GuiEventRoadRuleUpcomingRoads::E_ROAD_COUNT > leSide),
                  "(0 <= leRoadSide) && (GuiEventRoadRuleUpcomingRoads::E_ROAD_COUNT > leRoadSide)",
                  CGS_ARTIST_BRNROADRULECOMPONENT_H_FILE, 707);
    CGS_ASSERT_AT(NULL != lpEvent, "NULL != lpEvent", CGS_ARTIST_BRNROADRULECOMPONENT_H_FILE, 708);

    // The road-id test is held as a bool before the && chain: ARTIST @0x824104E0..0x824104F8
    // materialises it as 0/1 (li/clrlwi) and only then branches; the later terms branch directly.
    bool lbSameRoad = (lpEvent->mRoadIds[leSide] == mUpcomingRoadData.mRoadIds[leSide]);
    return lbSameRoad
        && (lpEvent->meRoadStates[leSide] == mUpcomingRoadData.meRoadStates[leSide])
        && (lpEvent->maaeLeaderTypes[leSide][0] == mUpcomingRoadData.maaeLeaderTypes[leSide][0])
        && (lpEvent->maaeLeaderTypes[leSide][1] == mUpcomingRoadData.maaeLeaderTypes[leSide][1]);
}

// @ 0x82410568 -- BrnRoadRuleComponent.h:731. Should the road sign use the in-event colouring? True while the cache's
// in-event colouring gate byte is set AND the game mode is not in the free-burn / showtime family. ARTIST 0x82410608..0x82410628
// loads the gate byte, returns 0 when it is clear, and with it set returns 1 only when lbIsInFreeburn is 0 (`beq` at 0x82410620
// keeps r11 = 1 for lbIsInFreeburn == 0). The earlier `showtime && gate` reading was the inverse of that.
bool RoadRuleComponent::ShouldUseInEventColouring()
{
    CGS_ASSERT_AT(0 != mpGuiCache, "mpGuiCache", CGS_ARTIST_BRNROADRULECOMPONENT_H_FILE, 731);   // (non-gating)

    // DWARF BrnRoadRuleComponent.h:733 leCurrentMode / :735 lbIsInFreeburn. ARTIST 0x824105B8..0x82410604 materialises the two
    // header-inline bools (GsmIO::IsOnlineFreeBurnLobby, then IsShowtimeGameMode when the first is false) into lbIsInFreeburn.
    const BrnGameState::GameStateModuleIO::EGameModeType leCurrentMode = mpGuiCache->GetGameMode();
    const bool lbIsInFreeburn = BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(leCurrentMode) ||
                                BrnGameState::GameStateModuleIO::IsShowtimeGameMode(leCurrentMode);

    return mpGuiCache->GetInEventColouringGate() && !lbIsInFreeburn;
}

// SetCurrentSignState @0x82410640 is defined in BrnRoadRuleComponent.h (its asserts name
// the header, :755 / :767).

// @ 0x82410720 -- BrnRoadRuleComponent.h:795 / BrnGuiCache.h:4210. Refresh the two
// upcoming-road panels' active leader-type slots from either the online or the
// offline leader-type set, chosen by the cache's road-rule score mode. (H2:
// rewritten onto the named X360-ordered members.)
void RoadRuleComponent::UpdateUpcomingRoadLeaders(GuiEventRoadRuleUpcomingRoads* lpEvent)
{
    CGS_ASSERT_AT(NULL != mpGuiCache, "mpGuiCache", CGS_ARTIST_BRNROADRULECOMPONENT_H_FILE, 795);

    if (mpGuiCache->GetActiveRoadRuleScoringMode() == GuiEventSetRoadRuleScoreMode::E_ROAD_PANEL_MODE_ONLINE)
    {
        for (BrnStreetData::ScoreType leType = BrnStreetData::E_SCORE_TYPE_START; leType < BrnStreetData::E_SCORE_TYPE_COUNT; leType++)
        {
            for (s32 liSide = 0; liSide < GuiEventRoadRuleUpcomingRoads::E_ROAD_COUNT; ++liSide)
            {
                lpEvent->maaeLeaderTypes[liSide][leType] = lpEvent->maaeOnlineLeaderTypes[liSide][leType];
            }
        }
    }
    else
    {
        for (BrnStreetData::ScoreType leType = BrnStreetData::E_SCORE_TYPE_START; leType < BrnStreetData::E_SCORE_TYPE_COUNT; leType++)
        {
            for (s32 liSide = 0; liSide < GuiEventRoadRuleUpcomingRoads::E_ROAD_COUNT; ++liSide)
            {
                lpEvent->maaeLeaderTypes[liSide][leType] = lpEvent->maaeOfflineLeaderTypes[liSide][leType];
            }
        }
    }
}

// @ 0x82473520 -- BrnRoadRuleComponent.h:628. Adopt the GUI cache pointer.
void RoadRuleComponent::SetCachePointer(GuiCache* lpGuiCache)
{
    CGS_ASSERT_AT(0 != lpGuiCache,
        "lpCache",
            "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnRoadRuleComponent.h", 628 /* ARTIST 0x8247354C */);   // :628 (non-gating)

    mpGuiCache = lpGuiCache;
}

}

#undef CGS_ARTIST_FILE_BRNGUIFLAPTCOMPONENT_H
#undef CGS_ARTIST_FILE_BRNFLAPTMOVIECLIPREF_H
