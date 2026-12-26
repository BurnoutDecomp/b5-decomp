// BrnVehicleConstants.h and BrnSharedConstants.h are included here; the others arrive through longer chains. The order is ARTIST's:
// BrnGuiOnlineScreenUnity's start-up table runs these headers' constants in this sequence (0x82CD0C64..0x82CD0C9C).
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "SharedClasses/BrnSharedConstants.h"
#include "GameSource/World/BrnWorldSharedConstants.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // ARTIST: VEC_EPSILON between these two (0x82CD0BA8, 0x82CD0D54, 0x82CD1D30)
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerTypes.h"
#include "GameSource/World/AI/BrnAISharedConstants.h"
#include "GameSource/Gui/Events/BrnGuiEventSetAvailablePresetRaces.h"
#include "GameSource/Gui/Events/BrnGuiEventRacePositionInfo.h"
// BrnGuiEventTypeDefs.h
// Home of the BrnGui GUI-event payload structs. This slice reconstructs ONLY
// BrnGui::GuiEventUpdateSatNav::SatNavIconInfo, and within it only the four
// range-checked accessors that the X360 ARTIST build emits as out-of-line
// functions (GetCounty / GetDistrict / GetActiveRaceCarIndex / GetPlayerTeam).
//
// Sources:
//   * X360 BURNOUT_X360_ARTIST.XEX  (binary, AUTHORITATIVE on layout/widths)
//       GetCounty             @ 0x823A6A20  -> lbz r,0x24(this)  (zero-extend -> u8)
//       GetDistrict           @ 0x823A6AA8  -> lbz r,0x25(this)  (zero-extend -> u8)
//       GetActiveRaceCarIndex @ 0x824B2EF8  -> lbz;extsb 0x26(this) (sign-extend -> s8)
//       GetPlayerTeam (IDA "GetPlay") @ 0x824EB190 -> lbz;extsb 0x27(this) (s8)
//   * references/DecFIGS/dwarfdump/GameSource/Gui/BrnGuiEventTypeDefs.h:303-381
//       (PS3 DWARF) names the icon-info members and the SatNavIconType enum.
//
// X360 / PS3-DWARF DRIFT (binary authoritative): the PS3 DWARF labels the four
// trailing bytes mu8County / mu8District / mi8ActiveRaceCarIndex / mi8IconType.
// The X360 ARTIST build reads 0x27 with a "lePlayerTeam" guard (range 0..8), i.e.
// the fourth trailing byte is a player-team field on X360, not the icon-type byte.
// We follow the X360 binary: the fourth byte is mi8PlayerTeam. (The icon type is
// carried by SetIconType/GetIconType, declared-only here.)
//
// LAYOUT NOTE: only the four trailing bytes (offsets 0x24..0x27) are load-bearing
// for the reconstructed accessors and are pinned by the X360 byte offsets above.
// The leading payload (position / id / rotation / speed / landmark / design /
// hidden) is reproduced from the PS3 DWARF as NAMED members but its exact
// inter-member padding is not independently verified against the X360 binary; it
// is grouped in an explicitly-reserved head so the four verified bytes sit at the
// proven offsets. This is an honest layout boundary, not a fabricated one.

#pragma once
#include "GameSource/Gui/Events/BrnGuiEventPreRaceMessages.h"

#include "GameSource/GameState/BrnGameActions.h"
#include "types.hpp"                                   // u8/s8/u32 widths, f32
#include <cstddef>                                     // offsetof
#include "BrnCommonTypes.h"                             // Vector3, CgsID
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"  // CgsResource::ResourceHandle
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"  // CgsContainers::FastBitArray
#include "GameShared/GameClasses/Containers/CgsBitArray.h"      // CgsContainers::BitArray<64u> (GuiEventRoadRuleNewRulers)
#include "GameShared/GameClasses/Containers/CgsArray.h"  // Array<T,N> (OfflinePostEventData's DerivedCarArray)
#include "GameSource/GameState/Progression/BrnDerivedCars.h"  // BrnProgression::DerivedCarArray (OfflinePostEventData)
#include "GameSource/BurnoutConstants.h"                // EActiveRaceCarIndex
#include "SharedClasses/World/BrnWorldRegion.h"         // BrnWorld::ECounty / EDistrict
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"      // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"          // CgsIDCompress
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"     // CgsGui::GuiEvent<N> (event payload base)
#include "GameShared/GameClasses/Gui/CgsImageFileInfo.h"  // CgsGui::ImageFileInfo (GuiEventAutosaveCompleted / GuiEventImageFilesLoaded)
#include "GameShared/GameClasses/Gui/CgsSaveLoad.h"       // CgsGui::KI_MAX_IMAGE_FILES_PER_OPERATION
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiPopupResource.h" // PopupStyle/PopupIcons/GuiPopupParameter
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiHudMessage.h"     // HudMessageParamTypes/HudMessageParameter
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"    // CgsUnicode::CgsUtf8 (GuiHudMessage::GetParam return)
#include "GameSource/GameState/ModeManager/Scoring/BrnBurnoutSkillzData.h" // BurnoutSkillzData (by value)
#include "SharedClasses/StreetData/BrnStreetData.h"     // BrnStreetData::RoadIndex (road-rules events)
#include "SharedClasses/StreetData/BrnChallengeData.h"  // BrnStreetData::ScoreType / E_SCORE_TYPE_COUNT (road-rules events)
#include "GameSource/GameState/BrnGameStateSharedIO.h"  // BrnGameState::GameStateModuleIO::EGameModeType (GuiEventJunctionInfo)
#include "GameSource/GameState/Progression/BrnProfile.h" // BrnProgression::ProfileEvent (GuiEventEventStateResponse's Array<ProfileEvent,175>)
#include "GameSource/GameState/BrnTakedownType.h"       // BrnGameState::ETakedownType (GuiTakedownEvent)
#include "GameSource/GameState/BrnGameActions.h"        // [gateui r3] BrnWorld::EPowerParkOutcome (GuiPowerParkResult) -- it has no
                                                        // fixed underlying type, so the opaque-enum idiom below cannot carry it
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"  // CgsSound::Playback::Name (mRivalUnlockName h:2424, mStreamName h:4222)
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostType.h" // [gateui r3] BrnWorld::EBoostType (GuiEventBoostInfo)
#include "GameSource/GameState/BrnCgsPlayerName.h"      // CgsNetwork::PlayerName (road-rule high score / left-lobby payloads)
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h" // BrnGameState::StuntInfo (GuiHUDMessageStuntPerformed)
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h" // BrnNetwork::EPaybackType (dirty-trick payloads)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficGuiInterface.h" // ScoringVehicleArray (GuiTrafficCarInfoEvent, DWARF BrnTrafficGuiInterface.h:54)
#include "GameSource/GameState/SharedIO/BrnGameStateToGuiEvents.h" // BrnGui::EFinishType (GuiFinishRaceEvent)
// Fixed-underlying-type opaque declaration (committed home BrnVehicleConstants.h:
// `enum EImpactType : s32`); keeps the vehicle-constants header out of this GUI payload
// home (same idiom as BrnScoringSystem.h).
namespace BrnPhysics { namespace Vehicle { enum EImpactType ; } }

// Pointer-only collaborators of GuiEventProgressionProfileData (id 350). The real homes
// are GameSource/GameState/Progression/BrnProfile.h and the progression manifest resource;
// this header only carries the two pointers, so a forward declaration is enough (and keeps
// the 118 KB progression profile out of every AddGuiEvent<T> translation unit).
namespace BrnProgression { class Profile; struct ProgressionData; }
namespace BrnNetwork { struct LiveRevengeProfile; }   // GuiEventLiveRevengeProfileLoaded (pointer only)
namespace CgsModule { template <s32, s32> class EventReceiverQueue; }   // GuiEventNetworkVehicleListRequest / GuiCarSelectWheelRequest (pointer only)

namespace BrnGui
{

class BrnGuiKeyboard;

// DecFIGS BrnGuiEventTypeDefs.h:810-812; ARTIST8250BE54..64 posts id142
// with one keyboard pointer. This is the stripped payload, naturally pointer-sized
// on the host, not the former fixed four-byte demangled shell.
struct GuiEventKeyboardResponse : public CgsModule::Event
{
    BrnGuiKeyboard* lpKeyboard;
    s32 GetEventType() const { return 142; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventKeyboardResponse) == sizeof(BrnGuiKeyboard*)),
              "keyboard response contains exactly one native pointer");

// The three GUI render/flow layers the cache tracks apt components for (DWARF:
// BrnGuiEventTypeDefs.h:883 `enum GuiFlow`). Used as the leading selector on the
// GuiCache apt-component bookkeeping (e.g. AppendExpectedAptComponent) and on the
// component AppendExpectedAptComponent helpers. ADDITIVE GROW: only adds this enum
// at its DWARF home; nothing existing is changed.
enum GuiFlow
{
    E_GUIFLOW_SCREEN  = 0,
    E_GUIFLOW_HUD     = 1,
    E_GUIFLOW_OVERLAY = 2,
    E_GUIFLOW_COUNT   = 3,
    E_GUIFLOW_FIRST   = 0,
};

// DWARF BrnGuiEventTypeDefs.h: `extern BrnGui::GuiFlow operator++(BrnGui::GuiFlow &, int)`, its assert at h:923
// (ARTIST GuiFsmController::HandleHudStateLoadComplete 0x824F1B84: li r5, 0x39b; r4 = 0x82035748, r3 = 0x82066A84).
#define CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiEventTypeDefs.h"
inline GuiFlow operator++(GuiFlow& leEnumIndex, int)
{
    const GuiFlow leOld = leEnumIndex;
    leEnumIndex = static_cast<GuiFlow>(leEnumIndex + 1);
    CGS_ASSERT_AT(leEnumIndex <= E_GUIFLOW_COUNT, "leEnumIndex <= E_GUIFLOW_COUNT", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 923);
    return leOld;
}

// BrnGuiAudioEvent.h:102 `struct BrnGui::GuiAudioEvent : public GuiEvent<451>` (DWARF, PS3 id;
// the X360 id is 456, the same +5 the rest of this block carries). The private members (h:145..148)
// are the audio cue's component type, action and extra word, and the HUD message the cue belongs to;
// the 8-byte CgsID puts the payload at 24 bytes (ARTIST OutputGuiEvent<GuiAudioEvent> 0x824367D8
// boxes it at offset 16 as {24, 456, 16}). Construct (h:109) stores the three words and no message:
// RaceMainHudState's case 148 (ARTIST 0x824807A8..0x824807BC) stores {2, 0, -1} and a zero qword
// before the post. ConstructHudMessage (h:123) adds the message id: InGameMessagesComponent::
// StartMessage / EndMessage store {1, 0 | 1, 0} and the live slot's mHudMessageId.
struct GuiAudioEvent : public CgsGui::GuiEvent<456>
{
private:
    s32   miComponentType;           // h:145
    s32   miAction;                  // h:146
    s32   miAdditionalInformation;   // h:147
    CgsID mHudMessageId;             // h:148

public:
    void Construct(s32 liComponentType, s32 liAction, s32 liAdditionalInformation)   // h:109
    {
        miComponentType         = liComponentType;
        miAction                = liAction;
        miAdditionalInformation = liAdditionalInformation;
        mHudMessageId           = 0;
    }

    void ConstructHudMessage(s32 liComponentType, s32 liAction, s32 liAdditionalInformation,
                             CgsID lHudMessageId)                                   // h:123
    {
        miComponentType         = liComponentType;
        miAction                = liAction;
        miAdditionalInformation = liAdditionalInformation;
        mHudMessageId           = lHudMessageId;
    }

    const s32   GetComponentType() const         { return miComponentType; }           // h:129
    const s32   GetAction() const                { return miAction; }                  // h:133
    const s32   GetAdditionalInformation() const { return miAdditionalInformation; }   // h:137
    const CgsID GetHudMessageId() const          { return mHudMessageId; }             // h:141
};
CGS_STATIC_ASSERT((sizeof(GuiAudioEvent) == 24), "ARTIST OutputGuiEvent<GuiAudioEvent> boxes a 24-byte payload");

// DWARF (CgsGuiEvent.h AddGuiEvent instance) `typedef GuiEvent<494> GuiStreamStartedEvent`; ARTIST MusicEffect::UpdateParams
// 0x826FF6C0 posts id 504 with one byte.
typedef CgsGui::GuiEvent<504> GuiStreamStartedEvent;

// BrnGuiAudioEvent.cpp / ARTIST @0x824F6350. The native payload is exactly
// { component[32], action, label[32], movie[32] } (100 bytes). The committed PC
// GuiEvent<N> carries its 12-byte queue header explicitly, making this queued
// record 112 bytes in total.
struct GuiAudioTriggerEvent : public CgsModule::Event
{
    char macComponent[32];
    s32  meAction;
    char macLabel[32];
    char macMovie[32];

    s32 GetEventType() const { return 457; }
    void Construct(const char* lpComponentName, const char* lpActionName,
                   const char* lpLabel, const char* lpMovieName);
    void Construct(s32 leAction, const char* lpComponentName,
                   const char* lpLabel, const char* lpMovieName = "");
    void Construct(const char* lpEventName, const char* lpMovieName);
};

CGS_STATIC_ASSERT((sizeof(GuiAudioTriggerEvent) == 100 &&
                  offsetof(GuiAudioTriggerEvent, meAction) == 32 &&
                  offsetof(GuiAudioTriggerEvent, macMovie) == 68),
              "ARTIST GUI457 is the raw 100-byte audio payload");

// ARTIST wire id 457 carries the same 100-byte payload without the PC
// GuiEvent<201> header. OutputGuiEvent wraps this record with its own 12-byte
// queue header before publication.
struct GuiAudioTriggerWirePayload457
{
    char macComponent[32];
    s32  meAction;
    char macLabel[32];
    char macMovie[32];
};

CGS_STATIC_ASSERT((sizeof(GuiAudioTriggerWirePayload457) == 100),
              "ARTIST GUI audio trigger payload is exactly 100 bytes");

// BrnGuiEventTypeDefs.h:912 -- HUD FSM selector carried by GuiEventRunFsm.
enum EHUDFSMs
{
    E_GUI_HUD_INVALID = -1,
    E_GUI_HUD_BOOT    = 0,
    E_GUI_HUD_FREEBURN = 1,
    E_GUI_HUD_EVENT   = 2,
    E_GUI_HUD_ONLINE  = 3,
    E_GUI_HUD_NUMSFSMS = 4,
};

// DWARF BrnGuiEventTypeDefs.h:925: the in-game HUD FSM resource names, one per EHUDFSMs
// (X360 table @0x820654E4). Defined in the game unit (GameBridgeGameStateToX.cpp): the GUI screen unit sees only the declaration,
// ShowtimeInstantResultsState::OnLeave loads its name from the table (0x824C6028 `lwz r3, 4(r11)`).
extern const char* const KAPC_INGAME_FSM_NAMES[E_GUI_HUD_NUMSFSMS];

// DecFIGS BrnGuiEventTypeDefs.h:3556; ARTIST BridgeGuiToGame
//823CBA30..BA6C copies this raw16-byte event362 into SnapShotRequest.
struct GuiSnapShotRequested : public CgsModule::Event
{
    f32 mfStartX;
    f32 mfStartY;
    f32 mfWidth;
    f32 mfHeight;
    s32 GetEventType() const { return 362; }
};
CGS_STATIC_ASSERT((sizeof(GuiSnapShotRequested) == 16), "ARTIST snapshot payload");

// BrnGuiEventTypeDefs.h:936 -- request to run a GUI FSM. X360 BrnGuiFsmController::RunFsm
// copies this record as three qwords and reads meFlowToUse at +0x14, proving the controller-facing
// record is 24 bytes with the ids first. The DecFIGS text lists meFsmToRun first, but the ARTIST
// assembly wins for field order.
class GuiEventRunFsm : public CgsModule::Event
{
public:
    // DWARF h:944, body at PS3 h:946: only the initial state is cleared (ARTIST 0x827E5CC4..0x827E5CEC).
    GuiEventRunFsm() { mInitialStateId = 0; }

    CgsID    mFsmId;          // +0x00 -- FSM LuaCode resource id to load
    CgsID    mInitialStateId; // +0x08 -- initial scripted state id
    EHUDFSMs meFsmToRun;      // +0x10
    GuiFlow  meFlowToUse;     // +0x14 -- RunFsm validates this against [0, E_GUIFLOW_COUNT)

    // 144 is the LIVE wire id on this build: the mounted consumer is BrnGuiModule.cpp's
    // case 144 -> GuiFsmController::RunFsm, and both producers post 144. The DecFIGS text
    // carried the dead PS3 id 142 here, which forced two hand-rolled AddEvent(...,144,...)
    // workarounds until 2026-08-27; the header is now truthful and the producers use it.
    s32 GetEventType() const { return 144; }
};

CGS_STATIC_ASSERT((sizeof(GuiEventRunFsm) == 24), "GuiEventRunFsm controller payload is 24 bytes");

// SatNavIconInfo::GetPlayerTeam's assert text names the game-state IO enum ("lePlayerTeam >= GsmIO::E_PLAYER_TEAM_START",
// ARTIST 0x820275CC): BrnGameState::GameStateModuleIO::EPlayerTeam, an int enum (BrnGameStateSharedIO.h, included above).
// The icon payload's own copy of its bounds (an s8 enum) was a stand-in and is gone.

// DWARF BrnGuiEventTypeDefs.h:618 (:123) -- one overhead road-sign score marker
// (world position + owning entity index). Carried in Array<OverheadSignScore,32>
// instantiations (stride 0x20, proven by the Array `slwi ...,5` element shift).
struct OverheadSignScore
{
    Vector3 mWorldSpacePosition;   // :125  @0x00 (alignas(16) Vector3, 16B)
    u16     muEntityIndex;         // :126  @0x10
};                                 // sizeof == 0x20 (X360 stride)

CGS_STATIC_ASSERT((sizeof(OverheadSignScore) == 0x20),
              "OverheadSignScore stride 0x20 (Array<OverheadSignScore,32> `slwi ...,5`)");

// [hud H3b tracking slice 2026-08-25] the two raw player-telemetry records the world->GUI
// bridge posts and GuiCache::RecEvent consumes (relocated here from the demangled-shell
// header, which would otherwise ODR-clash for TUs that include both).
//   GuiEventUpdateHud (147): BridgeWorldVehicleDataToGui @0x823E5768 builds a RAW 12-byte
//   {(s32)RaceCarState::mfSpeedMPH @972, (s32)mfRPM @984, (s32)mi8Gear @1092} local (word stores
//   +0/+4/+8, no GuiEvent header); AddGuiEvent<GuiEventUpdateHud> @0x823DA5C8 ==
//   AddEvent(&event, 147, 12). Cache case 147 -> +19208/+19212/+19216.
class GuiEventUpdateHud
{
public:
    s32 miPlayerMPH;   // @0, DecFIGS BrnGuiEventTypeDefs.h:961
    s32 miPlayerRPM;   // @4, :962
    s32 miPlayerGear;  // @8, :963; producer sign-extends the vehicle's signed byte
    s32 GetEventType() const { return 147; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventUpdateHud) == 12), "ARTIST event147 has three32-bit words");
CGS_STATIC_ASSERT((offsetof(GuiEventUpdateHud, miPlayerMPH) == 0 &&
    offsetof(GuiEventUpdateHud, miPlayerRPM) == 4 &&
    offsetof(GuiEventUpdateHud, miPlayerGear) == 8), "ARTIST event147 field geometry");

//   GuiPlayerRaceCarIdEvent (376): the raw {active, global} index pair
//   (@0x823DA458 == AddEvent(&event, 376, 8)); GuiCache case 376 asserts both ranges as
//   "lpRaceCarIdEvent->mePlayer*" -- the member names are the cache's own assert strings.
class GuiPlayerRaceCarIdEvent
{
public:
    s32 mePlayerActiveRaceCarIndex;  // @0 (BrnGuiCache.cpp:1904/1905)
    s32 mePlayerGlobalRaceCarIndex;  // @4 (:1906/1907)
    s32 GetEventType() const { return 376; }
};

// Declaration mirror of the DWARF parent. Only the nested SatNavIconInfo is modelled.
class GuiEventUpdateSatNav
{
public:
    struct SatNavIconInfo
    {
        // -- BrnGuiEventTypeDefs.h:1678 (PS3 DWARF) --
        enum SatNavIconType
        {
            E_SATNAVICON_PLAYER_CAR         = 0,
            E_SATNAVICON_MARKED_MAN         = 1,
            E_SATNAVICON_NETWORKRIVAL       = 2,
            E_SATNAVICON_RIVAL              = 3,
            E_SATNAVICON_LANDMARK           = 4,
            E_SATNAVICON_JUNCTION           = 5,
            E_SATNAVICON_FREEBURN_CHALLENGE = 6,
            E_SATNAVICON_JUNKYARD           = 7,
            E_SATNAVICON_CAR_PARK           = 8,
            E_SATNAVICON_BODYSHOP           = 9,
            E_SATNAVICON_GAS_STATION        = 10,
            E_SATNAVICON_PAINT_SHOP         = 11,
            E_SATNAVICON_TIRE_SHOP          = 12,
            E_SATNAVICON_ROADSIGN           = 13,
            E_SATNAVICON_MAX                = 14,
        };

        // ---- reconstructed accessors (X360 out-of-line) ----
        // DWARF h:1713 / :1719 / :1731 declare GetCounty / GetDistrict / GetIconType in the header and no .cpp
        // defines them (the locals leCounty / leDistrict / leIconType sit at BrnGuiEventTypeDefs.h:1828 /
        // :1844 / :1874 of _compile/BrnGameUnity.cpp): header members. ARTIST keeps out-of-line copies
        // (0x823A6A20 / 0x823A6AA8 / 0x823A6B30) and inlines them into DoWorstCase.
        BrnWorld::ECounty GetCounty() const                 // @ 0x823A6A20  reads mu8County  @0x24
        {
            const BrnWorld::ECounty leCounty = static_cast<BrnWorld::ECounty>( mu8County );
            CGS_ASSERT_AT( leCounty >= 0, "leCounty >= 0", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1865 /* ARTIST 0x823A6A50 */ );
            CGS_ASSERT_AT( leCounty < BrnWorld::E_COUNTY_COUNT, "leCounty < BrnWorld::E_COUNTY_COUNT",
                CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1866 /* ARTIST 0x823A6A74 */ );
            return leCounty;
        }
        BrnWorld::EDistrict GetDistrict() const             // @ 0x823A6AA8  reads mu8District @0x25
        {
            const BrnWorld::EDistrict leDistrict = static_cast<BrnWorld::EDistrict>( mu8District );
            CGS_ASSERT_AT( leDistrict >= 0, "leDistrict >= 0", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1881 /* ARTIST 0x823A6AD8 */ );
            CGS_ASSERT_AT( leDistrict < BrnWorld::E_DISTRICT_COUNT, "leDistrict < BrnWorld::E_DISTRICT_COUNT",
                CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1882 /* ARTIST 0x823A6AFC */ );
            return leDistrict;
        }
        EActiveRaceCarIndex GetActiveRaceCarIndex() const;  // @ 0x824B2EF8  reads mi8ActiveRaceCarIndex @0x26
        BrnGameState::GameStateModuleIO::EPlayerTeam GetPlayerTeam() const;   // @ 0x824EB190  reads mi8PlayerTeam @0x27

        // ---- setters (DWARF :1710-1731) -- bodied 2026-08-25 (hud H3b tracking slice):
        // the 199 producer fills each icon through them; the county/district range
        // asserts are the console's own (inlined at the bridge's fill sites,
        // BrnGuiEventTypeDefs.h:1857/:1873).
        void SetCounty(BrnWorld::ECounty leCounty)
        {
            CGS_ASSERT_AT(static_cast<s32>(leCounty) >= 0, "leCounty >= 0",
                          CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1857);   // ARTIST 0x824067xx: li r5, 0x741
            mu8County = static_cast<u8>(leCounty);
        }
        void SetDistrict(BrnWorld::EDistrict leDistrict)
        {
            CGS_ASSERT_AT(static_cast<s32>(leDistrict) >= 0, "leDistrict >= 0",
                          CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1873);   // ARTIST li r5, 0x751
            mu8District = static_cast<u8>(leDistrict);
        }
        void SetActiveRaceCarIndex(EActiveRaceCarIndex leIndex)
        {
            mi8ActiveRaceCarIndex = static_cast<s8>(leIndex);
        }
        void SetIconType(SatNavIconType leType)
        {
            mi8IconType = static_cast<s8>(leType);
        }
        SatNavIconType GetIconType() const   // ARTIST 0x823A6B30; mi8IconType is sign-extended (lbz ; extsb)
        {
            const SatNavIconType leIconType = static_cast<SatNavIconType>( mi8IconType );
            CGS_ASSERT_AT( leIconType >= 0,
                "leIconType >= 0", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1911 /* ARTIST 0x823A6B64 */ );
            CGS_ASSERT_AT( leIconType < E_SATNAVICON_MAX,
                "leIconType < E_SATNAVICON_MAX", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1912 /* ARTIST 0x823A6B88 */ );
            return leIconType;
        }

        // [H3b FLAG consumer-named faces] the PS3 DWARF exposes these head members
        // public with no setter pair; the 199 producer writes them through named faces
        // (the GetCgsId/SetPositionLane idiom above).
        void SetCgsId(CgsID lId)              { mCgsId = lId; }          // @0x10
        void SetRotation(f32 lfRotation)      { mfRotation = lfRotation; }   // @0x18
        void SetSpeedMph(f32 lfSpeedMph)      { mfSpeedMph = lfSpeedMph; }   // @0x1C
        void SetHiddenDriveThru(bool lbHidden){ mbIsHiddenDriveThru = lbHidden; } // @0x23
        const f32& GetRotation() const        { return mfRotation; }   // DWARF's public member, read in place (ARTIST 0x824FA6C4)

        // FLAGGED ADDITIVE GROW (Scene-Gui-Realmc group): the X360 DoWorstCase
        // @0x823B1980 reads/writes the position vector at icon-relative +0x00
        // (`lvx128 v0,r0,<icon>`, 16 bytes), the county/district/index bytes at
        // +0x24/+0x25/+0x26 and the icon-type byte at +0x28, with a 0x30-byte stride
        // between icons. So the full SatNavIconInfo is 0x30 bytes (the previously
        // 0x28-modelled struct undersized it). This grow ONLY ADDS named fields at
        // X360-proven offsets and pins the total size to 0x30; the four committed
        // accessors and their proven 0x24..0x27 offsets are untouched.

        // ADDITIVE GROW (BrnGui::MapIconManager TU): the MapIconManager icon loops read
        // the icon-type byte @0x28, the hidden-drive-through flag @0x23 and write the
        // player-team byte @0x27. The X360 inlines these as raw byte loads/stores; expose
        // them by name so the manager TU accesses them through the type, not by offset.
        // No field is reordered/retyped/removed - mbIsHiddenDriveThru is carved out of the
        // (previously fully-reserved) head at its DWARF-documented @0x23 position.
        s8   GetIconTypeByte() const   { return mi8IconType; }              // @0x28
        s8   GetPlayerTeamByte() const { return mi8PlayerTeam; }            // @0x27
        void SetPlayerTeam(BrnGameState::GameStateModuleIO::EPlayerTeam lePlayerTeam)   // @0x27; ARTIST 0x824F5110..0x824F5150
        {
            // The enum spells E_PLAYER_TEAM_START (0) E_PLAYER_TEAM_NONE, as in GetPlayerTeam.
            CGS_ASSERT_AT( lePlayerTeam >= BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_NONE,
                "lePlayerTeam >= GsmIO::E_PLAYER_TEAM_START", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1929 /* ARTIST 0x824F511C */ );
            CGS_ASSERT_AT( lePlayerTeam < BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_COUNT,
                "lePlayerTeam < GsmIO::E_PLAYER_TEAM_COUNT", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1930 /* ARTIST 0x824F513C */ );
            mi8PlayerTeam = static_cast<s8>( lePlayerTeam );
        }
        bool IsHiddenDriveThru() const { return mbIsHiddenDriveThru; }      // @0x23

        // ADDITIVE GROW (BrnSatNavRenderer TU): the sat-nav renderer's online-landmark icon path
        // (GetIconInformation display-type 2) copies the 16-byte position lane (@0x00) and the
        // signed landmark-index half-word (@0x20) out of a landmark record. Exposed by name so the
        // renderer stays off raw offsets. Returns the Vector4 position lane (the renderer narrows
        // it to its Vector3 icon position) and the sign-extended @0x20 half-word.
        const Vector4& GetPositionLane() const { return mv4Position; }      // @0x00
        s16  GetLandmarkIndexHalf() const                                   // @0x20 (within the head)
        {
            return miLandmarkIndex;   // [H3b] the head carve named it; same bytes.
        }
        // ADDITIVE GROW (wave-J CrashNavMap + PreRaceFlyBy TUs). Two named faces over head
        // members that are already DWARF-documented but were, until now, buried inside the
        // opaque reserved head:
        //   * mCgsId (@0x10) is the icon's identity word -- the drive-thru / landmark /
        //     rival CgsID. PreRaceFlyByState::SetEventIconResource @0x824BB5F8 loads it
        //     WHOLE (`ld r11, info+0x10` at 0x824BB704, after GetLandmarkInfoFromIndex
        //     filled the stack record) and switches on it; CrashNavMap::UpdateIconManager
        //     reads it for the hovered drive-thru / rival id.
        //   * the 16-byte position lane is WRITTEN (not just read) by
        //     CrashNavMap::UpdateIconManager / MoveCursor, which park a located icon into
        //     mLockedIconInfo with a `stvx128` of the whole lane.
        // FLAG consumer-named: the ACCESSORS are ours (the PS3 DWARF exposes mv3Position /
        // mCgsId as public members and declares no getter/setter pair); the MEMBER names
        // are the DWARF's. Same idiom as the GetIconTypeByte / GetPositionLane faces above.
        CgsID GetCgsId() const { return mCgsId; }                           // @0x10
        void  SetPositionLane(const Vector4& lv4Position)                   // @0x00
        {
            mv4Position = lv4Position;
        }
        // DWARF types the head member `Vector3 mv3Position` (BrnGuiEventTypeDefs.h :1699): a Vector3 source is its
        // 16-byte register copied whole. ARTIST's landmark fills (GetLandmarkInfoFromIndex 0x82506704..0x82506738)
        // build the landmark's Vector3 on the stack (three lfs, `stw 0` for w) and copy it with lvx128/stvx128; a
        // Vector4 built from it first copies the vector twice.
        void  SetPositionLane(const Vector3& lv3Position)                   // @0x00
        {
            mv4Position.mV = lv3Position.mV;
        }

        // ADDITIVE GROW (wave J, GuiCache map-side closure). The two head fields the
        // landmark-info fills write and nothing had a named face for yet:
        //   * the landmark half-word @0x20 -- GuiCache::GetLandmarkInfoFromIndex
        //     @0x82506688 `sth r27, 0x20(icon)` (the caller's landmark index) and
        //     GuiCache::GetLandmarkInfoFromID @0x825067E0 `sth <lm+0x28>, 0x20(icon)`
        //     (the resolved landmark's own TriggerRegion region index).
        //   * the design-index byte @0x22 -- both fills do `lbz r11, 0x31(lm)` /
        //     `stb r11, 0x22(icon)`, i.e. Landmark::GetDesignIndex().
        // FLAG consumer-named: the MEMBER names are the DWARF's (:1704/:1705); the
        // accessor pair is ours, same idiom as GetLandmarkIndexHalf / SetPositionLane.
        void SetLandmarkIndexHalf(s16 li16LandmarkIndex)                    // @0x20
        {
            miLandmarkIndex = li16LandmarkIndex;
        }
        u8   GetDesignIndex() const        { return mu8DesignIndex; }       // @0x22
        void SetDesignIndex(u8 lu8Design)  { mu8DesignIndex = lu8Design; }  // @0x22

    public:
        // ---- leading payload (PS3 DWARF :1699-1707) ----
        // The DWARF-documented head order is, at byte offsets: Vector3 mv3Position
        // @0x00; CgsID mCgsId @0x10; f32 mfRotation @0x18; f32 mfSpeedMph @0x1C;
        // LandmarkIndex @0x20; u8 mu8DesignIndex; bool mbIsHiddenDriveThru. The
        // 16-byte position lane (read/written by DoWorstCase via lvx128/stvx128) and
        // the 8-byte id at @0x10 (SetEventIconResource's whole-word `ld`) are pinned by
        // the X360 binary; the remaining head bytes' exact inter-member padding is NOT
        // independently verified, so they stay an explicitly-reserved mid block. This
        // keeps the four verified trailing bytes at their proven offsets. See LAYOUT
        // NOTE at top of file.
        Vector4 mv4Position;          // @0x00 .. 0x0F  (X360-pinned; DoWorstCase lvx128)
        CgsID   mCgsId;               // @0x10 .. 0x17  (DWARF head order, X360-pinned by
                                      //   the SetEventIconResource `ld info+0x10`)
        // ⭐ [hud H3b tracking slice 2026-08-25] the reserved mid block is carved to its
        // DWARF names: the 199 producer (BridgeWorldVehicleDataToGui @0x823E5768) writes
        // mfRotation (`stfs +0x18`, the heading angle vs north) and mfSpeedMph
        // (`stfs +0x1C`, speeds[idx] * flt_830180B0) per icon; the cache's case-199
        // player store reads mfRotation back (`lfs 24(r30)` -> cache +0x4AF4). The
        // landmark half at @0x20 keeps its accessor below; mu8DesignIndex fills @0x22.
        f32     mfRotation;           // @0x18  (DWARF :1702; heading, radians 0..2pi)
        f32     mfSpeedMph;           // @0x1C  (DWARF :1703)
        s16     miLandmarkIndex;      // @0x20  (DWARF :1704; GetLandmarkIndexHalf)
        u8      mu8DesignIndex;       // @0x22  (DWARF :1705)
        bool    mbIsHiddenDriveThru;  // @0x23  (DWARF head tail; MapIconManager drive-thru skip)

