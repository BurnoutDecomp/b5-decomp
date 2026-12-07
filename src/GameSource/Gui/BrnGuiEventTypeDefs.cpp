// BrnGuiEventTypeDefs.cpp
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The four range-checked accessors on
// BrnGui::GuiEventUpdateSatNav::SatNavIconInfo. Each reads a single byte off `this`,
// runs two non-fatal CGS_ASSERT range guards (the X360 binary returns the raw byte
// even when a guard fails), and returns the value cast to its enum type.
//
//   GetCounty             @ 0x823A6A20  byte @0x24 (zero-extended)  guards: >=0, < E_COUNTY_COUNT(6)
//   GetDistrict           @ 0x823A6AA8  byte @0x25 (zero-extended)  guards: >=0, < E_DISTRICT_COUNT(0x13)
//   GetActiveRaceCarIndex @ 0x824B2EF8  byte @0x26 (sign-extended)  guards: >= INVALID(-1), < COUNT(8)
//   GetPlayerTeam         @ 0x824EB190  byte @0x27 (sign-extended)  guards: >= START(0), < COUNT(9)
//
// The X360-baked assert file/line are discarded per project convention; the stringized
// condition matches the X360 assert message text.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiEventTypeDefs.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameSource/Gui/BrnGuiRaceCarInfoEvent.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"  // CgsCore::SPrintf / SnPrintf
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // CgsDev::Log
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h" // CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Core/CgsID.h"           // CgsID / CgsIDCompress
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"     // CgsUnicode::SafelyTerminate (GuiHudMessage::GetParam)
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h" // CgsNetwork::K_INVALID_PLAYER_ID

#include <cstring>  // std::memcpy -- the DoWorstCase compaction is a 0x30-byte block move.

extern bool gbLogGuiAudioTriggers; // X360 byte_82FB5098, registered by GuiDebugComponent.

#define CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiEventTypeDefs.h"

