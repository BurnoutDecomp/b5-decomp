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
#include "GameSource/Gui/BrnGuiShared.h"   // KAPC_AUDIO_ACTIONS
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
f32 GuiEventUpdateSatNav::msfMovementModifier = 0.0f;          // 82FB508C
bool GuiEventNetworkPlayerList::msbWorstCaseHudActive = false; // 82FB5090
bool GuiEventNetworkPlayerStatus::msbWorstCaseHudActive = false; // 82FB5091
bool GuiEventNetworkPlayerStatus::msbStatusSwitch = false;    // 82FB5092
bool GuiEventRoadRuleUpdate::msbWorstCaseHudActive = false;    // 82FB5093
f32 GuiEventRoadRuleUpdate::msfWorstCaseTimeElapsed = 0.0f;    // 82FB5094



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
    CGS_ASSERT_AT(lpActionName != NULL, "lpActionName",
                  "..\\..\\..\\GameSource\\Gui/Events/BrnGuiAudioEvent.cpp", 49 /* ARTIST 0x824FB9D8 */);
    s32 liFoundAction = 14;
    for (s32 liAction = 0; liAction < 14; ++liAction)
    {
        if (std::strcmp(lpActionName, KAPC_AUDIO_ACTIONS[liAction]) == 0)
        {
            liFoundAction = liAction;
            break;
        }
    }
    Construct(liFoundAction, lpComponentName, lpLabel, lpMovieName);
    if ((liFoundAction < 0 || liFoundAction >= 14) && ::gbLogGuiAudioTriggers &&
        (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "\nGUI AUDIO TRIGGERS: "
            << "Received invalid sound action. Component: "
            << lpComponentName
            << " Action: " << lpActionName
            << " Label: " << lpLabel
            << " Movie: " << lpMovieName << "\n";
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

// GetCounty / GetDistrict / GetIconType are header members (BrnGuiEventTypeDefs.h).

// @ 0x824B2EF8 — sign-extended byte; guards leActiveRaceCarIndex >= INVALID(-1) and
// < E_ACTIVE_RACE_CAR_INDEX_COUNT(8).
EActiveRaceCarIndex GuiEventUpdateSatNav::SatNavIconInfo::GetActiveRaceCarIndex() const
{
    const EActiveRaceCarIndex leActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(mi8ActiveRaceCarIndex);
    CGS_ASSERT_AT( leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID,
        "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID",
            CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1896 /* ARTIST 0x824B2F2C */);

    CGS_ASSERT_AT( leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
            CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1897 /* ARTIST 0x824B2F50 */);

    return leActiveRaceCarIndex;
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


// GuiEventUpdateSatNav::DoWorstCase (0x823B1980) is a header member (BrnGuiEventTypeDefs.h).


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


// DWARF h:5626 -- the pre-hashed sibling is header-inline now (see the header): it has no standalone X360 symbol
// because every caller inlines it (HandleStuntInfo @0x8251F650).

// The three AddParam overloads are header-inline members (DWARF BrnGuiEventTypeDefs.h:6923 / :6958 / :6991) and
// carry the header's asserts (ARTIST's lines 7265.. / 7300.. / 7333..). Each holds the overflow report inline:
// DWARF's `char liHudMsgName[13]` (h:6926 / :6961) is the CgsIDUnCompress buffer, the print is gated on
// CgsDev::Message::gxMessageFilterFlags & 1, and the report ends in an assert whose message is "\n"
// (the PS3 line table places the uncompress at :6962 and the fail at :6965, ARTIST 0x824EB394 / 0x824EB468).
//
// CONSOLE BEHAVIOUR, REPRODUCED VERBATIM: the guard is `count > KI_MAX_PARAMS_PER_STRING || count < 0`
// (ARTIST `cmpwi r11,4 ; bgt` then `cmpwi r11,0 ; bge` at 0x824EB37C), so a row that already holds four
// parameters still writes slot [4]; the assert is non-gating in this build.








} // namespace BrnGui

#undef CGS_ARTIST_FILE