    private:
        // ---- trailing bytes, X360-pinned (offsets proven by the four accessors) ----
        u8      mu8County;          // @0x24  (GetCounty / DoWorstCase write)
        u8      mu8District;        // @0x25  (GetDistrict / DoWorstCase write)
        s8      mi8ActiveRaceCarIndex; // @0x26 (GetActiveRaceCarIndex / DoWorstCase write)
        s8      mi8PlayerTeam;      // @0x27  (GetPlayerTeam, sign-extended; X360 drift vs DWARF mi8IconType)
        s8      mi8IconType;        // @0x28  (validity-loop read; DoWorstCase writes E_SATNAVICON_NETWORKRIVAL)
        u8      maTailReserved[7];  // @0x29 .. 0x2F  (pads SatNavIconInfo to its 0x30 stride)

        // DoWorstCase / SatNavI need direct access to these X360-pinned fields.
        friend struct GuiEventUpdateSatNav;
    };

    // FLAGGED ADDITIVE GROW (Scene-Gui-Realmc group): the OUTER GuiEventUpdateSatNav
    // body the X360 emitted (DoWorstCase @0x823B1980, SatNavI @0x823A6B30) treats the
    // event as an array of SatNavIconInfo entries at +0x00 (0x30-byte stride) followed
    // by an icon count at +0x900. 0x900 / 0x30 == 0x30 (48) entries of capacity. These
    // members are pinned by the X360 binary (count at byte +0x900, entry stride 0x30).
    static const s32 KI_MAX_SAT_NAV_ICONS = 0x900 / 0x30; // 48 (capacity)

    SatNavIconInfo maIconInfo[KI_MAX_SAT_NAV_ICONS]; // @0x000 .. 0x8FF
    s32            miNumIcons;                        // @0x900
    // ARTIST BSS 0x82FB508A; written by GuiDebugComponent::UpdateWorstCaseHUD.
    static bool msbForceWorstCase;
    // ARTIST .bss 0x82FB508C (DWARF h:1754 `extern float32_t msfMovementModifier`): the phase DoWorstCase
    // advances on every call and subtracts from the ring's x coordinate.
    static f32 msfMovementModifier;

    // ADDITIVE GROW (CgsGui::GuiModule::AddGuiEvent<GuiEventUpdateSatNav> @0x823D93A0):
    // the producer queues this event with the compile-time id 199 (inlined GetEventType()).
    // The type is not GuiEvent<N>-derived (flat icon array), so the id is carried by this
    // method. X360-attested by the AddEvent(&event, 199, 2320) literal.
    s32 GetEventType() const { return 199; }

    // @0x823B1980 (DWARF h:1751; its locals liPlayerPosIndex :1765, lStrStream :1776, liIconIndex :1787 and
    // lfZAxis :1798 sit in this header, so the body is a header member; ARTIST's out-of-line copy is emitted in
    // BrnGameUnity, the unit that calls it). Recompute the "worst case" sat-nav icon set:
    //   1. Scan the icons for the player car (icon type 0), the streamed "FAILED to find player pos" assert on
    //      reaching the last icon, then copy the player's icon over icon 0.
    //   2. Advance msfMovementModifier: reset past 100, else +1.5.
    //   3. Fill icons 1..7 from icon 0: county, district, type NETWORKRIVAL, index, and a position stepped 50
    //      along z from (z - 100), x offset by the modifier.
    void DoWorstCase()
    {
        s32 liPlayerPosIndex;
        for ( liPlayerPosIndex = 0; liPlayerPosIndex < miNumIcons; ++liPlayerPosIndex )
        {
            if ( maIconInfo[liPlayerPosIndex].GetIconType() == SatNavIconInfo::E_SATNAVICON_PLAYER_CAR )
                break;
            CGS_ASSERT_STREAM_AT( liPlayerPosIndex != miNumIcons - 1, "FAILED to find player pos to do worst case!",
                CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 1812 /* ARTIST 0x823B1A88 */ );
        }
        if ( liPlayerPosIndex != 0 )
        {
            maIconInfo[0] = maIconInfo[liPlayerPosIndex];
        }

        if ( msfMovementModifier > 100.0f )
            msfMovementModifier = 0.0f;
        else
            msfMovementModifier += 1.5f;

        s32 liIconIndex;
        f32 lfZAxis = maIconInfo[0].GetPositionLane().GetZ() - 100.0f;
        for ( liIconIndex = 1; liIconIndex < 8; ++liIconIndex )
        {
            maIconInfo[liIconIndex].SetCounty( maIconInfo[0].GetCounty() );
            maIconInfo[liIconIndex].SetDistrict( maIconInfo[0].GetDistrict() );
            maIconInfo[liIconIndex].SetIconType( SatNavIconInfo::E_SATNAVICON_NETWORKRIVAL );
            lfZAxis += 50.0f;
            maIconInfo[liIconIndex].SetActiveRaceCarIndex( static_cast<EActiveRaceCarIndex>( liIconIndex ) );
            // DWARF's call list names VecFloatRef<VectorAxisX>::operator float and VecFloatRef<VectorAxisY>::operator
            // float (_compile/BrnGameUnity.cpp, DoWorstCase): x and y are read as floats, so the sum is scalar
            // (fadds / fsubs).
            maIconInfo[liIconIndex].SetPositionLane( Vector3( static_cast<f32>( maIconInfo[0].GetPositionLane().GetX() ) + 50.0f - msfMovementModifier,
                                                              static_cast<f32>( maIconInfo[0].GetPositionLane().GetY() ), lfZAxis ) );
        }

        miNumIcons = 8;
    }


};

// The icon record is a pointer-free scalar run, so its host size is the X360 stride the
// binary proves (DoWorstCase indexes icons 0x30 apart; KI_MAX_SAT_NAV_ICONS above divides
// the +0x900 count offset by it). Pinned so a later head carve cannot silently resize it.
CGS_STATIC_ASSERT((sizeof(GuiEventUpdateSatNav::SatNavIconInfo) == 0x30),
              "SatNavIconInfo stride 0x30 (DoWorstCase icon step; 0x900/0x30 == 48 icons)");

// ===================================================================================
// BrnGui::GuiEventSetActiveLandmarks -- the "these landmarks are the live ones" payload.
//   DWARF home: this header (BrnGuiEventTypeDefs.h:1455, `struct GuiEventSetActiveLandmarks
//   : public GuiEvent<169>`), members verbatim: uint32_t muNumLandmarks;
//   LandmarkIndex maLandmarkIndices[512].
//
// ADDITIVE GROW (wave J, GuiCache map-side closure). The consumer is
// GuiCache::HandleSetActiveLandmarksEvent @0x824EE7D0, which asserts
// muNumLandmarks <= 512 and copies the list into the cache's +0x5288 u16 table, storing
// the count with a BYTE store at +0x5286 (see BrnGuiCache.h's muNumActiveLandmarks note).
// The producer in this wave is
// GuiCache::HACK_FindABetterPlaceForMe_SetActiveLandmarksByEventID @0x825071C8, which
// builds one on its stack and hands it straight to the handler -- NOT through the queue.
//
// ⛔ NOT DERIVED FROM CgsGui::GuiEvent<169> HERE, DELIBERATELY -- and this is X360-proven,
// not a shortcut. The committed CgsGui::GuiEvent<N> in this tree carries a REAL 12-byte
// header (muHeader0 / muEventType / muHeader2, CgsGuiEvent.h:33-45), but the X360 producer
// @0x8250736C passes `r1 + 0x90` and the handler @0x824EE7D0's first instruction is
// `lwz muNumLandmarks, 0(arg)` -- the count IS at byte 0. Deriving would push every member
// 12+ bytes down and silently break the offsets. This is the same call the flat
// GuiEventUpdateSatNav above makes: id carried by GetEventType(), no base bytes. (The PS3
// DWARF's `: public GuiEvent<169>` describes a base that is empty on that toolchain; the
// binary is authoritative on layout, per this file's LAYOUT NOTE.)
// KI_MAX_LANDMARKS_IN_GAME == 512 is the console's own bound -- its assert text spells it
// "lpActiveLandmarksEvent->muNumLandmarks <= static_cast<uint32_t>( KI_MAX_LANDMARKS_IN_GAME )".
// ===================================================================================
struct GuiEventSetActiveLandmarks
{
    // The console's own bound (the assert at BrnGuiCache.cpp:4067 compares against 0x200).
    static const u32 KU_MAX_LANDMARKS_IN_GAME = 512;

    u32                          muNumLandmarks;                             // @0x00
    BrnGameState::LandmarkIndex  maLandmarkIndices[KU_MAX_LANDMARKS_IN_GAME]; // @0x04 (stride 2)

    // The PS3 DWARF's template id for this payload (BrnGuiEventTypeDefs.h:1455). Carried
    // as a method for the same reason GuiEventUpdateSatNav carries its 199: the record is
    // a flat struct with no queue header. No producer in this wave queues it -- the only
    // X360 producer hands it straight to GuiCache::HandleSetActiveLandmarksEvent.
    s32 GetEventType() const { return 169; }
};

// ===================================================================================
// BrnGui::GuiEventDrawEventIcons -- the "draw event icons" GUI event payload.
//   Home: this header (Gui/BrnGuiEventTypeDefs.h; the X360 asserts reference it:
//   Construct @0x824EB218 -> BrnGuiEventTypeDefs.h:2785; GetIgnoreIcons @0x82443518 ->
//   :2815/:2816). Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Construct populates the event: a draw/hide flag, which event set the icon pass draws,
// a fade time, and an "icons to ignore" list (up to KI_MAX_ICONS_TO_IGNORE = 10 entries)
// copied in from a caller-supplied source array. GetIgnoreIcons reads the list back out
// (count + the entries).
//
// X360 layout (stores authoritative on width / offset):
//   mauIconsToIgnore[10] @0x00..0x27  (the copied list; Construct loop / GetIgnoreIcons)
//   mfFadeTime           @0x28        (stfs f1)
//   meIconDisplayType    @0x2C        (stw r5)
//   miNumIconsToIgnore   @0x30        (stw r8 -- read by both methods)
//   mbDrawIcons          @0x34        (stb r4)
//
// CORRECTED (wave J): the previously committed shape named these
// mfDisplayTime/muIconSetId/mbFlag and gave Construct a phantom 4th parameter
// (`s32 liUnused`). Both were artifacts of reading the X360 register usage without the
// PPC float-argument rule: a float argument travels in f1 and SKIPS its GPR slot, so r6
// is dead at 0x824EB218 -- there is no 4th integer parameter. The DWARF
// (BrnGuiEventTypeDefs.h:2680/2693-2697) gives the real member names and the 5-parameter
// signature, and the store offsets above match it position-for-position. The DWARF also
// returns void from both methods; the X360 leaves `this` in r3 only by accident (both
// bodies clobber r3 via the CgsDev::Assert calls and never restore it), so the old
// `returns this` was a decompiler artifact.
//
// NOT MODELLED: the PS3 DWARF derives this event from GuiEvent<539>. The X360 Construct
// writes maIgnoreIcons at `this`+0x00, so the console base contributes no bytes; adding
// the committed 12-byte PC GuiEvent<N> header here would be a layout change no X360
// AddGuiEvent instantiation attests. Left as a plain class -- flagged, not fixed.
// ===================================================================================
class GuiEventDrawEventIcons
{
public:
    // DWARF BrnGuiEventTypeDefs.h:2662 -- which event set the icon pass draws. Nested
    // here per the DWARF; BrnGui::GuiEventEnableSatNavIcons carries an identical-valued
    // copy at ITS OWN DWARF home (:7511) -- both are real, and the DWARF
    // MapIconManager::SetOwnerParameters signature (BrnMapIconManager.h:191) types its
    // 8th parameter with THIS one.
    enum EIconDisplayType
    {
        E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS       = 0,
        E_ICON_DISPLAY_TYPE_ONLINE_EVENT_STARTS  = 1,
        E_ICON_DISPLAY_TYPE_ONLINE_CHECKPOINTS   = 2,
        E_ICON_DISPLAY_TYPE_ONLINE_FINISH_POINTS = 3,
        E_ICON_DISPLAY_TYPE_ONLINE_EVENT_PRESETS = 4,
        E_ICON_DISPLAY_TYPE_COUNT                = 5,
    };

    // BrnGuiEventTypeDefs.h:2785 guard bound -- max entries in the ignore list.
    static const s32 KI_MAX_ICONS_TO_IGNORE = 10;

    // @0x824EB218 (DWARF :2680) -- populate the event. lbDrawIcons / leIconDisplayType /
    // lfFadeTime are stored verbatim; the ignore list
    // (lpuIconsToIgnore[0..liNumIconsToIgnore-1]) is copied into mauIconsToIgnore.
    // Asserts the list is empty OR (non-NULL and within bound).
    void Construct(bool lbDrawIcons,
                   EIconDisplayType leIconDisplayType,
                   f32 lfFadeTime,
                   u32* lpuIconsToIgnore,
                   s32 liNumIconsToIgnore);

    // @0x82443518 (DWARF :2688) -- copy the ignore list back out. Asserts both pointers
    // non-NULL, writes the count to *lpiNumIconsToIgnore, copies the entries to
    // lpuIconsToIgnore.
    void GetIgnoreIcons(u32* lpuIconsToIgnore, s32* lpiNumIconsToIgnore) const;

    // DWARF :2683 / :2684 / :2685 -- the three header-inline readers. The X360 emits no
    // out-of-line body for any of them: CrashNavIconRenderer::RecvEvent case 554
    // (@0x82456498) inlines all three as `lfs 0x28` / `lwz 0x2C` / `lbz 0x34` straight off
    // the payload, which is exactly the field set above. ADDITIVE (declared by the DWARF,
    // read by the one consumer); no layout change.
    f32              GetFadeTime()    const { return mfFadeTime; }
    EIconDisplayType GetDisplayType() const { return meIconDisplayType; }
    bool             GetDrawIcons()   const { return mbDrawIcons; }

    // ADDITIVE 2026-08-29 (main-menu wave G2). The wire type id this payload is queued
    // under: 554, X360-attested at BOTH producers and the consumer.
    //   * EventIconManager::Prepare         @0x82517390 and
    //   * EventIconManager::ReleaseResources @0x825174C0
    //     each stack-build the GuiEventWrapper header {sizeof(T)=56, type=554, offset=12}
    //     and AddEvent it on channels 41 and 42 -- the OutputViewState / OutputInternalState
    //     record shape CgsGuiEvent.h documents. 56 is sizeof(*this) here, which corroborates
    //     that the id word really is the middle one.
    //   * CrashNavIconRenderer::RecvEvent @0x82456498 dispatches `case 554` and then inlines
    //     GetFadeTime / GetDisplayType / GetDrawIcons straight off the payload.
    // Static + inline: GuiEventWrapper only ever spells `lrEvent.GetEventType()`, so no
    // GuiEvent<N> base is introduced and NO byte of the layout above moves (see the
    // NOT MODELLED note in the class banner).
    // [FLAG id divergence] the PS3 DWARF derives this event from GuiEvent<539>, not 539 vs
    // 554 reconciled here; the X360 wire value is what the queue and its one consumer agree
    // on, so 554 is what is used. Revisit if a DWARF-side dispatch table ever contradicts it.
    static s32       GetEventType()        { return 554; }

private:
    u32 mauIconsToIgnore[KI_MAX_ICONS_TO_IGNORE]; // @0x00 (DWARF :2693) -- the copied list
    f32 mfFadeTime;                               // @0x28 (DWARF :2694)
    EIconDisplayType meIconDisplayType;           // @0x2C (DWARF :2695)
    s32 miNumIconsToIgnore;                       // @0x30 (DWARF :2696) -- entry count
    bool mbDrawIcons;                             // @0x34 (DWARF :2697)
};

// Header-inline (DWARF BrnGuiEventTypeDefs.h:2680 / :2688, locals at :2709, no .cpp home): ARTIST keeps an
// out-of-line copy of each (Construct 0x824EB218, GetIgnoreIcons 0x82443518) whose asserts name this header
// (lines 2785 / 2815 / 2816), and expands Construct in place where its arguments are constants:
// EventIconManager::ReleaseResources 0x825174C0 (the 0x7C..0x84 stores), while EventIconManager::Prepare
// 0x82517390 calls it.
inline void GuiEventDrawEventIcons::Construct(bool lbDrawIcons,
                                              EIconDisplayType leIconDisplayType,
                                              f32 lfFadeTime,
                                              u32* lpuIconsToIgnore,
                                              s32 liNumIconsToIgnore)
{
    mfFadeTime         = lfFadeTime;
    mbDrawIcons        = lbDrawIcons;
    meIconDisplayType  = leIconDisplayType;
    miNumIconsToIgnore = liNumIconsToIgnore;

    CGS_ASSERT_AT( (miNumIconsToIgnore == 0) ||
                ((lpuIconsToIgnore != 0) && (miNumIconsToIgnore <= KI_MAX_ICONS_TO_IGNORE)),
        "(miNumIconsToIgnore == 0) || ((lpuIconsToIgnore != NULL) && (miNumIconsToIgnore <= KI_MAX_ICONS_TO_IGNORE) )",
            CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 2785 /* ARTIST 0x824EB264 */);

    for ( s32 liIndex = 0; liIndex < miNumIconsToIgnore; ++liIndex )
        mauIconsToIgnore[liIndex] = lpuIconsToIgnore[liIndex];
}

inline void GuiEventDrawEventIcons::GetIgnoreIcons(u32* lpuIconsToIgnore,
                                                   s32* lpiNumIconsToIgnore) const
{
    CGS_ASSERT_AT( lpuIconsToIgnore != 0,
        "lpuIconsToIgnore", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 2815 /* ARTIST 0x82443548 */);
    CGS_ASSERT_AT( lpiNumIconsToIgnore != 0,
        "lpiNumIconsToIgnore", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 2816 /* ARTIST 0x8244356C */);

    *lpiNumIconsToIgnore = miNumIconsToIgnore;

    for ( s32 liIndex = 0; liIndex < miNumIconsToIgnore; ++liIndex )
        lpuIconsToIgnore[liIndex] = mauIconsToIgnore[liIndex];
}

// ===================================================================================
// BrnGui::GuiOverlayRequest -- the "show an overlay" GUI request payload.
//   Home: this header. The X360 asserts reference it:
//     GetMessageParam @0x824EB948 -> BrnGuiEventTypeDefs.h:7508/7509
//     GetButton1Param @0x824EBA78 -> :7528
//     GetButton2Param @0x824EBB38 -> :7547
//   (Hex line numbers are the X360-baked assert lines; the strings below match the
//   X360 assert message text. Reconstructed from BURNOUT_X360_ARTIST.XEX.)
//
// The request carries a small array of "message" parameters plus two fixed "button"
// parameters. Each parameter is an id + a printf-formatted text string. The three
// accessors copy a parameter into a caller-supplied output record: they SPrintf the
// parameter's text (via "%s") into the output's text buffer and copy the parameter's
// id into the output's leading dword.
//
// X360 layout (stores/loads authoritative on width / offset). Each parameter is a
// 0x44-byte ParamInfo record { ...head 8B...; u32 muId @+0x08; char macText[56] @+0x0C }:
//   maMessages[2]   @0x00..0x87  (2 message params; GetMessageParam indexes 0x44*idx)
//   mButton1        @0x88        (id @0x90, text @0x94 == record+0x08 / record+0x0C)
//   mButton2        @0xCC        (id @0xD4, text @0xD8 == record+0x08 / record+0x0C)
//   ...reserved...  @0x110..0x117
//   miNumMessages   @0x118       (GetMessageParam bound: assert idx < miNumMessages)
//   mbButton1Used   @0x11C       (GetButton1Param guard byte: assert non-zero)
//   mbButton2Used   @0x11D       (GetButton2Param guard byte: assert non-zero)
//
// LAYOUT NOTE: only the offsets touched by the three accessors are X360-pinned (the
// message stride 0x44 + the +0x08/+0x0C sub-fields, the two button records at
// +0x88/+0xCC, the count at +0x118 and the two guard bytes at +0x11C/+0x11D). The two
// message slots are sized to exactly reach the first button record (+0x88 == 2*0x44);
// the 8 bytes between the last button record and the count are an explicitly-reserved
// span, not a fabricated member.
// ===================================================================================
class GuiOverlayRequest
{
public:
    static const s32 KI_MAX_MESSAGES = 2;
    CgsID mOverlayID;

    s32 GetEventType() const { return 184; }
    void Construct(const char* lpcOverlayId);
    void Construct(CgsID lOverlayId);
    void AddMessageParam(CgsGui::PopupParamTypes leType, const char* lpcParam);
    void GetMessageParam(CgsGui::GuiPopupParameter* lpOut, s32 liIndex) const;
    void GetButton1Param(CgsGui::GuiPopupParameter* lpOut) const;
    void GetButton2Param(CgsGui::GuiPopupParameter* lpOut) const;
    s32 GetMessageParamCount() const { return miNumMessages; }  bool IsButton1ParamUsed() const { return mbButon1ParamUsed; }  bool IsButton2ParamUsed() const { return mbButon2ParamUsed; }  // DWARF h:5748/5752; one line keeps this header's __LINE__s
    friend struct GuiOverlaysDirector;

private:
    CgsGui::GuiPopupParameter maMessageParams[KI_MAX_MESSAGES];
    CgsGui::GuiPopupParameter mButton1Param;
    CgsGui::GuiPopupParameter mButton2Param;
    s32 miNumMessages;
    bool mbButon1ParamUsed;
    bool mbButon2ParamUsed;
};
CGS_STATIC_ASSERT((sizeof(GuiOverlayRequest) == 0x120), "ARTIST overlay request payload");

// Header-inline (DWARF BrnGuiEventTypeDefs.h:5706): ARTIST has no out-of-line copy and
// CarSelectVehicle::OnEnter (0x824C98CC) inlines it after its CgsIDCompress call.
inline void GuiOverlayRequest::Construct(CgsID lOverlayId)
{
    mOverlayID = lOverlayId;
    miNumMessages = 0;
    mbButon1ParamUsed = false;
    mbButon2ParamUsed = false;
}
CGS_STATIC_ASSERT((__alignof(GuiOverlayRequest) == 8), "ARTIST overlay request alignment");

// ===================================================================================
// BrnGui::GuiNewBurnoutSkillzEvent -- the per-frame "new burnout skillz scores" event
// the scoring system publishes to the GUI. The burnout-skills HUD manager
// (BrnGui::BurnoutSkillsManager::SetSkillsData, X360 @0x825118F0) consumes it: it walks
// the carried per-skill score array, updates each skill's record-holder, fires the
// "you beat" HUD flash and, for newly-beaten records above a per-skill threshold, emits a
// GuiNewBurnoutHudMessageEvent.
//
// DWARF home BrnGuiEventTypeDefs.h:6330 (PS3 id526). ARTIST case168 and
// AddGuiEvent<GuiNewBurnoutSkillzEvent> @0x823D8260 pin the X360 raw record as id541/68 bytes:
// network ID @0, active-car index @4, 56-byte skillz data @8, and update-HUD flag @0x40. There
// is no 12-byte CgsGui::GuiEvent header in this transport record.
class GuiNewBurnoutSkillzEvent
{
public:
    // DWARF type is RoadRulesRecvData::NetworkPlayerID, a typedef of s32 (see
    // BrnNetwork::RoadRulesRecvData). Modelled as s32 here to avoid dragging the network
    // flyby header into this GUI payload home; value semantics are identical (the manager
    // stores it / compares it to -1 only).
    s32                                mNetworkPlayerID;    // BrnGuiEventTypeDefs.h:6333
    EActiveRaceCarIndex                meActiveRaceCarIndex;// BrnGuiEventTypeDefs.h:6334
    BrnGameState::BurnoutSkillzData    mSkillzData;         // BrnGuiEventTypeDefs.h:6335
    bool                               mbUpdateHUDMessage;  // +0x40 (BrnGuiEventTypeDefs.h:6336)

    s32 GetEventType() const { return 541; }
};
CGS_STATIC_ASSERT((offsetof(GuiNewBurnoutSkillzEvent, meActiveRaceCarIndex) == 4 &&
              offsetof(GuiNewBurnoutSkillzEvent, mSkillzData) == 8 &&
              offsetof(GuiNewBurnoutSkillzEvent, mbUpdateHUDMessage) == 0x40 &&
              sizeof(GuiNewBurnoutSkillzEvent) == 68), "X360 GUI 541 raw record layout");

// ===================================================================================
// BrnGui::GuiNewBurnoutHudMessageEvent -- the "show a burnout-skill HUD flash" event the
// burnout-skills manager pushes onto the GUI out-event queue when a record changes hands.
// DWARF home BrnGuiEventTypeDefs.h:6358 (GuiEvent<527>). The X360 SetSkillsData builds it
// field by field on the stack and publishes it via OutputBuffer::AddGuiOutEvent<>:
//   mRoadID         -- the road/road-rule id (left zero by SetSkillsData; head dword)
//   meMessageType   -- which flash text (X_BEAT_YS / X_BEAT_YOUR / X_GOT / YOU_GOT)
//   meSkill         -- the skill whose record changed
//   meNewOwner      -- the active race-car that now holds the record
//   mePreviousOwner -- the active race-car that previously held it (-1 if none)
// ARTIST case169 and AddGuiEvent<GuiNewBurnoutHudMessageEvent> @0x823D8318 pin the X360 raw
// record as id542/24 bytes: road ID @0, message type @8, skill @12, new owner @16, previous
// owner @20. There is no 12-byte CgsGui::GuiEvent header in this transport record.
class GuiNewBurnoutHudMessageEvent
{
public:
    // BrnGuiEventTypeDefs.h:6351 -- which of the four HUD flash strings to show.
    enum EBurnoutSkillzMessageTypes
    {
        E_BURNOUT_SKILLZ_MESSAGE_TYPE_X_BEAT_YS   = 0,
        E_BURNOUT_SKILLZ_MESSAGE_TYPE_X_BEAT_YOUR = 1,
        E_BURNOUT_SKILLZ_MESSAGE_TYPE_X_GOT       = 2,
        E_BURNOUT_SKILLZ_MESSAGE_TYPE_YOU_GOT     = 3,
        E_BURNOUT_SKILLZ_MESSAGE_TYPE_COUNT       = 4,
    };

    CgsID                                          mRoadID;        // BrnGuiEventTypeDefs.h:6361
    EBurnoutSkillzMessageTypes                     meMessageType;  // BrnGuiEventTypeDefs.h:6362
    BrnGameState::BurnoutSkillzData::EBurnoutSkillType meSkill;    // BrnGuiEventTypeDefs.h:6363
    EActiveRaceCarIndex                            meNewOwner;     // BrnGuiEventTypeDefs.h:6364
    EActiveRaceCarIndex                            mePreviousOwner;// BrnGuiEventTypeDefs.h:6365

    s32 GetEventType() const { return 542; }
};
CGS_STATIC_ASSERT((offsetof(GuiNewBurnoutHudMessageEvent, meMessageType) == 8 &&
              offsetof(GuiNewBurnoutHudMessageEvent, meSkill) == 12 &&
              offsetof(GuiNewBurnoutHudMessageEvent, meNewOwner) == 16 &&
              offsetof(GuiNewBurnoutHudMessageEvent, mePreviousOwner) == 20 &&
              sizeof(GuiNewBurnoutHudMessageEvent) == 24), "X360 GUI 542 raw record layout");

// The colour-calibration SCREEN's show / hide requests: the two events
// BrnGui::CrashNavColourCalibrate posts and BrnGui::ColourCalibrationScreen::RecvEvent
// (@0x824471D0) consumes.
//
// DWARF (rung 2, BrnGuiEventTypeDefs.h:150 / :163) declares them
//     struct BrnGui::GuiEventColourCalibrationScreenShow : public GuiEvent<504> {};
//     struct BrnGui::GuiEventColourCalibrationScreenHide : public GuiEvent<505> {};
// -- both EMPTY, no payload members. The X360 ids are 514 (0x202) / 515 (0x203), not the
// PS3 504/505; read off the binary at BOTH ends, producer and consumer:
//   * BrnGui::ColourCalibrationScreen::RecvEvent @0x82447268 `cmpwi cr6, r27, 0x202`
//     (-> PREPARE_TO_SHOW) and @0x82447270 `cmpwi cr6, r27, 0x203` (-> PREPARE_TO_HIDE);
//   * BrnGui::CrashNavColourCalibrate::ShowCalibrationCard @0x824CE7E8 `li r11, 0x202`
//     and @0x824CE7FC `li r11, 0x203`, baked into the record it queues;
//   * BrnGui::GuiModule::HandleEventsPostBaseModuleUpdate @0x8250788C dispatches
//     `r5 - 0x1ED` cases 21/22 (== 514/515) to ColourCalibrationScreen::RecvEvent, and
//     BrnGame::BrnGameModule::BridgeGuiToDirector @0x823CC6FC/@0x823CC744 turns the same
//     two ids into SetGotColourCalibration{Shown,Hidden}Event.
//
// EMPTY IS ATTESTED, NOT ASSUMED: ShowCalibrationCard queues a channel-40 GuiEventOut
// record { muHeader0 = 1 (payload BYTE COUNT == sizeof(T)), muEventType = 514/515,
// muHeader2 = 12 (payload offset) }, 16 bytes total (0x824CE7D8-F0 / 0x824CE7FC-14:
// `li r11,1 / stw var_30`, `li r11,0xC / stw var_28`, `li r5,0x28 (=channel 40)`,
// `li r6,0x10 (=16)`). A payload size of 1 is the sizeof of an EMPTY struct; a
// CgsGui::GuiEvent<N> base (12 bytes) would have made it 12 and the record 24. So, like
// its GuiOptionsBrightnessContrast siblings below, this is the PAYLOAD, not the record:
// the 12-byte header is supplied by whichever wire posts it and the type id is carried by
// GetEventType() alone.
// PRODUCER NOTE: BrnCrashNavColourCalibrate.cpp posts these as the console's 16-byte channel-40
// record (its TU-local GuiCommandWire16<514>/<515>, header {1, id, 12} + one unwritten payload
// byte); the consumer, BrnGui::ColourCalibrationScreen::RecvEvent, keys on the id alone. These
// two empty types are the DWARF-named payloads for that record.
// CgsGui::GuiEvent<N> is itself empty (CgsGuiEvent.h), so deriving from it keeps the 1-byte
// payload while carrying the X360 id the DWARF base names (PS3 504/505).
struct GuiEventColourCalibrationScreenShow : public CgsGui::GuiEvent<514>
{
};

struct GuiEventColourCalibrationScreenHide : public CgsGui::GuiEvent<515>
{
};

// The options screen's DISPLAY-CALIBRATION hand-off -- the event that carries the
// brightness / contrast slider positions from the GUI to the game module.
//
// DWARF (rung 2, BrnGuiEventTypeDefs.h:6425-6428) declares it
//     struct BrnGui::GuiOptionsBrightnessContrast : public GuiEvent<530>
//     { int32_t mBrightness; int32_t mContrast; };
// The X360 build's id is 545 (0x221), not the PS3 530: the same merge-window +15 that
// moved the PostFxControl sibling 531 -> 546. Both ids are read off the binary, not
// assumed -- BrnGui::CrashNavColourCalibrate::ApplySettings @0x824CEBCC bakes
// `li r11, 0x221` into the record it queues, and BrnGame::BrnGameModule::BridgeGuiToGame
// @0x823CB9D8 dispatches `cmpwi cr6, r3, 0x221`.
//
// THE TWO PRODUCERS both post it as a channel-40 GuiEventOut record
// { muHeader0 = 8 (payload bytes), muEventType = 545, muHeader2 = 12 (payload offset) }
// followed by the two payload words, 20 bytes total:
//   BrnGui::CrashNavColourCalibrate::ApplySettings              @0x824CEB50 (the slider)
//   BrnGui::ScreenLoading::ApplyOptionsDataProfileSettings      @0x824D0DC0 (the save)
// The consumer is BridgeGuiToGame's `case 0x221` @0x823CBA1C, two 32-bit loads at payload
// +0 / +4 into the game module's miBrightness (+10096740) / miContrast (+10096744).
//
// Like its PostFxControl sibling below this is the PAYLOAD, not the record: the queued
// record's 12-byte header is supplied by whichever wire posts it (CgsGui::GuiEvent<545>
// for the channel-40 form, CgsGuiModuleIO::OutputBuffer::AddGuiOutEvent's own keying for
// the type-keyed form), so the type id is carried by GetEventType() alone.
struct GuiOptionsBrightnessContrast : public CgsModule::Event
{
    s32 mBrightness;   // +0x00 (X360 `lwz r11, 0(r29)`)
    s32 mContrast;     // +0x04 (X360 `lwz r11, 4(r29)`)

