// ============================================================================
// b5-decomp/src/GameSource/GameState/BrnGameStateModuleIO.h
// ============================================================================
// GameStateModuleIO is a NAMESPACE. The three per-frame IO payload buffers the GameState
// module exchanges (PreWorldInputBuffer, PostWorldInputBuffer, OutputBuffer) all derive from
// CgsModule::IOBuffer (lock state machine; status byte at offset 0). The lock-guarded Get*/Set*
// accessors first assert the right lock then return &member-at-X360-offset.
//
// MINIMAL SLICE NOTE: each buffer's real layout (from the DWARF) is dozens of large composite
// interface members from other, un-reconstructed modules. Only the members the accessors in the
// GameStateModuleIO + OutputBuffer TUs touch are modelled, each pinned to its exact X360 byte
// offset with explicit u8 storage for the gaps. The interface types are forward-declared
// incomplete classes; the touched member is given as raw aligned storage of the correct width at
// the correct offset so the buffer's later (own-TU) full reconstruction can replace the
// storage+padding with the real typed members without moving anything.

#pragma once

#include <cstddef>   // offsetof (PreWorldInputBuffer layout asserts)
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"  // SetButtonPressed's streamed asserts
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"      // CgsModule::IOBuffer (base; lock state)
#include "GameShared/GameClasses/Module/CgsEventQueue.h"    // CgsModule::EventQueue<T,N> (mTrafficTypeResponseQueue)
#include "GameSource/GameState/TakedownManager/BrnTakedownManagerTypes.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // CgsModule::VariableEventQueue<N,16> (GUI output / dirty-trick HUD events)
#include "GameSource/GameState/BrnGameEvents.h"             // GameStateModuleIO::GameEventQueue (DWARF home BrnGameEvents.h:314)
#include "GameSource/BurnoutConstants.h"                    // EActiveRaceCarIndex (enum : s32)
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h" // BrnNetwork::EPaybackType (enum : s32)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficTypeInterface.h" // BrnTraffic::BrnTrafficIO::TrafficTypeResponse
#include "GameSource/World/AI/SharedIO/BrnAICarOutputInterface.h" // BrnAI::AIModuleIO::AICarOutputInterface (complete; embedded by value @ +0xAAC0)
#include "GameSource/Network/BrnNetworkModuleIO.h"                 // BrnNetwork::BrnNetworkModuleIO::PlayerResultsInterface (embedded @ +0x36B8)
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h" // InGamePlayerStatusInterface (embedded @ +0x2CC8)
#include "GameSource/World/EntityModules/TriggerEntityModule/SharedIO/BrnTriggerEntityModuleInputInterface.h" // BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface (OutputBuffer +0x9050, embedded by value)
#include "GameSource/GameState/SharedIO/BrnGameStateToGuiIOInterfaces.h" // GameStateToGuiInterface (OutputBuffer +0x4450, embedded by value -- see its member's ⚠️)
#include "GameSource/GameState/SharedIO/BrnGameStateModuleInputIOInterfaces.h" // GameStateToControllerInterface (OutputBuffer +0x43AC, embedded by value)
#include "GameSource/GameState/BrnGameStateSharedIO.h"      // SetUpAllEventStartsInterface (OutputBuffer console +176368, embedded by value)
#include "GameShared/GameClasses/System/Timer/CgsFrameRateTypeRequestInterface.h"
#include "GameShared/GameClasses/System/Timer/CgsTimerRequestInterface.h" // CgsSystem::TimerRequestInterface (OutputBuffer +16420) -- see the typedef below
#include "GameShared/GameClasses/System/Timer/CgsTime.h"          // CgsSystem::Time (mGameModeElapsedTime, DWARF BrnGameStateModuleIO.h:351)
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h" // CgsSystem::TimerStatusInterface (PreWorldInputBuffer +0x04)
// The PostWorldInputBuffer members, each embedded by value as its real type (see the struct).
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"        // VehicleOutputInterface (+0x220), VehicleManagerOutputInterface::RaceCarCrashEventQueue (+0x10)
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"                      // ContactSpyInterface (+0x6E30)
#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO.h" // TriggerEntityModuleOutputInterface (+0x6E34)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActive/GlobalRaceCarOutputInterface (+0x7250 / +0x9B40)

// TriggerQueryManager::UpdateTriggers arms/removes trigger regions through
// GetTriggerManagementInputInterface(); the grown interface methods below take these by
// incomplete pointer/reference, so forward declarations suffice.
namespace BrnTrigger { struct TriggerRegion; }
namespace BrnWorld { namespace TriggerEntityModuleIO { class InRemoveTriggerEvent; } }

// The OutputBuffer's +0x3414 member is the GameData resource-request interface. Only the
// TYPE NAME is needed here (every accessor hands out a pointer); the request-builder bodies
// live in BrnGameDataRequestQueue.h, which callers include for themselves. Forward-declaring
// the template keeps this widely-included header off the GameData include chain.
namespace BrnResource { namespace GameDataIO { template <s32 N> class RequestInterface; } }

// OutputBuffer::GetGameStateToNetworkInterface() (BrnPaybackManager grow) returns this by pointer
// only; forward-declare its real home (BrnNetworkModuleGameStateIOInterfaces.h).
namespace BrnNetwork { namespace BrnNetworkModuleIO { struct GameStateToNetworkInterface; } }

namespace BrnGameState
{
namespace GameStateModuleIO
{
    // DWARF BrnGameStateModuleIO.h:60: the analogue travel at which the pedals count as held for the race start (SetButtonPressed).
    const f32 KF_RACE_START_PRESSED_VALUE = 0.25f;

    // ---- forward declarations of the interface member types (own TUs) --------
    // Full layouts live with their own reconstructions; only pointers are returned by the
    // accessors, so incomplete declarations suffice.
    // ⭐ [gateui] SEAT PROMOTED 2026-08-20 -- this was `class GameEventQueue;`, forward-only, over
    // two 1552/1556-byte `u8` placeholders. It is now the DWARF definition verbatim:
    //     dwarfdump GameSource/GameState/BrnGameEvents.h:314
    //     `struct GameEventQueue : public VariableEventQueue<1536,16> {}`
    // WHY NOW: owner `bridge` lands BridgeWorldToGameState this round, which Appends the world's
    // per-frame queue into PostWorldInputBuffer's copy -- an `Append<1536,16>` call that CANNOT be
    // written against an incomplete type. Every existing caller reached it through a
    // `reinterpret_cast<GameEventQueue*>(&storage)` in the accessor; those casts still compile
    // unchanged, they now just hand back a usable type.
    //
    // ⚠️ THE PADS ARE A LOADED GUN -- the two seats were sized from CONSOLE offset arithmetic
    // (0x660-0x4C == 1556 and 0xAAC0-0xA4B0 == 1552), so promoting the seat means re-deriving the
    // remainder AT HOST SIZE, not assuming the console's fit. Measured, not assumed:
    // VariableEventQueue<1536,16> is POINTER-FREE (bool mbIsConstructed; char macData[1536];
    // three s32), so its host sizeof is 1552 -- the SAME as the console's -- and the
    // KI_..._SEAT_SIZE static_asserts below fail loudly the day that stops being true. The
    // PostWorld seat is therefore an exact fit; the PreWorld seat keeps 4 bytes of trailing
    // console padding, spelled as an explicit pad rather than folded into the member.
    // The class itself now lives in its DWARF home, BrnGameEvents.h:314 (included above), with
    // its AddGameEvent member template (h:3463).

    // PreWorldInputBuffer +0x660: the online takedowns the network module hands the game state.
    // BridgeNetworkToGameState appends the network output's EventQueue<TakedownEvent,8> into it
    // with the TakedownEvent queue's own Append, and TakedownManager::DetectNetworkTakedowns walks
    // it; the console span is 0x150 (a 16-byte head + 8 x 40), the host size is the same.
    typedef CgsModule::EventQueue<BrnGameState::TakedownEvent, 8> TakedownEventInputQueueType;
    // PreWorldInputBuffer +0x36B8: the network player-results interface is BrnNetwork's committed
    // PlayerResultsInterface (operator= @0x823B8F68); alias it so SetNetworkPlayerResultsInterface
    // can member-copy into it and the const getter still spells NetworkPlayerResultsInterface.
    typedef BrnNetwork::BrnNetworkModuleIO::PlayerResultsInterface NetworkPlayerResultsInterface;

    // ========================================================================
    // PreWorldInputBuffer member types (X360-recovered layouts).
    // ========================================================================

    // Controller-input button-state block embedded at PreWorldInputBuffer +0x34 (0x18 bytes).
    // SetButtonPressed (X360 0x823BA240) fills the 21 leading bool flags from the per-player pad
    // action table; GetControllerInput returns it read-locked.
    //
    // ⭐ THE DWARF NAMES ARE NOW KNOWN (2026-08-26) and they replace the invented ones that used
    // to sit here. references/DecFIGS/dwarfdump/GameSource/GameState/BrnGameStateSharedIO.h:912
    // declares `struct BrnGameState::GameStateModuleIO::ControllerInput` with exactly these 21
    // bools in exactly this declaration order (source lines 752..772) -- for a POD struct that IS
    // the memory order, so DWARF index N == byte +N here. The struct simply lives in the SharedIO
    // header in the DecFIGS build, which is why the previous comment here wrongly claimed there was
    // "no DWARF/reference shape". The old names (mbDrivingActive / mbReverseHeld / mbHandbrakeHeld /
    // mbBoostHeld / mbAction<hex>...) guessed DRIVING semantics for what is actually the FRONT-END
    // button block, and all four guesses were wrong -- "mbBoostHeld" is UI Cancel, for instance.
    //
    // Three independent cross-checks pin the DWARF order onto the 0x823BA240 stores, so this is
    // not a bare name transplant:
    //   * +0x08..+0x0B are (slot54 bit1, slot54 bit0, slot55 bit1, slot55 bit0) -- a pressed/held
    //     pair for each of two ADJACENT action slots, matching DWARF's LeftShoulderPressed /
    //     LeftShoulderDown / RightShoulderPressed / RightShoulderDown quartet.
    //   * +0x0D re-stores slot55 bit0 (right shoulder HELD) and DWARF calls it mbImpactTimeDown --
    //     impact time is the hold-right-bumper slow-mo.
    //   * +0x0E is (slot54 held && slot55 held) and DWARF calls it mbCrashModePressed -- Showtime
    //     is entered by holding BOTH bumpers.
    //
    // +0x11 mbRaceModePressed is the only analogue-derived flag, and it is the one this block used
    // to call "mbBothSticksDeflected". 0x823BA240 does `lfs f13,0(r30)` / `lfs f13,8(r30)` against
    // flt_82003F40 (0.25f) and stores the AND to `0x45(r31)` (0x823BA454..0x823BA480). Source byte
    // 0 is action slot 0's analogue value and source byte 8 is slot 1's, because the pointer the
    // caller passes IS &PadOutputInformation::maActionInfo[0] == padRecord+0x18 (see
    // GameSource/Game/GameBridgeControllerToX.cpp:353 and the 8-byte {value,status} ActionInfo
    // stride in GameShared/GameClasses/System/Input/CgsInputModuleIO.h). Slot 0 is ACCELERATE --
    // its own held bit is what +0x12 mbAcceleratePressed stores -- so the flag means "accelerator
    // AND brake analogue both past quarter travel", the offline hold-gas-and-brake event-start
    // gesture. It is NOT "both sticks deflected": the sticks sit at padRecord+0x00..+0x0C, ahead
    // of the action table this function is handed, so SetButtonPressed never sees them.
    //
    // Each comment below names the action-table slot the X360 reads (slot k = source byte 8*k,
    // status word at 8*k+4; bit1 == pressed this frame, bit0 == held).
    struct ControllerInput
    {
        bool mbAcceptPressed;               // +0x00 (slot 49 / src+0x18C bit1) -- ControllerInput +0x34
        bool mbStartPressed;                // +0x01 (slot 45 / src+0x16C bit1) -- +0x35
        bool mbSelectBackPressed;           // +0x02 (slot 46 / src+0x174 bit1) -- +0x36
        bool mbCancelPressed;               // +0x03 (slot 53 / src+0x1AC bit1) -- +0x37
        bool mbUpPressed;                   // +0x04 (slot 41 / src+0x14C bit1) -- +0x38
        bool mbDownPressed;                 // +0x05 (slot 42 / src+0x154 bit1) -- +0x39
        bool mbLeftPressed;                 // +0x06 (slot 43 / src+0x15C bit1) -- +0x3A
        bool mbRightPressed;                // +0x07 (slot 44 / src+0x164 bit1) -- +0x3B
        bool mbLeftShoulderPressed;         // +0x08 (slot 54 / src+0x1B4 bit1) -- +0x3C
        bool mbLeftShoulderDown;            // +0x09 (slot 54 / src+0x1B4 bit0) -- +0x3D
        bool mbRightShoulderPressed;        // +0x0A (slot 55 / src+0x1BC bit1) -- +0x3E
        bool mbRightShoulderDown;           // +0x0B (slot 55 / src+0x1BC bit0) -- +0x3F
        bool mbDirtyTrickPressed;           // +0x0C (slot 11 / src+0x05C bit1) -- +0x40
        bool mbImpactTimeDown;              // +0x0D (slot 55 / src+0x1BC bit0 -- same bit as +0x0B) -- +0x41
        bool mbCrashModePressed;            // +0x0E ((slot 54 bit0) && (slot 55 bit0) -- both bumpers) -- +0x42
        bool mbCrashbreakerPressed;         // +0x0F (slot  4 / src+0x024 bit1) -- +0x43
        bool mbStartEventPressed;           // +0x10 (slot 58 / src+0x1D4 bit1) -- +0x44
        bool mbRaceModePressed;             // +0x11 (slot0.value > 0.25 && slot1.value > 0.25 == accelerator+brake) -- +0x45
        bool mbAcceleratePressed;           // +0x12 (slot  0 / src+0x004 bit0 -- accelerate HELD) -- +0x46
        bool mbMaxPlayerStatsCheatActivate; // +0x13 (slot 60 / src+0x1E4 bit1) -- +0x47
        bool mbDPadLeftPressed;             // +0x14 (slot 39 / src+0x13C bit1) -- +0x48
        u8   maPad0x15[0x03];               // +0x15..+0x18 trailing pad to close the 0x18-byte block
    };