namespace BrnGui
{

// DWARF BrnGuiEventTypeDefs.h:925; the X360 table @0x820654E4 (read back from the image).
// Users load the names from it (ShowtimeInstantResultsState::OnLeave @0x824C6028 `lwz r3, 4(r11)`).
const char* const KAPC_INGAME_FSM_NAMES[E_GUI_HUD_NUMSFSMS] =
{
    "BRNBOOTFSM",
    "BRNFBFSM",
    "BRNEVENTFSM",
    "BRNONHUDFSM",
};

// Original debug HUD globals, written by UpdateWorstCaseHUD (8250CBC8).
bool GuiEventUpdateSatNav::msbForceWorstCase = false;          // 82FB508A
bool GuiRaceCarInfoEvent::msbForceWorstCase = false;           // 82FB508B
bool GuiEventNetworkPlayerList::msbWorstCaseHudActive = false; // 82FB5090
bool GuiEventNetworkPlayerStatus::msbWorstCaseHudActive = false; // 82FB5091
bool GuiEventNetworkPlayerStatus::msbStatusSwitch = false;    // 82FB5092
bool GuiEventRoadRuleUpdate::msbWorstCaseHudActive = false;    // 82FB5093
f32 GuiEventRoadRuleUpdate::msfWorstCaseTimeElapsed = 0.0f;    // 82FB5094


// File-scope sat-nav "worst case" animation phase (X360 flt_82FB508C). A persistent
// scalar advanced each DoWorstCase call: clamped-ramp up by 1.5 while <= 100, else reset
// to 0. Used to wobble the synthesised icon-ring X coordinate. The X360 stored this in a
// module global; modelled here as the equivalent translation-unit-local scalar.
static f32 sfWorstCasePhase = 0.0f;

// X360 immediates baked into DoWorstCase (named for clarity; values from the asm float
// pool): the phase ramp limit, the per-call phase step, and the icon-ring spacing/offset.
static const f32 KF_WORST_CASE_PHASE_LIMIT = 100.0f; // flt_820049E0
static const f32 KF_WORST_CASE_PHASE_STEP  = 1.5f;   // flt_82004D04
static const f32 KF_WORST_CASE_PHASE_RESET = 0.0f;   // flt_82001CC0
static const f32 KF_WORST_CASE_RING_STEP   = 50.0f;  // flt_820138DC (ring Z spacing & X offset)

// ARTIST off_82F2CFC0: 27 exact action labels, read from the calibrated original image.
static const char* const KAPC_GUI_AUDIO_ACTION_NAMES[27] = {
    "OnEnter", "OnExit", "OnFocus", "OnLoseFocus", "OnAccept", "OnCancel",
    "OnTick", "OnChange", "OnUp", "OnDown", "OnLeft", "OnLeftSweep",
    "OnRight", "OnRightSweep", "Pitch", "Azimuth", "Cutoff", "VolumeMenu",
    "VolumeMenu2", "VolumeMenu3", "VolumeInGame", "VolumeInGame2", "VolumeInGame3", "VolumeStream",
    "Off", "On", "SwitchedOn"
};
// @0x824F6350 -- copy the three names into their fixed 32-byte fields, force
// termination at byte 31, then store the action enum between component and label.
void GuiAudioTriggerEvent::Construct(s32 leAction, const char* lpComponentName,
                                     const char* lpLabel, const char* lpMovieName)
{
    CGS_ASSERT_AT(lpComponentName && lpLabel && lpMovieName,
        "lpComponentName && lpLabel && lpMovieName",
            "..\\..\\..\\GameSource\\Gui/Events/BrnGuiAudioEvent.cpp", 96 /* ARTIST 0x824F6390 */);


    CgsCore::SPrintf(macComponent, sizeof(macComponent), lpComponentName);
    macComponent[31] = 0;
    CgsCore::SPrintf(macLabel, sizeof(macLabel), lpLabel);
    macLabel[31] = 0;
    CgsCore::SPrintf(macMovie, sizeof(macMovie), lpMovieName);
    macMovie[31] = 0;
    meAction = leAction;
    if (::gbLogGuiAudioTriggers && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint
            << "\nGUI AUDIO TRIGGERS: "
            << "Received sound action. Sending GuiAudioEvent to Audio guys. Component: "
            << lpComponentName
            << " Action: " << KAPC_GUI_AUDIO_ACTION_NAMES[leAction]
            << " Label: " << lpLabel
            << " Movie: " << lpMovieName
            << "\n";
    }
}

// @ 0x823A6A20 — zero-extended byte; guards leCounty >= 0 (vacuous for an unsigned
// byte but the X360 still emits it) and leCounty < BrnWorld::E_COUNTY_COUNT.
// ARTIST824FB9A8: action tokens are the original uppercase FLApt names.
void GuiAudioTriggerEvent::Construct(const char* lpComponentName,
    const char* lpActionName, const char* lpLabel, const char* lpMovieName)
{
    CGS_ASSERT(lpActionName != NULL, "lpActionName");
    static const char* const KAPC_ACTION_NAMES[14] = {
        "ON_ENTER", "ON_LEAVE", "ON_FOCUS", "ON_LOSE_FOCUS",
        "ON_ACCEPT", "ON_CANCEL", "ON_TICK", "ON_CHANGE", "ON_UP",
        "ON_DOWN", "ON_LEFT", "ON_LEFTSWEEP", "ON_RIGHT", "ON_RIGHTSWEEP"
    };
    s32 liAction = 14;
    for (s32 liIndex = 0; liIndex < 14; ++liIndex)
    {
        if (std::strcmp(lpActionName, KAPC_ACTION_NAMES[liIndex]) == 0)
        {
            liAction = liIndex;
            break;
        }
    }
    Construct(liAction, lpComponentName, lpLabel, lpMovieName);
    if (liAction >= 14 && ::gbLogGuiAudioTriggers &&
        (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "\nGUI AUDIO TRIGGERS: "
            << "Received invalid sound action. Component: "
            << (lpComponentName ? lpComponentName : "<NULLSTRING>")
            << " Action: " << (lpActionName ? lpActionName : "<NULLSTRING>")
            << " Label: " << (lpLabel ? lpLabel : "<NULLSTRING>")
            << " Movie: " << (lpMovieName ? lpMovieName : "<NULLSTRING>") << "\n";
    }
}

// ARTIST824F64B0: a state-change event name and the current level-zero movie.
void GuiAudioTriggerEvent::Construct(const char* lpEventName, const char* lpMovieName)
{
    CgsCore::SPrintf(macComponent, 31, "NULL");
    macComponent[31] = 0;
    CgsCore::SPrintf(macLabel, 31, lpEventName);
    macLabel[31] = 0;
    meAction = 7;
    CgsCore::SPrintf(macMovie, 32, lpMovieName);
    if (::gbLogGuiAudioTriggers && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "\nGUI AUDIO TRIGGERS: "
            << "Received sound action from state change in code. Sending GuiAudioEvent to Audio guys: "
            << " Event: " << lpEventName << " Movie: " << lpMovieName
            << " Mapping" << lpEventName << " Action "
            << KAPC_GUI_AUDIO_ACTION_NAMES[meAction] << "\n";
    }
}

BrnWorld::ECounty GuiEventUpdateSatNav::SatNavIconInfo::GetCounty() const
{
    const BrnWorld::ECounty leCounty = static_cast<BrnWorld::ECounty>( mu8County );
    CGS_ASSERT_AT( leCounty >= 0, "leCounty >= 0", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1865 /* ARTIST 0x823A6A50 */ );
    CGS_ASSERT_AT( leCounty < BrnWorld::E_COUNTY_COUNT, "leCounty < BrnWorld::E_COUNTY_COUNT",
        CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1866 /* ARTIST 0x823A6A74 */ );
    return leCounty;
}

// @ 0x823A6AA8 — zero-extended byte; guards leDistrict >= 0 and
// leDistrict < BrnWorld::E_DISTRICT_COUNT (0x13).
BrnWorld::EDistrict GuiEventUpdateSatNav::SatNavIconInfo::GetDistrict() const
{
    const BrnWorld::EDistrict leDistrict = static_cast<BrnWorld::EDistrict>( mu8District );
    CGS_ASSERT_AT( leDistrict >= 0, "leDistrict >= 0", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1881 /* ARTIST 0x823A6AD8 */ );
    CGS_ASSERT_AT( leDistrict < BrnWorld::E_DISTRICT_COUNT, "leDistrict < BrnWorld::E_DISTRICT_COUNT",
        CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1882 /* ARTIST 0x823A6AFC */ );
    return leDistrict;
}

// @ 0x824B2EF8 — sign-extended byte; guards leActiveRaceCarIndex >= INVALID(-1) and
// < E_ACTIVE_RACE_CAR_INDEX_COUNT(8).
EActiveRaceCarIndex GuiEventUpdateSatNav::SatNavIconInfo::GetActiveRaceCarIndex() const
{
    const s8 liActiveRaceCarIndex = mi8ActiveRaceCarIndex;
    CGS_ASSERT_AT( liActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID,
        "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID",
            CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1896 /* ARTIST 0x824B2F2C */);

    CGS_ASSERT_AT( liActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
            CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1897 /* ARTIST 0x824B2F50 */);

    return static_cast<EActiveRaceCarIndex>( liActiveRaceCarIndex );
}

// @ 0x824EB190 (IDA "GetPlay") — sign-extended byte; guards lePlayerTeam >= START(0)
// and < GsmIO::E_PLAYER_TEAM_COUNT(9).
BrnGameState::GameStateModuleIO::EPlayerTeam GuiEventUpdateSatNav::SatNavIconInfo::GetPlayerTeam() const
{
    using namespace BrnGameState::GameStateModuleIO;
    // `lbz ; extsb r31`: one sign-extended register serves both tests and the return. The text says E_PLAYER_TEAM_START;
    // the tree's enum spells that value (0) E_PLAYER_TEAM_NONE (DWARF BrnGameStateSharedIO.h:112 lists both).
    const EPlayerTeam lePlayerTeam = static_cast<EPlayerTeam>( mi8PlayerTeam );
    CGS_ASSERT_AT( lePlayerTeam >= E_PLAYER_TEAM_NONE, "lePlayerTeam >= GsmIO::E_PLAYER_TEAM_START",
        CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1920 /* ARTIST 0x824EB1C4 */ );
    CGS_ASSERT_AT( lePlayerTeam < E_PLAYER_TEAM_COUNT, "lePlayerTeam < GsmIO::E_PLAYER_TEAM_COUNT",
        CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1921 /* ARTIST 0x824EB1E8 */ );
    return lePlayerTeam;
}

// ARTIST 0x823A6B30 uses the SatNavIconInfo receiver and its signed type byte.
GuiEventUpdateSatNav::SatNavIconInfo::SatNavIconType
GuiEventUpdateSatNav::SatNavIconInfo::GetIconType() const
{
    const s32 liIconType = mi8IconType; // lbz;extsb -> sign-extended
    CGS_ASSERT_AT( liIconType >= 0,
        "leIconType >= 0", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1911 /* ARTIST 0x823A6B64 */);
    CGS_ASSERT_AT( liIconType < SatNavIconInfo::E_SATNAVICON_MAX,
        "leIconType < E_SATNAVICON_MAX", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1912 /* ARTIST 0x823A6B88 */);

    return static_cast<SatNavIconType>(liIconType);
}

// ---------------------------------------------------------------------------
// GuiEventUpdateSatNav::DoWorstCase @ 0x823B1980
//
// Three phases (store order / offsets per the X360 asm; see BrnGuiEventTypeDefs.h
// outer-struct grow banner):
//
//   1. Scan the active icons for the player-car entry (icon-type 0). For each scanned
//      icon assert leIconType in [0, E_SATNAVICON_MAX); stop at the first type-0 icon;
//      if the scan reaches the last active icon without finding it, fire the X360
//      "FAILED to find player pos to do worst case!" assert. If the player icon was
//      found at index liPlayerIdx > 0, compact it to the front (a 0x30-byte block move).
//
//   2. Advance the module animation phase (sfWorstCasePhase): ramp +1.5 while <= 100,
//      else reset to 0.
//
//   3. Synthesise a 7-icon "worst case" ring (icons[1..7]) around the player icon's
//      position, all tagged E_SATNAVICON_NETWORKRIVAL (== 2) with the player icon's
//      county/district, an incrementing per-icon index, and a ring position offset by
//      the phase/step. Finally set the icon count to 8.
//
// The initial Z subtraction uses the original VMX operation; each completed position
// is stored as the original four-lane vector.
// ---------------------------------------------------------------------------
void GuiEventUpdateSatNav::DoWorstCase()
{
    // ---- phase 1: locate the player-car icon (type 0) and compact it to the front ----
    s32 liPlayerIdx = 0;
    if ( miNumIcons > 0 )
    {
        do
        {
            const s32 liIconType = maIconInfo[liPlayerIdx].mi8IconType; // lbz;extsb
            CGS_ASSERT( liIconType >= 0, "leIconType >= 0" );
            CGS_ASSERT( liIconType < SatNavIconInfo::E_SATNAVICON_MAX, "leIconType < E_SATNAVICON_MAX" );
            if ( liIconType == 0 )
                break;
            CGS_ASSERT( liPlayerIdx != miNumIcons - 1,
                        "FAILED to find player pos to do worst case!" );
            ++liPlayerIdx;
        }
        while ( liPlayerIdx < miNumIcons );

        if ( liPlayerIdx != 0 )
        {
            std::memcpy( &maIconInfo[0], &maIconInfo[liPlayerIdx], sizeof(SatNavIconInfo) );
        }
    }

    // ---- phase 2: advance the animation phase ----
    if ( sfWorstCasePhase <= KF_WORST_CASE_PHASE_LIMIT )
        sfWorstCasePhase = sfWorstCasePhase + KF_WORST_CASE_PHASE_STEP;
    else
        sfWorstCasePhase = KF_WORST_CASE_PHASE_RESET;

    // ---- phase 3: synthesise the 7-icon ring (icons[1..7]) ----
    const SatNavIconInfo& lPlayer = maIconInfo[0];
    // FLAG (ARTIST 0x823B1980): the ring-Z accumulator (f31) is seeded to
    // player.z - 100.0 (lvx128 this; vspltw lane 2 -> player.z; vsubfp 100.0;
    // lfs f31, var_A0), NOT the bare constant 100.0. Each entry then does f31 += 50
    // before the store, giving icon[i].z = player.z - 100 + 50*i. The earlier
    // "starts at 100.0" reading was a misread of the vsubfp pre-step.
    const Vector4 lPhaseLimit(KF_WORST_CASE_PHASE_LIMIT, KF_WORST_CASE_PHASE_LIMIT,
                              KF_WORST_CASE_PHASE_LIMIT, KF_WORST_CASE_PHASE_LIMIT);
    f32 lfRingZ = __vsubfp(__vspltw(lPlayer.mv4Position.mV, 2), lPhaseLimit.mV).x;
    for ( s32 liIndex = 1; liIndex < 8; ++liIndex )
    {
        SatNavIconInfo& lIcon = maIconInfo[liIndex];

        const u8 lu8County = lPlayer.mu8County;
        CGS_ASSERT( lu8County < BrnWorld::E_COUNTY_COUNT, "leCounty < BrnWorld::E_COUNTY_COUNT" );
        lIcon.mu8County = lu8County;

        const u8 lu8District = lPlayer.mu8District;
        CGS_ASSERT( lu8District < BrnWorld::E_DISTRICT_COUNT, "leDistrict < BrnWorld::E_DISTRICT_COUNT" );
        lIcon.mu8District = lu8District;

        lIcon.mi8IconType = SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL; // _R31[3] = 2
        lfRingZ = lfRingZ + KF_WORST_CASE_RING_STEP;                   // v17 += 50
        lIcon.mi8ActiveRaceCarIndex = static_cast<s8>( liIndex );      // _R31[1] = v12++

        // position = { player.x + 50 - phase, player.y, ringZ, 0 }
        lIcon.mv4Position = Vector4(
            (lPlayer.mv4Position.mV.x + KF_WORST_CASE_RING_STEP) - sfWorstCasePhase,
            lPlayer.mv4Position.mV.y, lfRingZ, 0.0f);
    }

    miNumIcons = 8;
}

// ===================================================================================
// BrnGui::GuiOverlayRequest -- the three out-of-line parameter accessors.
//
// Each copies one overlay parameter (id + text) into a caller-supplied output record:
// it SPrintf's the parameter text through "%s" into the output's 64-byte text buffer
// (output+0x04), then copies the parameter id into the output's leading dword
// (output+0x00, in that order, matching the X360 store sequence).
//
// The request stores the real CgsID followed by four GuiPopupParameter records.
// ARTIST Construct and accessors establish the ID, count, and guard offsets.
// ===================================================================================

void GuiOverlayRequest::Construct(const char* lpcOverlayId)
{
    CGS_ASSERT_STREAM_AT(lpcOverlayId != 0, "Invalid Overlay Id", CGS_ARTIST_FILE, 7404);
    mOverlayID = CgsIDCompress(lpcOverlayId);
    miNumMessages = 0;
    mbButon1ParamUsed = false;
    mbButon2ParamUsed = false;
}

void GuiOverlayRequest::AddMessageParam(CgsGui::PopupParamTypes leType, const char* lpcParam)
{
    CGS_ASSERT_STREAM_AT(miNumMessages < KI_MAX_MESSAGES,
        "Not enough free params in the Overlay (" << miNumMessages << "/" << KI_MAX_MESSAGES << ").", CGS_ARTIST_FILE, 7438);
    CGS_ASSERT_AT(lpcParam != 0, "lpcParam != NULL", CGS_ARTIST_FILE, 7440);
    // DWARF lists no element reference (only the stream of h:7096): the element is subscripted at each use.
    CgsCore::SPrintf(maMessageParams[miNumMessages].macParameter, 0x3F, "%s", lpcParam);
    maMessageParams[miNumMessages].macParameter[0x3F] = 0;
    maMessageParams[miNumMessages].meParamType = leType;
    ++miNumMessages;
}

void GuiOverlayRequest::GetMessageParam(CgsGui::GuiPopupParameter* lpOut, s32 liIndex) const
{
    CGS_ASSERT_STREAM_AT(liIndex < miNumMessages, "Index isn't used in Overlay.", CGS_ARTIST_FILE, 7508);
    CGS_ASSERT_STREAM_AT(liIndex >= 0, "Index isn't valid.", CGS_ARTIST_FILE, 7509);
    // DWARF lists no element reference (only the two streams of h:7166 / :7167): subscript at each use.
    CgsCore::SPrintf(lpOut->macParameter, sizeof(lpOut->macParameter), "%s", maMessageParams[liIndex].macParameter);
    lpOut->meParamType = maMessageParams[liIndex].meParamType;
}

void GuiOverlayRequest::GetButton1Param(CgsGui::GuiPopupParameter* lpOut) const
{
    CGS_ASSERT_STREAM_AT(mbButon1ParamUsed, "button 1 param isn't used in Overlay.", CGS_ARTIST_FILE, 7528);
    CgsCore::SPrintf(lpOut->macParameter, sizeof(lpOut->macParameter), "%s", mButton1Param.macParameter);
    lpOut->meParamType = mButton1Param.meParamType;
}

void GuiOverlayRequest::GetButton2Param(CgsGui::GuiPopupParameter* lpOut) const
{
    CGS_ASSERT_STREAM_AT(mbButon2ParamUsed, "button 2 param isn't used in Overlay.", CGS_ARTIST_FILE, 7547);
    CgsCore::SPrintf(lpOut->macParameter, sizeof(lpOut->macParameter), "%s", mButton2Param.macParameter);
    lpOut->meParamType = mButton2Param.meParamType;
}

// ============================================================================
// [gateui] GuiHudMessage -- the message-BUILDING half. These four bodies were
// declaration-only, which made every HudMessageAnalyzer::Handle* body in the tree
// unlinkable: Construct @0x824F78B0 has 59 X360 callers and AddParam 46 + 17. They are
// the keystone of the whole HUD-message path, so they land here in the type's own TU
// alongside the already-committed reading half (GetParam / GetParamCount).
//
// X360 RECORD LAYOUT (from AddParam's own address arithmetic @0x824EB2C8, which is the
// only place all three members are indexed together):
//     +0x00  CgsID mMessageIdHash                 (Construct stores it here)
//     +0x08  s32   maiNoOfParams[3]               ("4 * (a3 + 2)" == +8 + 4*stringIndex)
//     +0x14  HudMessageParameter maaParams[3][4]  (base a1+20, stride 68, row stride 4;
//                                                  meParamType @param+0, macParameter
//                                                  @param+4 -- "a1 + 24" in the asm)
// The host record widens (the GuiEvent<152> base sits in front of mMessageIdHash), so
// every access below is BY NAME; the offsets above are recorded only to show how the
// member roles were read out of the asm.
// ============================================================================

// @0x824F78B0 -- hash the message id and clear the three parameter counts.
// The X360 body's assert is the streamed form ("Invalid Message Id",
// BrnGuiEventTypeDefs.h:7225) and is NON-GATING: it falls through into CgsIDCompress with
// the null pointer exactly as written.
void GuiHudMessage::Construct(const char* lpcMessageId)
{
    CGS_ASSERT_STREAM_AT(lpcMessageId != NULL, "Invalid Message Id", CGS_ARTIST_FILE, 7225);

    mMessageIdHash = CgsIDCompress( lpcMessageId );
    maiNoOfParams[0] = 0;
    maiNoOfParams[1] = 0;
    maiNoOfParams[2] = 0;
}

// DWARF h:5626 -- the pre-hashed sibling. It has no standalone X360 symbol because every
// caller inlines it; the inline is verbatim in HandleStuntInfo @0x8251F650
// (`std r9, var_360` = the id straight into +0x00, then three `stw r10` zeroing
// +0x08/+0x0C/+0x10 @0x8251F69C..0x8251F6A4) -- i.e. the same body as the const char*
// overload minus the compress step and minus the null assert.
void GuiHudMessage::Construct(CgsID lMessageIdHash)
{
    mMessageIdHash = lMessageIdHash;
    maiNoOfParams[0] = 0;
    maiNoOfParams[1] = 0;
    maiNoOfParams[2] = 0;
}

// The three AddParam overloads are header-inline members (DWARF BrnGuiEventTypeDefs.h:6923 / :6958 / :6991) and
// carry the header's asserts (ARTIST's lines 7265.. / 7300.. / 7333..). Each holds the overflow report inline:
// DWARF's `char liHudMsgName[13]` (h:6926 / :6961) is the CgsIDUnCompress buffer, the print is gated on
// CgsDev::Message::gxMessageFilterFlags & 1, and the report ends in an assert whose message is "\n"
// (the PS3 line table places the uncompress at :6962 and the fail at :6965, ARTIST 0x824EB394 / 0x824EB468).
//
// CONSOLE BEHAVIOUR, REPRODUCED VERBATIM: the guard is `count > KI_MAX_PARAMS_PER_STRING || count < 0`
// (ARTIST `cmpwi r11,4 ; bgt` then `cmpwi r11,0 ; bge` at 0x824EB37C), so a row that already holds four
// parameters still writes slot [4]; the assert is non-gating in this build.

// @0x824EB2C8 -- append a STRING-valued parameter to display string liStringIdIndex.
void GuiHudMessage::AddParam(CgsGui::HudMessageParamTypes leParamType, s32 liStringIdIndex,
                             const char* lpcParam)
{
    CGS_ASSERT_STREAM_AT( liStringIdIndex >= 0 && liStringIdIndex < KI_NUMBER_OF_STRINGS,
                "Invalid string index.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7265 );

    if ( maiNoOfParams[liStringIdIndex] > KI_MAX_PARAMS_PER_STRING || maiNoOfParams[liStringIdIndex] < 0 )
    {
        char liHudMsgName[13];
        CgsIDUnCompress( mMessageIdHash, liHudMsgName );
        if ( ( CgsDev::Message::gxMessageFilterFlags & 1 ) != 0 )
        {
            *CgsDev::Log::gpDebugPrint
                << "Invalid num of params ( " << maiNoOfParams[liStringIdIndex]
                << " of max " << KI_MAX_PARAMS_PER_STRING
                << " ) in the Hud Message with ID " << liHudMsgName
                << " \n";
        }
        CGS_FAIL_AT( "\n", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7272 );
    }

    CGS_ASSERT_AT( lpcParam != NULL, "lpcParam != NULL", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7275 );

    CgsCore::SnPrintf( maaParams[liStringIdIndex][maiNoOfParams[liStringIdIndex]].macParameter,
                       CgsGui::HudMessageParameter::KI_MAX_PARAM_STRING_LENGTH,
                       "%s", lpcParam );
    CgsUnicode::SafelyTerminate( reinterpret_cast<CgsUnicode::CgsUtf8*>( maaParams[liStringIdIndex][maiNoOfParams[liStringIdIndex]].macParameter ),
                                 CgsGui::HudMessageParameter::KI_MAX_PARAM_STRING_LENGTH );
    maaParams[liStringIdIndex][maiNoOfParams[liStringIdIndex]].meParamType = leParamType;
    ++maiNoOfParams[liStringIdIndex];
}

// @0x824EB508 (unnamed in the export set; identified by its "%d" format and by being the
// callee of every `AddParam(msg, 2 /*INT*/, index, value)` site) -- the INT-valued overload.
void GuiHudMessage::AddParam(CgsGui::HudMessageParamTypes leParamType, s32 liStringIdIndex,
                             s32 liParam)
{
    CGS_ASSERT_STREAM_AT( liStringIdIndex >= 0 && liStringIdIndex < KI_NUMBER_OF_STRINGS,
                "Invalid string index.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7300 );

    if ( maiNoOfParams[liStringIdIndex] > KI_MAX_PARAMS_PER_STRING || maiNoOfParams[liStringIdIndex] < 0 )
    {
        char liHudMsgName[13];
        CgsIDUnCompress( mMessageIdHash, liHudMsgName );
        if ( ( CgsDev::Message::gxMessageFilterFlags & 1 ) != 0 )
        {
            *CgsDev::Log::gpDebugPrint
                << "Invalid num of params ( " << maiNoOfParams[liStringIdIndex]
                << " of max " << KI_MAX_PARAMS_PER_STRING
                << " ) in the Hud Message with ID " << liHudMsgName
                << " \n";
        }
        CGS_FAIL_AT( "\n", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7307 );
    }

    CgsCore::SnPrintf( maaParams[liStringIdIndex][maiNoOfParams[liStringIdIndex]].macParameter,
                       CgsGui::HudMessageParameter::KI_MAX_PARAM_STRING_LENGTH,
                       "%d", liParam );
    CgsUnicode::SafelyTerminate( reinterpret_cast<CgsUnicode::CgsUtf8*>( maaParams[liStringIdIndex][maiNoOfParams[liStringIdIndex]].macParameter ),
                                 CgsGui::HudMessageParameter::KI_MAX_PARAM_STRING_LENGTH );
    maaParams[liStringIdIndex][maiNoOfParams[liStringIdIndex]].meParamType = leParamType;
    ++maiNoOfParams[liStringIdIndex];
}

// @ 0x824EB720 (also unnamed in the export set; identified by its "%f" format and by being the
// callee of HandleLeaderPassedMileBoundary @0x8251C2F0 / HandleLeaderPassedKMBoundary @0x8251C398,
// both of which pass a float distance) -- the FLOAT-valued overload. PPC note: the value rides f1
// and consumes no GPR slot, which is why Hex-Rays renders this one's parameter list a word short.
void GuiHudMessage::AddParam(CgsGui::HudMessageParamTypes leParamType, s32 liStringIdIndex,
                             f32 lfParam)
{
    CGS_ASSERT_STREAM_AT( liStringIdIndex >= 0 && liStringIdIndex < KI_NUMBER_OF_STRINGS,
                "Invalid string index.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7333 );

    if ( maiNoOfParams[liStringIdIndex] > KI_MAX_PARAMS_PER_STRING || maiNoOfParams[liStringIdIndex] < 0 )
    {
        char liHudMsgName[13];
        CgsIDUnCompress( mMessageIdHash, liHudMsgName );
        if ( ( CgsDev::Message::gxMessageFilterFlags & 1 ) != 0 )
        {
            *CgsDev::Log::gpDebugPrint
                << "Invalid num of params ( " << maiNoOfParams[liStringIdIndex]
                << " of max " << KI_MAX_PARAMS_PER_STRING
                << " ) in the Hud Message with ID " << liHudMsgName
                << " \n";
        }
        CGS_FAIL_AT( "\n", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7340 );
    }

    CgsCore::SnPrintf( maaParams[liStringIdIndex][maiNoOfParams[liStringIdIndex]].macParameter,
                       CgsGui::HudMessageParameter::KI_MAX_PARAM_STRING_LENGTH,
                       "%f", lfParam );
    CgsUnicode::SafelyTerminate( reinterpret_cast<CgsUnicode::CgsUtf8*>( maaParams[liStringIdIndex][maiNoOfParams[liStringIdIndex]].macParameter ),
                                 CgsGui::HudMessageParameter::KI_MAX_PARAM_STRING_LENGTH );
    maaParams[liStringIdIndex][maiNoOfParams[liStringIdIndex]].meParamType = leParamType;
    ++maiNoOfParams[liStringIdIndex];
}

// @0x82674D60 -- copy display-string liStringIndex's parameter liParamIndex into *lpOut:
// format the value string (bounded), UTF-8-safely terminate it, and copy the param type.
// Returns the SafelyTerminate result (X360 r3).
CgsUnicode::CgsUtf8* GuiHudMessage::GetParam(CgsGui::HudMessageParameter* lpOut,
                                             s32 liStringIndex, s32 liParamIndex) const
{
    CGS_ASSERT_STREAM_AT( liStringIndex >= 0 && liStringIndex < KI_NUMBER_OF_STRINGS,
                "Invalid string index.", CGS_ARTIST_FILE, 7366 );
    CGS_ASSERT_STREAM_AT( liParamIndex < maiNoOfParams[liStringIndex], "Index isn't used in Message.", CGS_ARTIST_FILE, 7367 );
    CGS_ASSERT_STREAM_AT( liParamIndex >= 0, "Index isn't valid.", CGS_ARTIST_FILE, 7368 );

    // DWARF lists no element reference for GetParam (only the three streams of h:7024..7026): the element
    // is subscripted at each use, as ARTIST forms it once (0x82674EF0) and reads +0x14 / +0x18 from it.
    CgsCore::SnPrintf( lpOut->macParameter,
                       CgsGui::HudMessageParameter::KI_MAX_PARAM_STRING_LENGTH,
                       "%s", maaParams[liStringIndex][liParamIndex].macParameter );
    CgsUnicode::CgsUtf8* lpResult =
        CgsUnicode::SafelyTerminate( reinterpret_cast<CgsUnicode::CgsUtf8*>( lpOut->macParameter ),
                                     CgsGui::HudMessageParameter::KI_MAX_PARAM_STRING_LENGTH );
    lpOut->meParamType = maaParams[liStringIndex][liParamIndex].meParamType;
    return lpResult;
}

// @0x82674F20 -- parameter count for display string liStringIndex (maiNoOfParams[i]).
s32 GuiHudMessage::GetParamCount(s32 liStringIndex) const
{
    CGS_ASSERT_STREAM_AT( liStringIndex >= 0 && liStringIndex < KI_NUMBER_OF_STRINGS,
                "Invalid string index.", CGS_ARTIST_FILE, 7389 );
    return maiNoOfParams[liStringIndex];
}

// The remote-player-disconnect GUI event's two setters. BrnGameModule::TranslateGameActionsToGuiEvents
// fills the record from the game action before posting it (GUI event 267). Each asserts its
// argument, then stores it.
void GuiNetworkRemotePlayerDisconnectEvent::SetActiveRaceCarIndex(EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_AT( (leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
        "(leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
            CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7748 /* ARTIST 0x823A76DC */);

    meActiveRaceCarIndex = leActiveRaceCarIndex;
}

void GuiNetworkRemotePlayerDisconnectEvent::SetNetworkPlayerID(s32 lPlayerID)
{
    CGS_ASSERT_AT( lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
        "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7762 /* ARTIST 0x823A773C */);

    mPlayerID = lPlayerID;
}

} // namespace BrnGui

#undef CGS_ARTIST_FILE