    s32 GetEventType() const { return 545; }
};

// The "drive the brightness/contrast-calibration post-fx" GUI out-event the colour-
// calibration screen publishes (X360-attested by the AddGuiOutEvent instantiation
// @0x82465D98: AddEvent(&event, /*id*/546, /*X360 record*/12) -- a ResourceHandle qword
// plus the restore flag; no GuiEvent header rides in the X360 image, so the type id is
// carried by GetEventType() alone, matching the CgsGuiModuleIO AddGuiOutEvent generic).
struct GuiOptionsBrightnessContrastPostFxControl : public CgsModule::Event
{
    CgsResource::ResourceHandle mColourCalibrationTextureHandle;  // +0x00 (the X360 qword)
    // DWARF BrnGuiEventTypeDefs.h:6441 names this member mbEnablePostFx; the tree carried the
    // placeholder mbRestoreDefaults until this wave. Polarity is unchanged and was never in
    // doubt: ColourCalibrationScreen::Update stores FALSE while the ramp is on screen (X360
    // case 3, `stb r31 (=0)` @0x8246AD3C) and TRUE when it hides (case 4, `li r11,1; stb`
    // @0x8246AD64-70), and BridgeGuiToGame copies it straight into
    // mbEnableCalibrationUnfriendlyPostFx. Renamed to the DWARF name (rung 2 is the authority
    // for member NAMES) -- see the step-10 calib report section 6.
    // ⚠️ The MEMBER ORDER stays {handle, flag}: DWARF orders it {bool, ResourceHandle} but the
    // X360 image is {ResourceHandle, bool} (`std r11, var_100` at payload +0, `stb` at +8,
    // AddEvent(..., 546, 12) @0x82465D98) and the BINARY wins over the DWARF for layout.
    bool                        mbEnablePostFx;                   // +0x08 (1 = post-fx back on)

    s32 GetEventType() const { return 546; }
};

// The "activate / deactivate the CrashNav (front-end map) flow" GUI event. X360-attested
// by the OutputGuiEvent<BrnGui::GuiEventActivateCrashNav> instantiation @0x82493938: the
// queued wrapper is { 8 (payload bytes), 191, 12 (payload offset) } + two payload words,
// channel 40, 20 bytes. BrnGui::PauseScreen posts
// it as { 1, 0 } when the player picks the pause option that quits to CrashNav. ADDITIVE
// GROW (BrnPauseScreen TU): the second payload word's role is not recovered (the pause
// screen leaves it 0).
struct GuiEventActivateCrashNav : public CgsGui::GuiEvent<191>
{
    // DWARF BrnGuiEventTypeDefs.h:985/986 (meActivateDeactivate, meCrashNavType; no
    // constructor); ARTIST OutputGuiEvent<GuiEventActivateCrashNav> 0x82493938.
    s32 muActivate;   // +0x00 payload word 0, a signed (enum) word: ARTIST 0x825098F0 `cmpwi`; nonzero = activate CrashNav
    u32 muParam;      // +0x04 payload word 1 (role not recovered; posted as 0)
};

// DWARF BrnGuiEventTypeDefs.h:1902..1915: GuiEvent<202> on PS3, id 204 on the X360
// (FBurnMainHudState::EnableSatNavEventsFilter @0x8247CB00 `li r26, 0xcc`). The X360 lays the
// members out type, filter, flag -- the producer stores payload +0 = 0, +4 = the filter,
// +8 = the byte (@0x8247CB1C..34) and SatNavRenderer::RecvEvent reads them back the same
// way -- where the PS3 DWARF lists mbIconsEnabled first; ARTIST decides the layout.
struct GuiEventEnableSatNavIcons : public CgsGui::GuiEvent<204>
{
    enum EIconDisplayType
    {
        E_ICON_DISPLAY_TYPE_OFFLINE_EVENTS        = 0,
        E_ICON_DISPLAY_TYPE_ONLINE_EVENT_STARTS   = 1,
        E_ICON_DISPLAY_TYPE_ONLINE_CHECKPOINTS    = 2,
        E_ICON_DISPLAY_TYPE_ONLINE_FINISH_POINTS  = 3,
        E_ICON_DISPLAY_TYPE_ONLINE_EVENT_PRESETS  = 4,
        E_ICON_DISPLAY_TYPE_COUNT                 = 5,
    };

    EIconDisplayType meIconDisplayType;   // h:1914
    s32              meModeToFilter;      // h:1915 BrnProgression::RaceEventData::EModeType (not modelled here)
    bool             mbIconsEnabled;      // h:1913
};

// BrnGuiEventTypeDefs.h:1312 `struct GuiEventRoadRuleTickerScoreRequest : public GuiEvent<327>` (X360 id 329, size 4:
// InGameMessageRenderer::RequestNewRoadRulesScore posts it, ARTIST 0x82469020..0x82469028); the one member is the road's
// challenge index (h:1314, Road::ChallengeIndex == int32).
struct GuiEventRoadRuleTickerScoreRequest : public CgsGui::GuiEvent<329>
{
    s32 mRoadChallengeIndex;   // h:1314
};

// ===================================================================================
// BrnGui::GuiHudMessage -- one HUD message on its way to the message director: the
// hashed message id plus up to 4 formatted parameters per display string (3 strings).
// DWARF home BrnGuiEventTypeDefs.h:5610 (GuiEvent<152>). The Construct/AddParam
// bodies are REAL X360 functions, their own ledger rows (declaration-only here;
// AddParam(type, string, const char*) is the @0x824EB??? family the analyzer drives,
// the s32 overload @0x824EB508). X360 sizeof 840 (the analyzer's delayed-message
// memcpy length @0x8251E3xx).
// ===================================================================================
struct GuiHudMessage : public CgsGui::GuiEvent<154>   // DWARF h:5610 (PS3 GuiEvent<152>; ARTIST `li r5, 0x9A`)
{
    static const s32 KI_NUMBER_OF_STRINGS     = 3;   // DWARF h:5613
    static const s32 KI_MAX_PARAMS_PER_STRING = 4;   // DWARF h:5614

    CgsID mMessageIdHash;   // DWARF h:5616 (public)

    // DWARF h:5621/h:5626 -- hash lpcMessageId (or adopt the hash) and clear the
    // parameter counts.
    void Construct(const char* lpcMessageId);
    // Header-inline (DWARF h:5626 / BrnGuiEventTypeDefs.h:6900): ARTIST has no standalone copy and every caller carries
    // it inline (HandleStuntInfo @0x8251F650: the id stored straight into +0x00, then the three zeroed counts).
    void Construct(CgsID lMessageIdHash)
    {
        mMessageIdHash = lMessageIdHash;
        // The counts are cleared by a loop (PS3 BrnGuiEventTypeDefs.h:6902 / :6904): the XDK unrolls it and keeps
        // the count array's address in a register (ARTIST 0x8251F66C: `addi r11,r1,0x58` then `stw 0(r11)`,
        // `4(r11)`, `8(r11)`), where three plain stores would address the stack slot directly.
        for (s32 liIndex = 0; liIndex < KI_NUMBER_OF_STRINGS; ++liIndex)
        {
            maiNoOfParams[liIndex] = 0;
        }
    }

    // DWARF h:5633/h:5640/h:5647 -- append one parameter to display string
    // liStringIndex.
    void AddParam(CgsGui::HudMessageParamTypes leType, s32 liStringIndex, const char* lpcValue);
    void AddParam(CgsGui::HudMessageParamTypes leType, s32 liStringIndex, s32 liValue);
    void AddParam(CgsGui::HudMessageParamTypes leType, s32 liStringIndex, f32 lfValue);

    // DWARF h:5654 (GetParam) @0x82674D60 -- copy display-string liStringIndex's parameter
    // liParamIndex into *lpOut. Returns the CgsUnicode::SafelyTerminate result (X360 r3).
    CgsUnicode::CgsUtf8* GetParam(CgsGui::HudMessageParameter* lpOut,
                                  s32 liStringIndex, s32 liParamIndex) const;

    // @0x82674F20 -- parameter count for display string liStringIndex (maiNoOfParams[i]).
    s32 GetParamCount(s32 liStringIndex) const;

private:
    s32                        maiNoOfParams[KI_NUMBER_OF_STRINGS];                          // DWARF h:5663
    CgsGui::HudMessageParameter maaParams[KI_NUMBER_OF_STRINGS][KI_MAX_PARAMS_PER_STRING];   // DWARF h:5664
};

// ===================================================================================
// BrnGui::GuiLiveRevengeUpdateEvent -- an online live-revenge status change, consumed by
// HudMessageAnalyzer::HandleLiveRevengeUpdate (which reads the four fields in declaration
// order). The publisher bakes id 369 and a record size of 16, and the consumer reads the
// aggressor/victim indices at +0x08/+0x0C -- so the four fields sit at +0x00 and there is
// NO 12-byte GuiEvent base in front of them. The record is flat.
// ===================================================================================
class GuiLiveRevengeUpdateEvent
{
public:
    s32                 miDifference;                   // +0x00 (the points delta)
    s32                 meNewStatus;                    // +0x04 (BrnNetwork LiveRevengeStatus; raw s32 -- enum home pending)
    EActiveRaceCarIndex meAggressorActiveRaceCarIndex;  // +0x08
    EActiveRaceCarIndex meVictimActiveRaceCarIndex;     // +0x0C

    s32 GetEventType() const { return 369; }
};
CGS_STATIC_ASSERT((sizeof(GuiLiveRevengeUpdateEvent) == 16), "live-revenge update record is 16 bytes (id 369)");

// ===================================================================================
// Online Stunt Run HUD-event family -- the events BrnOnlineStuntRunMode publishes to the
// GUI that BrnGui::HudMessageAnalyzer::Handle* consume (X360 @0x8251FA90..0x8252006C). No
// DecFIGS DWARF entry exists for these payloads, so the member LAYOUT (offsets/widths) is
// X360-asm-authoritative (the handlers' lwz/lbz displacements) and only `mPlayerId` is named
// verbatim -- it appears in the X360 assert rodata
// ("lp<Event>->mPlayerId == CgsNetwork::K_INVALID_PLAYER_ID").
//
// FLAG: the remaining member NAMES are inferred from the handlers' behaviour and the HUD
// message-ids they select (OnlSr == Online Stunt Run; Pt/Tp == teammate variant, Rt/Ri ==
// rival variant, Lp == "last player standing"); their DWARF names are not recovered. The
// GuiEvent<N> base is EBO-empty (the handlers touch no base bytes), so these payloads are
// modelled as plain structs and their event-id N is not recovered. `mPlayerId` is a
// BrnNetwork::NetworkPlayerID (typedef s32); modelled as s32 to keep this GUI header off the
// network include (K_INVALID_PLAYER_ID == -1).
// ===================================================================================

// The three player-keyed status events (elimination / leading / victory) share the IDENTICAL
// X360 layout but are distinct event types with distinct handlers/assert-strings, so each is
// its own named struct.
//
//   +0x00  mbIsLocalPlayer  (s32; set == the event concerns the LOCAL player, no remote id)
//   +0x04  mPlayerId        (s32; the remote player's network id, -1 when local)   [asm-named]
//   +0x08  mbIsTeammate     (bool; selects the Pt/Tp teammate message vs the Rt/Ri rival one)
//   +0x09  mbIsLastPlayer   (bool; selects the Lp "last player standing" message)

struct GuiOnlineStuntRunEliminationEvent
{
    s32  mbIsLocalPlayer;   // +0x00
    s32  mPlayerId;         // +0x04
    bool mbIsTeammate;      // +0x08
    bool mbIsLastPlayer;    // +0x09
};

struct GuiOnlineStuntRunLeadingEvent
{
    s32  mbIsLocalPlayer;   // +0x00
    s32  mPlayerId;         // +0x04
    bool mbIsTeammate;      // +0x08
    bool mbIsLastPlayer;    // +0x09
};

struct GuiOnlineStuntRunVictoryEvent
{
    s32  mbIsLocalPlayer;   // +0x00
    s32  mPlayerId;         // +0x04
    bool mbIsTeammate;      // +0x08
    bool mbIsLastPlayer;    // +0x09
};

// The stunt-run score/time notification (HandleOnlineStuntRunMessage @0x8251FF38).
//   +0x00  mPlayerId      (s32; the scoring player, resolved to a name for the team branch)
//   +0x04  meMessageType  (s32; 1 == score notification, 3 == time notification)
//   +0x08  miValue        (s32; the score or the time -- appended as an INT HUD param)
struct GuiOnlineStuntRunMessageEvent
{
    // FLAG: only the two values the handler branches on are recovered (1 == score, 3 == time);
    // 0/2 are not observed in the asm.
    enum EMessageType
    {
        E_ONLINE_STUNT_RUN_MESSAGE_SCORE = 1,
        E_ONLINE_STUNT_RUN_MESSAGE_TIME  = 3,
    };

    s32 mPlayerId;      // +0x00
    s32 meMessageType;  // +0x04
    s32 miValue;        // +0x08
};

// The "last run started" notification (HandleOnlineStuntRunLastRun @0x8251FEC8). The handler
// only null-checks the pointer and fires the parameterless "OnlSRLastRun" message; no field is
// read, so the payload layout is not recovered. FLAG: opaque pointer-only payload.
struct GuiOnlineStuntRunLastRunEvent {};

// The developer-challenges-completed notification (X360-only debug flow; id 596, 8 bytes).
// HandleDeveloperChallengeMessageDEBUG @0x824F9D48 reads ONE u64 at +0x00 (ldx @0x824F9D90,
// ld @0x824F9DE0) and OR-accumulates it into the analyzer's FastBitArray<15>; the member name
// is VERBATIM X360 assert rodata (BrnGuiHudMessageAnalyzer.cpp:5974).
// Moved here from BrnGuiDemangledEventTypes.h (where it was an opaque u8[8]) per that
// header's own migration note: recovered analyzer payloads belong in this catalogue.
class GuiDeveloperChallengesCompleted
{
public:
    CgsContainers::FastBitArray<15> mCompletedDeveloperChallenges;   // +0x00 (one u64)

    s32 GetEventType() const { return 596; }   // id 596 size 8 (raw; size not GuiEvent-shaped)
};

// ===================================================================================
// BrnGui::GuiOverlayInternalRequestEvent -- DWARF BrnGuiEventTypeDefs.h:5805: GuiEvent<183 on PS3> { CgsGui::PopupStyle
// meStyle (h:5807) }. X360 id 185 (InvisibleOverlayState::Update 0x824B2188 compares the queued id with 0xB9); the
// requested style is the one word at +0x00, which the state reads through this type.
struct GuiOverlayInternalRequestEvent : public CgsGui::GuiEvent<185>
{
    CgsGui::PopupStyle meStyle;
};
CGS_STATIC_ASSERT((sizeof(GuiOverlayInternalRequestEvent) == 4), "GuiOverlayInternalRequestEvent is one word (id 185)");

// ===================================================================================
// BrnGui::GuiOverlayFullInfoRequest -- "send me the current overlay's full info"
// (posted by BaseOverlayState::Update's WFINIT phase @0x824B2BD8 through OutputGuiEvent:
// the record {1, 186, 12} on channel 40, 16 bytes (AddEvent size 0x10 @0x824B2BDC), so the
// payload is the empty event's one unwritten byte; answered by the overlays director's
// full-info response on 187).
// ===================================================================================
struct GuiOverlayFullInfoRequest : public CgsGui::GuiEvent<186>
{
};

// ===================================================================================
// BrnGui::GuiOverlayCompleteEvent -- "this overlay finished" (posted by the running
// overlay state on leave; consumed by the overlays director). DWARF home
// BrnGuiEventTypeDefs.h:5833. EVENT-ID DIVERGENCE: the PS3 DWARF bases it on
// GuiEvent<187>, but on X360 the overlay wire ids are shifted by two -- the full-info
// response rides id 187 and this complete event rides id 189 (BaseOverlayState::OnLeave
// @0x824B2DC8 posts {muHeader0=16, muEventType=189, muHeader2=16} + a 16-byte payload
// on channel 40, 32 bytes total; GuiOverlaysDirector::Update @0x82520668 dispatches the
// hidden notification on 189). X360 wins.
// ===================================================================================
struct GuiOverlayCompleteEvent : public CgsGui::GuiEvent<189>
{
    // DWARF BrnGuiEventTypeDefs.h:5837 -- how the overlay was left.
    enum LeaveMethod
    {
        E_LEAVEMETHOD_NONE   = 0,
        E_LEAVEMETHOD_OK     = 1,
        E_LEAVEMETHOD_CANCEL = 2,
        E_LEAVEMETHOD_COUNT  = 3,
    };

    CgsID       mOverlayId;     // +0x00 (DWARF h:5846; 8-aligned, so OutputGuiEvent's
                                //        wrapper puts it at offset 16, as the X360 record)
    LeaveMethod meLeaveMethod;  // +0x08 (DWARF h:5847)


    // DWARF h:5859 Construct(CgsID, LeaveMethod) -- fill the payload (the string-keyed
    // h:5853 overload is its own ledger function; not attested in this slice).
    void Construct(CgsID lOverlayId, LeaveMethod leLeaveMethod)
    {
        mOverlayId    = lOverlayId;
        meLeaveMethod = leLeaveMethod;
    }
};
// ARTIST823CB82C reads the payload returned by GetOutEventQueue, without a GUI header.
struct GuiOverlayCompletePayload : public CgsModule::Event
{
    CgsID mOverlayId;
    GuiOverlayCompleteEvent::LeaveMethod meLeaveMethod;
};
CGS_STATIC_ASSERT(offsetof(GuiOverlayCompletePayload, meLeaveMethod) == 8,
    "ARTIST overlay completion payload leave method");



// ===================================================================================
// BrnGui::GuiOverlayFullInfoResponse -- the full overlay description record the
// overlays director keeps (current + buffered) and publishes to the overlay flow on
// event 187 (the PS3 DWARF bases it on GuiEvent<185>; on X360 the id is carried
// out-of-band by AddEvent(., 187, 448) and the queued record starts straight at
// mNameId -- BaseOverlayState::UpdateWFInfo @0x824B25D0 reads the id at payload +0x00).
// DWARF home BrnGuiEventTypeDefs.h:5768; member names/order verbatim from the DWARF.
// X360-pinned offsets: mNameId @+0x00 / macName @+0x08 (GuiOverlaysDirector::
// HandleOverlayRequest @0x825162C8), meStyle @+0x18 (posted as the event-185 payload
// word by the director's Update), meIcon @+0x1C and macTitleId/macMessageId/
// maMessageParams/miMessageParamsUsed @+0x20/+0x40/+0x60/+0xE8 (BaseOverlayState::
// SetupOverlay @0x824B1690); the button tail -- Param @+0xEC/+0x154 BEFORE Id
// @+0x130/+0x198, used-flags @+0x150/+0x1B8 -- by BaseOkOverlayState::SetupOverlay
// @0x824B1BC0 / BaseOkCancelOverlayState::SetupOverlay @0x824B1C78 (the PS3 DWARF
// lists Id before Param inside each button block; the X360 loads win). Natural
// layout; X360 sizeof 448 (0x1C0).
// ===================================================================================
struct GuiOverlayFullInfoResponse
{
    static const s32 MKI_MAX_LENGTH_OF_STRING_ID   = 32;   // DWARF h:5772
    static const s32 MKI_MAX_LENGTH_OF_FLASH_FRAME = 32;   // DWARF h:5773
    static const s32 MKI_MAX_PARAMS_IN_MESSAGE     = 2;    // DWARF h:5774

    CgsID                     mNameId;                                       // +0x00 (0 == empty slot)
    char                      macName[13];                                   // +0x08 (printable overlay name)
    CgsGui::PopupStyle        meStyle;                                       // +0x18
    CgsGui::PopupIcons        meIcon;                                        // +0x1C
    char                      macTitleId[MKI_MAX_LENGTH_OF_STRING_ID];       // +0x20 (title loc-string id)
    char                      macMessageId[MKI_MAX_LENGTH_OF_STRING_ID];     // +0x40 (message loc-string id)
    CgsGui::GuiPopupParameter maMessageParams[MKI_MAX_PARAMS_IN_MESSAGE];    // +0x60 (0x44 stride)
    s32                       miMessageParamsUsed;                           // +0xE8
    CgsGui::GuiPopupParameter mButton1Param;                                 // +0xEC (type @+0xEC, text @+0xF0)
    char                      macButton1Id[MKI_MAX_LENGTH_OF_STRING_ID];     // +0x130 (button-1 loc-string id)
    bool                      mbButon1ParamUsed;                             // +0x150 (DWARF spelling)
    CgsGui::GuiPopupParameter mButton2Param;                                 // +0x154 (type @+0x154, text @+0x158)
    char                      macButton2Id[MKI_MAX_LENGTH_OF_STRING_ID];     // +0x198
    bool                      mbButon2ParamUsed;                             // +0x1B8 (-> pad to 0x1C0)
};

// ===================================================================================
// The overlay handshake records -- the three bare-id payloads the overlays director
// exchanges with the overlay flow. All three are RAW records: the queued bytes start
// at the overlay id with no event header in front of it (the director's dispatch and
// its wait-finish handler both read the id at payload +0x00), so each carries its
// wire id through GetEventType() rather than a CgsGui::GuiEvent<N> base.
//   188 GuiOverlayWaitFinishRequest   -- "stop waiting on this overlay"
//   189 GuiOverlayHiddenNotification  -- "the current overlay finished hiding"
//   190 GuiOverlayShowingNotification -- "the overlay is on screen now"
// Every publisher agrees on the 8-byte record: AddGuiEvent<GuiOverlayWaitFinishRequest>
// and AddGuiOutEvent<GuiOverlayWaitFinishRequest> both queue (188, 8), and the two
// OutputGuiEvent<T> instantiations box an 8-byte payload at record offset 16 under
// ids 188 / 190.
// ===================================================================================
class GuiOverlayWaitFinishRequest
{
public:
    CgsID mOverlayId;   // +0x00

    s32 GetEventType() const { return 188; }

    // Compress the overlay name into the record's single id word -- the whole attested
    // body, assert included.
    void Construct(const char* lpcOverlayName)
    {
        CGS_ASSERT_STREAM_AT(lpcOverlayName != 0,
                   "Invalid Overlay Id",
                       "..\\..\\..\\GameSource\\Gui/BrnGuiEventTypeDefs.h", 7608);
        mOverlayId = CgsIDCompress(lpcOverlayName);
    }
};

CGS_STATIC_ASSERT((sizeof(GuiOverlayWaitFinishRequest) == 8),
              "GuiOverlayWaitFinishRequest is the queued record: 8 bytes, id at +0x00");

struct GuiOverlayHiddenNotification
{
    CgsID mOverlayId;   // +0x00
};

struct GuiOverlayShowingNotification : public CgsModule::Event   // empty base; the record stays the bare id
{
    CgsID mOverlayId;   // +0x00

    CgsID GetOverlayID() const { return mOverlayId; }   // DWARF h:5879

    s32 GetEventType() const { return 190; }
};

CGS_STATIC_ASSERT((sizeof(GuiOverlayShowingNotification) == 8),
              "GuiOverlayShowingNotification is the queued record: 8 bytes, id at +0x00");

// ===================================================================================
// Road-rules event family (ADDITIVE GROW: BrnRoadRuleComponent.h TU). DWARF homes
// BrnGuiEventTypeDefs.h:113 (RoadRuleLeaderType) / :1071 (GuiEventRoadRuleEnter,
// GuiEvent<329>) / :1215 (GuiEventRoadRuleUpcomingRoads, GuiEvent<337>). Their
// Construct/Setup* bodies are their own ledger functions (declaration-only).
// ===================================================================================

// DWARF BrnGuiEventTypeDefs.h:113 -- who currently holds a road rule.
enum RoadRuleLeaderType
{
    E_ROADRULELEADERTYPE_AI     = 0,
    E_ROADRULELEADERTYPE_PLAYER = 1,
    E_ROADRULELEADERTYPE_FRIEND = 2,
    E_ROADRULELEADERTYPE_COUNT  = 3,
};

// The leader-name slot the road-rules events carry. H2 (2026-08-25): PlayerName is a
// 16-BYTE fixed name string, not an 8-byte hashed id -- pinned by two X360 witnesses:
// GetNameOfRule @0x82414074 (`slwi r11, type, 4; addi r6, r11+event, 0x4C` -- a 16-byte
// stride into the enter event's maFriendLeader block, then SPrintf'd as "%s") and
// HandleRoadRuleTargetUpdate @0x82435668 (a 16-byte memcpy per score type). The old
// {CgsID} stand-in FLAG is retired.
// It is the one CgsNetwork::PlayerName: GuiEventRoadRuleUpdateTargetScores::SetupRoadRule
// hands &maFriendLeader[type] straight to ChallengeHighScoreEntry::GetScore.
typedef CgsNetwork::PlayerName PlayerName;

// The world/game actions the road-rules event Constructs consume (pointer-only).
typedef BrnGameState::GameStateModuleIO::RoadRulesEnterRoadAction RoadRulesEnterRoadAction;
typedef BrnGameState::GameStateModuleIO::RoadRulesUpdateTargetScoreAction RoadRulesUpdateTargetScoreAction;
typedef BrnGameState::GameStateModuleIO::UpcomingRoadChangeAction UpcomingRoadChangeAction;

// DWARF :1071 -- "entered a road-ruled road" (the road-rules panel refresh
// payload). H2 (2026-08-25): the FULL X360 interior is now pinned (the old
// "unverified interior" FLAG is retired; the earlier "sizeof 120" note was wrong --
// HandleEnterRoadEvent @0x82413E30 copies exactly 0x70 == 112 bytes). Witnesses,
// all payload-relative:
//   +0x00 mRoadId          EnterRoad @0x82441460 `ld 0x3E8(this)`; HandleLeaveRoadEvent cmpld
//   +0x08 maAILeaderId     FLAG: slot only Construct-zeroed (std @+8/+0x10); no typed reader yet
//   +0x18/+0x20/+0x28      leader trios   Update @0x8243583C / HandleEnterRoadEvent loops
//   +0x30/+0x38/+0x40      best trios     Update / HandleRoadRuleEnd `lwz 0x418` / RefreshBestData
//   +0x48 miRoadIndex      HandleEnterRoadEvent `lwz 0x430(this)` (mTransitionData+0x48)
//   +0x4C maFriendLeader   GetNameOfRule 16-byte stride @+0x4C (PlayerName == char[16])
//   +0x6C mabChallenge     GuiEventRoadRuleEnter::Construct @0x824F60E4 (stbx @+0x6C+i)
// X360 AddGuiEvent<GuiEventRoadRuleEnter> @0x823D69F0 bakes id 333 (was PS3-DWARF 329).
class GuiEventRoadRuleEnter : public CgsGui::GuiEvent<333>   // DWARF: public GuiEvent<N> (X360 id)
{
public:
    CgsID                 mRoadId;                                                         // :1083 (X360 +0x00)
    CgsID                 maAILeaderId[BrnStreetData::E_SCORE_TYPE_COUNT];                 // :1075 (X360 +0x08; FLAG slot)
    RoadRuleLeaderType    maeRoadRuleLeaderType[BrnStreetData::E_SCORE_TYPE_COUNT];        // :1076 (X360 +0x18)
    RoadRuleLeaderType    maeOfflineRoadRuleLeaderType[BrnStreetData::E_SCORE_TYPE_COUNT]; // :1077 (X360 +0x20)
    RoadRuleLeaderType    maeOnlineRoadRuleLeaderType[BrnStreetData::E_SCORE_TYPE_COUNT];  // :1078 (X360 +0x28)
    s32                   maiBestValues[BrnStreetData::E_SCORE_TYPE_COUNT];                // :1080 (X360 +0x30)
    s32                   maiBestOfflineValues[BrnStreetData::E_SCORE_TYPE_COUNT];         // :1081 (X360 +0x38)
    s32                   maiBestOnlineValues[BrnStreetData::E_SCORE_TYPE_COUNT];          // :1082 (X360 +0x40)
    BrnStreetData::RoadIndex miRoadIndex;                                                 // :1084 (X360 +0x48)
    PlayerName            maFriendLeader[BrnStreetData::E_SCORE_TYPE_COUNT];               // :1074 (X360 +0x4C)
    bool                  mabChallenge[BrnStreetData::E_SCORE_TYPE_COUNT];                 // :1079 (X360 +0x6C)

    static const char* KAC_DEFAULT_RULE_STRINGIDS[BrnStreetData::E_SCORE_TYPE_COUNT];     // ARTIST 0x82F27EE8 (name: the PS3 symbol)

    // DWARF :1089 -- its own ledger function (declaration-only; the action-driven form).
    void Construct(const RoadRulesEnterRoadAction* lpAction);
    void SetupRoadRule(const RoadRulesEnterRoadAction* lpAction, BrnStreetData::ScoreType type);

    // @ 0x824F60B8 (DWARF :1093) -- reset: zero the road id, the AI-leader slots, the
    // ACTIVE leader/best pairs (the offline/online mirrors are deliberately left), the
    // road index, the friend-name lead bytes and the challenge flags. Bodied in
    // Events/BrnGuiEventRoadRuleUpcomingRoads.cpp (the road-rule event family TU).
    void Construct();
};

// DWARF :1215 -- the two upcoming junction roads (sides, states, rulers). X360
// sizeof 128 (RoadRuleComponent block-copies it @+0x460 / to a local).
// H2 (2026-08-25): FULL X360 payload order pinned, REORDERED off the PS3 DWARF (same
// mRoadId-first drift as the family siblings). Witnesses, all payload-relative:
//   +0x00 mRoadIds[2]              IsSameAsCurrentRoad ldx @side*8; ShowUpcomingRoads ld 0x460/0x468
//   +0x10 maRoadEntrancePosition   UpdateUpcomingRoadSign @0x8243FE20 lvx event+0x10+16*side ->
//                                  maRoadWorldPosition (the old "+0x60" note was WRONG)
//   +0x30/+0x40/+0x50 leader blocks [side][scoretype] (side stride 8, type stride 4):
//                                  UpdateUpcomingRoadLeaders slots; GetRoadSignColour @+0x490/+0x498
//   +0x60 maiTurningRoadIndices    Construct @0x824F6144 (stores -1); ShowUpcomingRoads lwz 0x4C0/0x4C4
//   +0x68 miCurrentRoadIndex       Construct @0x824F6164 (-1); GetSignOffsetSizeAdjustment lwz 0x4C8
//   +0x6C meRoadStates[2]          Construct zeroes; HandleRoadRuleBegin lwz 0x4CC/0x4D0
//   +0x74 meCurrentSignState       Construct @0x824F615C (:= 3), tail-pad to 0x80
// X360 AddGuiEvent<GuiEventRoadRuleUpcomingRoads> @0x823D6E40 bakes id 341 (was PS3-DWARF 337).
class GuiEventRoadRuleUpcomingRoads
{
public:
    s32 GetEventType() const { return 341; }
    // DWARF :1218 / :1226.
    enum ERoadSide
    {
        E_ROAD_LEFT  = 0,
        E_ROAD_RIGHT = 1,
        E_ROAD_COUNT = 2,
    };
    enum ERoadState
    {
        E_ROADSTATE_NORMAL    = 0,
        E_ROADSTATE_SUGGESTED = 1,
        E_ROADSTATE_WRONG     = 2,
        E_ROADSTATE_COUNT     = 3,
    };

    CgsID              mRoadIds[E_ROAD_COUNT];                                                 // :1238 (X360 +0x00)
    Vector3            maRoadEntrancePosition[E_ROAD_COUNT];                                   // :1243 (X360 +0x10)
    RoadRuleLeaderType maaeLeaderTypes[E_ROAD_COUNT][BrnStreetData::E_SCORE_TYPE_COUNT];        // :1235 (X360 +0x30)
    RoadRuleLeaderType maaeOfflineLeaderTypes[E_ROAD_COUNT][BrnStreetData::E_SCORE_TYPE_COUNT]; // :1236 (X360 +0x40)
    RoadRuleLeaderType maaeOnlineLeaderTypes[E_ROAD_COUNT][BrnStreetData::E_SCORE_TYPE_COUNT];  // :1237 (X360 +0x50)
    BrnStreetData::RoadIndex maiTurningRoadIndices[E_ROAD_COUNT];                              // :1239 (X360 +0x60)
    BrnStreetData::RoadIndex miCurrentRoadIndex;                                               // :1240 (X360 +0x68)
    ERoadState         meRoadStates[E_ROAD_COUNT];                                             // :1241 (X360 +0x6C)
    ERoadState         meCurrentSignState;                                                     // :1242 (X360 +0x74)