    // The per-player pad ACTION TABLE fed to SetButtonPressed. The caller passes
    // &PadOutputInformation::maActionInfo[0] == PadInfo+0x18 (X360
    // BrnGameModule::BridgeControllerToGameState 0x823CD738; the committed call site is
    // GameSource/Game/GameBridgeControllerToX.cpp:353), so byte 0 here is action SLOT 0, not the
    // pad record's head. Every slot is an 8-byte {f32 analogue value; u32 status} ActionInfo pair
    // (GameShared/GameClasses/System/Input/CgsInputModuleIO.h): status bit1 == pressed this frame,
    // bit0 == held. Only the words SetButtonPressed reads are named; gaps are storage.
    //
    // CORRECTION (2026-08-26): the two leading f32 are NOT analogue stick deflections, as this
    // comment used to say. The sticks live at padRecord+0x00..+0x0C, ahead of the table this
    // pointer addresses. They are the analogue travel of action slots 0 and 1 -- accelerator and
    // brake -- slot 0 being proven to be accelerate by its status bit landing in
    // ControllerInput::mbAcceleratePressed (see the ControllerInput banner above).
    struct ControllerActionSource
    {
        f32 mfAccelerateValue;        // +0x000 slot 0 analogue travel (> 0.25 test)
        u32 mStatus004;               // +0x004 slot 0 status (bit0 held == accelerate held)
        f32 mfBrakeValue;             // +0x008 slot 1 analogue travel (> 0.25 test)
        u8  maPad0x00C[0x024 - 0x00C];
        u32 mStatus024;               // +0x024
        u8  maPad0x028[0x05C - 0x028];
        u32 mStatus05C;               // +0x05C
        u8  maPad0x060[0x13C - 0x060];
        u32 mStatus13C;               // +0x13C
        u8  maPad0x140[0x14C - 0x140];
        u32 mStatus14C;               // +0x14C
        u8  maPad0x150[0x154 - 0x150];
        u32 mStatus154;               // +0x154
        u8  maPad0x158[0x15C - 0x158];
        u32 mStatus15C;               // +0x15C
        u8  maPad0x160[0x164 - 0x160];
        u32 mStatus164;               // +0x164
        u8  maPad0x168[0x16C - 0x168];
        u32 mStatus16C;               // +0x16C
        u8  maPad0x170[0x174 - 0x170];
        u32 mStatus174;               // +0x174
        u8  maPad0x178[0x18C - 0x178];
        u32 mStatus18C;               // +0x18C
        u8  maPad0x190[0x1AC - 0x190];
        u32 mStatus1AC;               // +0x1AC
        u8  maPad0x1B0[0x1B4 - 0x1B0];
        u32 mStatus1B4;               // +0x1B4
        u8  maPad0x1B8[0x1BC - 0x1B8];
        u32 mStatus1BC;               // +0x1BC
        u8  maPad0x1C0[0x1D4 - 0x1C0];
        u32 mStatus1D4;               // +0x1D4
        u8  maPad0x1D8[0x1E4 - 0x1D8];
        u32 mStatus1E4;               // +0x1E4
    };

    // Timer-status payload embedded at PreWorldInputBuffer +0x04: the system timer snapshot
    // itself (0x30 bytes, game block then sim block), imported by typedef.
    typedef CgsSystem::TimerStatusInterface TimerStatusInterface;
    // PostWorldInputBuffer +0x220: the physics module's per-race-car snapshot bundle
    // (BrnPhysics::Vehicle's struct). This alias replaces a local incomplete class of the same
    // name that no TU could ever define.
    typedef BrnPhysics::Vehicle::VehicleOutputInterface VehicleOutputInterface;
    // DWARF (BrnGameStateModuleIO.h:73,181,239): the PostWorldInputBuffer AICarOutputInterface
    // is a typedef IMPORT of the AI module's BrnAI::AIModuleIO::AICarOutputInterface (mirrors
    // the ActiveRaceCarOutputInterface == RCEntityActiveRaceCarOutputInterface pattern). It is
    // embedded by value @ +0xAAC0, so the real (complete) type is included above and aliased here.
    typedef BrnAI::AIModuleIO::AICarOutputInterface AICarOutputInterface; // PostWorldInputBuffer +0xAAC0
    // GameActionQueue (OutputBuffer +0x04) is a REAL typedef now -- see
    // BrnGameStateSharedIO.h (CgsModule::VariableEventQueue<13312,16>).
    // ⭐ RE-HOMED 2026-08-01 (was `class ResourceRequestInterface;` -- an INCOMPLETE
    // forward-declared class that no TU could ever define). The DWARF and the X360 agree the
    // OutputBuffer member at +0x3414 IS a BrnResource::GameDataIO::RequestInterface<3072>:
    //   * TriggerQueryManager::Prepare @0x82398218 calls
    //     `RequestInterface<3072>::LoadBundle(outBuf->GetResourceRequestInterface(), ...)`;
    //   * GameStateModule::Prepare @0x8239E578 calls GetVehicleList/GetWheelList/
    //     GetFreeburnChallengeList on the same pointer;
    //   * GamePrepare @0x823EFBD0 / LoadGameState2 @0x823EF4D8 hand it to
    //     `GameDataIO::InputBuffer::AppendRequestInterface<3072>`;
    //   * StreetManager::LoadAIData already reinterpret_casts it to exactly this type
    //     (BrnGameStateStreetManager_wB_01.cpp:63).
    // The storage blob below is 0x4024-0x3414 == 3088 bytes == sizeof(RequestInterface<3072>)
    // on the host too (the type is pointer-free: a VariableEventQueue<3072,16> is a 3072-byte
    // buffer plus a 16-byte {bool, 3*s32} header), so this is a pure type re-home -- no
    // layout change. Asserted in the .cpp.
    typedef BrnResource::GameDataIO::RequestInterface<3072> ResourceRequestInterface; // OutputBuffer +0x3414
    typedef CgsModule::EventQueue<BrnGameState::TakedownEvent, 8> TakedownEventOutputQueueType;
    // GameStateToGuiInterface (OutputBuffer +0x4450) used to be forward-declared here and carried
    // as an opaque span. It is a REAL TYPED MEMBER as of 2026-08-27 -- its complete definition
    // arrives with the BrnGameStateToGuiIOInterfaces.h include at the top of this file, because
    // OutputBuffer::Construct has to run the interface's own Construct (X360 0x82379908) BY NAME.
    // See the member declaration below for the host-width note.
    class RaceCarRaceDistanceInterface;    // OutputBuffer +0x2A48C (complete def: BrnGameStateSharedIO.h)
    // The two scoring snapshots BridgeGameStateToWorld (X360 0x823E1890) forwards. Both are
    // COMMITTED types with real member sets (BrnGameStateSharedIO.h); they are returned by
    // pointer only, so incomplete declarations keep this widely-included header off that chain.
    struct ScoringOutputInterface;         // OutputBuffer +173240 (console span 2736)
    struct OnlineScoringOutputInterface;   // OutputBuffer +175976 (console span 164)

    // OutputBuffer +169068. The console's OutputBuffer::Construct runs
    // `VariableEventQueue<4096,16>::Construct(this + 169068)` on it and BridgeGameStateToWorld
    // hands it to UpdateInputBuffer::AppendTriggerQueryInputInterface, whose own member is the
    // same instantiation -- the canonical name the PS3 DWARF spells for the merge is
    // BrnWorld::TriggerEntityModuleIO::TriggerQueryInputInterface::Append, but that aggregate
    // has no committed home yet, so (exactly as BrnWorldModuleIO.h does for its own copy) the
    // instantiation is reused by name here.
    typedef CgsModule::VariableEventQueue<4096, 16> TriggerQueryInputInterface;

    // Native timer and frame-rate request interfaces exposed by OutputBuffer.
    typedef CgsSystem::TimerRequestInterface OutputBufferTimerRequestInterface;
    typedef CgsSystem::FrameRateTypeRequestInterface OutputBufferFrameRateTypeReqInterface;
    typedef CgsModule::VariableEventQueue<18432, 16> OutputBufferGuiEventQueue;

    // ========================================================================
    // Minimal member types homed by the class:BrnGameState catch-all TU's remaining
    // GameStateModuleIO &member accessors. Each is a named opaque payload the accessor
    // returns the address of; their full (own-TU) reconstructions will widen the
    // opaque storage to real typed members without moving the surrounding anchors.
    // ========================================================================

    // PostWorldInputBuffer +0x10: the per-frame race-car crash-event queue, the physics
    // module's own VehicleManagerOutputInterface::RaceCarCrashEventQueue (an
    // EventQueue<RaceCarCrashEvent,8>). The ModeManager callers still cast it to the
    // same-shaped BrnGameState::VehicleManagerOutputInterface::RaceCarCrashEventQueue their
    // scorer signatures spell (BrnScoringSystemEventQueues.h).
    typedef BrnPhysics::Vehicle::VehicleManagerOutputInterface::RaceCarCrashEventQueue RaceCarCrashEventQueue;

    // PostWorldInputBuffer +0x6E34: the trigger-entity-module output interface, the world's own
    // VariableEventQueue<1024,16> alias. Read-locked by TriggerQueryManager::PostWorldUpdate,
    // write-locked by BridgeWorldToGameState.
    typedef BrnWorld::TriggerEntityModuleIO::TriggerEntityModuleOutputInterface TriggerEntityModuleOutputInterface;

    // PreWorldInputBuffer +0x7B0. This is the network subsystem's real input aggregate, not a
    // GameState-local lookalike. Its final miNetworkFrameSinceStart word (+0x2434) drives online
    // stunt expiry and the chainable-stunt debug table.
    typedef BrnNetwork::BrnNetworkModuleIO::NetworkToGameStateInterface NetworkToGameStateInterface;

    // OutputBuffer +0x9050. DWARF (:283/284, :347): the trigger-management input interface.
    // Returned read-locked (BridgeGameStateToWorld) and write-locked (ModeManager::StartGameMode).
    //
    // ⛔ RETYPED 2026-08-01 (BridgeGameStateToWorld wave). This was a LOCAL 16-byte opaque
    // placeholder struct with two declared-only methods. It is the SAME aggregate the world's
    // UpdateInputBuffer already carries by its canonical name -- and the console proves it here
    // too: OutputBuffer::Construct (X360 0x82382940) runs
    //     VariableEventQueue<131072,16>::Construct(this + 36944)   // == +0x9050, the add queue
    //     InRemoveTriggerEvent<..,256>::Construct(this + 168032)   // == 36944 + 131088
    // i.e. exactly the committed aggregate's two embedded queues at its own two offsets, and
    // 36944 + 132124 == 169068 == the trigger-query interface accessor's return (X360 0x823B9B88),
    // so the aggregate occupies the whole span. The old 16-byte model made the buffer's
    // Append/Construct legs impossible to write and would have had BridgeGameStateToWorld hand
    // AppendTriggerManagementInputInterface a 16-byte object to read 132128 bytes out of.
    // (Same retype BrnWorldModuleIO.h made for its own copy of this member, and for the same
    // reason.) The two placeholder methods are gone: AddTriggerRegion is the real type's own
    // (X360 0x8238ECF8), and RemoveTrigger is grown onto it there.
    typedef BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface TriggerManagementInputInterface;

    // OutputBuffer +0x43AC: GameStateToControllerInterface, complete in
    // SharedIO/BrnGameStateModuleInputIOInterfaces.h (included above). Write-locked by
    // GameStateInviteManager::Update.

    // ------------------------------------------------------------------------
    // Container element types for the two generic-container catch-all funcs.
    // ------------------------------------------------------------------------

    // 32-byte trigger-query record. Element of an Array<TriggerQueryRecord,16> indexed by
    // Array<T,16>::operator[] const (X360 0x8235FBE0); TriggerQueryManager::PreWorldUpdate reads
    // the two named words at +0x10/+0x14, the remaining bytes have no attested semantics and are
    // opaque storage closing the 32-byte stride. (No DWARF/reference shape -- recovered purely from the
    // caller's field reads.)
    struct TriggerQueryRecord
    {
        u8  maHeader[0x10]; // +0x00 leading block (no attested semantics)
        s32 miField10;      // +0x10 (read by TriggerQueryManager::PreWorldUpdate)
        s32 miField14;      // +0x14 (read by TriggerQueryManager::PreWorldUpdate)
        u8  maTail[0x20 - 0x18]; // +0x18 pad to the 32-byte stride
    };

    // 12-byte GUI-interface event. Element of a CgsModule::BaseEventQueue<GuiInterfaceEvent>
    // indexed by BaseEventQueue<T>::GetEvent(s32) const (X360 0x823AC338), drained by
    // BrnGameModule::TranslateGuiInterfaceToGuiEvents. No DWARF/reference shape -- only the 12-byte
    // stride is X360-attested (the accessor's `12*a2 + *a1`), so the three words are opaque storage.
    struct GuiInterfaceEvent
    {
        u32 muWord00; // +0x00
        u32 muWord04; // +0x04
        u32 muWord08; // +0x08
    };

    // ========================================================================
    // PreWorldInputBuffer  (DWARF BrnGameStateModuleIO.h:90)
    // ========================================================================
    struct PreWorldInputBuffer : public CgsModule::IOBuffer
    {
        // Raises the base status byte, clears the timer block and the controller-input bytes,
        // constructs every embedded queue and clears the player-status and player-results
        // interfaces. Body in the .cpp.
        void Construct();
        // DestroyIOBuffer<PreWorldInputBuffer> runs this before the buffer is freed. Body in the .cpp.
        void Destruct();

        // X360 0x823632F8 (read-lock; "Not locked for reading", line 377)
        const ControllerInput*                GetControllerInput() const;
        // X360 0x8231CD80 (read-lock; "Not locked for reading", line 130)
        const GameEventQueue*                 GetGameEventQueue() const;
        // X360 0x823B8C60 (write-lock; "Not locked for writing", line 131)
        GameEventQueue*                       GetGameEventQueue();
        // X360 0x823B8E18 (write-lock; "Not locked for writing", line 138)
        TakedownEventInputQueueType*          GetTakedownEventInputQueue();
        // X360 0x82362778 (read-lock; "Not locked for reading", line 137) -- the const half; the
        // exports carry it as an unnamed `sub_82362778` returning this+0x660. Caller:
        // TakedownManager::DetectNetworkTakedowns @0x823997A0 (the online takedowns the network
        // module queued for the game state). Body in the .cpp beside the write-side accessor.
        const TakedownEventInputQueueType*    GetTakedownEventInputQueue() const;
        // X360 0x8231D020 (read-lock; "Not locked for reading", line 149)
        const NetworkPlayerResultsInterface*  GetNetworkPlayerResultsInterface() const;
        // X360 0x8231CED0 (read-lock; "Not locked for reading", line 140) -- read-side accessor for
        // the network-to-game-state input interface (this+0x7B0). class:BrnGameState catch-all TU;
        // BurnoutSkillzManager::PreWorldUpdate reads it read-locked.
        const NetworkToGameStateInterface*    GetNetworkToGameStateInterface() const;
        // Merges the network module's interface onto this buffer's copy at +0x7B0. Header inline
        // with no lock assert of its own: BrnGameModule::BridgeNetworkToGameState calls
        // NetworkToGameStateInterface::Append on this+0x7B0 directly.
        void AppendGetNetworkToGameStateInterface(const NetworkToGameStateInterface* lpNetworkToGameStateInterface)
        {
            mNetworkToGameStateInterface.Append(lpNetworkToGameStateInterface);
        }
        // X360 0x8231CF78 -- read-side accessor for the embedded in-game player-status interface
        // (this+0x2CC8). ADDITIVE GROW (declare-only) for the BrnMugshotManager TU:
        // UpdateCameraStatusData reads each player's active-race-car slot + camera status off it.
        // Body lands with the GameStateModuleIO TU (mirrors the other read-locked &member getters).
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* GetPlayerStatusInterface() const;
        // Read-lock accessor ("Not locked for reading", line 143) for the controller-to-game-state
        // interface (console this+0x2BE8). Readers: AchievementManagerX360::Update,
        // RichPresenceManagerBase::Update, TrainingManager::Update, GameStateModule::PreWorldUpdate.
        const ControllerToGameStateInterface* GetControllerToGameStateInterface() const;
        // ARTIST 823B8EC0, original h:144: write-checked access to the same
        // interface for BridgeControllerToGameState's result queues and port.
        ControllerToGameStateInterface* GetControllerToGameStateInterface();

        // ---- this TU's 5 functions ----
        // X360 0x8231CE28 (read-lock; "Not locked for reading", line 133) -- read-side accessor for
        // the timer-status payload (this+0x04). (IDA spelled this Get returning unsigned char* this+4.)
        const TimerStatusInterface* GetTimerStatusInterface() const;
        // X360 0x823B8D08 (write-lock; line 135) -- copies a TimerStatusInterface into this+0x04.
        void SetTimerStatusInterface(const TimerStatusInterface* lpSource);
        // X360 0x823BA240 (write-lock; lines 393/394) -- derives the controller button-state block
        // (this+0x34) from the per-player pad action-info source. DWARF BrnGameStateModuleIO.h declares it
        // (const ActionInfo*, bool lbPlayingOnlineGame, bool lbWheelInput); ARTIST's body reads neither flag.
        void SetButtonPressed(const ControllerActionSource* lpActionInfo, bool lbPlayingOnlineGame,
                              bool lbWheelInput);
        // X360 0x823C9550 (write-lock; line 147) -- copies an InGamePlayerStatusInterface into this+0x2CC8.
        void SetPlayerStatusInterface(const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpSource);
        // X360 0x823C53D0 (write-lock; line 150) -- copies a PlayerResultsInterface into this+0x36B8.
        void SetNetworkPlayerResultsInterface(const NetworkPlayerResultsInterface* lpSource);
        // Inline on the console, no lock assert: BridgeNetworkToGameState stores the network
        // output's invites-open byte straight into +0x3798.
        void SetInvitesOpen(bool lbInvitesOpen) { mbInvitesOpen = lbInvitesOpen; }

        // DWARF BrnGameStateModuleIO.h:113 / :116 / :122, header-inline without a lock assert: DetectModeStarts loads
        // +0x42 (0x8239A5B0) and +0x45 (0x8239A508) straight from the buffer, and the PS3 body does the same.
        bool PlayerRequestedCrashModeStart() const { return mControllerInput.mbCrashModePressed; }
        bool PlayerRequestedMaxPlayerStatsCheat() const { return mControllerInput.mbMaxPlayerStatsCheatActivate; }
        bool PlayerRequestedRaceModeStart() const { return mControllerInput.mbRaceModePressed; }

    private:
        // --- members pinned to X360 offsets (gaps = padding) -----------------
        u8                   maPad0x01[0x04 - sizeof(CgsModule::IOBuffer)]; // status byte end -> 0x04
        TimerStatusInterface mTimerStatusInterface;                         // @ +0x0004 (0x30 bytes)
        ControllerInput      mControllerInput;                              // @ +0x0034 (0x18 bytes)
        // [gateui] real typed seat (was `u8 mGameEventQueueStorage[0x660 - 0x4C]`).
        GameEventQueue       mGameEventQueue;                               // @ +0x004C
        // The console seat is 4 bytes wider than the queue; keep the remainder explicit so
        // mTakedownEventInputQueue stays pinned at +0x660 (asserted below).
        u8  maPadAfterGameEventQueue[(0x660 - 0x4C) - sizeof(GameEventQueue)];
        TakedownEventInputQueueType mTakedownEventInputQueue;          // @ +0x0660 (0x150 bytes, host == console)
        NetworkToGameStateInterface mNetworkToGameStateInterface;      // @ +0x07B0 (real type; console span 0x2438, host span larger -- see below)
        // HOST LAYOUT: everything up to here sits at its console offset. The network interface's
        // five queue headers and the controller interface's two each carry a pointer, so from the
        // controller interface on the host drifts a few bytes later than the console; the console
        // offsets stay in the comments and every member is reached by name.
        ControllerToGameStateInterface mControllerToGameStateInterface; // console +0x2BE8 (0xE0 bytes)
        BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface mPlayerStatusInterface; // console +0x2CC8
        NetworkPlayerResultsInterface mNetworkPlayerResultsInterface;  // console +0x36B8 (PlayerResultsInterface, 224B)
        bool                          mbInvitesOpen;                   // console +0x3798

        // Compile-time offset guards (private members -> assert from a member-fn context).
        static void _AssertLayout()
        {
            CGS_STATIC_ASSERT((sizeof(ControllerInput) == 0x18), "ControllerInput must be 0x18 bytes");
            CGS_STATIC_ASSERT((sizeof(TimerStatusInterface) == 0x30), "TimerStatusInterface must be 0x30 bytes");
            CGS_STATIC_ASSERT((offsetof(PreWorldInputBuffer, mTimerStatusInterface)          == 0x04),   "mTimerStatusInterface @ +0x04");
            CGS_STATIC_ASSERT((offsetof(PreWorldInputBuffer, mControllerInput)               == 0x34),   "mControllerInput @ +0x34");
            // [gateui] the promoted seat: pin BOTH its offset and its HOST size, because the pad
            // that follows it is computed from `sizeof(GameEventQueue)` -- if the queue ever grows
            // a pointer, this is the assert that fires instead of silently shifting +0x660.
            CGS_STATIC_ASSERT((offsetof(PreWorldInputBuffer, mGameEventQueue)                == 0x4C),   "GameEventQueue @ +0x4C");
            CGS_STATIC_ASSERT((offsetof(PreWorldInputBuffer, mTakedownEventInputQueue)       == 0x660),  "TakedownEventInputQueue @ +0x660");
            CGS_STATIC_ASSERT((sizeof(TakedownEventInputQueueType)                           == 0x150),  "TakedownEventInputQueue spans +0x660..+0x7B0");
            CGS_STATIC_ASSERT((offsetof(PreWorldInputBuffer, mNetworkToGameStateInterface)   == 0x7B0),  "NetworkToGameStateInterface @ +0x7B0");
        }
    };

    // ========================================================================
    // PostWorldInputBuffer  (DWARF BrnGameStateModuleIO.h:182)
    // ========================================================================
    // The world -> game-state hand-off of one frame, and the ONLY way the post-world half of the
    // game state sees the world. Nobody owns an instance: the game module's post-world update
    // step stages one per frame on its update input-buffer stack (CreateIOBuffer<T>, which runs
    // Construct below), fills it under a write lock, hands it read-locked to
    // GameStateModule::PostWorldUpdate, then destroys it (Destruct below). Console sizeof 0xC1C0.
    //
    // HOST LAYOUT: everything up to and including mContactSpyInterface sits at its console
    // offset. From there on the host drifts: the contact-spy handle is one pointer (4 bytes on
    // the console, 8 here) and RCEntityActiveRaceCarOutputInterface is 10544 bytes here against
    // the console's 10480. Every later member keeps its console offset only in its comment; they
    // are reached by name, and every copy into or out of them must be by assignment, never by a
    // console byte count.
    struct PostWorldInputBuffer : public CgsModule::IOBuffer
    {
        typedef BrnPhysics::ContactSpy::ContactSpyInterface                               ContactSpyInterface;
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface     RCEntityActiveRaceCarOutputInterface;
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface     RCEntityGlobalRaceCarOutputInterface;
        typedef CgsModule::EventQueue<BrnTraffic::BrnTrafficIO::TrafficTypeResponse, 32> TrafficTypeResponseQueue;