    // @ 0x824F6108 (DWARF :1247) -- reset: zero the road ids / entrance positions /
    // ACTIVE leader block (the offline/online mirrors deliberately untouched), turning
    // indices := KI_INVALID_ROAD_INDEX (-1), road states := NORMAL, current index := -1,
    // current sign state := E_ROADSTATE_COUNT. Bodied in
    // Events/BrnGuiEventRoadRuleUpcomingRoads.cpp (the road-rule event family TU).
    void Construct();

    // DWARF :1252 -- its own ledger function (declaration-only; the action-driven form).
    void Construct(const UpcomingRoadChangeAction* lpAction);
    void FindRoadRuler(ERoadSide side, const UpcomingRoadChangeAction* action, BrnStreetData::ScoreType type);

    // DWARF BrnGuiEventTypeDefs.h:1268 (private; the X360 export truncates the name to "ConvertG", @ 0x824F6170): map a
    // game-state sign state (0..2) to this event's road state with two non-fatal range guards. A plain member: the
    // callers pass `this` in r3 and the value in r4 (0x824F6180 `mr r31,r4`).
    ERoadState ConvertGamestateEnumToGuiEnum(s32 liCastGamestateEnum);
};

// DWARF :1111 (PS3 GuiEvent<335>; X360 id 339). H2 (2026-08-25): full record, X360
// FIELD ORDER (the PS3 DWARF leads with maFriendLeader; the X360 leads with the road
// id -- the family drift again). Consumer witness HandleRoadRuleTargetUpdate
// @0x824355DC..: `ld 0(event)` road id; the 16-byte-per-type memcpy from event+0x08;
// leader words from event+0x28; best values from event+0x30.
class GuiEventRoadRuleUpdateTargetScores : public CgsGui::GuiEvent<339>
{
public:
    CgsID              mRoadId;                                                       // :1117 (X360 +0x00)
    PlayerName         maFriendLeader[BrnStreetData::E_SCORE_TYPE_COUNT];             // :1114 (X360 +0x08)
    RoadRuleLeaderType maeRoadRuleLeaderType[BrnStreetData::E_SCORE_TYPE_COUNT];      // :1115 (X360 +0x28)
    s32                maiBestValues[BrnStreetData::E_SCORE_TYPE_COUNT];              // :1116 (X360 +0x30)

    // Both bodied in Events/BrnGuiEventRoadRuleUpcomingRoads.cpp (the road-rule event family).
    void Construct(const RoadRulesUpdateTargetScoreAction* lpAction);
    void SetupRoadRule(const RoadRulesUpdateTargetScoreAction* lpAction, BrnStreetData::ScoreType leType);
};

// DWARF :1168 (PS3 GuiEvent<332>; X360 id 336). H2 (2026-08-25): full record; here
// the DWARF order HOLDS on X360 -- consumer witness HandleRoadRuleEnd @0x8243F27C:
// `ld 0(event)` road id, `lwz 8` rule type, `lfs 0xC` score, `lbz 0x10` attempt flag.
class GuiEventRoadRuleEnd : public CgsGui::GuiEvent<336>
{
public:
    CgsID                    mRoadId;         // :1170 (X360 +0x00)
    BrnStreetData::ScoreType meRuleType;      // :1171 (X360 +0x08)
    f32                      mfScore;         // :1172 (X360 +0x0C; seconds for the time rule)
    bool                     mbScoreAttempt;  // :1173 (X360 +0x10)
};

// ---- the flat road-rule records ------------------------------------------------------------
// Each is posted by TranslateGameActionsToGuiEvents as a FLAT record (no event header): the
// console's AddGuiEvent<T> bakes the (id, size) pairs asserted below, and every reader (the
// two main HUD states, GuiCache::RecEvent, InGameMessageRenderer::RecvEvent) loads the fields
// from +0x00. Member names are the debug information's; offsets are the console's.

// id 330, 4 bytes -- which road-rule scoreboard (offline / online) the panels show.
// GuiCache::RecEvent stores it; the progression-profile arm resolves COUNT from the profile.
class GuiEventSetRoadRuleScoreMode
{
public:
    enum ERoadPanelModes
    {
        E_ROAD_PANEL_MODE_OFFLINE = 0,
        E_ROAD_PANEL_MODE_ONLINE  = 1,
        E_ROAD_PANEL_MODE_COUNT   = 2,
    };
    ERoadPanelModes meNewRoadRuleScoreMode;   // +0x00
    s32 GetEventType() const { return 330; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventSetRoadRuleScoreMode) == 4), "AddGuiEvent<GuiEventSetRoadRuleScoreMode> size 4 (id 330)");

// id 335, 4 bytes -- a road rule started (the rule's score type).
class GuiEventRoadRuleBegin : public CgsGui::GuiEvent<335>   // DWARF: public GuiEvent<N> (X360 id)
{
public:
    BrnStreetData::ScoreType meRuleType;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleBegin) == 4), "AddGuiEvent<GuiEventRoadRuleBegin> size 4 (id 335)");

// id 338, 20 bytes -- the running rule's live scores, posted every frame a rule runs. The HUD
// reads the time at +0x00, the crash score at +0x0C and the multiplier at +0x10; the smash and
// stunt words are never written by the producer. The two statics are the debug worst-case-HUD
// switch and its time (both zero in the image; only GuiDebugComponent::UpdateWorstCaseHUD
// writes them).
class GuiEventRoadRuleUpdate
{
public:
    f32 mfCurrentTimeElapsed;   // +0x00
    f32 mfCurrentSmash;         // +0x04
    f32 mfCurrentStunt;         // +0x08
    f32 mfCurrentCrash;         // +0x0C
    s32 miCrashMultiplier;      // +0x10

    static bool msbWorstCaseHudActive;
    static f32  msfWorstCaseTimeElapsed;

    s32 GetEventType() const { return 338; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleUpdate) == 20), "AddGuiEvent<GuiEventRoadRuleUpdate> size 20 (id 338)");

// id 343, 4 bytes -- the active road rule changed (BrnGameState::EActiveRoadRule, named
// meScoreType in the debug information).
class GuiEventRoadRuleChangeMode : public CgsGui::GuiEvent<343>   // DWARF: public GuiEvent<N> (X360 id)
{
public:
    BrnGameState::EActiveRoadRule meScoreType;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleChangeMode) == 4), "AddGuiEvent<GuiEventRoadRuleChangeMode> size 4 (id 343)");

// id 344, 776 bytes -- the per-road "beaten" table. The console record keeps the game action's
// order (the count at +0x200, ahead of the four flag arrays), not the debug-information order.
class GuiEventRoadRuleBatchDataResponse
{
public:
    CgsID maRoadIds[64];                    // +0x000
    s32   miRoadCount;                      // +0x200
    bool  mabPlayerBeatenOfflineTime[64];   // +0x204
    bool  mabPlayerBeatenOfflineCrash[64];  // +0x244
    bool  mabPlayerBeatenOnlineTime[64];    // +0x284
    bool  mabPlayerBeatenOnlineCrash[64];   // +0x2C4
    s32 GetEventType() const { return 344; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleBatchDataResponse) == 776), "AddGuiEvent<GuiEventRoadRuleBatchDataResponse> size 776 (id 344)");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleBatchDataResponse, miRoadCount) == 0x200), "id 344 +0x200");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleBatchDataResponse, mabPlayerBeatenOnlineCrash) == 0x2C4), "id 344 +0x2C4");

// id 345, 48 bytes -- one road's ticker line (the answer to the ticker's score request).
// InGameMessageRenderer::RecvEvent reads the road id +0x00, the index +0x08, the name +0x0C,
// the rule +0x1C, the online score +0x24 and the ruler bytes +0x28 / +0x2A.
class GuiEventRoadRuleTickerScoreResponse
{
public:
    CgsID                         mRoadID;                  // +0x00
    BrnStreetData::ChallengeIndex mRoadChallengeIndex;      // +0x08
    PlayerName                    mPlayerName;              // +0x0C (16)
    BrnGameState::EActiveRoadRule meActiveRoadRule;         // +0x1C
    s32                           miOfflineScore;           // +0x20
    s32                           miOnlineScore;            // +0x24
    bool                          mbLocalPlayerRulesRoad;   // +0x28
    bool                          mbAIRulesRoadOffline;     // +0x29
    bool                          mbAIRulesRoadOnline;      // +0x2A
    s32 GetEventType() const { return 345; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleTickerScoreResponse) == 48), "AddGuiEvent<GuiEventRoadRuleTickerScoreResponse> size 48 (id 345)");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleTickerScoreResponse, meActiveRoadRule) == 0x1C), "id 345 +0x1C");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleTickerScoreResponse, mbLocalPlayerRulesRoad) == 0x28), "id 345 +0x28");

// id 346, 8 bytes -- the roads whose ruler changed (the ticker's breaking-news mask).
class GuiEventRoadRuleNewRulers
{
public:
    CgsContainers::BitArray<64u> mRoadRulesChangedBitArray;   // +0x00
    s32 GetEventType() const { return 346; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleNewRulers) == 8), "AddGuiEvent<GuiEventRoadRuleNewRulers> size 8 (id 346)");

// DWARF home BrnGuiEventTypeDefs.h:4727 -- the pending junction/event-start info pushed to
// the JunctionInfo HUD panel (BrnGui::JunctionInfoComponent). GuiEvent<309> is EBO-empty (a
// type-tag base with only a non-virtual GetEventType()), so the first data member sits at
// struct offset 0 and the whole record is a flat 0x20-byte POD -- X360-attested by
// JunctionInfoComponent::HandleJunctionChange (a 4-qword *lpEvent copy into this+0x100 with
// stb 0 @ this+0x10C == mi8Difficulty at struct+0x0C, requiring CgsID==8B) and
// SetupAptVariables (ld @+0x100 == mSpecialEventCarId, lwz @+0x108 == meGameModeType).
// id 169 size 12 -- the change-district record (HUD H1 wave, 2026-08-25; UPGRADED here from
// BrnGuiDemangledEventTypes.h's opaque `GuiEvent<169> {}` placeholder, which did not match
// the wire). The record is FLAT: three words at offset +0, no GuiEvent header. Pinned on the
// consumer side by GuiCache::RecEvent @0x8250DDF0 case 169 (three word copies from +0/+4/+8
// into cache+20384/20388/20392), on the producer side by TranslateGameActionsToGuiEvents
// @0x823E9CE0 case 112 (the game action's 8-byte {county,district} pair + a zeroed third
// word), and re-posted by FBurnMainHudState::UpdateRunning's marker refresh with the
// consumed byte set. The flag word's tested byte is its FIRST byte (BE `lbz` @+8 in the
// state's post-loop); modelled as a leading u8 so the LE host tests the authored byte.
// DWARF BrnGuiEventTypeDefs.h derives it from the empty GuiEvent<N> (X360 id 169): the base adds no bytes (sizeof stays 12) and
// lets the HUD states pass `&lDistrictChange` to GuiCache::RecEvent(const CgsModule::Event*, ...) with no cast.
class GuiEventChangeDistrict : public CgsGui::GuiEvent<169>
{
public:
    BrnWorld::WorldRegion mNewWorldRegion;   // +0x00 DWARF h:1398
    bool                  mbProcessed;       // +0x08 DWARF h:1399: 0 == fresh, 1 == consumed by the HUD marker
};
CGS_STATIC_ASSERT((sizeof(GuiEventChangeDistrict) == 12), "GuiEventChangeDistrict stays the 12-byte record the cache copies");

// ARTIST 0x823EA810 writes this payload from offset zero. AddGuiEvent at 0x823D1AE0
// queues the 32 bytes with event ID 311.
class GuiEventJunctionInfo
{
public:
    CgsID  mSpecialEventCarId;                                        // +0x00
    BrnGameState::GameStateModuleIO::EGameModeType meGameModeType;    // +0x08
    s8     mi8Difficulty;                                             // +0x0C
    s8     mi8MedalAchieved;                                          // +0x0D
    s32    miEventID;                                                 // +0x10
    bool   mbCanEnterEvent;                                           // +0x14
    bool   mbEventUnlocked;                                           // +0x15
    bool   mbOnEntry;                                                 // +0x16
    bool   mbSpecificCarEventValid;                                   // +0x17
    bool   mbIsNewlyDiscovered;                                       // +0x18
    bool   mbIsAutoUnlockedChallenge;                                 // +0x19

    s32 GetEventType() const { return 311; }
};

CGS_STATIC_ASSERT((sizeof(GuiEventJunctionInfo) == 0x20), "ARTIST junction event payload");

// ===================================================================================
// HudMessageAnalyzer event-payload family (ADDITIVE GROW: BrnGuiHudMessageAnalyzer.cpp
// keystone). The BrnGui GUI-event payloads the HUD-message analyzer's Handle* methods
// consume, upgraded from their BrnGuiDemangledEventTypes.h opaque placeholders to their
// real DWARF shapes (the placeholder entries are REMOVED from that header -- exactly one
// definition per type; CgsGuiModule_AddGuiEvent_Inst.cpp / the OutputGuiEvent Inst TU
// include both headers and keep compiling).
//
// MODELLING (X360-authoritative): the X360 queue records for this family carry their
// FIELDS AT RECORD OFFSET +0 -- pinned on the consumer side by the analyzer handlers'
// field reads (e.g. HandleTakedown reads meAggressorIndex at record+0x10) and on the
// producer side by the game-state bridge stores (GameBridgeGameStateToX.h documents the
// takedown stores at +0x00..+0x25). A 12-byte CgsGui::GuiEvent<N> base would displace
// every field, so these payloads are FLAT structs carrying their X360 wire id via
// GetEventType() (the raw-record form of the BrnGuiDemangledEventTypes recipe; same
// treatment as the committed GuiOnlineStuntRun* family above). Each struct's sizeof is
// pinned to the X360 AddGuiEvent/AddEvent size literal where one is attested.
//
// PS3-DWARF -> X360 id drift: the DWARF GuiEvent<N> template ids are the PS3 wire ids;
// the X360 ids (used here) come from the X360 AddGuiEvent instantiation literals (the
// former demangled-header entries) or, where no producer instantiation exists, from the
// HudMessageAnalyzer::Update dispatch case that routes the payload to its handler
// (jumptable bases: 82526234 = id 64+case, 82526838 = id 313+case, 82526BF0 = id
// 419+case -- X360 @0x82525FC0).
// ===================================================================================

// DWARF BrnGuiEventTypeDefs.h (before :113) -- which stunt-collectible family an
// area/all-complete event talks about.
enum StuntType
{
    E_STUNTTYPE_JUMP  = 0,
    E_STUNTTYPE_SMASH = 1,
    E_STUNTTYPE_STUNT = 2,
    E_STUNTTYPE_COUNT = 3,
};

// DWARF BrnGuiEventTypeDefs.h:562 area -- the crash-bar state-change payload
// (GuiEvent<373> on PS3; X360 wire id 377, record = the single state word).
// The analyzer stores meCurrentState in its meCrashEntryState member and keys the
// delayed-message flow off it (HandleCrashedEvent switch).
class GuiPlayerCrashingStateChangeEvent
{
public:
    // DWARF :567.
    enum CrashBarState
    {
        E_CRASHBARSTATE_INVALID        = -1,
        E_CRASHBARSTATE_START_CRASHED  = 0,
        E_CRASHBARSTATE_LEAVE_CRASHED  = 1,
        E_CRASHBARSTATE_START_TAKEDOWN = 2,
        E_CRASHBARSTATE_LEAVE_TAKEDOWN = 3,
        E_CRASHBARSTATE_COUNT          = 4,
    };

    CrashBarState meCurrentState;   // DWARF :1292; +0x00 (the whole 4-byte record)

    s32 GetEventType() const { return 377; }
};
CGS_STATIC_ASSERT((sizeof(GuiPlayerCrashingStateChangeEvent) == 4), "X360 record size 4 (id 377)");

// [hud reveal gate 2026-08-25] X360 id 379, record 4 bytes -- THE IGNITION LATCH, and the
// free-burn HUD's reveal gate. Moved here from BrnGuiDemangledEventTypes.h (where it was an
// opaque `u8 maData[4]`) now that its enum is recovered. It is GuiPlayerCrashingStateChangeEvent's
// literal neighbour: BridgeWorldVehicleDataToGui @0x823E5768 posts the crashing 377 first, then
// GuiPlayerDrivableFromCrash 378, then this, all before the IsPlayerCarActive gate.
//
// The enumerator NAMES are the console's own, lifted verbatim from the assert string baked at
// BrnFBurnMainHudState.cpp:1536 --
//   "( GuiPlayerEngineEvent::E_ENGINE_OFF == mpCache->GetPlayerEngineState( )) ||
//    ( GuiPlayerEngineEvent::E_ENGINE_ON  == mpCache->GetPlayerEngineState( ))"
// -- and their VALUES are pinned by that same assert's companion code: UpdateWFInit
// @0x8247C710 range-asserts the word `< 2` and then branches on `== 1`, so OFF is 0, ON is 1.
//
// ⚠️ These are NOT the world-side EActiveRaceCarEngineState values (OFF/STARTING/RUNNING/
// STOPPING/COUNT == 0..4). The producer narrows RUNNING(2) to this ON(1) bool, which is
// exactly why a raw STARTING->STOPPING move changes the world word but posts nothing here.
//
// The record is kept as the attested opaque word rather than a typed member: the console's
// AddGuiEvent<T> takes sizeof(T) and the payload's field breakdown beyond "one word" is not
// recovered, so naming it would be inventing structure.
class GuiPlayerEngineEvent
{
public:
    enum EEngineState : s32
    {
        E_ENGINE_OFF = 0,
        E_ENGINE_ON  = 1
    };

    // DWARF BrnGuiEventTypeDefs.h:3994 `EEngineState meNewEngineState`: the record's one word. maData stays as the
    // byte view the GameBridge producer writes through.
    union
    {
        u8 maData[4];
        EEngineState meNewEngineState;
    };

    s32 GetEventType() const { return 379; }
};
CGS_STATIC_ASSERT((sizeof(GuiPlayerEngineEvent) == 4), "X360 record size 4 (id 379)");

// DWARF BrnGuiEventTypeDefs.h:3565 area (GuiEvent<358>; X360 id 363, record 40 bytes).
// X360 FIELD ORDER (binary authoritative, differs from the PS3-DWARF member listing):
// the car-id qwords lead and the race-car indices follow -- pinned on BOTH sides:
//   producer: BrnGame::TranslateTakedownsToGuiEvents @0x823E1C38 (see the store map in
//             GameBridgeGameStateToX.h: ids @+0x00/+0x08, indices @+0x10/+0x14,
//             type @+0x18, chain @+0x1C, multi @+0x20, status bytes @+0x24/+0x25)
//   consumer: HudMessageAnalyzer::HandleTakedown @0x8251C3C0 (reads +0x10/+0x14/+0x18/
//             +0x24/+0x25) and ConstructTakedownMessage @0x824F9C28 (reads type @+0x18,
//             chain @+0x1C with the <2 / -2<9 ladder, multi @+0x20 with the <=1 gate).
// Member NAMES from the DWARF.
// [gateui r3] STALE NOTE CORRECTED: this used to say "GameBridgeGameStateToX.h keeps a
// file-local FLAGGED placeholder of this record for its own TU; the include graphs do not
// meet." Both halves are now false -- the graphs DO meet (that header reaches this one), the
// placeholder was a straight C2011 redefinition, and it has been deleted. That header now
// includes this one and uses THIS definition; see its own banner for the fork's history.
class GuiTakedownEvent
{
public:
    CgsID                       mAggressorCarID;          // +0x00
    CgsID                       mVictimCarID;             // +0x08
    EActiveRaceCarIndex         meAggressorIndex;         // +0x10
    EActiveRaceCarIndex         meVictimIndex;            // +0x14
    BrnGameState::ETakedownType meTakedownType;           // +0x18 (KAPC_TAKEDOWN_TYPES index; 3 == revenge/settled special case)
    s32                         miTakedownChainCount;     // +0x1C
    s32                         miMultipleTakedownCount;  // +0x20
    bool                        mbMarkedManTakeDown;      // +0x24
    bool                        mbSettledScore;           // +0x25
    // 2 tail-pad bytes -> the X360 40-byte record

    s32 GetEventType() const { return 363; }
};
CGS_STATIC_ASSERT((sizeof(GuiTakedownEvent) == 40), "X360 AddGuiEvent size 40 (id 363)");

// GuiSoftTakedownEvent (id 364, 32 bytes): the SOFT arm of the takedown bridge -- "somebody
// else got taken down", as opposed to GuiTakedownEvent's "the player did / was". Same family
// layout as GuiTakedownEvent above, minus the two chain counts, with the two status bytes
// pulled forward to +0x1C/+0x1D.
//
// Every field below is pinned by the producer's own stores in
// BrnGame::BrnGameModule::TranslateTakedownsToGuiEvents (the soft arm), read off the assembly:
//     stw  src+0x00 -> +0x10        stw  src+0x04 -> +0x14
//     std  src+0x08 -> +0x00        std  src+0x10 -> +0x08
//     stw  src+0x18 -> +0x18
//     stb  src+0x24 -> +0x1C        stb  src+0x26 -> +0x1D
// -- seven stores, no 12-byte CgsGui::GuiEvent header (the first store lands at +0x00), so this
// is a PLAIN record and NOT a GuiEvent<364> derivative. The size is pinned independently by the
// AddGuiEvent<GuiSoftTakedownEvent> instantiation, whose AddEvent immediate pair is (364, 32),
// and the consumer corroborates the aggressor slot: BoostMessageManager::RecvEvent's case 364
// compares +0x10 against GuiCache::mePlayerActiveRaceCarIndex.
class GuiSoftTakedownEvent
{
public:
    CgsID                       mAggressorCarID;     // +0x00 <- producer src +0x08
    CgsID                       mVictimCarID;        // +0x08 <- producer src +0x10
    EActiveRaceCarIndex         meAggressorIndex;    // +0x10 <- producer src +0x00
    EActiveRaceCarIndex         meVictimIndex;       // +0x14 <- producer src +0x04
    BrnGameState::ETakedownType meTakedownType;      // +0x18 <- producer src +0x18
    bool                        mbMarkedManTakeDown; // +0x1C <- producer src +0x24
    bool                        mbSettledScore;      // +0x1D <- producer src +0x26
    u8                          maPad1E[2];          // +0x1E tail pad to the 32-byte record

    s32 GetEventType() const { return 364; }
};
CGS_STATIC_ASSERT((sizeof(GuiSoftTakedownEvent) == 32), "AddGuiEvent<GuiSoftTakedownEvent> size 32 (id 364)");
CGS_STATIC_ASSERT((offsetof(GuiSoftTakedownEvent, mAggressorCarID)     == 0x00), "soft takedown +0x00");
CGS_STATIC_ASSERT((offsetof(GuiSoftTakedownEvent, mVictimCarID)        == 0x08), "soft takedown +0x08");
CGS_STATIC_ASSERT((offsetof(GuiSoftTakedownEvent, meAggressorIndex)    == 0x10), "soft takedown +0x10");
CGS_STATIC_ASSERT((offsetof(GuiSoftTakedownEvent, meVictimIndex)       == 0x14), "soft takedown +0x14");
CGS_STATIC_ASSERT((offsetof(GuiSoftTakedownEvent, meTakedownType)      == 0x18), "soft takedown +0x18");
CGS_STATIC_ASSERT((offsetof(GuiSoftTakedownEvent, mbMarkedManTakeDown) == 0x1C), "soft takedown +0x1C");
CGS_STATIC_ASSERT((offsetof(GuiSoftTakedownEvent, mbSettledScore)      == 0x1D), "soft takedown +0x1D");

// (GuiShutdownEvent -- DWARF :3618 {CgsID mVictimCarID} -- KEEPS its
// BrnGuiDemangledEventTypes.h placeholder, id 373 size 8: HandleShutdown is not part of
// this keystone's fan-out and the analyzer header only forward-declares the type.)

// DWARF :3645 (GuiEvent<360>; X360 id 365, record 12 bytes). HandleImpact @0x824F2E48
// guards meImpactType in (0, 9).
class GuiImpactEvent
{
public:
    BrnPhysics::Vehicle::EImpactType meImpactType;                 // +0x00
    EActiveRaceCarIndex              meAggressorActiveRaceCarIndex; // +0x04
    EActiveRaceCarIndex              meVictimActiveRaceCarIndex;    // +0x08

    s32 GetEventType() const { return 365; }
};
CGS_STATIC_ASSERT((sizeof(GuiImpactEvent) == 12), "X360 AddGuiEvent size 12 (id 365)");

// DWARF :1992 (GuiEvent<207>; X360 id 209, record 56 bytes == sizeof(Array<u16,25>), count word
// +0x34). [FX-GS2 2026-09-23, crash-parity G10-D9] The traffic cars the world removed this frame:
// WorldModule::BridgeTrafficCarEntityInfoToOutput_PrePhysics builds it (an Array<short,25> of 14-bit
// entity indices -- the same byte image) and posts it with AddEvent(.., 209, 56);
// BrnGameModule::BridgeWorldTrafficAndPropDataToGui @0x823E5560 forwards it to the GUI and hands it
// to CrashModeScoring::DealWithRemovedTraffic @0x8232BF90, which reads it with `lhz` (u16).
struct GuiRemovedTrafficEvent
{
    CgsContainers::Array<u16, 25> mRemovedTrafficArray;   // DWARF :1994  +0x00 (count word +0x34)

    // DWARF :1997 (the bridge calls it once on its local, BrnWorldBridgesUnity's call list).
    void Construct() { mRemovedTrafficArray.Construct(); }

    s32 GetEventType() const { return 209; }
};
CGS_STATIC_ASSERT((sizeof(GuiRemovedTrafficEvent) == 56), "X360 AddEvent size 56 (id 209)");

// DWARF :1975 (GuiEvent<206>; X360 id 208, record 656 bytes, count word +0x280). The scored traffic
// cars the HUD marks: WorldModule::BridgeTrafficEntityInfoToOutput_PreScene posts the traffic
// module's ScoringVehicleArray with AddEvent(.., 208, 656), and
// BrnGameModule::BridgeWorldTrafficAndPropDataToGui @0x823E5560 forwards it while the mode is in
// progress (`li r5, 0xD0 ; li r6, 0x290` @0x823E567C) and an empty one otherwise (0x823E5688).
struct GuiTrafficCarInfoEvent
{
    BrnTraffic::BrnTrafficIO::ScoringVehicleArray mScoreTargets;   // DWARF :1977  +0x00 (count word +0x280)

    // DWARF :1980. Inlined into the bridge's empty record as the one store `stw r27(=0), var_460`
    // @0x823E5688 -- var_460 - var_6E0 == +0x280, the array's count word.
    void Construct() { mScoreTargets.Construct(); }

    s32 GetEventType() const { return 208; }
};
CGS_STATIC_ASSERT((sizeof(GuiTrafficCarInfoEvent) == 656), "X360 AddEvent size 656 (id 208, `li r6, 0x290`)");

// DWARF :1985 (GuiEvent<208>; X360 id 210, record 1040 bytes, count word +0x400). The overhead signs
// on screen; forwarded like 208 (`li r5, 0xD2 ; li r6, 0x410` @0x823E56D8), with an empty record whose
// only store is the count word (`stw r27(=0), var_50` @0x823E56E8; var_50 - var_450 == +0x400) when
// the mode is not in progress.
struct GuiOverheadSignInfoEvent
{
    typedef CgsContainers::Array<OverheadSignScore, 32> VisibleOverheadSignArray;   // DWARF :129

    VisibleOverheadSignArray mVisibleOverheadSignArray;   // DWARF :1987  +0x00 (count word +0x400)

    s32 GetEventType() const { return 210; }
};
CGS_STATIC_ASSERT((sizeof(GuiOverheadSignInfoEvent) == 1040), "X360 AddEvent size 1040 (id 210, `li r6, 0x410`)");

// DWARF :234 (GuiEvent<502>; X360 id 512, record 1 byte). The traffic pool emptied (true) or refilled
// (false): TrafficEntityModule::UpdateStreaming posts it (AddEvent(.., 512, 1) @0x82748920 /
// 0x8274896C) and the bridge forwards it unchanged (`li r5, 0x200 ; li r6, 1` @0x823E572C).
struct GuiEventTrafficPoolEmptied
{
    bool mbTrafficPoolEmpty;   // DWARF :236  +0x00

    s32 GetEventType() const { return 512; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventTrafficPoolEmptied) == 1), "X360 AddEvent size 1 (id 512)");

// DWARF :3708 (GuiEvent<363>; X360 id 368 = Update dispatch 313+55). HandleSignatureStunt
// @0x8251D7E8 reads the id qword @+0x00.
struct GuiSignatureStuntEvent
{
    CgsID mId;   // +0x00

    s32 GetEventType() const { return 368; }
};

// DWARF :3741/:3779/:3846 -- the online dirty-trick (payback) trio (PS3 GuiEvent<175/177/179>;
// X360 ids 177/179/181, records 12/12/16 bytes). The analyzer reads aggressor @+0x00,
// victim @+0x04, trick type @+0x08 (guarded < 3 -- the 3-entry X360 Pbk tables) and, on
// the ended event only, the survived byte @+0x0C. NOTE: the X360 'no trick pending'
// sentinel the analyzer stores is 3 (the PS3 six-axis slot of BrnNetwork::EPaybackType).
class GuiDirtyTrickNewEvent
{
public:
    EActiveRaceCarIndex      meAggressorActiveRaceCarIndex;  // +0x00
    EActiveRaceCarIndex      meVictimActiveRaceCarIndex;     // +0x04
    BrnNetwork::EPaybackType meTrickType;                    // +0x08

    s32 GetEventType() const { return 177; }
};
CGS_STATIC_ASSERT((sizeof(GuiDirtyTrickNewEvent) == 12), "X360 AddGuiEvent size 12 (id 177)");

class GuiDirtyTrickTriggerEvent
{
public:
    EActiveRaceCarIndex      meAggressorActiveRaceCarIndex;  // +0x00
    EActiveRaceCarIndex      meVictimActiveRaceCarIndex;     // +0x04
    BrnNetwork::EPaybackType meTrickType;                    // +0x08

    s32 GetEventType() const { return 179; }
};
CGS_STATIC_ASSERT((sizeof(GuiDirtyTrickTriggerEvent) == 12), "X360 AddGuiEvent size 12 (id 179)");

// DWARF :3798 -- the payback-award prompt, an EMPTY event (PS3 GuiEvent<365>; X360 id 370:
// PaybackComponent::SendAwardTriggerableEvent 0x82437878 queues the bare {1, 370, 12} header).
struct GuiDirtyTrickTriggerableEvent : public CgsGui::GuiEvent<370>
{
};

// DWARF :849 -- ask the front end for the player's name, an EMPTY event (PS3 GuiEvent<497>;
// X360 id 507: BootProfile::OnLeave 0x824785EC queues the bare {1, 507, 12} header).
struct GuiEventTriggerGetPlayerName : public CgsGui::GuiEvent<507>
{
};

// DWARF BrnGuiEventTypeDefs.h:1657 `struct GuiEventPreraceTriggerExit : public GuiEvent<161>` (PS3 id; X360 id 163, the
// same +2 as GuiEventPreraceTrigger 158 -> 160): payload-free. PreRaceFlyByState::Update posts it as its `lExitEvent`
// (DWARF BrnPreRaceFlyBy.cpp:543) once the fly-by timer runs out: the {1, 163, 12} record ARTIST builds at
// 0x824DC988..0x824DC9A0 and the 16-byte AddEvent on channel 40.
struct GuiEventPreraceTriggerExit : public CgsGui::GuiEvent<163>
{
};