        // Raises the constructed bit, then constructs or clears every embedded member in the
        // console's order (listed at the body).
        void Construct();
        // Empties the game-event queue, re-inits the contact-spy handle, empties the two fixed
        // event queues, then tears down the base.
        void Destruct();

        // X360 0x8231D218 (read-lock; "Not locked for reading", line 201)
        const VehicleOutputInterface* GetVehicleOutputInterface() const;
        // X360 0x823B9300 (write-lock; "Not locked for writing", line 202)
        VehicleOutputInterface*       GetVehicleOutputInterface();
        // X360 0x8231D0C8 (read-lock; "Not locked for reading", line 195)
        const GameEventQueue*         GetGameEventQueue() const;
        // X360 0x823B91B0 (write-lock; "Not locked for writing", line 196)
        GameEventQueue*               GetGameEventQueue();
        // X360 0x8231D2C0 (read-lock; "Not locked for reading", line 210) -- the active-race-car
        // output interface (this+0x7250). BurnoutSkillzManager::PostWorldUpdate reads it read-locked.
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
                                      GetActiveRaceCarOutputInterface() const;
        // X360 0x8231D410 (read-lock; "Not locked for reading", line 216)
        const AICarOutputInterface*   GetAICarOutputInterface() const;
        // X360 0x823B9648 (write-lock; "Not locked for writing", line 217) -- non-const twin
        AICarOutputInterface*         GetAICarOutputInterface();

        // Write lock, assert line 220: appends the source onto the traffic-type response queue
        // with the queue's own Append.
        void AppendTrafficTypeResponseQueue(const TrafficTypeResponseQueue* lpQueue);
        // Read lock, assert line 219.
        const TrafficTypeResponseQueue* GetTrafficTypeResponseQueue() const;

        // Write lock, assert line 199 (the const twin is below).
        RaceCarCrashEventQueue*       GetRaceCarCrashEventQueue();
        // Read lock, assert line 204 / write lock, assert line 205.
        const ContactSpyInterface*    GetContactSpyInterface() const;
        ContactSpyInterface*          GetContactSpyInterface();
        // Write lock, assert line 211 (the const twin is above).
        RCEntityActiveRaceCarOutputInterface*       GetActiveRaceCarOutputInterface();
        // Read lock, assert line 213 / write lock, assert line 214.
        const RCEntityGlobalRaceCarOutputInterface* GetGlobalRaceCarOutputInterface() const;
        RCEntityGlobalRaceCarOutputInterface*       GetGlobalRaceCarOutputInterface();

        // Header-inline with no lock test: the post-world update step stores the byte straight
        // into the write-locked buffer, and GameStateModule::PostWorldUpdate reads it straight
        // back after it has already dropped its read lock.
        void       SetInPictureParadise(bool lbIsInPictureParadise) { mbIsInPictureParadise = lbIsInPictureParadise; }
        const bool GetInPictureParadise() const                      { return mbIsInPictureParadise; }

        // X360 0x8231D170 (read-lock; "Not locked for reading", line 198) -- read-side accessor for
        // the race-car crash-event queue (this+0x10). class:BrnGameState catch-all TU;
        // ModeManager::ProcessPlayerCrashes reads it read-locked.
        const RaceCarCrashEventQueue* GetRaceCarCrashEventQueue() const;
        // X360 0x82362A30 (read-lock; "Not locked for reading", line 207) -- read-side accessor for
        // the trigger-entity-module output interface (this+0x6E34). TriggerQueryManager::PostWorldUpdate.
        const TriggerEntityModuleOutputInterface* GetTriggerEntityOutputInterface() const;
        // X360 0x823B9450 (write-lock; "Not locked for writing", line 208) -- non-const twin of the
        // above (this+0x6E34). BridgeWorldToGameState writes it write-locked.
        TriggerEntityModuleOutputInterface*       GetTriggerEntityOutputInterface();

    private:
        RaceCarCrashEventQueue               mRaceCarCrashEventQueue;        // +0x10
        VehicleOutputInterface               mVehicleOutputInterface;        // +0x220
        ContactSpyInterface                  mContactSpyInterface;           // +0x6E30
        TriggerEntityModuleOutputInterface   mTriggerEntityOutputInterface;  // +0x6E34
        RCEntityActiveRaceCarOutputInterface mActiveRaceCarOutputInterface;  // +0x7250
        RCEntityGlobalRaceCarOutputInterface mGlobalRaceCarOutputInterface;  // +0x9B40
        GameEventQueue                       mGameEventQueue;                // +0xA4B0
        AICarOutputInterface                 mAICarOutputInterface;          // +0xAAC0
        TrafficTypeResponseQueue             mTrafficTypeResponseQueue;      // +0xBFA8
        bool                                 mbIsInPictureParadise;          // +0xC1B8

        // Private members, so the layout is asserted from a member-function context.
        static void _AssertLayout()
        {
            // The pointer-free prefix sits at its console offsets.
            CGS_STATIC_ASSERT((offsetof(PostWorldInputBuffer, mRaceCarCrashEventQueue) == 0x10),   "mRaceCarCrashEventQueue @ +0x10");
            CGS_STATIC_ASSERT((offsetof(PostWorldInputBuffer, mVehicleOutputInterface) == 0x220),  "mVehicleOutputInterface @ +0x220");
            CGS_STATIC_ASSERT((offsetof(PostWorldInputBuffer, mContactSpyInterface)    == 0x6E30), "mContactSpyInterface @ +0x6E30");
            // Members whose host size is the console's. No offset is asserted past
            // mContactSpyInterface: its pointer and the larger active-race-car interface move
            // everything after them on the host.
            CGS_STATIC_ASSERT((sizeof(RaceCarCrashEventQueue)               == 0x210),  "RaceCarCrashEventQueue is 0x210 bytes");
            CGS_STATIC_ASSERT((sizeof(VehicleOutputInterface)               == 0x6C10), "VehicleOutputInterface is 0x6C10 bytes");
            CGS_STATIC_ASSERT((sizeof(TriggerEntityModuleOutputInterface)   == 0x410),  "TriggerEntityModuleOutputInterface is 0x410 bytes");
            CGS_STATIC_ASSERT((sizeof(RCEntityGlobalRaceCarOutputInterface) == 0x970),  "RCEntityGlobalRaceCarOutputInterface is 0x970 bytes");
            CGS_STATIC_ASSERT((sizeof(GameEventQueue)                       == 0x610),  "GameEventQueue is 0x610 bytes");
            CGS_STATIC_ASSERT((sizeof(AICarOutputInterface)                 == 0x14E8), "AICarOutputInterface is 0x14E8 bytes");
            CGS_STATIC_ASSERT((sizeof(TrafficTypeResponseQueue)             == 0x210),  "TrafficTypeResponseQueue is 0x210 bytes");
        }
    };

    // ========================================================================
    // OutputBuffer  (DWARF BrnGameStateModuleIO.h:253)
    //
    // Merged layout: the GameStateModuleIO TU's 5 OutputBuffer accessors (GameActionQueue +0x04,
    // ResourceRequestInterface +0x3414, TakedownEventOutputQueue +0x4040, GameStateToGuiInterface
    // +0x4450, RaceCarRaceDistanceInterface +0x2A48C) and the OutputBuffer TU's 18 accessors
    // (Timer/FrameRate/Gui interfaces, payback type/aggressor, elapsed time, the three valid/active
    // bools) all target the same struct, so the union of touched members is pinned here by byte
    // offset. Every gap is explicit u8 storage; named anchors will not move when the un-homed
    // member types are widened to their real DWARF layouts by their own TUs.
    // ========================================================================
    struct OutputBuffer : public CgsModule::IOBuffer
    {
        // X360 0x82382940. Raises the base status byte and constructs every embedded queue /
        // interface. Body (with the console's full construct list, verbatim) in the .cpp.
        void Construct();
        // DestroyIOBuffer<OutputBuffer> runs this before the buffer is freed. Body in the .cpp.
        void Destruct();

        // ---- GameStateModuleIO TU accessors ----
        // X360 0x8231D4B8 (write-lock; "Not locked for writing", line 266)
        GameActionQueue*                  GetGameActionQueue();
        // X360 0x823B96F0 (read-lock;  "Not locked for reading", BrnGameStateModuleIO.h line 265).
        // RECOVERED IDENTITY: the exports carry this as an unnamed `sub_823B96F0`; it is the
        // const half of GetGameActionQueue (returns this+4, asserts the read lock, and its
        // assert's __FILE__/__LINE__ is BrnGameStateModuleIO.h:265, one line above the
        // write-side's 266). BrnGameModule::BridgeGameStateToDirector @0x823CD170 is its
        // caller -- it is the SOURCE of every game action the director ever sees.
        const GameActionQueue*            GetGameActionQueue() const;
        // X360 0x823B9840 (read-lock; BrnGameStateModuleIO.h line 271) -- likewise an unnamed
        // `sub_823B9840` in the exports; returns this+0x4040, the takedown-event output queue.
        const TakedownEventOutputQueueType* GetTakedownEventOutputQueue() const;
        // X360 0x823B9798 (read-lock;  "Not locked for reading", line 268)
        const ResourceRequestInterface*   GetResourceRequestInterface() const;
        // X360 0x82362B80 (write-lock; "Not locked for writing", line 272)
        TakedownEventOutputQueueType*     GetTakedownEventOutputQueue();
        // X360 0x8231D8A8 (write-lock; "Not locked for writing", line 296)
        GameStateToGuiInterface*          GetGameStateToGuiInterface();
        // ADDITIVE GROW (declare-only) for the BrnPaybackManager TU. The X360 PaybackManager bodies
        // (HandleHavingPayback / ProcessDirtyTrickEventQueue) post the per-car dirty-trick game-action
        // records onto the output buffer's variable-size game-action queue
        // (CgsModule::VariableEventQueue<13312,16> == the GameStateModuleIO GameActionQueue) via
        // AddEvent(&ev, type, size) / AddGameAction<T>. Concrete-typed twin of GetGameActionQueue()
        // (whose forward-declared incomplete GameActionQueue cannot be called through); returned
        // write-locked, body lands with the OutputBuffer TU.
        CgsModule::VariableEventQueue<13312, 16>* GetGuiOutputQueue();

        // ADDITIVE GROW (declare-only) for the BrnPaybackManager TU. X360 PaybackManager::Update
        // appends the manager's per-frame outbound dirty-trick queue into the output buffer's
        // GameState->Network interface (GetGameStateToNetworkInterface()->GetDirtyTrickQueue()->
        // Append(...)). Returns the embedded interface by pointer; body lands with the OutputBuffer TU.
        BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface* GetGameStateToNetworkInterface();
        // Read-lock ("Not locked for reading", line 289) -- const twin of the
        // above (this+0x4190). BridgeGameStateToNetwork hands it to the network post-sim input.
        const BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface* GetGameStateToNetworkInterface() const;
        // X360 0x823B9D80 (read-lock; "Not locked for reading", line 295) -- const twin of the above.
        // (class:BrnGameState catch-all TU; the BridgeGameStateToGui consumer reads it read-locked.)
        const GameStateToGuiInterface*    GetGameStateToGuiInterface() const;
        // X360 0x823630F0 (write-lock; "Not locked for writing", line 311)
        RaceCarRaceDistanceInterface*     GetRaceCarRaceDistanceInterface();
        // X360 0x82362D78 (write-lock; "Not locked for writing", line 293) -- write-side accessor for
        // the game-state-to-controller output interface (this+0x43AC). GameStateInviteManager::Update.
        // X360 0x823B9CD8 (read-lock; line 292) -- bridge read-side, this+0x43AC.
        const GameStateToControllerInterface* GetGameStateToControllerInterface() const;
        GameStateToControllerInterface*   GetGameStateToControllerInterface();
        // X360 0x823B9AE0 (read-lock; "Not locked for reading", line 283) -- read-side accessor for
        // the trigger-management input interface (this+0x9050). BridgeGameStateToWorld.
        const TriggerManagementInputInterface* GetTriggerManagementInputInterface() const;
        // X360 0x8231D758 (write-lock; "Not locked for writing", line 284) -- non-const twin of the
        // above (this+0x9050). ModeManager::StartGameMode writes it write-locked.
        TriggerManagementInputInterface*       GetTriggerManagementInputInterface();

        // ---- BridgeGameStateToWorld (X360 0x823E1890) read side ---------------------------
        // The four remaining sources that bridge reads off this buffer. The first two are real
        // X360 symbols the exports carry UNNAMED (recovered by their asserts' own
        // __FILE__/__LINE__ + the member offset each returns, exactly as GetGameActionQueue()
        // const / GetTakedownEventOutputQueue() const were); the last two are INLINED on the
        // X360 (the bridge computes `outputBuffer + 173240` / `+ 175976` in-line and passes the
        // address straight to the world setters -- see the two `addis r4,r30,3` pairs at
        // 0x823E1938 / 0x823E1948), so they carry no own address.
        //
        // X360 0x823B9B88 (read-lock; BrnGameStateModuleIO.h line 279) -- returns this+169068.
        const TriggerQueryInputInterface*      GetTriggerQueryInputInterface() const;
        TriggerQueryInputInterface*            GetTriggerQueryInputInterface(); // ARTIST82362CD0
        // X360 0x823BA038 (read-lock; BrnGameStateModuleIO.h line 310) -- returns this+173196.
        const RaceCarRaceDistanceInterface*    GetRaceCarRaceDistanceInterface() const;
        // Header-inline, with no lock assert: ARTIST has no symbol for any of the six scoring / online-scoring /
        // game-mode accessors, and none of their inlined sites carries assert code. BridgeGameStateToWorld computes
        // `outputBuffer + 173240` / `+ 175976` itself (0x823E1938 `addis r4,r30,3` / 0x823E1940 `addi r4,r4,-0x5B48`,
        // 0x823E1948 / 0x823E1950), BridgeGameStateToSound 0x823CDE84..0x823CDEAC computes +173240 / +175976 / +176344,
        // and the producer GameStateModule::CopyScoringDataToOutput 0x8236CDC0 (0x8236CDD4..0x8236CDE8) and
        // ModeManager::PreWorldUpdate 0x823537B8 compute the same addresses. The console spans are the storage widths
        // below (2736, 164 and 16 bytes); the typed views are checked in _AssertLayout.
        const ScoringOutputInterface*          GetScoringOutputInterface() const
        {
            return reinterpret_cast<const ScoringOutputInterface*>(&mScoringOutputInterfaceStorage);
        }
        const u8* GetUnboundPlayerScoreBytes() const;
        const OnlineScoringOutputInterface*    GetOnlineScoringOutputInterface() const
        {
            return reinterpret_cast<const OnlineScoringOutputInterface*>(&mOnlineScoringOutputInterfaceStorage);
        }
        // ---- write-side twins (A9 scoring-feed wave 2026-08-27) --------------------------
        // ALSO INLINED on X360, on the PRODUCER side this time: GameStateModule::
        // CopyScoringDataToOutput @0x8236CDC0 opens by materialising both addresses off its
        // OutputBuffer argument (`addis r26,r4,3 ; addi r26,r26,-0x5B48` == out+173240 and
        // `addis r29,r4,3 ; addi r29,r29,-0x5098` == out+175976, 0x8236CDD4..0x8236CDE8) and
        // hands them straight to ModeManager::WriteDataToOutput before writing the 12 scalars
        // itself. De-inlined to these named accessors so no reconstructed body pokes a byte
        // offset into a foreign buffer (hazards H9). The console holds the buffer's WRITE lock
        // across that whole span (GameStateModule::PreWorldUpdate @0x823A5328 does
        // `IOBuffer::LockForWrite(lpOutput)` at the top), so these carry the write-lock assert
        // the other write-side accessors on this class carry.
        ScoringOutputInterface*                GetScoringOutputInterface()
        {
            return reinterpret_cast<ScoringOutputInterface*>(&mScoringOutputInterfaceStorage);
        }
        OnlineScoringOutputInterface*          GetOnlineScoringOutputInterface()
        {
            return reinterpret_cast<OnlineScoringOutputInterface*>(&mOnlineScoringOutputInterfaceStorage);
        }
        const GameModeOutputInterface*         GetGameModeOutputInterface() const
        {
            return reinterpret_cast<const GameModeOutputInterface*>(&mGameModeOutputInterfaceStorage);
        }
        // The write-side twin (the ModeManager publish; same idiom as the scoring accessors).
        GameModeOutputInterface*               GetGameModeOutputInterface()
        {
            return reinterpret_cast<GameModeOutputInterface*>(&mGameModeOutputInterfaceStorage);
        }

        // ---- OutputBuffer TU accessors ----
        // X360 0x8231D560 (write-lock; line 269) -- non-const twin of GetResourceRequestInterface()
        ResourceRequestInterface*                GetResourceRequestInterface();
        // X360 0x8231D608 (write, line 275) / 0x823B98E8 (read, line 274)
        OutputBufferTimerRequestInterface*       GetTimerRequestInterface();
        const OutputBufferTimerRequestInterface* GetTimerRequestInterface() const;
        // X360 0x8231D6B0 (write, line 278) / 0x823B9990 (read, line 277)
        OutputBufferFrameRateTypeReqInterface*       GetFrameRateTypeRequestInterface();
        const OutputBufferFrameRateTypeReqInterface* GetFrameRateTypeRequestInterface() const;
        // X360 0x82362C28 (write, line 281) / 0x823B9A38 (read, line 280)
        OutputBufferGuiEventQueue*       GetGuiEventQueue();
        const OutputBufferGuiEventQueue* GetGuiEventQueue() const;

        // Active payback (meActivePaybackType @+173180, meActivePaybackAggressor @+173184)
        BrnNetwork::EPaybackType GetActivePaybackType() const;                          // 0x823B9E28 read, line 298
        void                     SetActivePaybackType(BrnNetwork::EPaybackType lePaybackType); // 0x82362E20 write, line 299
        ::EActiveRaceCarIndex    GetActivePaybackAggressor() const;                     // 0x823B9ED8 read, line 301
        void                     SetActivePaybackAggressor(::EActiveRaceCarIndex leAggressor);   // 0x82362ED0 write, line 302

        // Game-mode elapsed time (mGameModeElapsedTime @+173188)
        void                       SetGameModeElapsedTime(const CgsSystem::Time* lpTime);   // 0x82362F80 write, line 305 (DWARF `const Time*`)

        // Controller-active flag (mbControllerActive @+192490)
        bool GetControllerActive() const;            // 0x823B9F88 read, line 307
        void SetControllerActive(bool lbActive);     // 0x82363040 write, line 308

        // SetUpAllEventStarts interface valid flag (mbSetUpAllEventStartsInterfaceIsValid @+192488)
        bool GetSetUpAllEventStartsInterfaceIsValid() const;         // 0x823BA0E0 read, line 328
        void SetSetUpAllEventStartsInterfaceIsValid(bool lbValid);   // 0x82363198 write, line 329

        // ⭐ [event-starts producer wave 2026-08-27] THE INTERFACE THE FLAG ABOVE GUARDS.
        // X360-INLINED at both ends -- the console reaches it by the raw adjust and memcpys the
        // whole 0x20E0 object, so there is no standalone accessor symbol to match:
        //   producer  SendSetUpAllEventStartsMessage @0x82375E44
        //             `addis r3, r29, 3 / addi r3, r3, -0x4F10` == out + 0x2B0F0 (176368), 0x20E0 in
        //   consumer  BridgeGameStateToGui           @0x823EF1B8  the identical adjust, 0x20E0 out
        // De-inlined to this named pair so neither side pokes the buffer at an absolute offset.
        SetUpAllEventStartsInterface&       GetSetUpAllEventStartsInterface()       { return mSetUpAllEventStartsInterface; }
        const SetUpAllEventStartsInterface& GetSetUpAllEventStartsInterface() const { return mSetUpAllEventStartsInterface; }

        // SpecificGameModeEvent interface valid flag (mbSpecificGameModeEventInterfaceIsValid @+192489)
        bool GetSpecificGameModeEventInterfaceIsValid() const;       // 0x823BA190 read, line 334
        void SetSpecificGameModeEventInterfaceIsValid(bool lbValid); // 0x82363248 write, line 335

        // ⭐ [preset-races producer wave 2026-09-12] THE INTERFACE THE FLAG ABOVE GUARDS. Same
        // de-inlining as the event-starts pair: INLINED at both ends of the shipped build
        // (producer memcpy dst
        // `out + 0x2D1D0`, bridge memcpy src at the identical adjust, 0x1E18 both ways), so
        // there is no console symbol to match and neither side pokes an absolute offset.
        SpecificGameModeEventInterface&       GetSpecificGameModeEventInterface()       { return mSpecificGameModeEventInterface; }
        const SpecificGameModeEventInterface& GetSpecificGameModeEventInterface() const { return mSpecificGameModeEventInterface; }