// DWARF :783 area (after GuiEventShowLoadingScreen :777 / GuiEventHideLoadingScreen :780):
// `typedef GuiEvent<136> GuiEventShowLoadingScreenAsBackground` on PS3; X360 id 138
// (BootProfile::Update 0x8247E6E0 queues the bare {1, 138, 12} header).
typedef CgsGui::GuiEvent<138> GuiEventShowLoadingScreenAsBackground;
// DWARF BrnGuiEventTypeDefs.h:793 `struct GuiEventTriggerCrashMud : GuiEvent<138>` (PS3 138; X360 140 on the same +2
// offset as the loading-screen events above: CrashedHudState::UpdateRunning 0x824767D8 dispatches case 0x8C), one member
// (h:804) of the enum declared at h:796. The record is the payload alone, one word.
struct GuiEventTriggerCrashMud : public CgsGui::GuiEvent<140>
{
    enum TriggerType                        // DWARF h:796
    {
        E_TRIGGERTYPE_SHOW  = 0,
        E_TRIGGERTYPE_HIDE  = 1,
        E_TRIGGERTYPE_COUNT = 2,
    };
    TriggerType meTriggerType;              // DWARF h:804
};
CGS_STATIC_ASSERT((sizeof(GuiEventTriggerCrashMud) == 4), "ARTIST UpdateRunning reads one word of the id-140 record");
// DWARF BrnGuiEventTypeDefs.h:5681 `typedef GuiEvent<154> GuiHudMessageTerminate` (X360 id 156 = the PS3 id + 2, the same shift as
// GuiHudMessage PS3 GuiEvent<152> -> ARTIST 154 at 0x82511824 `li r5, 0x9A`): the empty terminate tag the HUD message
// director queues as lTerminateEvent (ARTIST `li r5, 0x9C` before VariableEventQueue<18432,16>::AddEvent at 0x8250C880 /
// 0x8250C8FC / 0x8250C974).
typedef CgsGui::GuiEvent<156> GuiHudMessageTerminate;
// DWARF BrnGuiEventTypeDefs.h:5812 `typedef GuiEvent<155> GuiHudMessageControllerRequest` (X360 id 157): the bare tag
// InGameMessagesComponent::Construct posts so the HUD message controller starts delivering (ARTIST 0x824370A4..0x824370C8).
typedef CgsGui::GuiEvent<157> GuiHudMessageControllerRequest;
// The loading-screen handshake and the online-loading notices, each a bare GuiEvent tag in the DWARF
// (BrnGuiEventTypeDefs.h:243 / :244 / :2906 / :2911, :4298 / :4310). X360 ids are the PS3 ids on this
// stretch's own offset: the neighbouring pairs fix GuiEventNetworkGameOptionsRequest (PS3 258 -> 260, ARTIST
// OutputGuiEvent<GuiEventNetworkGameOptionsRequest> 0x824A3ED0 bakes 0x104), GuiEventNetworkLoadingScreenShown
// (279 -> 281) and the director pair (474 / 475 -> 479 / 480) at +2 / +2 / +5; the loading-screen pair sits one
// below its PS3 ids (the offset steps from 0 to -1 at 84..93: GuiEventPrepareForModeStart 94 -> 93), so
// GuiEventCheckForLoadingScreen (PS3 92) is 91 and GuiEventLoadingScreenLoaded (PS3 93) is 92. OnlineLoading
// observes 91 and answers 92 once its components are up, which is what the names say.
typedef CgsGui::GuiEvent<91>  GuiEventCheckForLoadingScreen;
typedef CgsGui::GuiEvent<92>  GuiEventLoadingScreenLoaded;
typedef CgsGui::GuiEvent<260> GuiEventNetworkGameOptionsRequest;
typedef CgsGui::GuiEvent<281> GuiEventNetworkLoadingScreenShown;
// DWARF CgsGuiEvent.h:8443 `typedef GuiEvent<247> GuiEventNetworkFinishRound` (PS3 id): the bare tag the pause
// screen's debug row raises. ARTIST's OnlinePause::HandleControllerInput 0x8249B8C0 queues the record
// {1, 0xE7, 0xC, <unwritten byte>}, so the X360 id is 231.
typedef CgsGui::GuiEvent<231> GuiEventNetworkFinishRound;
// DWARF CgsGuiEvent.h:8051 `typedef GuiEvent<456> GuiEventAudioTraxAdvanceTrack` (PS3 id): the bare tag the
// game-room screen posts when the next EA Trax track is due. ARTIST's OnlineGameRoomPlayerInfo::Update
// 0x824B0770 queues the record {1, 0x1CD, 0xC, <unwritten byte>}, so the X360 id is 461.
typedef CgsGui::GuiEvent<461> GuiEventAudioTraxAdvanceTrack;

// The tags and empty structs the HUD and screen states post as DWARF types: a bare GuiEvent<N> typedef (CgsGuiEvent.h
// :6330..:8899, BrnGuiHudMessageAnalyzer.h:370) or an empty / one-member struct on GuiEvent<N> (BrnGuiEventTypeDefs.h).
// The id in each line is the X360 one ARTIST's record carries where the state posts it; the PS3 id in the comment lands
// on it through the offsets this tree already pins from ARTIST (+15 over PS3 541..575: GuiEventEventStateResponse 556,
// GuiEventTickerClearMessages 536; +5 over 401..437: GuiPlayerInfoResponse 406, GuiEventStatsRequest 435; +3 at
// GuiEventUpdateDirtyTrickCountdown 235; +2 over 122..174; -1 over 91..121: GuiEventCheckForLoadingScreen 91). Each is
// the type of a DWARF local of the posting function (the _compile Gui unity dumps give the local's name).
typedef CgsGui::GuiEvent<60>  GuiViewEventFontRotateDefault;               // CgsGuiEvent.h:6386 GuiEvent<60> (the same id on the X360)
typedef CgsGui::GuiEvent<61>  GuiViewEventFontEffectRotateDefault;         // CgsGuiEvent.h:6414 GuiEvent<61>
typedef CgsGui::GuiEvent<236> GuiEventStarted;                              // CgsGuiEvent.h:6562 GuiEvent<233>
typedef CgsGui::GuiEvent<433> GuiEventStartPursuitEvent;                    // BrnGuiHudMessageAnalyzer.h:370 GuiEvent<428>
typedef CgsGui::GuiEvent<543> GuiNewBurnoutSkillzSelectNextCategory;        // CgsGuiEvent.h:6330 GuiEvent<528>
typedef CgsGui::GuiEvent<544> GuiFreeburnChallengeTargetSelectNextCategory; // CgsGuiEvent.h:6358 GuiEvent<529>
typedef CgsGui::GuiEvent<54>  GuiEventNetworkStartPressed;                  // CgsGuiEvent.h:8283 GuiEvent<54>
typedef CgsGui::GuiEvent<265> GuiEventNetworkChangeTeams;                   // CgsGuiEvent.h:8311 GuiEvent<263>
typedef CgsGui::GuiEvent<175> GuiCustomEventHostEasyDriveStartEvent;        // CgsGuiEvent.h:8695 GuiEvent<173>
typedef CgsGui::GuiEvent<110> GuiEventScoreboardRequestCategoryEvent;       // CgsGuiEvent.h:8747 GuiEvent<111>
typedef CgsGui::GuiEvent<114> GuiEventScoreboardRequestPageUpEvent;         // CgsGuiEvent.h:8871 GuiEvent<115>
typedef CgsGui::GuiEvent<115> GuiEventScoreboardRequestPageDownEvent;       // CgsGuiEvent.h:8899 GuiEvent<116>
struct GuiEventBlackOverlayFadeIn  : public CgsGui::GuiEvent<589> {};       // h:6634 GuiEvent<574>
struct GuiEventBlackOverlayFadeOut : public CgsGui::GuiEvent<590> {};       // h:6638 GuiEvent<575>
struct GuiEventStatsRequest        : public CgsGui::GuiEvent<435> {};       // h:4936 GuiEvent<430>
struct GuiEventDirectorNewProfileIntroStart : public CgsGui::GuiEvent<476> {};  // h:4262 GuiEvent<471>
struct GuiEventDirectorFlybyStart  : public CgsGui::GuiEvent<477> {};       // h:4274 GuiEvent<472>
struct GuiEventDirectorFlybyFinish : public CgsGui::GuiEvent<478> {};       // h:4286 GuiEvent<473>
struct GuiEventEnableAutoSave      : public CgsGui::GuiEvent<553>           // h:2642 GuiEvent<538>
{
    bool mbAutoSaveEnabled;   // h:2644
};
struct GuiEventDirectorOnlineLoadingStarted  : public CgsGui::GuiEvent<479> {};
struct GuiEventDirectorOnlineLoadingFinished : public CgsGui::GuiEvent<480> {};

// DWARF BrnGuiEventTypeDefs.h:6651 `struct GuiAudioEventResults : public GuiEvent<460>` (id 465 on the X360: the record's
// {8, 0x1d1, 12} header, ARTIST 0x8247DF40..0x8247DF54); h:6659 / :6660 hold the two payload words and h:6657 the
// Construct(int32_t, float32_t) that stores them. CrashedStuntHudState::UpdateCrashRunningState posts it every frame.
struct GuiAudioEventResults : public CgsGui::GuiEvent<465>
{
    s32 miStuntDisplayedResultScore;   // h:6659
    f32 mfShowtimeDisplayedScore;      // h:6660

    void Construct(s32 liStuntDisplayedResultScore, f32 lfShowtimeDisplayedScore)   // h:6657
    {
        miStuntDisplayedResultScore = liStuntDisplayedResultScore;
        mfShowtimeDisplayedScore    = lfShowtimeDisplayedScore;
    }
};

// The four records CarSelectUnlock::UpdateRunning reads and posts, each the type of one of its DWARF locals: h:500
// `struct GuiCarUnlockNewCarEvent : public GuiEvent<73>` (h:503 mCarModelId), h:4682 `struct GuiCarUnlockEvent :
// public GuiEvent<76>` (h:4684 mCurrentCarToUnlock), h:447 `struct GuiEventTickerStatus : public GuiEvent<523>` (h:449
// mbActive; id 538 on the X360, +15 over PS3 541..575 as GuiEventTickerClearMessages 536, and the id the screen
// registers for in maiEventToObserve 0x82066054) and h:4624 `struct GuiCarUnlockTickerClosed : public GuiEvent<77>`
// (no member; the id is the same on the X360, ARTIST 0x824CA7A8..0x824CA7B8 queues {1, 77, 12}).
struct GuiCarUnlockNewCarEvent : public CgsGui::GuiEvent<73>
{
    CgsID mCarModelId;   // h:503
};
struct GuiCarUnlockEvent : public CgsGui::GuiEvent<76>
{
    CgsID mCurrentCarToUnlock;   // h:4684
};
struct GuiEventTickerStatus : public CgsGui::GuiEvent<538>
{
    bool mbActive;   // h:449
};
struct GuiCarUnlockTickerClosed : public CgsGui::GuiEvent<77> {};

// BrnGuiEventTypeDefs.h:824 `struct GuiEventCache : public GuiEvent<64>` (same id on the X360): the cache hands itself
// to every state once (h:826 mpCachePointer).
class GuiCache;
struct GuiEventCache : public CgsGui::GuiEvent<64>
{
    GuiCache* mpCachePointer;   // h:826
};

// X360 only, so no build names it: GuiModule::Update posts the word when the system UI opens or closes
// (ARTIST 0x82529D94..0x82529DA4: AddEvent(&event, 516, 4)).
struct GuiEventSystemUIVisible : public CgsGui::GuiEvent<516>
{
    u32 muVisible;
};

// BrnGuiEventTypeDefs.h:275 `struct GuiEventPreloadedResourcesLoaded : public GuiEvent<72>` (same id on the X360):
// BootPreload::Update posts the bare {1, 72, 12} record on the internal channel (42) and the GUI-out channel (40),
// ARTIST 0x82478210..0x82478258; it has no member.
struct GuiEventPreloadedResourcesLoaded : public CgsGui::GuiEvent<72> {};

// The two empty tags CrashNavMap posts. DWARF CgsGuiEvent.h:10174 `typedef GuiEvent<326>
// GuiEventRoadRuleBatchDataRequest` (X360 id 328: CrashNavMap::Update's cache arm posts the bare {1, 328, 12}
// record, cpp:344) and BrnGuiEventTypeDefs.h:2766 `struct GuiEventEventStateRequest : public GuiEvent<540>`
// (X360 id 555: CrashNavMap::OnEnter 0x824CB248..0x824CB284, cpp:210); neither stores its payload byte.
typedef CgsGui::GuiEvent<328> GuiEventRoadRuleBatchDataRequest;
struct GuiEventEventStateRequest : public CgsGui::GuiEvent<555> {};

// BrnGuiEventTypeDefs.h:3492 `struct GuiAutosaveRequestEvent : public GuiEvent<351>` (X360 id 356): the one byte of
// the record is mbForceAutosave (h:3500), cleared by the constructor (h:3495); the posters store it as ARTIST does
// (AddGuiEvent<GuiAutosaveRequestEvent> 0x823D03E0, OutputGuiEvent<> 0x824937E0).
struct GuiAutosaveRequestEvent : public CgsGui::GuiEvent<356>
{
    bool mbForceAutosave;   // h:3500

    GuiAutosaveRequestEvent() : mbForceAutosave(false) {}   // h:3495
};
CGS_STATIC_ASSERT((sizeof(GuiAutosaveRequestEvent) == 1), "id 356 size 1");

class GuiDirtyTrickEndedEvent
{
public:
    EActiveRaceCarIndex      meAggressorActiveRaceCarIndex;  // +0x00
    EActiveRaceCarIndex      meVictimActiveRaceCarIndex;     // +0x04
    BrnNetwork::EPaybackType meTrickType;                    // +0x08
    bool                     mbSurvived;                     // +0x0C

    s32 GetEventType() const { return 181; }
};
CGS_STATIC_ASSERT((sizeof(GuiDirtyTrickEndedEvent) == 16), "X360 AddGuiEvent size 16 (id 181)");

// DWARF :1497..:1506 -- the "dirty trick available" HUD notification (PS3 GuiEvent<174>; X360 id
// 176: PaybackManager::ChangeState 0x823919B0 posts AddEvent(&rec, 0xB0, 4) with meAvailable 1).
struct GuiEventDirtyTrickAvailable : public CgsGui::GuiEvent<176>
{
    enum EAvailable                     // :1500
    {
        E_AVAILABLE_TRUE  = 0,
        E_AVAILABLE_FALSE = 1
    };

    EAvailable meAvailable;             // :1506
};
CGS_STATIC_ASSERT((sizeof(GuiEventDirtyTrickAvailable) == 4), "X360 AddGuiEvent size 4 (id 176)");

// DWARF :2204..:2206 -- the dirty-trick countdown (PS3 GuiEvent<232>; X360 id 235:
// PaybackManager::RemoveCountdown / UpdateCountdown post AddEvent(&rec, 0xEB, 4)).
struct GuiEventUpdateDirtyTrickCountdown : public CgsGui::GuiEvent<235>
{
    f32 mrSecsRemaining;                // :2206
};
CGS_STATIC_ASSERT((sizeof(GuiEventUpdateDirtyTrickCountdown) == 4), "X360 AddGuiEvent size 4 (id 235)");

// DWARF :3812/:3828 (PS3 GuiEvent<479/480>; X360 ids 484/485, records 16 bytes).
// HandleTookLead/HandleTookLast read the index @+0x08 (bounds < 8).
class GuiTookLeadEvent
{
public:
    CgsID               mOfflineRivalCarID;        // +0x00
    EActiveRaceCarIndex meLeadActiveRaceCarIndex;  // +0x08

    s32 GetEventType() const { return 484; }
};
CGS_STATIC_ASSERT((sizeof(GuiTookLeadEvent) == 16), "X360 AddGuiEvent size 16 (id 484)");

class GuiTookLastEvent
{
public:
    CgsID               mOfflineRivalCarID;        // +0x00
    EActiveRaceCarIndex meLastActiveRaceCarIndex;  // +0x08

    s32 GetEventType() const { return 485; }
};
CGS_STATIC_ASSERT((sizeof(GuiTookLastEvent) == 16), "X360 AddGuiEvent size 16 (id 485)");

// DWARF :3875 / :3892 (PS3 GuiEvent<366> / <367>; X360 ids 371 / 372, records 8 bytes: `li r6, 8`
// ahead of `li r5, 0x173` @0x823D9E4C in AddGuiEvent<GuiOvertakeEvent> @0x823D9DB0, and the same
// pair in AddGuiEvent<GuiFinishRaceEvent> @0x823D9E68). Their one producer is
// BrnGameModule::TranslateGuiInterfaceToGuiEvents @0x823E1D90, which re-orders the game-state
// interface records into these: overtake {u8 position @+0, slot @+4} -> `lwz` slot / `stw` @+0,
// `lbz` position / `stb` @+4 (0x823E2040..0x823E204C); finish {type @+0, slot @+4} -> slot @+0,
// type @+4 (0x823E20F8..0x823E2104). No console GUI consumer reads either record: 371 / 372 fall
// to the default arm of every GUI switch whose range covers them (GuiCache::RecEvent,
// HudMessageAnalyzer::Update, CustomRendererManager::RecvEvent, InGame::Update, GuiModule::Update)
// -- HudMessageAnalyzer::HandleOvertake / HandleFinishRace are DWARF-only. (Upgraded from the
// BrnGuiDemangledEventTypes.h u8[8] placeholders, removed there.)
class GuiOvertakeEvent
{
public:
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00  DWARF :3878
    u8                  muNewPosition;          // +0x04  DWARF :3879 (1-based race place)

    s32 GetEventType() const { return 371; }
};
CGS_STATIC_ASSERT((sizeof(GuiOvertakeEvent) == 8), "X360 AddGuiEvent size 8 (id 371)");
CGS_STATIC_ASSERT((offsetof(GuiOvertakeEvent, muNewPosition) == 0x04),
              "X360 position byte @+4 (stb @0x823E2044)");

class GuiFinishRaceEvent
{
public:
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00  DWARF :3895
    EFinishType         meFinishType;           // +0x04  DWARF :3896

    s32 GetEventType() const { return 372; }
};
CGS_STATIC_ASSERT((sizeof(GuiFinishRaceEvent) == 8), "X360 AddGuiEvent size 8 (id 372)");
CGS_STATIC_ASSERT((offsetof(GuiFinishRaceEvent, meFinishType) == 0x04),
              "X360 finish type @+4 (stw @0x823E20FC)");

// DWARF :3908 (PS3 GuiEvent<370>; X360 id 375, record 16 bytes). The analyzer parks a
// copy in mTrophyCarUnlockedEvent (Update id-375 case copies the 2 qwords) and
// HandleTrophyCarUnlocked prints mTrophyCarID.
class GuiEventTrophyCarUnlock
{
public:
    // DWARF type BrnProgression::TrophyUnlockData::UnlockType -- raw s32 here (the
    // trophy-progression home is not yet committed; the analyzer only forwards it).
    s32   meUnlockType;    // +0x00
    CgsID mTrophyCarID;    // +0x08

    s32 GetEventType() const { return 375; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventTrophyCarUnlock) == 16), "X360 AddGuiEvent size 16 (id 375)");

// DWARF :4323/:4353 (PS3 GuiEvent<477/481>; X360 ids 482/486, records 16 bytes). Both
// carry a rival car id qword and the race-car index @+0x08 the analyzer gamer-tags.
class GuiNetworkPlayerCrashingEvent
{
public:
    CgsID               mRivalCarID;                         // +0x00
    EActiveRaceCarIndex meNetworkPlayerActiveRaceCarIndex;   // +0x08

    s32 GetEventType() const { return 482; }
};
CGS_STATIC_ASSERT((sizeof(GuiNetworkPlayerCrashingEvent) == 16), "X360 AddGuiEvent size 16 (id 482)");

class GuiNetworkPlayerOnTailEvent
{
public:
    CgsID               mOfflineRivalCarID;          // +0x00
    EActiveRaceCarIndex meOnTailActiveRaceCarIndex;  // +0x08

    s32 GetEventType() const { return 486; }
};
CGS_STATIC_ASSERT((sizeof(GuiNetworkPlayerOnTailEvent) == 16), "X360 AddGuiEvent size 16 (id 486)");

// DWARF :4461 (PS3 GuiEvent<148>; X360 id 150, record 16 bytes). HandleJoinedEvent
// prints the joining rival's id.
class GuiEventCarJoinedEvent
{
public:
    CgsID mJoiningRivalID;   // +0x00
    bool  mbDoCamera;        // +0x08

    s32 GetEventType() const { return 150; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventCarJoinedEvent) == 16), "X360 AddGuiEvent size 16 (id 150)");

// DWARF :1542 typedef GuiEventCarEliminatedFromEvent = GuiEvent<149> (payload-less on
// PS3). ARTIST X360 id 151 is a one-byte event, but neither GuiCache::RecEvent nor
// HudMessageAnalyzer::HandleEliminatedEvent reads its byte: the cache decrements
// miOpponentsInEvent and the handler formats that count. Preserve a one-byte raw tag without
// assigning an unattested payload meaning.
typedef CgsGui::GuiEvent<151> GuiEventCarEliminatedFromEvent;
CGS_STATIC_ASSERT((sizeof(GuiEventCarEliminatedFromEvent) == 1), "ARTIST GUI151 is a one-byte tag");

// DWARF :4528 (PS3 GuiEvent<217>; X360 id 219, record 8 bytes). "All collectibles of
// this stunt family in this county are done" -- HandleStuntsComplete @0x8251F6E8 fires
// "StntAllDone" with KAPC_COLLECTABLE_COMPLETION_STRINGID[meStuntElementType] (< 3) and
// KAPC_COUNTY_STRINGID[meCounty] (< 5).
class GuiEventStuntAreaComplete
{
public:
    StuntType         meStuntElementType;   // +0x00 (DWARF :2090)
    BrnWorld::ECounty meCounty;             // +0x04 (DWARF :2091)

    s32 GetEventType() const { return 219; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventStuntAreaComplete) == 8), "X360 AddGuiEvent size 8 (id 219)");

// ===================================================================================
// [gateui] The rest of the stunt-collectible HUD family. These four payloads used to be
// opaque shells in BrnGuiDemangledEventTypes.h (the auto-derived table read a 12-byte
// record as "GuiEvent header only, no payload", and a 4-byte one as an anonymous byte
// blob). They are NOT header-only: their consumers read named words straight off the
// queued record, so the record IS the payload -- the same correction the committed
// GuiEventStuntAreaComplete / GuiEventProgressionProfileData entries carry.
//
// PS3-DWARF -> X360 id drift in this family is +2 (StuntInfo 215->217, BoostBar 216->218,
// AreaComplete 217->219, AllComplete 218->220); the sign-smash event drifts +5
// (395->400). Every (id,size) pair below is the X360 AddGuiEvent instantiation's two
// literals, read from the asm:
//   AddGuiEvent<GuiEventStuntInfo>          @0x823D3B38 -> AddEvent(q, ev, 217, 12)
//   AddGuiEvent<GuiEventBoostBarStuntInfo>  @0x823D3A80 -> AddEvent(q, ev, 218, 12)
//   AddGuiEvent<GuiEventStuntAllComplete>   @0x823D3CA8 -> AddEvent(q, ev, 220,  4)
//   AddGuiEvent<GuiHUDMessageSignSmashed>   @0x823D9960 -> AddEvent(q, ev, 400,  4)
// ===================================================================================

// DWARF :4515 (PS3 GuiEvent<215>; X360 id 217, record 12 bytes). "Billboards Smashed
// 12/45" -- the running collectible tally for ONE stunt family. HandleStuntInfo
// @0x8251F650 reads the three words at +0x00/+0x04/+0x08 in this order (`lwz r6,0(r31)`
// current, `lwz r6,4(r31)` total, `lwz r8,8(r31)` the type it scales by 8 to index the
// 3-entry CgsID message-name table KA_STUNT_INFO_MESSAGES).
class GuiEventStuntInfo
{
public:
    s32       miCurrentCount;   // +0x00 (DWARF :2081)
    s32       miTotalCount;     // +0x04 (DWARF :2082)
    StuntType meStuntType;      // +0x08 (DWARF :2083)

    s32 GetEventType() const { return 217; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventStuntInfo) == 12), "X360 AddGuiEvent size 12 (id 217)");

// DWARF :4502 (PS3 GuiEvent<216>; X360 id 218, record 12 bytes). The IDENTICAL payload,
// posted instead of 217 by the game-action-58 translation when the current game mode
// wants the boost-bar-anchored presentation. It has no HudMessageAnalyzer::Update arm on
// the X360 (only 217 dispatches to HandleStuntInfo) -- its consumer is the HUD boost-bar
// component -- so it is a distinct type with its own id, not an alias.
class GuiEventBoostBarStuntInfo
{
public:
    s32       miCurrentCount;   // +0x00 (DWARF :2071)
    s32       miTotalCount;     // +0x04 (DWARF :2072)
    StuntType meStuntType;      // +0x08 (DWARF :2073)

    s32 GetEventType() const { return 218; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventBoostBarStuntInfo) == 12), "X360 AddGuiEvent size 12 (id 218)");

// DWARF :4538 (PS3 GuiEvent<218>; X360 id 220, record 4 bytes). "Every collectible of
// this family is done, city-wide" -- HandleStuntsComplete @0x8251F7E8 bound-asserts the
// single word (`lwz r11,0(r31)`; `cmpwi r11,3`) and fires "StntAllDone" with the family
// completion string id and the literal "PARADISE_CITY".
class GuiEventStuntAllComplete
{
public:
    StuntType meStuntElementType;   // +0x00 (DWARF :2097)

    s32 GetEventType() const { return 220; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventStuntAllComplete) == 4), "X360 AddGuiEvent size 4 (id 220)");

// DWARF :6194 (PS3 GuiEvent<395>; X360 id 400, record 4 bytes). The CRASH-MODE OVERHEAD
// SIGN score popup -- NOT a billboard/smash-gate event. Its only producer is
// BrnGame::BrnGameModule::TranslateShowtimeActionToGuiEvent @0x823E1988 case 128
// (E_ACTION_OVERHEAD_SIGN_HIT), whose whole translate call is gated on game mode 2/16;
// the feeder is PropEntityIO's mHitOverheadSignQueue -> CrashModeScoring::
// DealWithHitOverheadSign @0x82312928. HandleSignSmashMessage @0x8251BF40 fires
// "ShowSignHit" with the single word as an INT param on display string 2.
class GuiHUDMessageSignSmashed
{
public:
    s32 miPointsAwarded;   // +0x00 (DWARF :5358)

    s32 GetEventType() const { return 400; }
};
CGS_STATIC_ASSERT((sizeof(GuiHUDMessageSignSmashed) == 4), "X360 AddGuiEvent size 4 (id 400)");

// [gateui] The three crash-mode HUD-popup payloads that sat next to GuiHUDMessageSignSmashed
// as opaque byte blobs. Same recovery, same evidence shape (DWARF fields + the X360
// AddGuiEvent (id,size) literals + the handler's own loads).

// DWARF :6170 (PS3 GuiEvent<425>; X360 id 430, record 8 bytes -- AddGuiEvent @0x823D5B90).
// HandleComboPerformed @0x8251BE40 branches on the BYTE at +0x04 to pick "StuntCmbBst" vs
// "StuntCmb" and appends the word at +0x00 as an INT param of display string 1.
class GuiHUDMessageComboPerformed
{
public:
    s32  miScore;       // +0x00 (DWARF :5315)
    bool mbBestScore;   // +0x04 (DWARF :5316)

    s32 GetEventType() const { return 430; }
};
CGS_STATIC_ASSERT((sizeof(GuiHUDMessageComboPerformed) == 8), "X360 AddGuiEvent size 8 (id 430)");

// DWARF :6199 (PS3 GuiEvent<396>; X360 id 401, record 4 bytes -- AddGuiEvent @0x823D9738).
// HandleCrushComboMessage @0x8251BFA8 fires "ShowCombo" with the count as an INT param.
class GuiHUDMessageCrushCombo
{
public:
    s32 miCrushComboCount;   // +0x00 (DWARF :5372)

    s32 GetEventType() const { return 401; }
};
CGS_STATIC_ASSERT((sizeof(GuiHUDMessageCrushCombo) == 4), "X360 AddGuiEvent size 4 (id 401)");

// DWARF :5343/:5344 (PS3 GuiEvent<394>; X360 id 399, record 8 bytes -- AddGuiEvent
// @0x823D97F0). HandleShowtimeMultiplierMessage @0x8251BEC0 compares the NEW multiplier
// (+0x00) against the analyzer's miLastSignMultiplier latch and, when it changed, fires
// "ShowSmash" with the EARNED value (+0x04) as an INT param before re-latching.
class GuiHUDMessageShowtimeMultiplier
{
public:
    s32 miNewMultiplier;      // +0x00 (DWARF :5343)
    s32 miMultiplierEarned;   // +0x04 (DWARF :5344)

    s32 GetEventType() const { return 399; }
};
CGS_STATIC_ASSERT((sizeof(GuiHUDMessageShowtimeMultiplier) == 8), "X360 AddGuiEvent size 8 (id 399)");

// [gateui] DWARF :6126/:6136 (PS3 GuiEvent<443/444>; X360 ids 448/449, records 8 bytes --
// AddGuiEvent @0x823D4D30 / @0x823D4DE8). The online road-rage "leader is N miles/km from
// the finish" chatter. Both handlers (@0x8251C270 / @0x8251C318) resolve the car index to
// an online name, then append the metre distance converted in the handler itself
// (x0.0006213712 for miles, x0.001 for km) -- the record always carries METRES.
class GuiLeaderPassedMileBoundaryEvent
{
public:
    EActiveRaceCarIndex meActiveRaceCarIndex;        // +0x00 (DWARF :5251)
    f32                 mfDistanceToFinishInMetres;  // +0x04 (DWARF :5252)

    s32 GetEventType() const { return 448; }
};
CGS_STATIC_ASSERT((sizeof(GuiLeaderPassedMileBoundaryEvent) == 8), "X360 AddGuiEvent size 8 (id 448)");

class GuiLeaderPassedKMBoundaryEvent
{
public:
    EActiveRaceCarIndex meActiveRaceCarIndex;        // +0x00 (DWARF :5263)
    f32                 mfDistanceToFinishInMetres;  // +0x04 (DWARF :5264)

    s32 GetEventType() const { return 449; }
};
CGS_STATIC_ASSERT((sizeof(GuiLeaderPassedKMBoundaryEvent) == 8), "X360 AddGuiEvent size 8 (id 449)");

// DWARF :4795 (PS3 GuiEvent<314>; X360 id 316, record 8 bytes). The special-event car
// the burning route could not start with.
class GuiEventFailedToStartEvent
{
public:
    CgsID mSpecialCarID;   // +0x00 (DWARF :2539)

    s32 GetEventType() const { return 316; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventFailedToStartEvent) == 8), "X360 AddGuiEvent size 8 (id 316)");

// DWARF :4846/:4853 (PS3 GuiEvent<274/275>; X360 ids 276/277, records 4/24 bytes).
// RoadRulesRecvData::NetworkPlayerID is a typedef of s32 (-1 == no player).
class GuiEventNetworkPlayerJoinedLobby
{
public:
    s32 mNetworkPlayerID;   // +0x00 (DWARF :2959)

    s32 GetEventType() const { return 276; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventNetworkPlayerJoinedLobby) == 4), "X360 AddGuiEvent size 4 (id 276)");

class GuiEventNetworkPlayerLeftLobby
{
public:
    s32                    mNetworkPlayerID;        // +0x00 (DWARF :2973)
    CgsNetwork::PlayerName mPlayerName;             // +0x04 (DWARF :2974; 16-byte name)
    bool                   mbIsLocalPlayerInGame;   // +0x14 (DWARF :2975)

    s32 GetEventType() const { return 277; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventNetworkPlayerLeftLobby) == 24), "X360 AddGuiEvent size 24 (id 277)");

// DWARF :5422 (PS3 GuiEvent<265>; X360 id 267, record 8 bytes). DWARF declares the two
// fields private behind get/setters; the two setters are bodied in BrnGuiEventTypeDefs.cpp
// and the analyzer reads via GetNetworkPlayerID.
class GuiNetworkRemotePlayerDisconnectEvent
{
public:
public:
    void                SetActiveRaceCarIndex(EActiveRaceCarIndex leIndex);   // DWARF :5426
    EActiveRaceCarIndex GetActiveRaceCarIndex() const                          // DWARF :5429 (X360 inlines the read)
    { return meActiveRaceCarIndex; }
    void SetNetworkPlayerID(s32 liPlayerID);                                   // DWARF :5433
    s32  GetNetworkPlayerID() const                                            // DWARF :5436 (X360 inlines the read @+0x04)
    { return mPlayerID; }

    s32 GetEventType() const { return 267; }

private:
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00 (DWARF :5439)
    s32                 mPlayerID;              // +0x04 (DWARF :5440)
};
CGS_STATIC_ASSERT((sizeof(GuiNetworkRemotePlayerDisconnectEvent) == 8), "X360 AddGuiEvent size 8 (id 267)");

// DWARF :6066/:6079 (PS3 GuiEvent<434/435>; X360 ids 439/440, records 24/16 bytes).
class GuiRivalryStatusChange
{
public:
    // DWARF :3620.
    enum ERivalryLevels
    {
        E_RIVAL_LEVEL_NEW     = 0,
        E_RIVAL_LEVEL_RIVAL   = 1,
        E_RIVAL_LEVEL_TARGET  = 2,
        E_RIVAL_LEVEL_WRECKED = 3,
        E_RIVAL_LEVEL_COUNT   = 4,
    };

    CgsID          mRivalID;      // +0x00 (DWARF :5125)
    CgsID          mCarID;        // +0x08 (DWARF :5126; HandleRivalryChangeEvent prints it)
    ERivalryLevels meNewStatus;   // +0x10 (DWARF :5127; the handler's switch operand)

    s32 GetEventType() const { return 439; }
};
CGS_STATIC_ASSERT((sizeof(GuiRivalryStatusChange) == 24), "X360 AddGuiEvent size 24 (id 439)");

class GuiRivalIsFleeing
{
public:
    CgsID mRivalID;   // +0x00 (DWARF :5138)
    CgsID mCarID;     // +0x08 (DWARF :5139)

    s32 GetEventType() const { return 440; }
};
CGS_STATIC_ASSERT((sizeof(GuiRivalIsFleeing) == 16), "X360 AddGuiEvent size 16 (id 440)");

// DWARF :6146 (PS3 GuiEvent<448>; X360 id 453, record 4 bytes).
class GuiTraitorousTakedownEvent
{
public:
    EActiveRaceCarIndex meAggActiveRaceCarIndex;   // +0x00 (DWARF :5275)

    s32 GetEventType() const { return 453; }
};
CGS_STATIC_ASSERT((sizeof(GuiTraitorousTakedownEvent) == 4), "X360 AddGuiEvent size 4 (id 453)");

// DWARF :6163 (PS3 GuiEvent<424>; X360 id 429, record 24 bytes). The stunt snapshot the
// scoring system publishes; the analyzer keys skill messages off the flag masks and the
// spin/roll counters. ARTIST copies six dwords from the scorer's StuntInfo; DecFIGS names only
// the first five words. The final four bytes remain opaque in StuntInfo. HandleStuntPerformed
// @0x8251B608 reads their halfwords at +0x14/+0x16, but their source names remain unresolved.
class GuiHUDMessageStuntPerformed
{
public:
    BrnGameState::StuntInfo mStuntInfo;        // +0x00..+0x17 (DWARF prefix + X360 tail)

    s32 GetEventType() const { return 429; }
};
CGS_STATIC_ASSERT((sizeof(GuiHUDMessageStuntPerformed) == 24), "X360 AddGuiEvent size 24 (id 429)");

// DWARF :6208 (PS3 GuiEvent<147>; X360 id 149 = Update dispatch 64+85; no producer
// AddGuiEvent literal). Field names verbatim from the X360 assert strings
// ("strlen(lpEvent->mTitle) < sizeof(lpEvent->mTitle)", cpp:2252/2253).
struct GuiGenericHUDMessage
{
    char mTitle[64];      // +0x00 (DWARF :5386)
    char mSubtitle[64];   // +0x40 (DWARF :5387)

    s32 GetEventType() const { return 149; }
};

// DWARF :6228 (PS3 GuiEvent<440>; X360 id 445, record 4 bytes).
class GuiOnlineTeamChangeEvent
{
public:
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00 (DWARF :5413)

    s32 GetEventType() const { return 445; }
};
CGS_STATIC_ASSERT((sizeof(GuiOnlineTeamChangeEvent) == 4), "X360 AddGuiEvent size 4 (id 445)");

// (GuiEventPlayerWrecked -- DWARF :3856, payload-less -- KEEPS its
// BrnGuiDemangledEventTypes.h placeholder, id 548 size 1: HandleWreckedEvent reads no
// payload field, so the opaque 1-byte record is already the faithful shape.)

// DWARF :2017 (PS3 GuiEvent<392>; X360 id 397, record 16 bytes). HandleShowtimeModeSwitch
// @0x8251F240 resolves mNetworkPlayerID to a name, keys off meActiveRaceCarIndex vs the
// local player and fires only when mbEnteringShowtime is set.
class GuiShowtimeModeSwitch
{
public:
    s32                 mNetworkPlayerID;       // +0x00 (DWARF :6393)
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x04 (DWARF :6394)
    s32                 miFinalShowtimeScore;   // +0x08 (DWARF :6395)
    bool                mbEnteringShowtime;     // +0x0C (DWARF :6396)

    s32 GetEventType() const { return 397; }
};
CGS_STATIC_ASSERT((sizeof(GuiShowtimeModeSwitch) == 16), "X360 AddGuiEvent size 16 (id 397)");

// Debug info  (reference GuiEvent<393>; console id 398, record 1 byte). ProcessGameEvents' case-51 arm
// copies the bounce-prompt byte into it; RaceMainHudState keeps it as mbBounceBoostPromptNeeded.
struct GuiShowtimeBouncePrompt
{
    bool mbPromptNeeded;   // +0x00 (debug info)

    s32 GetEventType() const { return 398; }
};
CGS_STATIC_ASSERT((sizeof(GuiShowtimeBouncePrompt) == 1), "AddGuiEvent size 1 (id 398)");

// DWARF :6659 (PS3 GuiEvent<563>; X360 id 578, record 24 bytes). HandleChallengeEnded
// @0x824F33E0 switches on meChallengeStatus (1/2/3/6 park a copy in mChallengedEndedData;
// 4 is ignored; anything else asserts "Unknown Challenge Status") and copies the whole
// 24-byte record.
class GuiChallengeEndEvent
{
public:
    CgsID                         mChallengeID;                  // +0x00 (DWARF :6609)
    BrnGameState::EChallengeStatus meChallengeStatus;            // +0x08 (DWARF :6610)
    s32                           miNumChallengesComplete;       // +0x0C (DWARF :6611)
    s32                           miTotalNumChallenges;          // +0x10 (DWARF :6612)
    bool                          mbAbortingToStartNewChallenge; // +0x14 (DWARF :6613)

    s32 GetEventType() const { return 578; }
};
CGS_STATIC_ASSERT((sizeof(GuiChallengeEndEvent) == 24), "X360 AddGuiEvent size 24 (id 578)");

// DWARF :6617 / :6621 -- the profile task's empty start/finish events (GuiEvent<67> / <68>;
// ARTIST ProfileManager's inlined StartTask queues id 67 with size 1 and writes no payload,
// 0x82513AD4..0x82513AF4).
struct GuiSaveLoadOperationStarted : public CgsGui::GuiEvent<67>
{
};

struct GuiSaveLoadOperationCompleted : public CgsGui::GuiEvent<68>
{
};

// The profile load / autosave completion payloads ProfileManager::ReportTaskCompleted queues. DWARF
// BrnGuiEventTypeDefs.h:3412 / :3426 / :3512 / :3527 (PS3 ids 347 / 348 / 352 / 355; the X360 AddEvent immediates
// are +5: 352 / 353 / 357 / 360, ARTIST 0x82513F9C / 0x82513FE8 / 0x82514108 / 0x82514108). Members and sizes
// from DWARF (a pointer each; the image-record array of three, KI_MAX_IMAGE_FILES_PER_OPERATION).
struct GuiEventProgressionProfileLoaded : public CgsGui::GuiEvent<352>
{
    BrnProgression::Profile* mpProgressionProfile;                                      // h:3414
};

struct GuiEventLiveRevengeProfileLoaded : public CgsGui::GuiEvent<353>
{
    BrnNetwork::LiveRevengeProfile* mpLiveRevengeProfile;                               // h:3428
};

struct GuiEventAutosaveCompleted : public CgsGui::GuiEvent<357>
{
    s32 miNumberOfImageFiles;                                                           // h:3514
    CgsGui::ImageFileInfo mImageFileInfo[CgsGui::KI_MAX_IMAGE_FILES_PER_OPERATION];     // h:3515
};

struct GuiEventImageFilesLoaded : public CgsGui::GuiEvent<360>
{
    CgsGui::ImageFileInfo mImageFileInfo[CgsGui::KI_MAX_IMAGE_FILES_PER_OPERATION];     // h:3529
};

// DWARF BrnGuiEventTypeDefs.h:4108 `GuiEventControllerSettings : GuiEvent<467>` and :4124 `GuiEventGameOptionsSettings :
// GuiEvent<468>` (X360 ids 472 / 473, ARTIST 0x825111D8 / 0x82511204): bool members, copied byte for byte by
// OptionsDataProfile::NotifyOtherModulesLoadComplete (0x825111D0..0x82511214, `lbz ; stb` with no normalisation).
// GuiEventControllerSettings was the raw u8[3] mirror in BrnGuiDemangledEventTypes.h.
struct GuiEventControllerSettings : public CgsGui::GuiEvent<472>
{
    bool mbSixAxisShowtime;                                                             // h:4111
    bool mbSixAxisSteering;                                                             // h:4112
    bool mbForceFeedback;                                                               // h:4113
};

struct GuiEventGameOptionsSettings : public CgsGui::GuiEvent<473>
{
    bool mbGameTips;                                                                    // h:4126
};

// DWARF :874 `typedef GuiEvent<90> GuiEndGameEvent` (PS3 id); X360 id 89: ProfileManager::
// BootupResult queues it as an empty record of size 1 (0x82511000..0x82511010).
typedef CgsGui::GuiEvent<89> GuiEndGameEvent;

// DWARF :4198 (PS3 GuiEvent<333>; X360 id 337, record 48 bytes). X360 FIELD ORDER pinned
// by HandleRoadRuleFailed @0x8251F020: the road id qword LEADS the record (SPrintf'd
// "%llu" from +0x00 -- same X360 mRoadId-first drift as the committed GuiEventRoadRuleEnter),
// the failed rule type is the word @+0x08 (0 == time rule, 1 == showtime/crash rule,
// anything else asserts), the current ruler's name string sits @+0x0C and the two
// ruled-by flags @+0x2C/+0x2D. Member names verbatim from the DWARF.
struct GuiEventRoadRuleFail
{
    CgsID                    mRoadID;                    // +0x00 (X360-pinned head)
    BrnStreetData::ScoreType meRuleType;                 // +0x08
    char                     macCurrentRulerName[32];    // +0x0C
    bool                     mbRoadRuledByLocalPlayer;   // +0x2C
    bool                     mbRoadRuledByAI;            // +0x2D

    s32 GetEventType() const { return 337; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleFail) == 48), "X360 OutputGuiEvent size 48 (id 337)");

// DWARF :4252 (PS3 GuiEvent<338>; X360 id 342, record 48 bytes).
//
// [gateui r3] X360 FIELD ORDER, REORDERED 2026-08-20 -- the DWARF member order (16-byte
// PlayerName FIRST) is PS3-only drift; the X360 record leads with the road id. Two
// independent store-for-store witnesses, both re-derived from the asm:
//   READER   HudMessageAnalyzer::TriggerNewRoadRulesHighScoreMessage @0x8251ED08, with
//            mRoadRuleHighScoreData at analyzer+0x480: `ld r6, 0x480` feeds
//            SPrintf("%llu") from record+0x00; `lwz 0x488` meScoreType; `lwz 0x48C`
//            miNumScoresLost; `lwz 0x490` miNumRoadsNowRuled; `addi r30, r31, 0x494`
//            passes record+0x14 as the STRING (char*) param; `lbz 0x4A4/5/6/7/8` the
//            five bools.
//   PRODUCER TranslateGameActionsToGuiEvents case 281 @0x823EC7C4: `ld r11, 0(r31)` +
//            `std` for the leading qword id, `memcpy(dst+0x14, src+0x14, 0x10)` for the
//            name, the three words at +0x08/+0x0C/+0x10, then `lbz 0x24(r31)` onward.
// sizeof is 48 in BOTH orders, which is exactly why the static_assert below could never
// have caught it. Same mRoadId-first drift the siblings GuiEventRoadRuleFail (:337) and
// GuiEventRoadRuleEnter already carry. This closes this struct's old "the interior X360
// offsets are unverified" FLAG.
// NOTE (not a live corruption before the fix): the only producer/consumer pair in the tree
// is BrnGuiHudMessageAnalyzer_wB_07.cpp's typed struct copy `mRoadRuleHighScoreData =
// *lpEvent;`, so host code was self-consistent whatever the order. Re-verified this round:
// nothing reads this record at raw X360 offsets.
class GuiEventRoadRuleNewHighScore
{
public:
    CgsID                    mRoadId;                    // +0x00  DWARF :1276
    BrnStreetData::ScoreType meScoreType;                // +0x08  DWARF :1277
    s32                      miNumScoresLost;            // +0x0C  DWARF :1278
    s32                      miNumRoadsNowRuled;         // +0x10  DWARF :1279
    CgsNetwork::PlayerName   mPlayerName;                // +0x14  DWARF :1275 (16-byte name)
    bool                     mbIsLocalPlayer;            // +0x24  DWARF :1280
    bool                     mbIsWholeRoadOwned;         // +0x25  DWARF :1281
    bool                     mbWasRulePlayersBefore;     // +0x26  DWARF :1282
    bool                     mbMultipleScores;           // +0x27  DWARF :1283
    bool                     mbOnlineLossButOfflineWin;  // +0x28  DWARF :1284

    s32 GetEventType() const { return 342; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleNewHighScore) == 48), "X360 AddGuiEvent size 48 (id 342)");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleNewHighScore, mRoadId)            == 0x00), "X360 mRoadId @0x00");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleNewHighScore, meScoreType)        == 0x08), "X360 meScoreType @0x08");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleNewHighScore, miNumScoresLost)    == 0x0C), "X360 miNumScoresLost @0x0C");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleNewHighScore, miNumRoadsNowRuled) == 0x10), "X360 miNumRoadsNowRuled @0x10");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleNewHighScore, mPlayerName)        == 0x14), "X360 mPlayerName @0x14");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleNewHighScore, mbIsLocalPlayer)    == 0x24), "X360 mbIsLocalPlayer @0x24");
CGS_STATIC_ASSERT((offsetof(GuiEventRoadRuleNewHighScore, mbOnlineLossButOfflineWin) == 0x28),
              "X360 mbOnlineLossButOfflineWin @0x28");

// ---------------------------------------------------------------------------------------
// GuiEventProgressionProfileData (id 350, X360 record 12 bytes)
//
// The live-progression handoff from the GAME STATE module to the GUI. Recovered end to
// end from BURNOUT_X360_ARTIST.XEX this wave:
//
//   producer   BrnGameState::GameStateModule::PreWorldUpdate @0x823A5EA4 --
//              AddEvent(&{ &this->mProfile (this+48288),
//                          ResourcePtr<ProgressionData> ? its resource : NULL,
//                          byte }, /*game action*/ 193, /*size*/ 12)
//              on the module output buffer's GameActionQueue (VariableEventQueue<13312,16>).
//   transport  BrnGame::BrnGameModule::BridgeGameStateToGui @0x823EE880 ->
//              TranslateGameActionsToGuiEvents @0x823E9CE0, jump-table case 193
//              @0x823EBBA4: `lwz 0(payload)` / `lwz 4(payload)` / `lbz 8(payload)` into a
//              12-byte stack record, then AddGuiEvent<GuiEventProgressionProfileData>
//              @0x823EBBC8 (the ONLY producer of event 350 in the image).
//   consumers  CgsGui::GuiModule::Update case 209 (== id 350; the switch is rebased by
//              141) @0x82528AB4 -> ProfileManager::SetProgressionProfile(payload[0],
//              payload[1]); plus the registered flow states (BrnGui::InGame,
//              BrnGui::Intro, BrnGui::FBurnMainHudState, BrnGui::HudMessageAnalyzer),
//              all of which read the Profile pointer at offset 0.
//
// The X360 record is {u32,u32,u8} padded to 12; the pointers widen to 8 bytes here
// (semantic parity by named members). The trailing flag is the OR the producer computes
// from Profile::muMedalCountFromTheStart >= 4 and two game-state-module words -- the same
// medal-count test ProgressionManager::AreRoadRulesAvailable uses -- so it is named for
// that meaning; no reconstructed consumer reads it yet.
//
// (This type used to sit in BrnGuiDemangledEventTypes.h as an opaque
// `GuiEvent<350>`-derived shell, i.e. the auto-derived table read the attested record
// size 12 as "header only, no payload". That was wrong: the 12 bytes ARE the payload.)
class GuiEventProgressionProfileData
{
public:
    BrnProgression::Profile*               mpProfile;              // +0x00
    const BrnProgression::ProgressionData* mpProgressionData;      // +0x04 (X360) / +0x08 (x64)
    bool                                   mbRoadRulesAvailable;   // +0x08 (X360)

    GuiEventProgressionProfileData()
        : mpProfile(0)
        , mpProgressionData(0)
        , mbRoadRulesAvailable(false)
    {
    }

    s32 GetEventType() const { return 350; }
};

// =========================================================================================
// [gateui r3] TEN MORE HudMessageAnalyzer-consumed payloads, upgraded here from their
// opaque BrnGuiDemangledEventTypes.h placeholders (`u8 maData[8]` / `u8 maPayload[N]` /
// an empty GuiEvent<N> shell). Those placeholders are DELETED in the same change -- there
// is exactly one definition of each name in the program.
//
// MODELLING: plain payload structs, NO CgsGui::GuiEvent<N> base -- the same treatment the
// round-1 upgrades got, and for the same reason: the X360 GuiEvent<N> base is provably
// EMPTY while the host's is 12 bytes, so only a plain struct makes sizeof(T) equal the
// console's baked AddEvent literal. Every consumer reads its fields at record+0, which a
// 12-byte base would displace. Each therefore carries its own
// `s32 GetEventType() const { return <X360 id>; }` -- the member CgsGui::GuiModule::
// AddGuiEvent<T> bakes (CgsGuiModule.h:69) -- plus the house sizeof pin.
//
// LAYOUTS: DecFIGS DWARF (references/DecFIGS/dwarfdump/GameSource/Gui/BrnGuiEventTypeDefs.h
// at the cited lines), each confirmed member-for-member against the X360 consumer's loads.
// SIZES: the `AddEvent(queue, payload, <id>, <size>)` literal pair inside that type's
// AddGuiEvent<T> instantiation. Where NO instantiation exists in the image the size is not
// pinned by a literal and the record is pinned by offsetof instead, never by a guess.
// IDS: X360 wire ids. In this range the X360 id is the PS3-DWARF GuiEvent<N> + 5.
// =========================================================================================

// DWARF :5467 (GuiEvent<399>; X360 id 404). sizeof 8 == the AddEvent literal @0x823D8488.
// HandlePowerParkingResult @0x8251F330 tests meOutcome == E_PPO_SUCCESS(1) / != E_PPO_FAILURE(2)
// and bands miOverallRating by a literal 20.
class GuiPowerParkResult
{
public:
    BrnWorld::EPowerParkOutcome meOutcome;        // +0x00  (lwz 0(a2))
    s32                         miOverallRating;  // +0x04  (lwz 4(a2))

    s32 GetEventType() const { return 404; }
};
CGS_STATIC_ASSERT((sizeof(GuiPowerParkResult) == 8), "X360 AddGuiEvent size 8 (id 404)");

// DWARF :5608 (GuiEvent<414>; X360 id 419). NO AddGuiEvent<T> instantiation exists anywhere
// in the image, so the record SIZE is not pinned by a console literal -- the two consumer
// loads in HandleEventDistanceToFinish @0x8251E550 (`lfs 0(a2)` / `lwz 4(a2)`) are the whole
// attestation and the record is pinned by offsetof below.
struct GuiInEventDistanceToFinish
{
    f32 mfDistanceToFinish;   // +0x00  metres
    s32 miPlayerPosition;     // +0x04  1-based

    s32 GetEventType() const { return 419; }
};
CGS_STATIC_ASSERT((offsetof(GuiInEventDistanceToFinish, mfDistanceToFinish) == 0x00),
              "X360 mfDistanceToFinish @0x00 (lfs 0(a2) @0x8251E5B0)");
CGS_STATIC_ASSERT((offsetof(GuiInEventDistanceToFinish, miPlayerPosition) == 0x04),
              "X360 miPlayerPosition @0x04 (lwz 4(a2) @0x8251E5C8)");

// DWARF :5618 (GuiEvent<415>; X360 id 420). sizeof 24 == the AddEvent literal @0x823D55D0
// (8 + 4 + 4 + 1 rounded to CgsID's 8-byte alignment).
class GuiInEventLeaderSplit
{
public:
    CgsID               mLeadersCarID;               // +0x00
    f32                 mfLeadTime;                  // +0x08  (lfs 8(a2) @0x8251E6E0)
    EActiveRaceCarIndex meLeaderActiveRaceCarIndex;  // +0x0C  (lwz 0xC(a2))
    bool                mbLocalPlayerIsLeading;      // +0x10  (lbz 0x10(a2))

    s32 GetEventType() const { return 420; }
};
CGS_STATIC_ASSERT((sizeof(GuiInEventLeaderSplit) == 24), "X360 AddGuiEvent size 24 (id 420)");
CGS_STATIC_ASSERT((offsetof(GuiInEventLeaderSplit, mfLeadTime) == 0x08), "X360 mfLeadTime @0x08");
CGS_STATIC_ASSERT((offsetof(GuiInEventLeaderSplit, meLeaderActiveRaceCarIndex) == 0x0C),
              "X360 meLeaderActiveRaceCarIndex @0x0C");
CGS_STATIC_ASSERT((offsetof(GuiInEventLeaderSplit, mbLocalPlayerIsLeading) == 0x10),
              "X360 mbLocalPlayerIsLeading @0x10");

// DWARF :5638 / BrnGuiEventTypeDefs.h:4788 (GuiEvent<417>; X360 id 422). sizeof 24 == the AddEvent
// literal in AddGuiEvent<GuiInEventRivalProgress> @0x823D57F8 (`li r6, 0x18 ; li r5, 0x1A6`). Flat
// record: its one producer, TranslateGameActionsToGuiEvents case 248 @0x823EC0A0, copies the action's
// +0x08 / +0x00 qwords and +0x10 word to the same offsets. No console GUI switch reads 422 (it falls
// to the default arm of HudMessageAnalyzer::Update's third table @0x82526BF0 and every other
// covering switch). [FX-FLOW 2026-09-24] Upgraded from the BrnGuiDemangledEventTypes.h
// GuiEvent<422> + u8[12] placeholder, removed there.
class GuiInEventRivalProgress
{
public:
    CgsID               mRivalID;                    // +0x00  DWARF :4790
    CgsID               mLandmarkID;                 // +0x08  DWARF :4791
    EActiveRaceCarIndex meRivalActiveRaceCarIndex;   // +0x10  DWARF :4792

    s32 GetEventType() const { return 422; }
};
CGS_STATIC_ASSERT((sizeof(GuiInEventRivalProgress) == 24), "X360 AddGuiEvent size 24 (id 422)");
CGS_STATIC_ASSERT((offsetof(GuiInEventRivalProgress, mLandmarkID) == 0x08), "X360 mLandmarkID @0x08");
CGS_STATIC_ASSERT((offsetof(GuiInEventRivalProgress, meRivalActiveRaceCarIndex) == 0x10),
              "X360 meRivalActiveRaceCarIndex @0x10");

// DWARF :5690 (GuiEvent<420>; X360 id 425). sizeof 12 == the AddEvent literal @0x823D4B08.
// HandleRaceCheckpointReached @0x8251B350 compares the GLOBAL index (not the active one).
class GuiRaceCheckpointReached
{
public:
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00
    EGlobalRaceCarIndex meGlobalRaceCarIndex;   // +0x04
    s32                 miCheckpointIndex;      // +0x08  0-based

    s32 GetEventType() const { return 425; }
};
CGS_STATIC_ASSERT((sizeof(GuiRaceCheckpointReached) == 12), "X360 AddGuiEvent size 12 (id 425)");

// DWARF :6153 (GuiEvent<449>; X360 id 454). sizeof 8 == the AddEvent literal @0x823D5968.
class GuiBHRCheckpointReachedEvent
{
public:
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00
    s32                 miNumCheckpointsToGo;   // +0x04

    s32 GetEventType() const { return 454; }
};
CGS_STATIC_ASSERT((sizeof(GuiBHRCheckpointReachedEvent) == 8), "X360 AddGuiEvent size 8 (id 454)");

// DWARF :6218 (GuiEvent<450>; X360 id 455). sizeof 8 == the AddEvent literal @0x823D5A20.
class GuiHUDMessageBHRRunnerCrashed
{
public:
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00
    s32                 miNumCrashesToGo;       // +0x04

    s32 GetEventType() const { return 455; }
};
CGS_STATIC_ASSERT((sizeof(GuiHUDMessageBHRRunnerCrashed) == 8), "X360 AddGuiEvent size 8 (id 455)");

// DWARF :5097 (GuiEvent<361>; X360 id 366). sizeof 8 == the AddEvent literal @0x823D3070.
// HandleDriveThrough @0x8251D570 asserts meDriveThroughType < E_DRIVE_THROUGH_TYPE_COUNT and
// selects one of three message tables on mbEffective (lbz 4(a2)).
class GuiDriveThroughEvent
{
public:
    // DWARF :3665 -- the nested enumerator set, verbatim.
    enum DriveThroughType
    {
        E_DRIVE_THROUGH_TYPE_CAR_WASH    = 0,
        E_DRIVE_THROUGH_TYPE_BODY_SHOP   = 1,
        E_DRIVE_THROUGH_TYPE_PAINT_SHOP  = 2,
        E_DRIVE_THROUGH_TYPE_GAS_STATION = 3,
        E_DRIVE_THROUGH_TYPE_AUTO_PARTS  = 4,
        E_DRIVE_THROUGH_TYPE_FAILED      = 5,
        E_DRIVE_THROUGH_TYPE_COUNT       = 6,
    };

    DriveThroughType meDriveThroughType;   // +0x00  DWARF :3680
    bool             mbEffective;          // +0x04  DWARF :3681

    s32 GetEventType() const { return 366; }
};
CGS_STATIC_ASSERT((sizeof(GuiDriveThroughEvent) == 8), "X360 AddGuiEvent size 8 (id 366)");

// DWARF :5651 (GuiEvent<418>; X360 id 423). sizeof 8 == the AddEvent literal @0x823D5740.
// HandleEventFinisher @0x824F2FB0 fires only for miFinishPosition == 1.
class GuiInEventFinisher
{
public:
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00  DWARF :4803
    s32                 miFinishPosition;       // +0x04  DWARF :4804  (1-based)

    s32 GetEventType() const { return 423; }
};
CGS_STATIC_ASSERT((sizeof(GuiInEventFinisher) == 8), "X360 AddGuiEvent size 8 (id 423)");

// DWARF :5315 (GuiEvent<478>; X360 id 483 -- the case the committed fan-out dispatches,
// BrnGuiHudMessageAnalyzer_wB_12.cpp :: Update). This type had NO definition anywhere in the
// tree, only the forward declaration at BrnGuiHudMessageAnalyzer.h:74. Like
// GuiInEventDistanceToFinish it has NO AddGuiEvent<T> instantiation in the image, so the
// size is not pinned by a literal; the two consumer loads in HandleNetworkBattling
// @0x8251CDC0 (`lwz 0(a2)` / `lwz 4(a2)`, each range-asserted against [0, 8)) are the
// attestation and the record is pinned by offsetof.
struct GuiNetworkPlayerBattlingEvent
{
    EActiveRaceCarIndex meAggressorActiveRaceCarIndex;   // +0x00  DWARF :4340
    EActiveRaceCarIndex meVictimActiveRaceCarIndex;      // +0x04  DWARF :4341

    s32 GetEventType() const { return 483; }
};
CGS_STATIC_ASSERT((offsetof(GuiNetworkPlayerBattlingEvent, meAggressorActiveRaceCarIndex) == 0x00),
              "X360 aggressor index @0x00 (lwz 0(a2) @0x8251D004)");
CGS_STATIC_ASSERT((offsetof(GuiNetworkPlayerBattlingEvent, meVictimActiveRaceCarIndex) == 0x04),
              "X360 victim index @0x04 (lwz 4(a2) @0x8251D034)");

// -----------------------------------------------------------------------------------------
// DWARF :4566 (GuiEvent<204>; X360 id 206). sizeof 28 == the AddEvent literal @0x823DA510.
//
// X360 FIELD ORDER (binary authoritative; the PS3 DWARF lists the nine leading bools first,
// the X360 record leads with the scalars). Pinned STORE FOR STORE by the sole producer,
// BrnGame::BrnGameModule::BridgeWorldVehicleDataToGui @0x823E5768 (@0x823E5AFC..0x823E5B70),
// which copies the world's 36-byte BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo
// (BrnRaceCarEntityModuleOutputInterface.h:72, itself X360-attested) field by field:
//
//   dst+0x00 <- src+0x0C muNumChained        dst+0x10 <- src+0x1C mbBoostIsFull
//   dst+0x04 <- src+0x10 mfBoostAmount       dst+0x11 <- src+0x00 mbIsBoosting
//   dst+0x08 <- src+0x14 mfMaxBoost          dst+0x12 <- src+0x01 mbIsInAir
//   dst+0x0C <- src+0x20 meBoostType         dst+0x13 <- src+0x02 mbIsOncoming
//                                            dst+0x14 <- src+0x03 mbIsDrifting
//                                            dst+0x15 <- src+0x04 mbNearMiss
//                                            dst+0x16 <- src+0x05 mbIsBlueMode
//                                            dst+0x17 <- src+0x06 mbWasChainJustCompleted
//                                            dst+0x18 <- src+0x0A mbAllowedToBoost
//                                            dst+0x19 <- src+0x08 mbIsTailgating
//
// Fourteen stores, fourteen DWARF members -- the mapping is exact, not inferred, and it is
// the SECOND witness the round-2 park asked for (the first being HandleChainedBoost's own
// reads of +0x00 / +0x0C / +0x10 / +0x11 / +0x17). `mbIsBlueMode` is the world-side name for
// the slot the GUI DWARF calls `mbIsChainedMode`; the GUI name is used here.
// The producer post-processes two slots in Showtime/Crash mode (game mode 2 or 16,
// @0x823E5B74): mbBoostIsFull is FORCED true and mbAllowedToBoost becomes
// `!CrashModeScoring::HasCrashModeEnded() && mbAllowedToBoost`.
//
// The old model (`GuiEvent<206>` + `u8 maPayload[16]`) was provably wrong: HandleChainedBoost
// reads a live field at record+0x00, which a 12-byte host header would displace.
// -----------------------------------------------------------------------------------------
class GuiEventBoostInfo
{
public:
    u32                  muNumChained;             // +0x00  DWARF :2152
    f32                  mfBoostAmount;            // +0x04  DWARF :2153
    f32                  mfMaxBoost;               // +0x08  DWARF :2154
    BrnWorld::EBoostType meBoostType;              // +0x0C  DWARF :2155
    bool                 mbBoostIsFull;            // +0x10  DWARF :2156
    bool                 mbIsBoosting;             // +0x11  DWARF :2143
    bool                 mbIsInAir;                // +0x12  DWARF :2144
    bool                 mbIsOncoming;             // +0x13  DWARF :2145
    bool                 mbIsDrifting;             // +0x14  DWARF :2146
    bool                 mbNearMiss;               // +0x15  DWARF :2147
    bool                 mbIsChainedMode;          // +0x16  DWARF :2148 (world-side mbIsBlueMode)
    bool                 mbWasChainJustCompleted;  // +0x17  DWARF :2149
    bool                 mbAllowedToBoost;         // +0x18  DWARF :2150
    bool                 mbIsTailgating;           // +0x19  DWARF :2151
    // 2 tail-pad bytes -> the X360 28-byte record

    // Header-inline (DWARF BrnGuiEventTypeDefs.h:2142; the PS3 line table expands it inside BoostBarRenderer::Construct
    // at :2162..:2175, in this order). Both payloads of the renderer are cleared with it (ARTIST 0x8245A9A0 stores
    // the fourteen fields at +132..+157 and +160..+185 with mbAllowedToBoost = true).
    void Construct()
    {
        mbIsBoosting            = false;   // :2162
        mbIsInAir               = false;   // :2163
        mbIsOncoming            = false;   // :2164
        mbIsDrifting            = false;   // :2165
        mbNearMiss              = false;   // :2166
        mbIsChainedMode         = false;   // :2167
        mbWasChainJustCompleted = false;   // :2168
        mbAllowedToBoost        = true;    // :2169
        mbIsTailgating          = false;   // :2170
        muNumChained            = 0;       // :2171
        mfBoostAmount           = 0.0f;    // :2172 (0x82001CC0)
        mfMaxBoost              = 0.0f;    // :2173
        meBoostType             = BrnWorld::E_BOOST_TYPE_DANGER;   // :2174
        mbBoostIsFull           = false;   // :2175
    }

    s32 GetEventType() const { return 206; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventBoostInfo) == 28), "X360 AddGuiEvent size 28 (id 206)");
CGS_STATIC_ASSERT((offsetof(GuiEventBoostInfo, muNumChained)            == 0x00), "X360 muNumChained @0x00");
CGS_STATIC_ASSERT((offsetof(GuiEventBoostInfo, meBoostType)             == 0x0C), "X360 meBoostType @0x0C");
CGS_STATIC_ASSERT((offsetof(GuiEventBoostInfo, mbBoostIsFull)           == 0x10), "X360 mbBoostIsFull @0x10");
CGS_STATIC_ASSERT((offsetof(GuiEventBoostInfo, mbIsBoosting)            == 0x11), "X360 mbIsBoosting @0x11");
CGS_STATIC_ASSERT((offsetof(GuiEventBoostInfo, mbWasChainJustCompleted) == 0x17), "X360 mbWasChainJustCompleted @0x17");
CGS_STATIC_ASSERT((offsetof(GuiEventBoostInfo, mbIsTailgating)          == 0x19), "X360 mbIsTailgating @0x19");