    private:
        // --- data members at exact X360 byte offsets (absolute from `this`) ----
        u8  maPadToGameActionQueue[0x04 - sizeof(CgsModule::IOBuffer)];   // base end -> 0x0004
        u8  mGameActionQueueStorage[0x3414 - 0x04];                       // GameActionQueue              @ +0x0004
        u8  mResourceRequestInterfaceStorage[0x4024 - 0x3414];            // ResourceRequestInterface     @ +0x3414 (RequestInterface<3072>, 3088B -> +0x4024 = 16420)
        CgsSystem::TimerRequestInterface mTimerRequestInterface;         // +0x4024, 16 bytes
        CgsSystem::FrameRateTypeRequestInterface mFrameRateTypeRequestInterface; // +0x4034, 8 bytes
        // ⭐ [challenge-manager mount 2026-09-07] SPLIT. This used to be ONE opaque span
        //     u8 mTakedownEventOutputQueueStorage[0x43AC - 0x4040];   // 876 bytes
        // and the label was only half right: OutputBuffer::Construct's own console list (see the
        // body in the .cpp) reads `TakedownEvent<..,8>::Construct(this + 16448)` AND
        // `GameStateToNetworkInterface::Clear(this + 16784)`, i.e. TWO objects share that span.
        // 16784 == 0x4190 is confirmed independently by the accessor itself: X360 0x8231D800
        // (exported unnamed as sub_8231D800) asserts "Not locked for writing" with
        // __FILE__/__LINE__ = BrnGameStateModuleIO.h:290 and then returns `addi r3, r28, 0x4190`.
        // Its one caller in the ChallengeManager mount, WriteDataToOutput @0x82346CE8, names it in
        // the very next assert string: "lpOutput->GetGameStateToNetworkInterface()".
        //
        // ⚠️ HOST WIDTH, MEASURED on this x64 build: sizeof(EventQueue<TakedownEvent,8>) == 336,
        // an EXACT fit for the console's 16448..16784; sizeof(GameStateToNetworkInterface) == 544
        // against the console's 540 (16784..17324) -- the embedded EventQueue<DirtyTrickEvent,28>
        // head widens on LLP64. The seat is therefore sized at the HOST width, not the console's,
        // for the same reason mTriggerManagementInputInterface / mTriggerQueryInputInterface are
        // (they overshoot by 4 too): everything after slides 4 bytes past its console offset, which
        // is inert because every access to this buffer is BY NAMED MEMBER and the buffer is
        // heap-allocated at sizeof. Keeping the console's 540 would be the bug -- a 544-byte object
        // viewed through a 540-byte blob, overlapping mGameStateToControllerInterface.
        // _AssertLayout carries the static_assert that keeps that claim honest.
        static const s32 KI_GAME_STATE_TO_NETWORK_INTERFACE_SEAT_SIZE = 544; // console span is 0x43AC - 0x4190 == 540
        TakedownEventOutputQueueType mTakedownEventOutputQueue;          // console +0x4040, host size336
        // Typed by value so Construct can build it by name (its dirty-trick queue Construct
        // and its Clear are on the console's construct list); host size pinned to the seat
        // width above in _AssertLayout.
        BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface mGameStateToNetworkInterface; // console +0x4190 (16784)
        GameStateToControllerInterface mGameStateToControllerInterface;   // console +0x43AC (17324; bind + unbind request queues)
        u8  maPadToGameStateToGui[0x4450 - (0x43AC + sizeof(GameStateToControllerInterface))]; // -> +0x4450
        // ⭐ 2026-08-27 (stunt-races frontier round 2, defect D2): was
        //     u8 mGameStateToGuiInterfaceStorage[0x4840 - 0x4450];
        // an opaque 1008-byte span, and BECAUSE it was opaque OutputBuffer::Construct could not
        // run GameStateToGuiInterface::Construct on it (that line is in the console's own
        // construct list, and it sat in this body's "STILL NOT MADE" checklist). Every queue in
        // the interface therefore stayed mpEvents == NULL, and the first publisher to fire --
        // ModeManager::FinishCurrentMode -> AddFinishedRaceEvent, at the end of the first stunt
        // run -- wrote through the null. Run scratch/flow_run/20260827_134528/BrnGame.log:
        // "mpEvents != NULL" then EXCEPTION_ACCESS_VIOLATION WRITING 0x0. Typed by value here so
        // the Construct call is by-name, exactly as mTriggerManagementInputInterface above.
        //
        // ⚠️ HOST WIDTH, MEASURED on this x64 build: sizeof(GameStateToGuiInterface) == 1040
        // against the console's 1008-byte span (0x4840-0x4450). The nine BaseEventQueue<T> heads
        // widen from 12 to 16 bytes each on LLP64 (T* mpEvents 4 -> 8 plus alignment), which
        // pushes the trailing crash queue from console +480 to host +512 (re-measured 2026-09-23,
        // FX-GS2 G11-D5: that queue is now the typed EventQueue<RaceCarCrashEvent,8>, 528 bytes and
        // 16-aligned because RaceCarCrashEvent is alignas(16); it was 1032 / +504 as the opaque
        // u8[524] tail). Every member after this one therefore sits at least 32 bytes past its
        // console offset -- fine, and safe for the SAME
        // reason the trigger interfaces' 4-byte overshoot is: every access to this buffer is BY
        // NAMED MEMBER (nothing pokes it at an absolute offset), and the buffer is heap-allocated
        // at sizeof by GameStateModule::Construct's `new OutputBuffer()`. Keeping the console's
        // 1008-byte span here would have been the bug: a 1040-byte object viewed through a
        // 1008-byte blob, overlapping mGuiEventQueueStorage's first 32 bytes.
        GameStateToGuiInterface mGameStateToGuiInterface;                 // console +0x4450 (17488)
        OutputBufferGuiEventQueue mGuiEventQueue;                       // console +18496 .. +0x9050
        // ⛔ CORRECTED 2026-08-01 (BridgeGameStateToWorld wave). These two members used to be
        //     TriggerManagementInputInterface mTriggerManagementInputInterface;   // 16-byte placeholder
        //     u8 mPostGuiEventQueueStorage[173180 - (0x9050 + sizeof(...))];      // 136220-byte blob
        // -- a 16-byte stand-in followed by an unnamed blob labelled "post-GUI event queue".
        // NEITHER label was right. The console's own OutputBuffer::Construct list (transcribed at
        // the body in the .cpp) reads
        //     VariableEventQueue<131072,16>::Construct(this + 36944)   // == +0x9050
        //     InRemoveTriggerEvent<..,256>::Construct(this + 168032)   // == 36944 + 131088
        //     VariableEventQueue<4096,16>::Construct (this + 169068)
        // The first two ARE the committed TriggerManagementInputInterface aggregate at its own two
        // internal offsets, so it spans 36944..169068 (132124); the third is a trigger-QUERY input
        // interface (VariableEventQueue<4096,16>, 4112 bytes) filling 169068..173180 exactly, and
        // 169068 is precisely what the read-side accessor X360 0x823B9B88 returns. So the whole
        // 136236-byte region is two named interfaces, and the buffer's Construct could not build
        // either of them while they were an opaque blob. There is NO post-GUI event queue here.
        //
        // Both are real typed members now; the host sizes them (132128 + 4112 == 136240, four
        // bytes over the console's 136236 because the embedded remove queue pads differently on
        // x64). Everything after them therefore sits four bytes past its console offset -- which
        // is fine and is why the trailing comments say "console +N", not "+N": every access to
        // this buffer is BY NAMED MEMBER. Nothing in the tree pokes it at an absolute offset
        // (verified by grep over 173180/173196/173240/175976/192488).
        TriggerManagementInputInterface mTriggerManagementInputInterface; // console +0x9050 (36944)
        TriggerQueryInputInterface      mTriggerQueryInputInterface;      // console +169068 (4112)
        BrnNetwork::EPaybackType meActivePaybackType;                     // console +173180
        ::EActiveRaceCarIndex    meActivePaybackAggressor;                // console +173184
        CgsSystem::Time          mGameModeElapsedTime;                    // console +173188 (8B; DWARF :351 `Time`)
        // The tail, carved at the console's own anchors (all three spans are attested by
        // OutputBuffer::Construct's zero-fills / memsets and by the two inlined address
        // computations in BridgeGameStateToWorld). Each stays OPAQUE storage of the CONSOLE's
        // width, with a .cpp static_assert that the committed type fits -- see the ⚠️ note on
        // GetScoringOutputInterface's body for why the console width, not the host sizeof, is
        // the one that matters here.
        u8  mRaceCarRaceDistanceInterfaceStorage[173240 - 173196];        // console +173196 (44)
        u8  mScoringOutputInterfaceStorage[175976 - 173240];              // console +173240 (2736)
        u8  mOnlineScoringOutputInterfaceStorage[176140 - 175976];        // console +175976 (164)
        InterestInterface mInterestInterface;                             // console +176144 (200; DWARF mInterestInterface)
        u8  mGameModeOutputInterfaceStorage[176360 - 176344];             // console +176344 (16; phase C3b)
        // ⭐ [event-starts producer wave 2026-08-27] THE TAIL IS NOT UNMODELLED ANY MORE, and the
        // carve is EXACT rather than approximate. It used to be one 16128-byte
        // `maUnmodelledTailStorage[192488 - 176360]` blob; the two interfaces inside it are both
        // named by BridgeGameStateToGui @0x823EF1A0..0x823EF218, which reads each valid flag and
        // then memcpys a fixed span out of this buffer at a fixed adjust:
        //     out + 0x2B0F0 (176368), size 0x20E0 (8416)  -> GuiEventUpdateEventStarts   (id 203)
        //     out + 0x2D1D0 (184784), size 0x1E18 (7704)  -> GuiEventSpecificPresetRaces (id 205)
        // and 176360 + 8 + 8416 + 7704 == 192488 EXACTLY -- the two spans plus the 8-byte 16-align
        // hole in front of the first one fill the old blob with nothing left over, which is the
        // arithmetic that proves the carve rather than assuming it.
        // BOTH are typed now. SetUpAllEventStartsInterface is a complete type in
        // BrnGameStateSharedIO.h (included above) and its _AssertLayout pins sizeof == 0x20E0.
        // ⭐ [preset-races producer wave 2026-09-12] SpecificGameModeEventInterface was CONSOLE-
        // WIDTH OPAQUE storage pending "type it when its producer lands" -- the producer landed
        // (GameStateModule_SendSpecificPreSetRacesModes.cpp), and the host sizeof IS the console's
        // 7704: the Event record is 16 LandmarkIndex (2 bytes each) + three 4-byte words == 44
        // with no host padding, so Array<Event,175> is 175*44 + the count word == 0x1E18 exactly.
        // SpecificGameModeEventInterface::_AssertLayout pins that sizeof, so the two flag bytes
        // that follow cannot shift off the offsets three accessors already agree on.
        u8  maPadToSetUpAllEventStarts[176368 - 176360];                  // console +176360 (8; 16-align)
        SetUpAllEventStartsInterface   mSetUpAllEventStartsInterface;     // console +176368 (8416)
        SpecificGameModeEventInterface mSpecificGameModeEventInterface;   // console +184784 (7704)
        bool mbSetUpAllEventStartsInterfaceIsValid;                       // console +192488
        bool mbSpecificGameModeEventInterfaceIsValid;                     // console +192489
        bool mbControllerActive;                                          // console +192490

        // ⭐ [preset-races producer wave 2026-09-12] Compile-time guards for the buffer TAIL,
        // added with the typing of mSpecificGameModeEventInterface above. Both interfaces are
        // now real types rather than opaque spans, so a width change in either would slide the
        // three flag bytes -- which three accessors and both bridges agree on -- silently.
        // RELATIVE, not absolute: the host buffer's absolute offsets differ from the console's
        // (its base and several un-homed member types are not console-width), so what is pinned
        // here is the ADJACENCY the console's own offset arithmetic states. Private members, so
        // this has to be a member-fn context. NEVER CALLED.
        static void _AssertLayout()
        {
            CGS_STATIC_ASSERT((sizeof(ScoringOutputInterface) == (175976 - 173240)),
                          "ScoringOutputInterface matches the console's 2736-byte span");
            CGS_STATIC_ASSERT((sizeof(OnlineScoringOutputInterface) <= (176140 - 175976)),
                          "OnlineScoringOutputInterface must fit the console's +175976 span (164 bytes)");
            CGS_STATIC_ASSERT((sizeof(CgsSystem::TimerRequestInterface) == 16), "timer request native size");
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mTimerRequestInterface) == 0x4024), "timer request offset");
            CGS_STATIC_ASSERT((sizeof(CgsSystem::FrameRateTypeRequestInterface) == 8), "frame-rate request native size");
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mFrameRateTypeRequestInterface) == 0x4034), "frame-rate request offset");
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mTakedownEventOutputQueue) == 0x4040), "takedown queue offset");
            // The GameState->Network interface keeps the host seat width the members after it
            // were laid out against.
            // The two interfaces are ADJACENT, with nothing between them: the console span
            // between them is exactly one SetUpAllEventStartsInterface wide.
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mSpecificGameModeEventInterface)
                            - offsetof(OutputBuffer, mSetUpAllEventStartsInterface)
                          == sizeof(SetUpAllEventStartsInterface)),
                          "the two published interfaces are adjacent (184784 - 176368 == 0x20E0)");
            // And the three flag bytes sit immediately behind the second one, in this order.
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mbSetUpAllEventStartsInterfaceIsValid)
                            - offsetof(OutputBuffer, mSpecificGameModeEventInterface)
                          == sizeof(SpecificGameModeEventInterface)),
                          "the valid flags sit right behind the second interface (0x1E18 on)");
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mbSpecificGameModeEventInterfaceIsValid)
                          == offsetof(OutputBuffer, mbSetUpAllEventStartsInterfaceIsValid) + 1),
                          "mbSpecificGameModeEventInterfaceIsValid is the second flag byte");
            CGS_STATIC_ASSERT((offsetof(OutputBuffer, mbControllerActive)
                          == offsetof(OutputBuffer, mbSetUpAllEventStartsInterfaceIsValid) + 2),
                          "mbControllerActive is the third flag byte");
        }
    };

    // X360 0x823BA240 - write-lock setter deriving the controller button-state block (this+0x34) from
    // the per-player pad action TABLE (the caller passes &maActionInfo[0] == padRecord+0x18). Each bool
    // is the corresponding action slot's status bit (bit1 == pressed this frame, bit0 == held). Two
    // asserts: the write lock and a non-null source.
    //
    // Member names are the DecFIGS DWARF names (BrnGameStateSharedIO.h:912); the store ORDER below is
    // the X360 order, and the mapping between the two is argued in the ControllerInput banner in
    // BrnGameStateModuleIO.h. Note mbRaceModePressed (formerly the misnamed "mbBothSticksDeflected"):
    // it is the accelerator+brake analogue gesture, not a stick test -- SetButtonPressed is handed the
    // action table, which begins AFTER the pad record's four stick floats.
    inline void PreWorldInputBuffer::SetButtonPressed(const ControllerActionSource* lpActionInfo, bool lbPlayingOnlineGame,
                                               bool lbWheelInput)
    {
        // DWARF BrnGameStateModuleIO.h:393 / :394: the two streamed asserts of the header-resident body (ARTIST's copy
        // 0x823BA240 is what BridgeControllerToGameState calls). The two flags are in the signature (r5 / r6 of the
        // call) and ARTIST's body never reads them.
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateModuleIO.h", 393);
        CGS_ASSERT_STREAM_AT(lpActionInfo != 0, "No action info supplied\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateModuleIO.h", 394);
        (void)lbPlayingOnlineGame;
        (void)lbWheelInput;

        const u32 KU_PRESSED_BIT = 2;
        const u32 KU_HELD_BIT    = 1;

        // The stores in ARTIST's order (0x823BA340..0x823BA480).
        mControllerInput.mbUpPressed                = (lpActionInfo->mStatus14C & KU_PRESSED_BIT) != 0;
        mControllerInput.mbDownPressed              = (lpActionInfo->mStatus154 & KU_PRESSED_BIT) != 0;
        mControllerInput.mbLeftPressed              = (lpActionInfo->mStatus15C & KU_PRESSED_BIT) != 0;
        mControllerInput.mbRightPressed             = (lpActionInfo->mStatus164 & KU_PRESSED_BIT) != 0;
        mControllerInput.mbCancelPressed            = (lpActionInfo->mStatus1AC & KU_PRESSED_BIT) != 0;
        mControllerInput.mbLeftShoulderPressed      = (lpActionInfo->mStatus1B4 & KU_PRESSED_BIT) != 0;
        mControllerInput.mbLeftShoulderDown         = (lpActionInfo->mStatus1B4 & KU_HELD_BIT) != 0;
        mControllerInput.mbRightShoulderPressed     = (lpActionInfo->mStatus1BC & KU_PRESSED_BIT) != 0;
        mControllerInput.mbRightShoulderDown        = (lpActionInfo->mStatus1BC & KU_HELD_BIT) != 0;
        mControllerInput.mbAcceptPressed            = (lpActionInfo->mStatus18C & KU_PRESSED_BIT) != 0;
        mControllerInput.mbDirtyTrickPressed        = (lpActionInfo->mStatus05C & KU_PRESSED_BIT) != 0;
        // Impact time is the hold-right-bumper slow-mo, so the X360 stores slot 55's held bit twice.
        mControllerInput.mbImpactTimeDown           = (lpActionInfo->mStatus1BC & KU_HELD_BIT) != 0;
        // Showtime/crash mode is entered by holding BOTH bumpers.
        mControllerInput.mbCrashModePressed         =
            ((lpActionInfo->mStatus1B4 & KU_HELD_BIT) != 0) && ((lpActionInfo->mStatus1BC & KU_HELD_BIT) != 0);
        mControllerInput.mbStartPressed             = (lpActionInfo->mStatus16C & KU_PRESSED_BIT) != 0;
        mControllerInput.mbCrashbreakerPressed      = (lpActionInfo->mStatus024 & KU_PRESSED_BIT) != 0;
        mControllerInput.mbStartEventPressed        = (lpActionInfo->mStatus1D4 & KU_PRESSED_BIT) != 0;
        mControllerInput.mbAcceleratePressed        = (lpActionInfo->mStatus004 & KU_HELD_BIT) != 0;
        mControllerInput.mbMaxPlayerStatsCheatActivate = (lpActionInfo->mStatus1E4 & KU_PRESSED_BIT) != 0;
        mControllerInput.mbDPadLeftPressed          = (lpActionInfo->mStatus13C & KU_PRESSED_BIT) != 0;
        mControllerInput.mbSelectBackPressed        = (lpActionInfo->mStatus174 & KU_PRESSED_BIT) != 0;
        // 0x823BA454..0x823BA480: both analogue travels compared against flt_82003F40 (0.25f), the AND
        // stored to +0x45. Accelerator AND brake held == the offline event-start gesture.
        mControllerInput.mbRaceModePressed          =
            (lpActionInfo->mfAccelerateValue > KF_RACE_START_PRESSED_VALUE) && (lpActionInfo->mfBrakeValue > KF_RACE_START_PRESSED_VALUE);
    }

    // ---- free predicate over EGameModeType (X360 0x821F2B08) -----------------
    // (Declared here for completeness; body lives in BrnGameStateSharedIO.cpp where its
    // EGameModeType home -- BrnGameStateSharedIO.h -- is the owning header.)

} // namespace GameStateModuleIO
} // namespace BrnGameState