// =========================================================================================
// [E1 event-status wave 2026-08-26] THE EVENT SCORE / TIMER FEED PAYLOADS.
//
// The three records BrnGameModule::BridgeGameStateToGui @0x823EE880 posts to carry an
// event's clock and score. All three used to be opaque `GuiEvent<N> + u8[]` shells in
// BrnGuiDemangledEventTypes.h, i.e. modelled as "12-byte GuiEvent header + payload"; the
// asm proves every one of them is RAW -- each AddGuiEvent<T> instantiation hands AddEvent
// the object AS PASSED, so the queued bytes open at field +0x00. Their (id,size) pairs are
// unchanged, so the explicit instantiations in CgsGuiModule_AddGuiEvent_Inst.cpp still
// match the console constants.
//
// They live HERE rather than in the demangled catalogue because their consumer,
// GuiCache::RecEvent, cannot include that header: BrnGuiOptionsDataProfile.h (which
// BrnGuiCache.cpp needs for the +0xB878 options block) defines its own compile-only
// `BrnGui::GuiEventAudioTraxUpdate` slice, and the two definitions are a hard C2011. This
// is the same migration the header's own top-of-file rule prescribes and that
// GuiEventBoostInfo / GuiEventChangeDistrict / GuiEventBoostBarStuntInfo already took.
// =========================================================================================
// [E1 event-status wave 2026-08-26] RECOVERED (was the opaque `GuiEvent<492> + u8[108]`
// shell). THE RECORD IS RAW: AddGuiEvent<GuiEventCurrentStatus> @0x823D0DF0 ends
//     li r6, 0x78 ; li r5, 0x1EC ; mr r4, r27 ; bl ...AddEvent
// with r27 == the object as passed, so the 120 queued bytes open at +0x00. Size 120 and
// id 492 are unchanged, so the AddGuiEvent<T> instantiation is unaffected.
//
// Producer BrnGameModule::BridgeGameStateToGui @0x823EEB48..0x823EEC20 builds it at
// sp+0x1B0 (var_2450) -- the SAME stack slot the id-239 GuiEventRaceDistanceRemaining
// record was posted from four instructions earlier, which is why only +0x00..+0x37 are
// rewritten here; +0x38.. is the checkpoint-index OUT buffer
// (`addi r4, r1, var_2418` == payload+0x38) that CarCheckpointData::
// GetAllRemainingCheckpointIndexes @0x823C4D50 fills, and its 16-entry bound is that
// function's own `cmpwi r10, 0x10` guard -- 16*4 == 64 == 0x78-0x38 exactly.
//   +0x00/+0x04  <- mTimerStatusInterface.GetGameTimerStatus()->GetTime()
//                   (lwz/lfs 0(r22)/4(r22), r22 == gm+10095388 == that status +0x10)
//   +0x08        <- GetGameTimerStatus()->GetCurrentTimeStep()  (lfs 8(r21) * lfs 4(r21))
//   +0x0C        <- ScoringOutputInterface::maCarScoreData[player].mfDistanceToFinishLive
//                   (`mulli 0x128` + `lfs 0x18`)
//   +0x10        <- ScoringOutputInterface::mfDistanceDrivenInCurrentCar (lfs 0xAA4)
//   +0x14..+0x33 <- OnlineScoringOutputInterface::maePlayerTeam[8] (the 8-word ctr loop
//                   from r7 == onlineScoring+0x60)
//   +0x34        <- the remaining-checkpoint COUNT (0 on every path but the
//                   E_MODE_ONLINE_BURNING_HOME_RUN runner search)
// Consumer GuiCache::RecEvent @0x82510540..0x82510600 (jpt_825101AC case 112 == id 492)
// reads +0x34 -> cache 0x4F9C, +0x38.. as the landmark-tracker source, +0x10 (lfs) ->
// cache 0x13B94 (mfDistanceDriven) and +0x14..+0x33 -> cache 0xB808 (maCurrentPlayerTeam).
// FLAG: the four leading time/distance words have no recovered consumer yet (RecEvent
// does not read them); they are producer-named.
class GuiEventCurrentStatus
{
public:
    CgsSystem::Time mTime;                   // +0x00  DWARF h:2256
    f32 mfTimestep;                          // +0x08  DWARF h:2257
    f32 mfDistanceToFinishLive;              // +0x0C  <- maCarScoreData[player].mfDistanceToFinishLive
    f32 mfDistanceDrivenInCurrentCar;        // +0x10  -> GuiCache::mfDistanceDriven (+0x13B94)
    BrnGameState::GameStateModuleIO::EPlayerTeam maePlayerTeam[8];   // +0x14  -> GuiCache::maCurrentPlayerTeam (+0xB808)
    s32 miNumRemainingCheckpoints;           // +0x34  -> GuiCache +0x4F9C
    s32 maiRemainingCheckpointIndexes[16];   // +0x38  (GetAllRemainingCheckpointIndexes OUT)

    s32 GetEventType() const { return 492; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventCurrentStatus) == 120), "X360 AddGuiEvent size 120 (id 492) @0x823D0DF0");
CGS_STATIC_ASSERT((offsetof(GuiEventCurrentStatus, mfDistanceDrivenInCurrentCar) == 0x10 &&
              offsetof(GuiEventCurrentStatus, maePlayerTeam)                == 0x14 &&
              offsetof(GuiEventCurrentStatus, miNumRemainingCheckpoints)    == 0x34 &&
              offsetof(GuiEventCurrentStatus, maiRemainingCheckpointIndexes) == 0x38),
              "GuiEventCurrentStatus wire drift (RecEvent case 112 @0x82510540/0x825105A0/0x825105B0)");

// =========================================================================================
// ⭐⭐ [event-starts producer wave 2026-08-27] GuiEventUpdateEventStarts (id 203, size 8416)
// -- RECOVERED, and MOVED HERE out of BrnGuiDemangledEventTypes.h for the usual two reasons:
// its consumer is GuiCache::RecEvent (which cannot include that header -- see the note above
// GuiEventCurrentStatus), and the placeholder that stood there was WRONG, not merely opaque.
//
// ⛔ WHAT THE PLACEHOLDER GOT WRONG. It read `GuiEvent<203> + u8 maPayload[8404]`, i.e. "a
// 12-byte GuiEvent header then 8404 bytes of payload" -- the honest default the demangled
// header applies when nothing is known. The asm says otherwise: THERE IS NO HEADER. The one
// producer, BridgeGameStateToGui @0x823EF1B8..0x823EF1DC, does
//     li r5, 0x20E0 ; addi r4, r15, 0x2B0F0 ; addi r3, r1, var_2180 ; bl memcpy
//     addi r4, r1, var_2180 ; bl AddGuiEvent<GuiEventUpdateEventStarts>
// -- it memcpys the OutputBuffer's SetUpAllEventStartsInterface onto a bare stack local and
// hands that local straight to AddGuiEvent, which queues `sizeof(T)` bytes from offset 0
// (@0x823D1394 `li r6, 0x20E0 ; li r5, 0xCB`). So the queued 8416 bytes ARE the interface,
// starting at its first EventStart's position lane. Under the old shape the first 12 of them
// would have been read as a GuiEvent header and the array would have been 12 bytes out --
// silently, since the size literal matched either way.
// The consumer confirms it from the other end: RecEvent's case-203 arm is
// `memcpy(cache + 22160, payload, 8416)` and cache+0x5690 is the FIRST EventStart of the
// cache's own embedded copy (GuiCache.h's maEventStarts[175] + miEventStartsCount @+0x7760).
//
// So the record IS the interface, spelled by name rather than as an opaque span. That also
// makes the 8416 self-proving: SetUpAllEventStartsInterface::_AssertLayout already pins its
// own sizeof at 0x20E0 against the SAME two console literals.
class GuiEventUpdateEventStarts
{
public:
    BrnGameState::GameStateModuleIO::SetUpAllEventStartsInterface mEventStarts;

    s32 GetEventType() const { return 203; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventUpdateEventStarts) == 0x20E0),
              "X360 AddGuiEvent size 8416 (id 203) @0x823D1394 == the bridge memcpy 0x20E0 @0x823EF1C0");

// DWARF BrnGuiEventTypeDefs.h:2783 (id 541 on the PS3 build, 556 on the X360): the game state's
// Array<ProfileEvent,175> of discovered events, queued whole (ARTIST AddGuiEvent<
// GuiEventEventStateResponse> 0x823D85F8 posts sizeof == 1404 == 175 * 8 + the count word). GuiEvent<N>
// is an empty base, so the record is the array alone. GuiCache::RecEvent case 556 assigns it to
// mProfileEventState (ARTIST memcpy of 1404 bytes onto this+0x135DC).
struct GuiEventEventStateResponse : public CgsGui::GuiEvent<556>
{
    CgsContainers::Array<BrnProgression::ProfileEvent, 175> maEvents;   // DWARF :2783
};
CGS_STATIC_ASSERT((sizeof(GuiEventEventStateResponse) == 1404),
              "X360 AddGuiEvent<GuiEventEventStateResponse> posts 1404 bytes (id 556)");

// DWARF BrnGuiEventTypeDefs.h:1064/1065 (GuiEvent<324> on the PS3 build, 326 here). The road-rules mode
// switch the friends list's shortcut menu posts. The DWARF lists mbRoadRulesOn first; ARTIST's
// stores (HandleBranchDPadRightShortcuts 0x82438E54/58) put the mode word at +0 and the bool at
// +4, so the X360 declaration order is meNewMode first (size 8 either way).
struct GuiEventRoadRuleModeRequest : public CgsGui::GuiEvent<326>
{
    BrnStreetData::ScoreType meNewMode;   // +0x00
    bool mbRoadRulesOn;                    // +0x04
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleModeRequest) == 8), "X360 event 326 is {8,326,12}+8");

// DWARF BrnGuiEventTypeDefs.h:5502 (GuiEvent<282> on the PS3 build, 284 here).
struct GuiEventPerformOnlineMainMenuOption : public CgsGui::GuiEvent<284>
{
    enum EMainMenuOptions
    {
        E_MAIN_MENU_OPTIONS_FREEBURN_PLAY_NOW = 0,
        E_MAIN_MENU_OPTIONS_FREEBURN_CUSTOM_MATCH = 1,
        E_MAIN_MENU_OPTIONS_FREEBURN_CREATE = 2,
        E_MAIN_MENU_OPTIONS_IMAGE_GALLERY = 3,
        E_MAIN_MENU_OPTIONS_VIEW_CHALLENGES = 4,
        E_MAIN_MENU_OPTIONS_UNRANKED_PLAY_NOW = 5,
        E_MAIN_MENU_OPTIONS_UNRANKED_CUSTOM_MATCH = 6,
        E_MAIN_MENU_OPTIONS_UNRANKED_CREATE = 7,
        E_MAIN_MENU_OPTIONS_RANKED_PLAY_NOW = 8,
        E_MAIN_MENU_OPTIONS_RANKED_CUSTOM_MATCH = 9,
        E_MAIN_MENU_OPTIONS_RANKED_CREATE = 10,
        E_MAIN_MENU_OPTIONS_SCOREBOARDS = 11,
        E_MAIN_MENU_OPTIONS_NEWS = 12,
        E_MAIN_MENU_OPTIONS_COUNT = 13
    };
    EMainMenuOptions meMainMenuOption;   // DWARF :5502
};
CGS_STATIC_ASSERT((sizeof(GuiEventPerformOnlineMainMenuOption) == 4), "X360 event 284 carries one word");

// DWARF BrnGuiEventTypeDefs.h:5541 (GuiEvent<281> on the PS3 build, 283 here).
struct GuiEventPerformOnlinePauseOption : public CgsGui::GuiEvent<283>
{
    enum EPauseOptions
    {
        E_PAUSE_OPTIONS_LAUNCH = 0,
        E_PAUSE_OPTIONS_CREATE_EVENT = 1,
        E_PAUSE_OPTIONS_CHANGE_TEAMS = 2,
        E_PAUSE_OPTIONS_VIEW_LOBBY = 3,
        E_PAUSE_OPTIONS_LEAVE_GAME = 4,
        E_PAUSE_OPTIONS_VIEW_CHALLENGES = 5,
        E_PAUSE_OPTIONS_VIEW_EVENT = 6,
        E_PAUSE_OPTIONS_CANCEL_EVENT = 7,
        E_PAUSE_OPTIONS_VIEW_MAP = 8,
        E_PAUSE_OPTIONS_CHANGE_SECURITY = 9,
        E_PAUSE_OPTIONS_SECURITY_ALLCOMERS = 10,
        E_PAUSE_OPTIONS_SECURITY_FRIENDS_ONLY = 11,
        E_PAUSE_OPTIONS_SECURITY_INVITE_ONLY = 12,
        E_PAUSE_OPTIONS_SETTINGS = 13,
        E_PAUSE_OPTIONS_COUNT = 14
    };
    EPauseOptions mePauseOption;   // DWARF :5541
};
CGS_STATIC_ASSERT((sizeof(GuiEventPerformOnlinePauseOption) == 4), "X360 event 283 carries one word");

// [E1 event-status wave 2026-08-26] RECOVERED (was the opaque `GuiEvent<424> + u8[8]`
// shell). THE RECORD IS RAW: AddGuiEvent<GuiEventScoreUpdate> @0x823D0EA8 ends
//     li r6, 0x14 ; li r5, 0x1A8 ; mr r4, r27 ; bl ...AddEvent
// with r27 == the object as passed. Size 20 / id 424 unchanged.
//
// Producer BrnGameModule::BridgeGameStateToGui @0x823EEC54..0x823EED6C, built at
// sp+0x50 (var_25B0):
//   +0x00 <- ScoringOutputInterface::meCurrentMedalTarget      (lwz 0xA9C -> stw +0x00)
//   +0x04 <- ::mfModeTimeElapsed                               (lfs 0xA90 -> stfs +0x04)
//            ...OVERWRITTEN in the mode-{3,7,12,14,17} arm (jpt_823EEC98 cases
//            0,4,9,11,14 of `mode - 3`) by ::mfModeTimeRemaining CLAMPED AT ZERO --
//            `lfs f0, 0xA94 ; fsel f0, f0, f0, f31` with f31 == flt_82001CC0, and
//            image.bin @0x82001CC0 == 00 00 00 00 == 0.0f, i.e. (x >= 0) ? x : 0.
//   +0x08 <- ::mfCurrentTargetModeTime                         (lfs 0xA98 -> stfs +0x08)
//   +0x0C <- maCarScoreData[player].mfDistanceToNextCheckpointLive (`mulli 0x128`+`lfs 0x20`)
//   +0x10 <- ::mbTimerActive                                   (lbz 0xAA8 -> stb +0x10)
// Consumer GuiCache::RecEvent @0x825107F4..0x82510878 (jpt_825101AC case 44 == id 424):
//   cache 0x9F28 <- +0x00; and ONLY IF +0x10 != 0, cache 0x9F2C (mfEventTime) <- +0x04
//   and cache 0x9F30 (mfTargetTime) <- +0x08; then +0x0C drives mfDistanceInEvent
//   (0x9F48) unless it equals the sentinel flt_82F27EFC (image.bin: 7F 7F FF FF == FLT_MAX),
//   in which case the cached distance is only raised to 0.0f when it had gone negative.
class GuiEventScoreUpdate
{
public:
    s32  meCurrentMedalTarget;            // +0x00 <- ScoringOutputInterface::meCurrentMedalTarget
    f32  mfModeTime;                      // +0x04 <- ::mfModeTimeElapsed, or max(::mfModeTimeRemaining, 0)
    f32  mfCurrentTargetModeTime;         // +0x08 <- ::mfCurrentTargetModeTime
    f32  mfDistanceToNextCheckpoint;      // +0x0C <- maCarScoreData[player].mfDistanceToNextCheckpointLive
    bool mbTimerActive;                   // +0x10 <- ::mbTimerActive (gates the two time words)
    u8   maPad11[3];                      // +0x11..+0x13 (the console posts 20 bytes)

    s32 GetEventType() const { return 424; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventScoreUpdate) == 20), "X360 AddGuiEvent size 20 (id 424) @0x823D0EA8");
CGS_STATIC_ASSERT((offsetof(GuiEventScoreUpdate, mfModeTime)               == 0x04 &&
              offsetof(GuiEventScoreUpdate, mfDistanceToNextCheckpoint) == 0x0C &&
              offsetof(GuiEventScoreUpdate, mbTimerActive)            == 0x10),
              "GuiEventScoreUpdate wire drift (RecEvent case 44 @0x82510814/0x82510834/0x82510804)");

// [E1 event-status wave 2026-08-26] RECOVERED (was the opaque `GuiEvent<428> + u8[28]`
// shell, which mis-modelled the wire as a 12-byte GuiEvent header plus 28 payload bytes).
// THE RECORD IS RAW: AddGuiEvent<GuiAttackScoreUpdate> @0x823D1188 ends
//     li r6, 0x28 ; li r5, 0x1AC ; mr r4, r27 ; bl VariableEventQueue<32768,16>::AddEvent
// with r27 == the object AS PASSED (no +12), so the 40 queued bytes OPEN with the first
// score word. Size 40 and id 428 are unchanged, so the instantiation is unaffected.
//
// Pinned at BOTH ends, field for field:
//   producer  BrnGameModule::BridgeGameStateToGui @0x823EEE4C..0x823EEEA8 (the
//             mode-{7,9,12,14,17} arm of jpt_823EED94) copies ScoringOutputInterface
//             +0xA64/+0xA68/+0xA6C/+0xA70/+0xA74/+0xA78 -> payload +0x00..+0x14,
//             +0xA84 (lfs) -> +0x18, +0xA7C (ld, the merged maStunts[0] pair) -> +0x1C/+0x20,
//             +0xA88/+0xA89 (lbz) -> +0x24/+0x25.
//   consumer  GuiCache::RecEvent @0x82510960..0x82510A08 (jpt_825101AC case 48 == id 428)
//             reads +0x00/+0x04/+0x08/+0x0C -> cache 0x9FC4/0x9FC8/0x9FCC/0x9FD0,
//             +0x10/+0x14 -> 0xAC64/0xAC68, +0x18 (lfs) -> 0xAC6C,
//             +0x1C/+0x20 -> 0xAC5C/0xAC60, +0x24/+0x25 (lbz) -> 0xAC70/0xAC71.
// The NAMES are the producer's own member names (BrnGameStateSharedIO.h
// ScoringOutputInterface :559-:568) -- every payload word is a straight copy of the
// like-named scoring-output member, and the consumer stores each into the cache slot
// BrnGuiCache.h already carries under that name.
class GuiAttackScoreUpdate
{
public:
    s32  miCurrentScore;             // +0x00  <- ScoringOutputInterface::miCurrentScore
    s32  miTargetScore;              // +0x04  <- ::miTargetScore
    s32  miComboScore;               // +0x08  <- ::miComboScore
    s32  miComboMultiplier;          // +0x0C  <- ::miComboMultiplier
    u32  muCurrentStunts;            // +0x10  <- ::muCurrentStunts
    u32  muAllStunts;                // +0x14  <- ::muAllStunts
    f32  mfComboWarningTimeActive;   // +0x18  <- ::mfComboWarningTimeActive
    BrnGameState::StuntToDisplay maStunts[1];   // +0x1C  DWARF h:4909 (ARTIST 0x823EEEA0 copies the 8-byte record whole)
    bool mbComboWarningActive;       // +0x24  <- ::mbComboWarningActive
    bool mbComboInProgress;          // +0x25  <- ::mbComboInProgress
    u8   maPad26[2];                 // +0x26..+0x27 (the console posts 40 bytes)

    s32 GetEventType() const { return 428; }
};
CGS_STATIC_ASSERT((sizeof(GuiAttackScoreUpdate) == 40), "X360 AddGuiEvent size 40 (id 428) @0x823D1188");

// DWARF BrnGuiEventTypeDefs.h:1665 (X360 id 201, 8 bytes): the drive-thru to hide on the maps.
class GuiEventHideDriveThru
{
public:
    CgsID mDriveThruID;   // +0x00  DWARF h:1667

    s32 GetEventType() const { return 201; }
};
CGS_STATIC_ASSERT((offsetof(GuiAttackScoreUpdate, mfComboWarningTimeActive) == 0x18 &&
              offsetof(GuiAttackScoreUpdate, maStunts)                 == 0x1C &&
              offsetof(GuiAttackScoreUpdate, mbComboWarningActive)     == 0x24),
              "GuiAttackScoreUpdate wire drift (RecEvent case 48 @0x825109E4/0x825109FC/0x825109EC)");

// =========================================================================================
// ⭐⭐⭐ [showtime score wave 2026-08-29] RECOVERED (was the opaque
// `GuiEvent<434> { u8 maPayload[4]; }` shell in BrnGuiDemangledEventTypes.h, which
// mis-modelled the wire as a 12-byte GuiEvent header plus 4 payload bytes).
// THE RECORD IS RAW: AddGuiEvent<GuiCrashScoreUpdate> @0x823D10D0 ends
//     li r6, 0x10 ; li r5, 0x1B2 ; mr r4, r27 ; bl VariableEventQueue<32768,16>::AddEvent
// with r27 == the object AS PASSED (no +12), so the 16 queued bytes OPEN with miCarsCrashed.
// Size 16 and id 434 are unchanged, so the AddGuiEvent<T> instantiation
// (CgsGuiModule_AddGuiEvent_Inst.cpp:77) is unaffected.
//
// ⛔⛔ THE ID IS 434, NOT THE DWARF'S 429 -- AND THAT MATTERS.
// The DecFIGS DWARF spells this `struct GuiCrashScoreUpdate : public GuiEvent<429>`
// (BrnGuiEventTypeDefs.h:4883). It is a PS3-build id. This whole family is shifted by +5 in
// ARTIST, every one of them read off its own instantiation's `li r5`:
//     GuiEventScoreUpdate      DWARF 419 -> X360 424 (0x1A8) @0x823D0EA8
//     GuiRoadRageScoreUpdate   DWARF 421 -> X360 426 (0x1AA) @0x823D0F60
//     GuiAttackScoreUpdate     DWARF 423 -> X360 428 (0x1AC) @0x823D1188
//     GuiPursuitScoreUpdate    DWARF 427 -> X360 432 (0x1B0) @0x823D1018
//     GuiCrashScoreUpdate      DWARF 429 -> X360 434 (0x1B2) @0x823D10D0
// Posting the DWARF id would be a producer no consumer can hear: RecEvent's third
// sub-switch rebases by 0x17C, and 429-380 == 49 sits inside jpt_825101AC's DEFAULT case
// list (cases 41-53), so that arm discards the record without a diagnostic.
//
// Pinned at BOTH ends, field for field:
//   producer  BrnGameModule::BridgeGameStateToGui @0x823EEE18..0x823EEE44 (the mode-{2,16}
//             arm of jpt_823EED94 -- jump-table cases 0 and 14, the table being indexed by
//             mode-2) copies ScoringOutputInterface +0xA54 -> payload +0x00,
//             +0xA5C -> +0x04, +0xA58 -> +0x08 and +0xA60 (lfs) -> +0x0C.
//   consumer  GuiCache::RecEvent @0x82510AA0..0x82510B28 (jpt_825101AC case 54 == id 434)
//             reads +0x00 -> cache 0xA004, +0x04 -> 0xA008, +0x0C (lfs) -> 0xA00C.
// ⚠️ +0x08 (miScoreMultiplier) IS POSTED AND NEVER CONSUMED. The console writes it into the
// record and RecEvent's arm has no store for it -- GuiCache carries no member for it either.
// That is the binary's behaviour; it is transcribed, not "cleaned up".
//
// The NAMES are the DWARF's own (BrnGuiEventTypeDefs.h:4885-4888) and their ORDER matches the
// producer's offsets exactly, which is the independent corroboration that the +5 shift is an
// ID shift and not a different record.
class GuiCrashScoreUpdate
{
public:
    s32 miCarsCrashed;         // +0x00  <- ScoringOutputInterface::miShowtimeCarsCrashed
    s32 miComboMultiplier;     // +0x04  <- ::miShowtimeComboMultiplier
    s32 miScoreMultiplier;     // +0x08  <- ::miShowtimeScoreMultiplier   (posted, unconsumed)
    f32 mfDistanceTravelled;   // +0x0C  <- ::mfShowtimeDistanceTravelled

    s32 GetEventType() const { return 434; }
};
CGS_STATIC_ASSERT((sizeof(GuiCrashScoreUpdate) == 16), "X360 AddGuiEvent size 16 (id 434) @0x823D10D0");
CGS_STATIC_ASSERT((offsetof(GuiCrashScoreUpdate, miComboMultiplier)   == 0x04 &&
              offsetof(GuiCrashScoreUpdate, miScoreMultiplier)   == 0x08 &&
              offsetof(GuiCrashScoreUpdate, mfDistanceTravelled) == 0x0C),
              "GuiCrashScoreUpdate wire drift (RecEvent case 54 @0x82510AF4/0x82510B10/0x82510B18)");

// =========================================================================================
// [road-rage wave 2026-09-02] RECOVERED (was the opaque `{ u8 maData[8]; }` shell in
// BrnGuiDemangledEventTypes.h). THE RECORD IS RAW: AddGuiEvent<GuiRoadRageScoreUpdate>
// @0x823D0F60 ends
//     li r6, 8 ; li r5, 0x1AA ; mr r4, r27 ; bl VariableEventQueue<32768,16>::AddEvent
// with r27 == the object AS PASSED (no +12), so the 8 queued bytes OPEN with the takedown
// count. Size 8 and id 426 are unchanged, so the AddGuiEvent<T> instantiation
// (CgsGuiModule_AddGuiEvent_Inst.cpp:263) is unaffected.
//
// ⛔ THE ID IS 426, NOT THE DWARF'S 421 (the same +5 family shift as every sibling listed on
// GuiCrashScoreUpdate above). 421-380 == 41 sits inside jpt_825101AC's DEFAULT case list.
//
// Pinned at BOTH ends, field for field:
//   producer  BrnGameModule::BridgeGameStateToGui @0x823EEDD8..0x823EEDF4 (the mode-3 arm
//             of jpt_823EED94 -- jump-table case 1, the table being indexed by mode-2):
//             `lwz r11, 0xA4C(r27) ; stw var_25B0` and `lwz r11, 0xA50(r27) ; stw var_25B0+4`,
//             r27 == ScoringOutputInterface, i.e. miRoadRageNumTakedowns -> +0x00 and
//             miRoadRageTakedownTarget -> +0x04.
//   consumer  GuiCache::RecEvent @0x82510888..0x825108E4 (jpt_825101AC case 46 == id 426)
//             reads +0x00 -> cache 0x9FBC miTakedownsCurrent, +0x04 -> 0x9FC0 miTakedownTarget.
// The NAMES are the DWARF's own (BrnGuiEventTypeDefs.h:4862-4863).
class GuiRoadRageScoreUpdate
{
public:
    s32 miCurrentTakedowns;    // +0x00  <- ScoringOutputInterface::miRoadRageNumTakedowns
    s32 miTargetTakedowns;     // +0x04  <- ::miRoadRageTakedownTarget

    s32 GetEventType() const { return 426; }
};
CGS_STATIC_ASSERT((sizeof(GuiRoadRageScoreUpdate) == 8), "X360 AddGuiEvent size 8 (id 426) @0x823D0F60");
CGS_STATIC_ASSERT((offsetof(GuiRoadRageScoreUpdate, miTargetTakedowns) == 0x04),
              "GuiRoadRageScoreUpdate wire drift (RecEvent case 46 @0x825108D4)");

// =========================================================================================
// [A9 mode-type arm 2026-08-27] RECOVERED (was the opaque `GuiEvent<93> + u8[140]` shell in
// BrnGuiDemangledEventTypes.h, which mis-modelled the wire as a 12-byte GuiEvent header plus
// 140 payload bytes). THE RECORD IS RAW: AddGuiEvent<GuiEventPrepareForModeStart> @0x823D27D0
// posts the object AS PASSED, and GuiCache::RecEvent's case-93 arm reads the 8-byte pursued-car
// id with `ld r11, 0(r30)` (@0x8250E968) -- i.e. the 152 queued bytes OPEN with that id.
// Size 152 and id 93 are unchanged, so the AddGuiEvent<T> instantiation
// (CgsGuiModule_AddGuiEvent_Inst.cpp:140) is unaffected.
//
// Pinned at BOTH ends, field for field:
//   producer  BrnGameModule::TranslateGameActionsToGuiEvents case 23 -- the console's
//             GameBridgeGameStateToX @0x823EADCC..0x823EAFD0 store map, transcribed in
//             GameSource/Game/GameBridgeGameStateToX_EventFlowGuiEvents.cpp (the TU-local
//             `PrepareForModeStartWire93` this type supersedes -- see the conductor request).
//   consumer  GuiCache::RecEvent @0x8250E7E0..0x8250EAA0 (jumptable 8250DE3C case 89 ==
//             GUI id 93; the console's jump-table index is `id - 4`).
//             +0x0C -> cache 0x9E58 meGameModeType   *** THE EventInfoComponent::Update GATE ***
//             +0x10 -> 0x9E5C muEventID       +0x14 -> 0x9E60 muJunctionID
//             +0x84 -> 0x9F2C mfEventTime AND 0x9F30 mfTargetTime (the SAME word, twice)
//             +0x80/+0x7C/+0x78 -> 0x9F34/0x9F38/0x9F3C mafTargetScores[0..2]
//             +0x88 -> 0x9FEC   +0x8C -> 0x9FB8 (lbz/stb)   +0x8E -> 0x9F44 (lbz/stb)
//             +0x8F -> 0x9FC0 (lbz + EXTSB + stw -- a SIGNED byte widened to a word)
//             +0x90 -> 0x4B4C (lbz/stb)   +0x00 -> 0x9FE0 (ld/std, the 8-byte CgsID)
//             +0x18[i] -> 0x9F54 + 2i (sth)   +0x38[i] -> 0x9F74 + 4i (stw)
// The trailing 6 bytes are the record's tail padding to the attested 152 (the console posts a
// stack frame that width; nothing reads +0x92..+0x97).

class GuiEventPrepareForModeStart : public CgsGui::GuiEvent<93>   // DWARF: public GuiEvent<N> (X360 id)
{
public:
    CgsID mPursuedCarId;                   // +0x00  GameModeParams::mPursuedCarID
    s32   miCurrentRound;                  // +0x08  action->GetCurrentRound()
    BrnGameState::GameStateModuleIO::EGameModeType meGameModeType; // +0x0C  GameModeParams::GetGameModeType() (DWARF h:251)
    u32   muEventJunctionID;               // +0x10  GameModeParams::muEventJunctionID
    u32   muJunctionID;                    // +0x14  GameModeParams::muJunctionID
    u16   mau16CheckpointLandmark[16];     // +0x18  CheckpointData[i]+0x00
    s32   maiCheckpointDistrict[16];       // +0x38  CheckpointData[i]+0x04
    f32   mfNeedForBronze;                 // +0x78  GameModeParams+0x60
    f32   mfNeedForSilver;                 // +0x7C  GameModeParams+0x64
    f32   mfNeedForGold;                   // +0x80  GameModeParams+0x68
    f32   mfModeTimeLimit;                 // +0x84  GameModeParams+0x6C
    s32   miPursuitRivalTotalDamage;       // +0x88  GameModeParams+0x50
    u8    mu8CheckpointCount;              // +0x8C  (u8)GameModeParams::GetCheckpointCount()
    u8    mu8DifficultyLevel;              // +0x8D  GameModeParams::muDifficultyLevel
    u8    mu8CarCount;                     // +0x8E  mbIsOnline ? miNumNetworkPlayers : miNumRivals
    s8    mi8RoadRageThreshold;            // +0x8F  (s8)GameModeParams::miRoadRageThreshold
                                           //        ⚠️ SIGNED: RecEvent widens it with `extsb`.
    bool  mbIsOnline;                      // +0x90  GameModeParams::mbIsOnline
    u8    mbOnlineLobbyTransition;         // +0x91  (name FLAGGED at the producer)
    u8    maPad92[6];                      // +0x92..+0x97 tail padding to the attested 152

};
CGS_STATIC_ASSERT((sizeof(GuiEventPrepareForModeStart) == 152),
              "X360 AddGuiEvent size 152 (id 93) @0x823D27D0");
CGS_STATIC_ASSERT((offsetof(GuiEventPrepareForModeStart, meGameModeType)          == 0x0C &&
              offsetof(GuiEventPrepareForModeStart, mau16CheckpointLandmark) == 0x18 &&
              offsetof(GuiEventPrepareForModeStart, maiCheckpointDistrict)   == 0x38 &&
              offsetof(GuiEventPrepareForModeStart, mfModeTimeLimit)         == 0x84 &&
              offsetof(GuiEventPrepareForModeStart, mu8CheckpointCount)      == 0x8C &&
              offsetof(GuiEventPrepareForModeStart, mbIsOnline)              == 0x90),
              "GuiEventPrepareForModeStart wire drift (RecEvent case 89 @0x8250E7E4/0x8250E90C/"
              "0x8250E9CC/0x8250E8FC)");

// ==========================================================================================
// GuiEventOfflinePostEvent::OfflinePostEventData -- the 192-byte offline event-result record.
//
// WHERE THE SIZE AND BASE COME FROM (both proven, neither guessed):
//   InstantResultsState::HandleIncomingEvents @0x824DBAD8 case 64 does, verbatim,
//       memcpy(this + 0x2278, *lpEvent + 40552, 192)
//   -- so the record is EXACTLY 192 bytes, and the state's copy sits at +0x2278. The far end
//   is independently confirmed: the very next member the class touches is
//   mpcAnimatingComponentName at +0x2338, and 0x2278 + 192 == 0x2338 exactly. Two independent
//   derivations of the same boundary.
//
// ⚠️⚠️ THE PS3 DWARF'S DECLARATION ORDER IS **NOT** THE X360 ORDER, SO IT IS NOT USED HERE
// AS A LAYOUT SOURCE. The DWARF (BrnGuiEventTypeDefs.h:2382-2412) lists
// meFinishedGameModeType first and mbHasRankedUp fourth-from-last; the X360 asm puts
// meFinishedGameModeType at +24 and mbHasRankedUp LAST at +184, and gathers every small
// member into one run at the tail. C++ does not reorder members, so ARTIST's header genuinely
// declares them in a different order (the FIGS->main merge-window delta, AGENTS.md BUILD
// LINEAGE). Every offset below therefore comes from the ARTIST **assembly**, and the DWARF is
// used only to supply the NAME once the asm has pinned the slot.
//
// EVERY NAMED MEMBER IS ATTESTED BY THE BINARY, one at a time:
//   +0x00  mNewlyUnlockedRivalID   `ld r11, 0x2278(r31)` in SelectSubstates @0x824D5A4C --
//          an EIGHT-byte load whose truth gates mabSubStateFlags[RANK_UP_SHOWING_RIVALS].
//          ⚠️ Hex-Rays renders this load as `*(a1 + 8828)` (i.e. +0x227C); the ASM says
//          0x2278 and the asm is rung 1. Do not "correct" this back to +4.
//   +0x10  mBeatenRival            `ld`, streamed by the debug print "Results.Beaten Rival = "
//                                  through the CgsID formatter (sub_82203EE8), not the int one.
//   +0x18  meFinishedGameModeType  `lwz r11, 0x2290(r31)` (SelectSubstates @0x824D59DC);
//          streamed as "OFFLINE INSTANT RESULTS RECEIVED FOR GAME MODE = " and switched on by
//          SetupComponents @0x824B3FF0.
//   +0x20  mfTime                  SPrintf'd into "POSTRACE_FINISH_YOUR_TIME" (SetupComponents
//                                  case 5) as a float.
//   +0x30  maCarsToUnlockFromSpecialEvent  `Array<__int64,8>::GetLength(this + 8872)` in the
//          HandleIncomingEvents debug print "Results.Cars To Unlock Count = ". The DWARF types
//          it DerivedCarArray, and BrnDerivedCars.h:2 declares
//          `DerivedCarArray : public Array<CgsID,8u>` -- i.e. Array<u64,8>, whose committed
//          layout is {T maElements[N]; s32 miCount;}. TRIPLE CHECK: that puts miCount at
//          0x2278+0x30+64 == 0x22E8, which is EXACTLY where the class constructor
//          @0x825007F8 emits `stw r11(-1)` -- and CgsArray.h's own comment already records
//          that the -1 KI_UNCONSTRUCTED sentinel "the X360 emits as a single `stw -1`".
//   +0xA0..+0xAC  miPlayerOldRank / miPlayerNewRank / miCarsRevealed / miEventsUnlocked --
//          streamed by name: "Results.Rank Up (Old -> New) = ... ( old = ", ", new = ",
//          "Results.Cars Revealed = ", "Results.Events Unlocked = ".
//   +0xB0  miPlayerFinishPosition  streamed "Results.Player Finish Position = "; SetupComponents
//          uses (it - 1) as the index into KAC_FINISH_POS_STRINGIDS[8] and asserts
//          "liFinishPositionIndex < KI_NUM_FINISH_POS_STRINGS".
//   +0xB6  mbCompletedLastRank     streamed "Results.Completed Last Rank = " (bool formatter).
//   +0xB7  mbHasUnlockedFreeCar    streamed "Results.Unlocked Free Car = "; `lbz 0x232F`.
//   +0xB8  mbHasRankedUp           `lbz r11, 0x2330(r31)` gating mabSubStateFlags[RANK_UP_LICENSE].
//
// Remaining reserved spans stay unnamed until their producer/consumer chain is pinned.
// Do not assign them by DWARF order: ARTIST places win/crashed-out/timed-out at B1/B2/B3,
// which differs from the PS3 declaration order. The named fields below cite their evidence.
// ARTIST 0x824C5BE4..0x824C5C0C (an inline OutputGuiEvent): event 298 carries the sequence name
// and voice key, {16, 298, 16} + 16 payload bytes on channel 40, 32 bytes. DecFIGS
// (BrnGuiEventTypeDefs.h:2424/2425: Name mRivalUnlockName, Attribute::Key mVoiceOver) numbers it
// 296; ARTIST uses 298.
struct GuiEventPostEventNewRivalSequenceStart : public CgsGui::GuiEvent<298>
{
    CgsSound::Playback::Name mRivalUnlockName;   // +0x00
    u64 mVoiceOver;         // +0x08
};
CGS_STATIC_ASSERT((sizeof(GuiEventPostEventNewRivalSequenceStart) == 16), "rival sequence payload size");

// DWARF BrnGuiEventTypeDefs.h:2441 `Attribute::Key mVoiceOver` (GuiEvent<300> on PS3); ARTIST posts it as id 302
// with an 8-byte, 8-aligned payload (OutputGuiEvent<> 0x824C2DF8).
struct GuiEventPostEventFreeCarSequenceStart : public CgsGui::GuiEvent<302>
{
    u64 mVoiceOver;   // h:2442
};
CGS_STATIC_ASSERT((sizeof(GuiEventPostEventFreeCarSequenceStart) == 8), "free car sequence payload size");

// The replay screen's camera choice for the director, ARTIST id 591 with a 4-byte payload (no build names the type):
// BridgeGuiToDirector 0x823CC970 takes 0 and 1 and asserts "Unhandled camera type" on anything else.
struct GuiEventSetCameraTypeWire : public CgsGui::GuiEvent<591>
{
    s32 miCameraType;   // 0 chase, 1 bumper
};

// DWARF BrnGuiEventTypeDefs.h:2445 `GuiEventPostEventRankUpSequenceStart : GuiEvent<301>` with
// `int32_t miPlayerNewRank` (h:2447) and `bool mbIsOneHundredPercentComplete` (h:2448); ARTIST posts it
// as id 303 with an 8-byte payload (OutputGuiEvent<> 0x824C2E48: {8, 303, 12} + 8 on channel 40).
struct GuiEventPostEventRankUpSequenceStart : public CgsGui::GuiEvent<303>
{
    s32  miPlayerNewRank;                // h:2447
    bool mbIsOneHundredPercentComplete;  // h:2448
};
CGS_STATIC_ASSERT((sizeof(GuiEventPostEventRankUpSequenceStart) == 8), "rank up sequence payload size");

// DWARF BrnGuiEventTypeDefs.h:4222 `Name mStreamName` (GuiEvent<463> on PS3); ARTIST id 468, 4-byte payload
// (OutputGuiEvent<> 0x824C2DA8: {4, 468, 12} + 4 on channel 40).
struct GuiEventAudioGenericSequence : public CgsGui::GuiEvent<468>
{
    CgsSound::Playback::Name mStreamName;   // h:4222
};
CGS_STATIC_ASSERT((sizeof(GuiEventAudioGenericSequence) == 4), "audio generic sequence payload size");

// The other platform numbers it GuiEvent<315>; console id 317. The online finishing order: the active
// race-car index in each finish position. GuiCache::RecEvent copies the record word for
// word into GuiCache::mOnlineFinishingOrder (8 words, no event header).
struct GuiEventOnlineEventFinishingOrder
{
    EActiveRaceCarIndex maeActiveRaceCarIndexForFinishPosition[E_ACTIVE_RACE_CAR_INDEX_COUNT];

    s32 GetEventType() const { return 317; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventOnlineEventFinishingOrder) == 32), "finishing-order record (8 words)");

// The other platform numbers it GuiEvent<322>; console id 324. Empty request the online "you win" screen
// sends once its photo screen is up; it travels boxed in GuiEventWrapper<T,40> as the
// 16-byte {1, 324, 12, pad} record.
struct GuiRequestOnlinePhotoFinishEvent : public CgsModule::Event
{
    s32 GetEventType() const { return 324; }
};

class GuiEventOfflinePostEvent
{
public:
    struct OfflinePostEventData
    {
        CgsID mNewlyUnlockedRivalID;             // +0x00  ld @0x824D5A4C (gates substate 7)
        CgsID mNewlyUnlockedFreeCarID;           // +0x08; ARTIST UpdateFreeCarUnlock loads 0x2280.
        CgsID mBeatenRival;                      // +0x10  ld; "Results.Beaten Rival = "
        s32   meFinishedGameModeType;            // +0x18  lwz @0x824D59DC; switched on
        s32   miModeScore;                       // +0x1C  SetupComponents case 7/9 SPrintf's it
                                                 //   "%d" into "POSTRACE_FINISH_YOUR_SCORE_POINTS"
                                                 //   (== "your score"), beside GetTargetScoreInEvent
                                                 //   for the target -- so this word is the PLAYER's
                                                 //   mode score. String-id attested, not inferred.
        f32   mfTime;                            // +0x20  "POSTRACE_FINISH_YOUR_TIME"
        // ---- the SHOWTIME trio (named 2026-08-29, was `u8 maReserved24[12]`) -------------
        // These are the three slots BrnGui::ShowtimeInstantResultsState reads, and they are
        // named from TWO independent sources that agree:
        //   (a) the DecFIGS DWARF declares exactly `int32_t miBaseScore; int32_t
        //       miScoreMultiplier; float32_t mfDistanceTravelled;` as a consecutive run
        //       (BrnGuiEventTypeDefs.h:2393/:2394/:2395), and this 12-byte hole is the only
        //       3-slot run left unaccounted for in the X360 record;
        //   (b) the X360 pins the MIDDLE one by name in its own stringized assert --
        //       UpdateScoreTotalling @0x824C62C4 fires `"mResults.miScoreMultiplier > 0"`
        //       on the word it loads from +0x28. With the middle slot nailed, the DWARF's
        //       declaration order fixes the two either side.
        // Corroborating uses: SetupTotalling @0x824BB548 multiplies mfDistanceTravelled by
        // 1.0936133 (the metres->yards constant flt_820DB5A8) and UpdateScoreTotalling hands
        // it to SetLocalisedText under "KAC_SHOWTIME_DISTANCE_IN_METRES" -- i.e. it really is
        // a distance in metres; and miScoreMultiplier - 1 is the multiplier SetupTotalling
        // scales the score by. Layout-neutral: three 4-byte slots in the same 12 bytes.
        s32   miBaseScore;                       // +0x24  DWARF :2393
        s32   miScoreMultiplier;                 // +0x28  DWARF :2394, ASSERT-ATTESTED
        f32   mfDistanceTravelled;               // +0x2C  DWARF :2395 (metres)
        // DWARF BrnGuiEventTypeDefs.h:2397 `DerivedCarArray maCarsToUnlockFromSpecialEvent`:
        // Array<CgsID,8> (+0x30, count @+0x70) + its maLiveryTypes Array<ELiveryType,8>
        // (+0x78, count @+0x98) -- the two -1 count words every copy's ctor writes
        // (InstantResultsState @0x825007F8/0x825007FC: 0x22E8 / 0x2310).
        BrnProgression::DerivedCarArray maCarsToUnlockFromSpecialEvent;  // +0x30..+0xA0 (0x9C..0xA0
                                                 //   is its 8-aligned tail padding)
        s32   miPlayerOldRank;                   // +0xA0  "( old = "
        s32   miPlayerNewRank;                   // +0xA4  ", new = "
        s32   miCarsRevealed;                    // +0xA8  "Results.Cars Revealed = "
        s32   miEventsUnlocked;                  // +0xAC  "Results.Events Unlocked = "
        s8    miPlayerFinishPosition;            // +0xB0  "Results.Player Finish Position = "
        bool  mbPlayerWon;                       // +0xB1; bridge copies action E0, produced by HasPlayerWon().
        bool  mbCrashedOut;                      // +0xB2  DWARF :2387; ARTIST SetupComponents
                                                 // tests it for POSTRACE_TOTALLED. The bridge copies
                                                 // action+E2, written from mbPlayerFinishedCarDestroyed.
        bool  mbTimedOut;                        // +0xB3; bridge copies action E1 (mbPlayerFinishedTimedOut).
        bool  mbEliminated;                      // +0xB4 action E3
        bool  mbCountsTowardsProgression;         // +0xB5 action DA; DWARF :2390
        bool  mbCompletedLastRank;               // +0xB6  "Results.Completed Last Rank = "
        bool  mbHasUnlockedFreeCar;              // +0xB7  lbz @0x824D5A3C
        bool  mbHasRankedUp;                     // +0xB8  lbz @0x824D59F0
        u8    maReservedB9[7];                   // +0xB9  tail padding to the attested 192
    };

    // The wire record for GUI event id 289 IS the data (see the tombstone left in
    // BrnGuiDemangledEventTypes.h): the attested record size is 192 and the record carries no
    // CgsGui::GuiEvent<289> header, exactly like GuiEventPrepareForModeStart (id 93, 152).
    OfflinePostEventData mPostEventData;

    s32 GetEventType() const { return 289; }
};
CGS_STATIC_ASSERT((sizeof(GuiEventOfflinePostEvent) == 192),
              "GuiEventOfflinePostEvent id 289 record is 192 bytes of payload, no GuiEvent<289> header");

// The memcpy length AND the distance to the next member both say 192; this asserts we
// reproduced it. It holds on x64 too because the record contains no pointers -- CgsID is
// u64 on both sides, so nothing widens.
CGS_STATIC_ASSERT((sizeof(GuiEventOfflinePostEvent::OfflinePostEventData) == 192),
              "OfflinePostEventData is 192 bytes (memcpy @0x824DBAD8 case 64; and "
              "0x2338 - 0x2278 == 192)");
CGS_STATIC_ASSERT((offsetof(GuiEventOfflinePostEvent::OfflinePostEventData, mBeatenRival)           == 0x10 &&
              offsetof(GuiEventOfflinePostEvent::OfflinePostEventData, meFinishedGameModeType) == 0x18 &&
              offsetof(GuiEventOfflinePostEvent::OfflinePostEventData, mfTime)                 == 0x20 &&
              offsetof(GuiEventOfflinePostEvent::OfflinePostEventData, maCarsToUnlockFromSpecialEvent) == 0x30 &&
              offsetof(GuiEventOfflinePostEvent::OfflinePostEventData, miPlayerOldRank)        == 0xA0 &&
              offsetof(GuiEventOfflinePostEvent::OfflinePostEventData, miPlayerFinishPosition) == 0xB0 &&
              offsetof(GuiEventOfflinePostEvent::OfflinePostEventData, mbHasRankedUp)          == 0xB8),
              "OfflinePostEventData slot drift vs the X360 loads (0x2278/0x2288/0x2290/0x2298/"
              "0x22A8/0x2318/0x2328/0x2330 with the record based at 0x2278)");

// DWARF BrnGuiEventTypeDefs.h:2795 / :2809: the crash-nav map's two icon-selection events,
// GuiEvent<542> / GuiEvent<543> on the PS3 and ids 557 / 558 on the X360 (the explicit
// OutputViewState / OutputInternalState instances 0x824C2FA0 / 0x82493D98 / 0x82493DE8 queue a
// 4-byte payload, record 16, under those ids). The empty GuiEvent<N> base adds no storage, so
// each is its single member.
struct GuiEventFilterEventIcons : public CgsGui::GuiEvent<557>
{
    BrnProgression::RaceEventData::EModeType meModeToFilter;   // h:2797
};

struct GuiEventSetInspectedEventIcon : public CgsGui::GuiEvent<558>
{
    u32 muInspectedEventID;   // h:2811
};

// ===================================================================================
// The CRASH-NAV MAP status payloads -- ids 560 / 561 / 562. DWARF home:
// BrnGuiEventTypeDefs.h:2840 / :2856 / :2871 (this file), so they are homed here rather
// than modelled opaquely at the receiver.
//
// The ONE consumer in the binary is BrnGui::CrashNavIconRenderer::RecvEvent @0x82456168,
// and its store sets pin each record's width exactly:
//   560 -> `addi r11,r22,0x1A0` + FOUR ld/std pairs at +0x00/+0x08/+0x10/+0x18  = 32 bytes
//   561 -> `addi r10,r22,0x1C4` + TWO lwz/stw pairs at +0x00/+0x04              =  8 bytes
//   562 -> `addi r10,r22,0x1544` + TWO lwz/stw pairs at +0x00/+0x04             =  8 bytes
// The console leads 560 with a 16-byte VMX lane (the ctor's `stvx128 v0, r31, 0x1A0`
// zeroes exactly +0x1A0..+0x1AF) and then writes two words at +0x10/+0x14 (`li r10,2` ->
// miDisplayState, `li r11,4` -> miAnimationState), which is Vector2 (16B VMX) + two s32.
// NO CgsGui::GuiEvent<N> header is present: the first payload word IS mv2Position's x
// lane, so these are plain records carrying their own GetEventType() -- the same shape as
// GuiEventDrawEventIcons above, whose Construct also writes its first member at +0x00.
// ===================================================================================

class CrashNavMapIcon;    // GameSource/Gui/SatNav/BrnSatNavIcon.h (the 0x1F0 pool element)
struct RoadSignIcon;      // GameSource/Gui/View/BrnRoadSignIconManager.h

// DWARF :2840 -- where the map cursor is and what it is doing. X360 +0x1A0 on the
// renderer, copied whole by RecvEvent case 560 (which first asserts the pointer,
// "lpMapCursorStatus", BrnCrashNavIconRenderer.cpp:461).
struct GuiEventMapCursorStatus
{
    Vector2 mv2Position;      // :2842  payload +0x00 (16-byte VMX lane on console)
    s32     miDisplayState;   // :2843  payload +0x10 (renderer ctor seeds 2)
    s32     miAnimationState; // :2844  payload +0x14 (renderer ctor / SetRenderEnabled seed 4)

    s32 GetEventType() const { return 560; }
};

// DWARF :2856 -- the live crash-nav icon bank the map component publishes each frame.
// X360 +0x1C4 on the renderer (RecvEvent case 561, assert "lpMapIconStatus" :471).
//
// The bank pointer is MapIconManager::mCrashNavIcons[0] (manager +0x9A0, UpdateCrashNavIcons
// @0x825212C0 posts `{8, 561, 12, miNumUsedIcons, this + 2464}`), and the one consumer walks
// it at the POOL-ELEMENT stride: RenderDriveThroughs @0x82469038 steps `v7 += 496` and reads
// the map icon at `bank + v7 + 144` (the GuiComponent base is 0x90 bytes on the console). The
// DWARF's `CrashNavMapIcon*` names that 0x1F0 element: CrashNavMapIcon is one class, GuiComponent
// first and MapIconBrnBase second, so `[liIndex]` is the console's `+496*i` and the map-icon
// calls take its `+144` subobject.
struct GuiEventMapIconStatus
{
    CrashNavMapIcon*       lpSatNavIcons;    // :2858  payload +0x00 (DWARF spells it lp*, sic)
    s32                    liNumberOfIcons;  // :2859  payload +0x04

    s32 GetEventType() const { return 561; }
};

// DWARF :2871 -- the road-sign icon bank + its screen scale. X360 +0x1544 on the renderer
// (RecvEvent case 562, assert "lRoadSignIconStatus" :481).
struct GuiEventRoadSignIconStatus
{
    RoadSignIcon* mpRoadSignIcons;   // :2873  payload +0x00
    f32           mfScaleFactor;     // :2874  payload +0x04

    s32 GetEventType() const { return 562; }
};

//  -- a GUI out-event asking the GameData module for the vehicle list AND the
// wheel list; both replies go to the requesting screen's receiver queue. id 263 (the
// original header's GuiEvent<261> is the other platform's numbering). Its one consumer is
// BrnGameModule::BridgeGuiToResource, which reads the receiver pointer at payload +0x00.
struct GuiEventNetworkVehicleListRequest
{
    CgsModule::EventReceiverQueue<256, 16>* mpReceiverQueue;   //   payload +0x00

    s32 GetEventType() const { return 263; }
};

// X360 TranslateGameActionsToGuiEvents case 184 posts this raw 1072-byte payload as GUI 412.
// ARTIST writes the Array count at +0x400, appends the live CgsIDs from +0, copies the two
// 128-bit sets from +0x408/+0x418, and writes miMaxAvailableCars at +0x428. There is no
// 12-byte CgsGui::GuiEvent header in front of this data.
class GuiCarSelectionEvent
{
public:
    CgsContainers::Array<CgsID, 128>             maCars;                 // +0x000, count word +0x400
    CgsContainers::BitArray<128>  mHasBeenDrivenBitArray; // +0x408
    CgsContainers::BitArray<128>  mWreckedArray;          // +0x418
    s32                           miMaxAvailableCars;     // +0x428

    s32 GetEventType() const { return 412; }
};
CGS_STATIC_ASSERT((offsetof(GuiCarSelectionEvent, mHasBeenDrivenBitArray) == 0x408 &&
              offsetof(GuiCarSelectionEvent, mWreckedArray) == 0x418 &&
              offsetof(GuiCarSelectionEvent, miMaxAvailableCars) == 0x428 &&
              sizeof(GuiCarSelectionEvent) == 1072), "X360 GUI 412 raw payload layout");

// DWARF BrnGuiEventTypeDefs.h:4611: GuiEvent<404> on the PS3. The PS3 -> X360 shift here is +5 (the sibling
// GuiCarSelectionEvent is 407 there and 412 here), so the X360 id is 409: the two-flag record
// CarSelectVehicle::OnEnter (DWARF cpp:146, local lSelectionEvent) and OnlineGameOptions::HandleGuiCacheEvent
// (DWARF cpp:1184) post as { 2, 409, 12, u8 1, u8 0 }.
struct GuiCarSelectionRequest : public CgsGui::GuiEvent<409>
{
    bool mbUnlocked;   // +0x00 (DWARF h:4613)
    bool mbDummy;      // +0x01 (DWARF h:4614)
};
CGS_STATIC_ASSERT((sizeof(GuiCarSelectionRequest) == 2), "X360 GUI 409 payload is two bytes");

// DWARF BrnGuiEventTypeDefs.h:4707 `struct BrnGui::GuiPlayerCarColourRequest : public GuiEvent<406>` with the one
// CgsID member mCarId (h:4709) and no constructor. The PS3 -> X360 shift is +5 here as for GuiCarSelectionRequest
// (404 -> 409) and GuiCarSelectionEvent (407 -> 412), so the X360 id is 411: CarSelectLivery::SetupComponents (DWARF
// cpp:594, local lPlayerEvent) and SetupCar post it as { 8, 411, 16, mCarId } on channel 40 (ARTIST 0x824C8734 / 0x824C873C).
struct GuiPlayerCarColourRequest : public CgsGui::GuiEvent<411>
{
    CgsID mCarId;   // +0x10 (DWARF h:4709)
};

// DWARF BrnGuiEventTypeDefs.h:6477: GuiEvent<124> on the PS3, 126 on the X360 (+2, as GuiEventOnlineAccountSettings
// 123 -> 125). CrashNavAccountManagement::ApplyAndSaveSettings (DWARF cpp:867, local lUpdateEvent) posts it as
// { 3, 126, 12, EA, partners, telemetry } on channel 40.
struct GuiEventOnlineAccountUpdate : public CgsGui::GuiEvent<126>
{
    bool mbAgreeToShareInfoEA;          // +0x00 (DWARF h:6479)
    bool mbAgreeToShareInfoPartners;    // +0x01 (DWARF h:6480)
    bool mbTelemetryEnable;             // +0x02 (DWARF h:6481)
};
CGS_STATIC_ASSERT((sizeof(GuiEventOnlineAccountUpdate) == 3), "X360 GUI 126 payload is three bytes");

//  -- the car-select screen's wheel-list request (wheel list only). id 417
// (GuiEvent<412> on the other platform). Consumer: BrnGameModule::BridgeGuiToResource (payload +0x00).
struct GuiCarSelectWheelRequest
{
    CgsModule::EventReceiverQueue<256, 16>* mpReceiverQueue;   //   payload +0x00

    s32 GetEventType() const { return 417; }
};

// DWARF BrnGuiEventTypeDefs.h:12365: `struct BrnGui::GuiVideoVolumeEvent : public GuiEvent<503>` with the one float
// member mfVideoVolume (h:12367). The queue id is 513 on the X360 (+10 on the PS3 number): MusicEffect::ProcessUpdate
// 0x826F6D70 queues it with AddEvent(&event, 0x201, 4) through the sound module's GuiOut queue (0x826F6F6C..0x826F6F70).
struct GuiVideoVolumeEvent : public CgsGui::GuiEvent<513>
{
    f32 mfVideoVolume;
};
CGS_STATIC_ASSERT((sizeof(GuiVideoVolumeEvent) == 4), "X360 GUI 513 payload is one float");

} // namespace BrnGui

// ARTIST direct BridgeGameStateToGui payloads: plain records, no GuiEvent header.
namespace BrnGui
{
    // The per-car race-distance record BrnGameModule::BridgeGameStateToGui posts every frame
    // (id 239, 144 bytes; the stores are record-relative, so the record carries no GuiEvent
    // header). The members, in their order, plus the console's per-car word at +0x60. FLAG: that
    // word is named after its producer's source, CarScoreData::GetOnlineStuntScore.
    class GuiEventRaceDistanceRemaining
    {
    public:
        CgsID maCarId[8];                 // +0x00
        f32   mafDistanceToFinish[8];     // +0x40
        s32   maiOnlineStuntScore[8];     // +0x60
        bool  mabPlayerEliminated[8];     // +0x80
        bool  mabValid[8];                // +0x88
        s32 GetEventType() const { return 239; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventRaceDistanceRemaining) == 144), "id 239 is posted with 144 bytes");
    // The player's distance to the next checkpoint (id 240, 4 bytes).
    class GuiEventRaceDistanceToCheckpoint
    {
    public:
        f32 mfDistanceToCheckpoint;       // +0x00
        s32 GetEventType() const { return 240; }
    };

    class GuiPursuitScoreUpdate
    {
    public:
        s32 miRivalDamage;
        s32 GetEventType() const { return 432; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiPursuitScoreUpdate) == 4), "ARTIST 823D1018 posts four bytes");

    class GuiEventSpecificPresetRaces
    {
    public:
        BrnGameState::GameStateModuleIO::SpecificGameModeEventInterface mEvents;
        s32 GetEventType() const { return 194; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventSpecificPresetRaces) == 7704), "ARTIST 823D13B0 posts 0x1E18 bytes");
}

namespace BrnGui
{
    // id 493 size 4: the GUI's collision-world request (BrnGuiEventTypeDefs.h). The
    // payload is the request kind; BrnGameModule::BridgeGuiToWorld switches on it.
    class GuiEventRequestCollisionWorldEvent
    {
    public:
        enum EEventType
        {
            E_COLLISON_WORLD_INVALIDATE  = 0,
            E_COLLISON_WORLD_VALIDATE    = 1,
            E_COLLISON_WORLD_INVALIDATED = 2,
            E_COLLISON_WORLD_VALIDATED   = 3,
            E_COLLISON_WORLD_COUNT       = 4,
        };
        EEventType meEventType;   // payload +0x00
        s32 GetEventType() const { return 493; }
    };
    CGS_STATIC_ASSERT((sizeof(GuiEventRequestCollisionWorldEvent) == 4), "ARTIST823DA2CC..D8: GUI493 payload is four bytes");
}


namespace BrnGui {
inline void GuiOverlayRequest::Construct(const char* lpcOverlayId)
{
    CGS_ASSERT_STREAM_AT(lpcOverlayId != 0, "Invalid Overlay Id", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7404);
    mOverlayID = CgsIDCompress(lpcOverlayId);
    miNumMessages = 0;
    mbButon1ParamUsed = false;
    mbButon2ParamUsed = false;
}

inline void GuiOverlayRequest::AddMessageParam(CgsGui::PopupParamTypes leType, const char* lpcParam)
{
    CGS_ASSERT_STREAM_AT(miNumMessages < KI_MAX_MESSAGES,
        "Not enough free params in the Overlay (" << miNumMessages << "/" << KI_MAX_MESSAGES << ").", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7438);
    CGS_ASSERT_AT(lpcParam != 0, "lpcParam != NULL", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7440);
    // DWARF lists no element reference (only the stream of h:7096): the element is subscripted at each use.
    CgsCore::SPrintf(maMessageParams[miNumMessages].macParameter, 0x3F, "%s", lpcParam);
    maMessageParams[miNumMessages].macParameter[0x3F] = 0;
    maMessageParams[miNumMessages].meParamType = leType;
    ++miNumMessages;
}

inline void GuiOverlayRequest::GetMessageParam(CgsGui::GuiPopupParameter* lpOut, s32 liIndex) const
{
    CGS_ASSERT_STREAM_AT(liIndex < miNumMessages, "Index isn't used in Overlay.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7508);
    CGS_ASSERT_STREAM_AT(liIndex >= 0, "Index isn't valid.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7509);
    // DWARF lists no element reference (only the two streams of h:7166 / :7167): subscript at each use.
    CgsCore::SPrintf(lpOut->macParameter, sizeof(lpOut->macParameter), "%s", maMessageParams[liIndex].macParameter);
    lpOut->meParamType = maMessageParams[liIndex].meParamType;
}

inline void GuiOverlayRequest::GetButton1Param(CgsGui::GuiPopupParameter* lpOut) const
{
    CGS_ASSERT_STREAM_AT(mbButon1ParamUsed, "button 1 param isn't used in Overlay.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7528);
    CgsCore::SPrintf(lpOut->macParameter, sizeof(lpOut->macParameter), "%s", mButton1Param.macParameter);
    lpOut->meParamType = mButton1Param.meParamType;
}

inline void GuiOverlayRequest::GetButton2Param(CgsGui::GuiPopupParameter* lpOut) const
{
    CGS_ASSERT_STREAM_AT(mbButon2ParamUsed, "button 2 param isn't used in Overlay.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7547);
    CgsCore::SPrintf(lpOut->macParameter, sizeof(lpOut->macParameter), "%s", mButton2Param.macParameter);
    lpOut->meParamType = mButton2Param.meParamType;
}

// @0x824F78B0 -- hash the message id and clear the three parameter counts.
// The X360 body's assert is the streamed form ("Invalid Message Id",
// BrnGuiEventTypeDefs.h:7225) and is NON-GATING: it falls through into CgsIDCompress with
// the null pointer exactly as written.
inline void GuiHudMessage::Construct(const char* lpcMessageId)
{
    CGS_ASSERT_STREAM_AT(lpcMessageId != NULL, "Invalid Message Id", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7225);

    mMessageIdHash = CgsIDCompress( lpcMessageId );
    maiNoOfParams[0] = 0;
    maiNoOfParams[1] = 0;
    maiNoOfParams[2] = 0;
}

// @0x824EB2C8 -- append a STRING-valued parameter to display string liStringIdIndex.
inline void GuiHudMessage::AddParam(CgsGui::HudMessageParamTypes leParamType, s32 liStringIdIndex,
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
inline void GuiHudMessage::AddParam(CgsGui::HudMessageParamTypes leParamType, s32 liStringIdIndex,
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
inline void GuiHudMessage::AddParam(CgsGui::HudMessageParamTypes leParamType, s32 liStringIdIndex,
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
inline CgsUnicode::CgsUtf8* GuiHudMessage::GetParam(CgsGui::HudMessageParameter* lpOut,
                                             s32 liStringIndex, s32 liParamIndex) const
{
    CGS_ASSERT_STREAM_AT( liStringIndex >= 0 && liStringIndex < KI_NUMBER_OF_STRINGS,
                "Invalid string index.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7366 );
    CGS_ASSERT_STREAM_AT( liParamIndex < maiNoOfParams[liStringIndex], "Index isn't used in Message.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7367 );
    CGS_ASSERT_STREAM_AT( liParamIndex >= 0, "Index isn't valid.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7368 );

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
inline s32 GuiHudMessage::GetParamCount(s32 liStringIndex) const
{
    CGS_ASSERT_STREAM_AT( liStringIndex >= 0 && liStringIndex < KI_NUMBER_OF_STRINGS,
                "Invalid string index.", CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7389 );
    return maiNoOfParams[liStringIndex];
}

// The remote-player-disconnect GUI event's two setters. BrnGameModule::TranslateGameActionsToGuiEvents
// fills the record from the game action before posting it (GUI event 267). Each asserts its
// argument, then stores it.
inline void GuiNetworkRemotePlayerDisconnectEvent::SetActiveRaceCarIndex(EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_AT( (leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
        "(leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
            CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7748 /* ARTIST 0x823A76DC */);

    meActiveRaceCarIndex = leActiveRaceCarIndex;
}

inline void GuiNetworkRemotePlayerDisconnectEvent::SetNetworkPlayerID(s32 lPlayerID)
{
    CGS_ASSERT_AT( lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
        "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_BRNGUIEVENTTYPEDEFS_H_FILE, 7762 /* ARTIST 0x823A773C */);

    mPlayerID = lPlayerID;
}
}