#ifndef CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE
#define CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateModuleIO.h"   // the header-inline accessors' assert path
#endif
#ifndef CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE
#define CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE "..\\..\\..\\GameSource\\GameState/BrnGameStateModuleIO.h"   // the header-inline accessors' assert path
#endif

namespace BrnGameState { namespace GameStateModuleIO {
// X360 0x823632F8 - read-lock accessor for the controller input (this+0x34).
inline const ControllerInput* PreWorldInputBuffer::GetControllerInput() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 377);
    return &mControllerInput;
}

// X360 0x8231CE28 - read-lock accessor for the timer-status payload (this+0x04).
inline const TimerStatusInterface* PreWorldInputBuffer::GetTimerStatusInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 133);
    return &mTimerStatusInterface;
}

// Write-lock setter copying the timer-status interface (this+0x04); the console inlines
// TimerStatusInterface::operator= as the field-by-field copy of both blocks.
inline void PreWorldInputBuffer::SetTimerStatusInterface(const TimerStatusInterface* lpSource)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 135);
    mTimerStatusInterface = *lpSource;
}

// X360 0x823C9550 - write-lock setter copying an InGamePlayerStatusInterface into this+0x2CC8.
// Forwards to the committed BrnNetwork InGamePlayerStatusInterface::operator= (X360 0x8236B020).
inline void PreWorldInputBuffer::SetPlayerStatusInterface(
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpSource)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 147);
    mPlayerStatusInterface = *lpSource;
}

// X360 0x823C53D0 - write-lock setter copying a PlayerResultsInterface into this+0x36B8.
// Forwards to the committed BrnNetwork PlayerResultsInterface::operator= (X360 0x823B8F68).
inline void PreWorldInputBuffer::SetNetworkPlayerResultsInterface(const NetworkPlayerResultsInterface* lpSource)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 150);
    mNetworkPlayerResultsInterface = *lpSource;
}

// X360 0x8231CD80 - read-lock accessor for the buffered game-event queue (this+0x4C).
inline const GameEventQueue* PreWorldInputBuffer::GetGameEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 130);
    // [gateui] `&member`, not a reinterpret_cast over a u8 seat -- the seat is the real type now.
    return &mGameEventQueue;
}

// X360 0x823B8C60 - write-lock (mutable) accessor for the game-event queue (this+0x4C).
inline GameEventQueue* PreWorldInputBuffer::GetGameEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 131);
    return &mGameEventQueue;
}

// X360 0x823B8E18 - write-lock accessor for the takedown-event input queue (this+0x660).
inline TakedownEventInputQueueType* PreWorldInputBuffer::GetTakedownEventInputQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 138);
    return &mTakedownEventInputQueue;
}

// X360 0x82362778 - read-lock accessor for the takedown-event input queue (this+0x660).
inline const TakedownEventInputQueueType* PreWorldInputBuffer::GetTakedownEventInputQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 137);
    return &mTakedownEventInputQueue;
}

// X360 0x8231D020 - read-lock accessor for the network player-results interface (this+0x36B8).
inline const NetworkPlayerResultsInterface* PreWorldInputBuffer::GetNetworkPlayerResultsInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 149);
    return &mNetworkPlayerResultsInterface;
}

// X360 0x8231CED0 - read-lock accessor for the network-to-game-state input interface (this+0x7B0).
inline const NetworkToGameStateInterface* PreWorldInputBuffer::GetNetworkToGameStateInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 140);
    return &mNetworkToGameStateInterface;
}

// X360 0x8231CF78 - read-lock accessor for the embedded in-game player-status interface
// (this+0x2CC8). The console body is the plain read-locked &member shape, decompiled whole:
//     if ( ((*a1 >> 4) & 1) == 0 )                       // the read-lock bit every getter here tests
//         ... FireAssert("Not locked for reading\n",
//                        "..\\..\\..\\GameSource\\GameState/BrnGameStateModuleIO.h", 146);
//     return a1 + 11464;                                 // 11464 == 0x2CC8
// 0x2CC8 is the console seat of mPlayerStatusInterface, so the return is &member, not a
// reinterpret_cast over a byte seat. Assert line 146 matches the declaration's recorded line.
// Consumers: BrnMugshotManager.cpp:218 and BrnModeManager_WorldTick.cpp:165.
inline const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface*
PreWorldInputBuffer::GetPlayerStatusInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 146);
    return &mPlayerStatusInterface;
}

// Read-lock accessor for the controller-to-game-state interface (console this+0x2BE8, assert
// line 143 of the header). The export names it GameStateModule::GetControllerToGameStateInterface;
// every call site passes the PreWorldInputBuffer and its asserts read
// "lpPreWorldInputBuffer->GetControllerToGameStateInterface()".
inline const ControllerToGameStateInterface* PreWorldInputBuffer::GetControllerToGameStateInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
        "Not locked for reading\n",
        CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 143);
    return &mControllerToGameStateInterface;
}

// ARTIST 823B8EC0..823B8F60, original BrnGameStateModuleIO.h:144.
// The assertion continues to the same canonical interface on failure.
inline ControllerToGameStateInterface* PreWorldInputBuffer::GetControllerToGameStateInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 144);
    return &mControllerToGameStateInterface;
}

// X360 0x8231D218 - read-lock accessor for the vehicle output interface (this+0x220).
inline const VehicleOutputInterface* PostWorldInputBuffer::GetVehicleOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 201);
    return &mVehicleOutputInterface;
}

// X360 0x823B9300 - write-lock accessor for the vehicle output interface (this+0x220).
inline VehicleOutputInterface* PostWorldInputBuffer::GetVehicleOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 202);
    return &mVehicleOutputInterface;
}

// X360 0x8231D0C8 - read-lock accessor for the game-event queue (this+0xA4B0).
inline const GameEventQueue* PostWorldInputBuffer::GetGameEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 195);
    // [gateui] `&member`, not a reinterpret_cast over a u8 seat -- the seat is the real type now.
    // This is the queue owner `bridge`'s BridgeWorldToGameState @0x823E5368 Appends the world's
    // per-frame game events into, and the one GameStateModule::PostWorldUpdate @0x8238F358 drains
    // into the module's carry queue.
    return &mGameEventQueue;
}

// X360 0x823B91B0 - write-lock accessor for the game-event queue (this+0xA4B0).
inline GameEventQueue* PostWorldInputBuffer::GetGameEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 196);
    return &mGameEventQueue;
}

// X360 0x8231D2C0 - read-lock accessor for the active-race-car output interface (this+0x7250).
inline const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
PostWorldInputBuffer::GetActiveRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 210);
    return &mActiveRaceCarOutputInterface;
}

// Write-lock twin, assert line 211.
inline PostWorldInputBuffer::RCEntityActiveRaceCarOutputInterface* PostWorldInputBuffer::GetActiveRaceCarOutputInterface()
{
    // ARTIST 0x823B94F8 (an unnamed export; called by BridgeWorldToGameState at 0x823E5400): the
    // streamed write-lock assert on line 211 (`li r5,0xd3`), file string 0x8202D918.
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 211);
    return &mActiveRaceCarOutputInterface;
}

// X360 0x8231D410 - read-lock accessor for the AI-car output interface (this+0xAAC0).
inline const AICarOutputInterface* PostWorldInputBuffer::GetAICarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 216);
    return &mAICarOutputInterface;
}

// X360 0x823B9648 - write-lock (mutable) accessor for the AI-car output interface (this+0xAAC0).
// Non-const twin of GetAICarOutputInterface() const.
inline AICarOutputInterface* PostWorldInputBuffer::GetAICarOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 217);
    return &mAICarOutputInterface;
}

// Write lock, assert line 220: the source is appended onto the traffic-type response queue
// (+0xBFA8) with the queue's own Append.
inline void PostWorldInputBuffer::AppendTrafficTypeResponseQueue(const TrafficTypeResponseQueue* lpQueue)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 220);
    mTrafficTypeResponseQueue.Append(*lpQueue);
}

// Read lock, assert line 219 (+0xBFA8). ARTIST 0x82362AD8 (an unnamed export: its only difference from this body is the name).
inline const PostWorldInputBuffer::TrafficTypeResponseQueue* PostWorldInputBuffer::GetTrafficTypeResponseQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 219);
    return &mTrafficTypeResponseQueue;
}

// X360 0x8231D170 - read-lock accessor for the race-car crash-event queue (this+0x10).
inline const RaceCarCrashEventQueue* PostWorldInputBuffer::GetRaceCarCrashEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 198);
    return &mRaceCarCrashEventQueue;
}

// Write-lock twin, assert line 199 (+0x10). ARTIST 0x823B9258 (an unnamed export).
inline RaceCarCrashEventQueue* PostWorldInputBuffer::GetRaceCarCrashEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 199);
    return &mRaceCarCrashEventQueue;
}

// X360 0x82362A30 - read-lock accessor for the trigger-entity-module output interface (this+0x6E34).
inline const TriggerEntityModuleOutputInterface* PostWorldInputBuffer::GetTriggerEntityOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 207);
    return &mTriggerEntityOutputInterface;
}

// X360 0x823B9450 - write-lock (mutable) twin accessor for the trigger-entity-module output
// interface (this+0x6E34).
inline TriggerEntityModuleOutputInterface* PostWorldInputBuffer::GetTriggerEntityOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 208);
    return &mTriggerEntityOutputInterface;
}

// Read lock, assert line 204: the contact-spy handle (+0x6E30). ARTIST 0x82362988 (an unnamed export).
inline const PostWorldInputBuffer::ContactSpyInterface* PostWorldInputBuffer::GetContactSpyInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 204);
    return &mContactSpyInterface;
}

// Write lock, assert line 205. ARTIST 0x823B93A8 (an unnamed export).
inline PostWorldInputBuffer::ContactSpyInterface* PostWorldInputBuffer::GetContactSpyInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 205);
    return &mContactSpyInterface;
}

// Read lock, assert line 213: the global race-car output interface (+0x9B40).
// X360 0x8231D368 (streamed read-lock assert at BrnGameStateModuleIO.h:213).
inline const PostWorldInputBuffer::RCEntityGlobalRaceCarOutputInterface* PostWorldInputBuffer::GetGlobalRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 213);
    return &mGlobalRaceCarOutputInterface;
}

// Write lock, assert line 214.
inline PostWorldInputBuffer::RCEntityGlobalRaceCarOutputInterface* PostWorldInputBuffer::GetGlobalRaceCarOutputInterface()
{
    // ARTIST 0x823B95A0 (unnamed; called at 0x823E5420): streamed write-lock assert, line 214
    // (`li r5,0xd6`), file string 0x8202D918.
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 214);
    return &mGlobalRaceCarOutputInterface;
}

// X360 0x8231D4B8 - write-lock accessor for the game-action queue (this+0x04).
inline GameActionQueue* OutputBuffer::GetGameActionQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 266);
    return reinterpret_cast<GameActionQueue*>(&mGameActionQueueStorage);
}

// X360 0x823B96F0 (exported unnamed as sub_823B96F0) - read-lock accessor for the game-action
// queue (this+0x04); assert __FILE__/__LINE__ = BrnGameStateModuleIO.h:265.
inline const GameActionQueue* OutputBuffer::GetGameActionQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 265);
    return reinterpret_cast<const GameActionQueue*>(&mGameActionQueueStorage);
}

// X360 0x823B9840 (exported unnamed as sub_823B9840) - read-lock accessor for the takedown-event
// output queue (this+0x4040); assert __FILE__/__LINE__ = BrnGameStateModuleIO.h:271.
inline const TakedownEventOutputQueueType* OutputBuffer::GetTakedownEventOutputQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 271);
    return &mTakedownEventOutputQueue;
}

// X360 0x823B9798 - read-lock accessor for the resource-request interface (this+0x3414).
inline const ResourceRequestInterface* OutputBuffer::GetResourceRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 268);
    return reinterpret_cast<const ResourceRequestInterface*>(&mResourceRequestInterfaceStorage);
}

// X360 0x82362B80 - write-lock accessor for the takedown-event output queue (this+0x4040).
inline TakedownEventOutputQueueType* OutputBuffer::GetTakedownEventOutputQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 272);
    return &mTakedownEventOutputQueue;
}

// X360 0x8231D800 (exported unnamed as sub_8231D800) - write-lock accessor for the
// GameState->Network interface (this+0x4190 == 16784). [challenge-manager mount 2026-09-07]
//
// RECOVERED IDENTITY, the same route GetGameActionQueue() const / GetTriggerQueryInputInterface()
// const were recovered by: the body is the "Not locked for writing\n" assert with
// __FILE__/__LINE__ = BrnGameStateModuleIO.h:290 followed by `addi r3, r28, 0x4190` and nothing
// else. Its caller ChallengeManager::WriteDataToOutput @0x82346CE8 supplies the NAME -- the very
// next assert string is "lpOutput->GetGameStateToNetworkInterface()" (BrnChallengeManager.cpp:0x6FB)
// on that call's own result -- and OutputBuffer::Construct's console list supplies the type
// (`GameStateToNetworkInterface::Clear(this + 16784)`).
//
// The member is HOST-width (544), not the console's 540-byte span -- see the note on the
// member in the header; OutputBuffer::_AssertLayout pins it.
inline BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface* OutputBuffer::GetGameStateToNetworkInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 290);
    return &mGameStateToNetworkInterface;
}

// Read-lock twin of the accessor above (exported unnamed): the
// "Not locked for reading\n" assert with __LINE__ 289 (the write-side one is 290), then
// `addi r3, r28, 0x4190`. BridgeGameStateToNetwork calls it on the read-locked game-state output.
// ARTIST 0x823B9C30 (an unnamed export): the streamed read-lock assert on line 289 with the absolute path.
inline const BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface* OutputBuffer::GetGameStateToNetworkInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 289);
    return &mGameStateToNetworkInterface;
}

// X360 0x823630F0 - write-lock accessor for the race-car race-distance interface (this+0x2A48C).
inline RaceCarRaceDistanceInterface* OutputBuffer::GetRaceCarRaceDistanceInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 311);
    return reinterpret_cast<RaceCarRaceDistanceInterface*>(&mRaceCarRaceDistanceInterfaceStorage);
}

// X360 0x823B9CD8 (exported unnamed as sub_823B9CD8) - read-lock accessor for the game-state-to-controller output
// interface (this+0x43AC); the assert's __FILE__/__LINE__ is BrnGameStateModuleIO.h:292 (DWARF h:418).
inline const GameStateToControllerInterface* OutputBuffer::GetGameStateToControllerInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 292);
    return &mGameStateToControllerInterface;
}

// X360 0x82362D78 (exported as the truncated name BrnGameState::GameStateModuleIO) - the write-lock twin, assert
// line 293 (DWARF h:421). ARTIST keeps it out of line: GameStateInviteManager::Update calls it twice.
inline GameStateToControllerInterface* OutputBuffer::GetGameStateToControllerInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 293);
    return &mGameStateToControllerInterface;
}

// X360 0x823B9AE0 - read-lock accessor for the trigger-management input interface (this+0x9050).
inline const TriggerManagementInputInterface* OutputBuffer::GetTriggerManagementInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 283);
    return &mTriggerManagementInputInterface;
}

// X360 0x8231D758 - write-lock (mutable) twin accessor for the trigger-management input interface
// (this+0x9050).
inline TriggerManagementInputInterface* OutputBuffer::GetTriggerManagementInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 284);
    return &mTriggerManagementInputInterface;
}

// X360 0x823B9B88 (exported unnamed as sub_823B9B88) - read-lock accessor for the trigger-query
// input interface (this+169068); assert __FILE__/__LINE__ = BrnGameStateModuleIO.h:279.
// RECOVERED IDENTITY, same route as GetGameActionQueue() const: the exports carry it unnamed, and
// the member it returns is pinned by the return offset (169068 == 36944 + 132124, i.e. exactly
// past the trigger-management interface) plus the console's own Construct call
// `VariableEventQueue<4096,16>::Construct(this + 169068)`.
// ARTIST 0x82362CD0, mutable twin (write-lock checked, streamed assert on line 287).
inline TriggerQueryInputInterface* OutputBuffer::GetTriggerQueryInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 287);
    return &mTriggerQueryInputInterface;
}

// ARTIST 0x823B9B88 (read lock, streamed assert on line 286).
inline const TriggerQueryInputInterface* OutputBuffer::GetTriggerQueryInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 286);
    return &mTriggerQueryInputInterface;
}

// X360 0x823BA038 (exported unnamed as sub_823BA038) - read-lock accessor for the race-car
// race-distance interface (this+173196); const twin of the 0x823630F0 write-side accessor.
inline const RaceCarRaceDistanceInterface* OutputBuffer::GetRaceCarRaceDistanceInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 310);
    return reinterpret_cast<const RaceCarRaceDistanceInterface*>(&mRaceCarRaceDistanceInterfaceStorage);
}

// X360 0x8231D560 - write-lock accessor for the resource-request interface (this+0x3414).
inline ResourceRequestInterface* OutputBuffer::GetResourceRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 269);
    return reinterpret_cast<ResourceRequestInterface*>(&mResourceRequestInterfaceStorage);
}

// X360 0x8231D608 - write-lock accessor for the timer-request interface (this+16420).
inline OutputBufferTimerRequestInterface* OutputBuffer::GetTimerRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
        "Not locked for writing\n",
        CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 275);
    return &mTimerRequestInterface;
}

// X360 0x823B98E8 - read-lock accessor for the timer-request interface (this+16420).
inline const OutputBufferTimerRequestInterface* OutputBuffer::GetTimerRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
        "Not locked for reading\n",
        CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 274);
    return &mTimerRequestInterface;
}

// X360 0x8231D6B0 - write-lock accessor for the frame-rate-type request interface (this+16436).
inline OutputBufferFrameRateTypeReqInterface* OutputBuffer::GetFrameRateTypeRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
        "Not locked for writing\n",
        CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE_RELATIVE, 278);
    return &mFrameRateTypeRequestInterface;
}

// X360 0x823B9990 - read-lock accessor for the frame-rate-type request interface (this+16436).
inline const OutputBufferFrameRateTypeReqInterface* OutputBuffer::GetFrameRateTypeRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 277);
    return &mFrameRateTypeRequestInterface;
}

// X360 0x82362C28 - write-lock accessor for the GUI event queue (this+18496).
inline OutputBufferGuiEventQueue* OutputBuffer::GetGuiEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 281);
    return &mGuiEventQueue;
}

// X360 0x823B9A38 - read-lock accessor for the GUI event queue (this+18496).
inline const OutputBufferGuiEventQueue* OutputBuffer::GetGuiEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 280);
    return &mGuiEventQueue;
}

// X360 0x823B9E28 - read-lock getter for meActivePaybackType (this+173180).
inline BrnNetwork::EPaybackType OutputBuffer::GetActivePaybackType() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 298);
    return meActivePaybackType;
}

// X360 0x82362E20 - write-lock setter for meActivePaybackType (this+173180).
inline void OutputBuffer::SetActivePaybackType(BrnNetwork::EPaybackType lePaybackType)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 299);
    meActivePaybackType = lePaybackType;
}

// X360 0x823B9ED8 - read-lock getter for meActivePaybackAggressor (this+173184).
inline ::EActiveRaceCarIndex OutputBuffer::GetActivePaybackAggressor() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 301);
    return meActivePaybackAggressor;
}

// X360 0x82362ED0 - write-lock setter for meActivePaybackAggressor (this+173184).
// (Verifier fix: was CGS_ASSERT_W, an undefined macro -> explicit Begin/Fire/End.)
inline void OutputBuffer::SetActivePaybackAggressor(::EActiveRaceCarIndex leAggressor)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 302);
    meActivePaybackAggressor = leAggressor;
}

// X360 0x82362F80 - write-lock setter for mGameModeElapsedTime (this+173188, two-word copy).
// (Verifier fix: was CGS_ASSERT_W -> explicit Begin/Fire/End.)
inline void OutputBuffer::SetGameModeElapsedTime(const CgsSystem::Time* lpTime)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 305);
    mGameModeElapsedTime = *lpTime;
}

// X360 0x823B9F88 - read-lock getter for mbControllerActive (this+192490).
inline bool OutputBuffer::GetControllerActive() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 307);
    return mbControllerActive;
}

// X360 0x82363040 - write-lock setter for mbControllerActive (this+192490).
// (Verifier fix: was CGS_ASSERT_W -> explicit Begin/Fire/End.)
inline void OutputBuffer::SetControllerActive(bool lbActive)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 308);
    mbControllerActive = lbActive;
}

// X360 0x823BA0E0 - read-lock getter for mbSetUpAllEventStartsInterfaceIsValid (this+192488).
inline bool OutputBuffer::GetSetUpAllEventStartsInterfaceIsValid() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 328);
    return mbSetUpAllEventStartsInterfaceIsValid;
}

// X360 0x82363198 - write-lock setter for mbSetUpAllEventStartsInterfaceIsValid (this+192488).
// (Verifier fix: was CGS_ASSERT_W -> explicit Begin/Fire/End.)
inline void OutputBuffer::SetSetUpAllEventStartsInterfaceIsValid(bool lbValid)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 329);
    mbSetUpAllEventStartsInterfaceIsValid = lbValid;
}

// X360 0x823BA190 - read-lock getter for mbSpecificGameModeEventInterfaceIsValid (this+192489).
inline bool OutputBuffer::GetSpecificGameModeEventInterfaceIsValid() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 334);
    return mbSpecificGameModeEventInterfaceIsValid;
}

// X360 0x82363248 - write-lock setter for mbSpecificGameModeEventInterfaceIsValid (this+192489).
// (Verifier fix: was CGS_ASSERT_W -> explicit Begin/Fire/End.)
inline void OutputBuffer::SetSpecificGameModeEventInterfaceIsValid(bool lbValid)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNGAMESTATEMODULEIO_H_FILE, 335);
    mbSpecificGameModeEventInterfaceIsValid = lbValid;
}
}}
