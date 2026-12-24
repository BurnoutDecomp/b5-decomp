// ============================================================================
// b5-decomp/src/GameSource/World/BrnWorldModuleIO.h
//
// Home of BrnWorldIO::UpdateInputBuffer and BrnWorldIO::UpdateOutputBuffer -- the
// World module's per-frame "Update" input/output IO-buffers (derive
// CgsModule::IOBuffer). The 32 ledger functions for class:BrnWorldIO::
// UpdateInputBuffer and the 46 for class:BrnWorldIO::UpdateOutputBuffer are the
// out-of-line accessors/mutators the X360 build emitted for these buffers (the
// const/non-const getters that did not get inlined, the queue Append* mergers,
// and the interface Set* writers).
//
// LAYOUT (FROZEN, X360-authoritative):
//   The member list + order is the DecFIGS DWARF for BrnWorldModuleIO.h:324..354
//   (UpdateInputBuffer private members). The leading per-active-race-car arrays sit
//   at proven byte offsets (the X360 SetRaceCar*/SetLostContact/SetCarSelectStatus
//   bodies store at this+2/this+18/this+34/.../this+74), pinned below with
//   static_asserts in _AssertLayout(). The IOBuffer base is a single status byte;
//   MSVC pads it to +2 before the first u16 array exactly as the X360 layout does.
//
//   The large per-frame interface/queue payloads (VehicleInputInterface,
//   TakedownEventQueue, the trigger/traffic/crash/scoring/replay interfaces, ...) are
//   modelled as minimal-complete sized slices in their canonical-spelling local
//   namespaces. Per the project minimal-slice pattern (see the sibling
//   BrnRaceCarEntityModuleIO.h traffic slices) they are embedded BY VALUE and accessed
//   only BY NAME -- the accessor bodies return &member / forward to a member method, so
//   the byte-exact internal size of each payload is NOT load-bearing for this TU and is
//   grown additively by each payload's own canonical TU. The accessor lock semantics,
//   the member touched, and the store-for-store mutation ARE the parity contract here.
//
// ACCESSOR SHAPE (X360 binary, authoritative): every body tests the buffer status flag
// then acts on the named member. Lock bit -> const-ness / message:
//   ">>3 &1" (eStatusLockedForWrite 0x08) => write-lock, "Not locked for writing",
//                                            mutable getter / Append / Set mutator;
//   ">>4 &1" (eStatusLockedForRead  0x10) => read-lock,  "Not locked for reading",
//                                            const getter.
#pragma once

#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"
#include "types.hpp"                                              // s8/s16/s32/u8/u16/u32/f32
#include "GameShared/GameClasses/Core/CgsAssert.h"                // CGS_ASSERT (per-race-car inline getters)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"

// ARTIST WorldModule::BridgeInputToEntityModules at 0x827ADF88 uses this header path.
#ifndef CGS_ARTIST_WORLD_MODULE_IO_H_FILE
#define CGS_ARTIST_WORLD_MODULE_IO_H_FILE "..\\..\\..\\GameSource\\World/BrnWorldModuleIO.h"
#endif
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"            // CgsModule::IOBuffer base
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue<N,16>
#include "GameShared/GameClasses/Module/CgsEventQueue.h"          // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"               // CgsGui::GuiEventQueueBase<N,16> (GuiEventInputQueue)
#include "GameSource/GameState/BrnGameEvents.h"                   // BrnGameState::GameStateModuleIO::GameEventQueue (GameEventQueue)
#include "GameSource/BurnoutConstants.h"                          // EActiveRaceCarIndex, EGlobalRaceCarIndex

// ---- UpdateOutputBuffer member-type homes (all committed, reused by name) ----
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_TriangleCache.h"                   // CgsSceneManager::SceneManagerIO::TriangleCacheInterface
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModuleIO.h"                          // CgsAttribSys::AttribSysIO::AttribSysRequestInterface (<2048>-shaped)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"                  // BrnPhysics::Vehicle::VehicleOutputInterface / VehicleManagerOutputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h"             // BrnPhysics::Vehicle::VehicleDriverInputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"                   // BrnPhysics::Vehicle::VehicleInputInterface (mVehicleInputInterface, retyped 2026-08-09)
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"                                // BrnPhysics::ContactSpy::ContactSpyInterface
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h"          // BrnPhysics::Deformation::DeformationOutputInterface
#include "GameSource/Physics/PropManager/SharedIO/BrnPropEvents.h"                                 // BrnPhysics::Props::PropUpdateNotification
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"                                  // BrnResource::GameDataIO::RequestInterface<N>
#include "GameSource/GameState/BrnBaseGameActionQueue.h"                                               // BaseGameActionQueue<13312>
#include "GameSource/Director/Camera/Utils/BrnDebugController.h"                                     // BrnDirector::Camera::Utils::DebugController
#include "GameSource/Director/SharedIO/BrnDirectorVehicleInputInterface.h"                         // BrnDirector::BrnDirectorVehicleInputInterface
#include "GameSource/Effects/SharedIO/BrnEffectsEnvironmentInterface.h"                            // BrnEffects::EffectsEnvironmentInterface
#include "GameSource/Replays/BrnReplayRequestInterface.h"                                          // BrnReplays::ReplayIO::RequestInterface
#include "GameSource/Director/Camera/Utils/BrnDebugController.h"                                   // BrnDirector::Camera::Utils::DebugController
#include "GameSource/Replays/BrnReplayStatusInterface.h"                                           // BrnReplays::ReplayIO::StatusInterface
#include "GameSource/Sound/Module/SharedIO/BrnSoundRootSharedIO.h"                                 // BrnSound::Module::Io::SoundWorldLoadEvent
#include "GameSource/World/AI/SharedIO/BrnAICarOutputInterface.h"                                  // BrnAI::AIModuleIO::AICarOutputInterface
#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"                                         // BrnAI::RouteMapModuleIO::RouteResponseQueue
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleNetworkIOInterfaces.h"               // BrnWorld::CrashIO::NetworkOutputInterface
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModuleIO.h"                 // BrnWorld::PropEntityIO::PropVFXLocatorEvent
#include "GameSource/World/EntityModules/PropEntityModule/SharedIO/BrnPropBecamePhysicalEvent.h"   // BrnWorld::PropEntityIO::PropBecamePhysicalEvent
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActive/Global race-car output interfaces + AudioCarDataLoadedEvent
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficDirectorInterfaces.h"  // BrnTraffic::BrnTrafficIO::TrafficDirectorOutputInterface
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficNetworkInterfaces.h"   // BrnTraffic::BrnTrafficIO::TrafficNetworkOutputInterface / TrafficNetworkInputInterface
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnPlayerVehicleControls.h"    // BrnWorld::PlayerVehicleControls
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficSoundInterfaces.h"     // BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficTypeInterface.h"       // BrnTraffic::BrnTrafficIO::TrafficTypeResponse
#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO.h"           // BrnWorld::TriggerEntityModuleIO::TriggerEntityModuleOutputInterface
#include "GameSource/World/EntityModules/TriggerEntityModule/SharedIO/BrnTriggerEntityModuleInputInterface.h" // BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface
#include "GameSource/World/EntityModules/WorldEntityModule/SharedIO/BrnWorldEntityRequestInterface.h"  // BrnWorld::WorldEntityIO::RequestInterface
#include "GameSource/World/EntityModules/WorldEntityModule/SharedIO/BrnWorldEntityStatusInterface.h"   // BrnWorld::WorldEntityIO::StatusInterface
#include "GameSource/GameState/TakedownManager/BrnTakedownManagerTypes.h"                          // BrnGameState::TakedownEvent
#include "GameSource/GameState/BrnGameStateSharedIO.h"                                             // BrnGameState::GameStateModuleIO::RaceCarRaceDistanceInterface

#include <cstddef>   // offsetof
#include <cstring>   // memcpy

// EPaybackType is a network enum homed elsewhere; only its name/width is needed here.
namespace BrnNetwork { enum EPaybackType ; }

namespace BrnWorldIO
{
    // BrnWorldModuleIO.h:67-68
    const s32 KI_WORLD_EVENT_QUEUE_MAX_SIZE        = 4096;
    const s32 KI_WORLD_RENDER_EVENT_QUEUE_MAX_SIZE = 32768;

    // ------------------------------------------------------------------------
    // Minimal-complete sized payload slices (canonical-spelling local namespaces).
    // Each carries the small surface the X360 accessor bodies actually invoke:
    //   - interface payloads: an Append(const T*) / Set(const T*) merge-or-copy entry;
    //   - the trigger/game-action queues: VariableEventQueue<N,16> typedefs reused by name.
    // Real layouts/sizes are grown by each payload's own TU; sizes here are NOMINAL.
    // ------------------------------------------------------------------------

    // ⭐⭐ RETYPED 2026-08-09 (feed wave) -- THIS WAS A 256-BYTE NOMINAL SLICE STANDING IN FOR A
    // ~142 KB INTERFACE, AND IT WAS ABOUT TO BE Append()ED THROUGH.
    // The canonical home IS committed (BrnPhysics::Vehicle::VehicleInputInterface, the same type
    // the physics module's own InputBuffer already typedefs), and its X360-attested Append
    // @0x823C87C0 -- the "distinct VehicleInputInterface::Append symbol" the old note said had
    // not been recovered -- is bodied now (14 per-queue merges out to console byte +141376).
    // WorldModule::BridgeInputToPhysicsModule @0x827AB830 does
    //     physicsInput->GetVehicleInputInterface()->Append( worldInput->GetVehicleInputInterface() )
    // so the two sides MUST be the same type: reinterpret_cast'ing the 256-byte slice to the real
    // interface would have walked fourteen queue headers ~138 KB past the end of the slice.
    // Retyping also restores what the old note itself said the console does -- X360
    // UpdateInputBuffer::Construct @0x827C9E90 calls the REAL
    // BrnPhysics::Vehicle::VehicleInputInterface::Construct on this member (+96), which seats the
    // fifteen embedded EventQueues' mpEvents; the zero-fill stand-in never did.
    // The update input buffer stack is 16 MB, so the buffer growth is absorbed.
    typedef BrnPhysics::Vehicle::VehicleInputInterface VehicleInputInterface;

    // VehicleDriverInputInterface: canonical home is committed
    // (GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h). X360
    // AppendVehicleDriverInputInterface forwards `this` (the interface's base, i.e. its leading
    // mDriverUpdateQueue member) straight into BrnPhysics::Vehicle::VehicleDriverInputInterface::
    // Append, a thin queue-merge -- modelled via the committed type's own
    // GetUpdateDriverQueue()->Append(...) in the accessor body below.
    typedef BrnPhysics::Vehicle::VehicleDriverInputInterface VehicleDriverInputInterface;

    // Trigger query input interface = VariableEventQueue<4096,16> (X360 Append into +293412
    // dispatches CgsModule::VariableEventQueue<4096,16>::Append). Reused by name.
    typedef CgsModule::VariableEventQueue<KI_WORLD_EVENT_QUEUE_MAX_SIZE, 16> TriggerQueryInputInterface;

    // Trigger management input interface: the canonical home IS committed
    // (BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface, add queue
    // VariableEventQueue<131072,16> @+0 + EventQueue<InRemoveTriggerEvent,256> @+131088).
    // UpdateInputBuffer::Construct @0x827C9E90 proves this member IS that aggregate: it runs
    //   VariableEventQueue<131072,16>::Construct(this+161288)
    //   InRemoveTriggerEvent_256_::Construct(this+292376)      // == +161288 + 131088
    // i.e. exactly the committed aggregate's two embedded queues at its own two offsets.
    // (Was an opaque 64-byte slice; the WorldBridgeInputToEntityModules consumer already
    // reinterpret_cast it to the real type, so this retype also retires that cross-home cast.)
    typedef BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface TriggerManagementInputInterface;

    // ARTIST 0x823B487C copies the two real timer status records field by field.
    typedef CgsSystem::TimerStatusInterface TimerStatusInterface;

    // RaceCarRaceDistanceInterface: DWARF BrnWorldModuleIO.h:117 `typedef RaceCarRaceDistanceInterface
    // RaceCarRaceDistanceInterface;`, the GameState module's own class (BrnGameStateSharedIO.h:663, 10 words).
    // UpdateInputBuffer::Construct calls ITS Clear on the member (+317496, ARTIST 0x82357470) and
    // SetRaceCarRaceDistanceInterface copies the 10 words.
    typedef BrnGameState::GameStateModuleIO::RaceCarRaceDistanceInterface RaceCarRaceDistanceInterface;

    // ScoringInterface (X360 SetScoringInterface XMemCpy 2736 bytes into +317536).
    struct ScoringInterface
    {
        // X360 Construct clears the whole interface with a literal memset(+317536, 0, 2736).
        void Clear() { std::memset(maData, 0, sizeof(maData)); }
        u8 maData[2736];     // X360 SetScoringInterface copies 2736 bytes
    };

    // OnlineScoringInterface (X360 SetOnlineScoringInterface memcpy 164 bytes into +322384).
    struct OnlineScoringInterface
    {
        // X360 UpdateInputBuffer::Construct tail: the eight-word block at interface+32 is
        // seeded to -1 (the per-active-race-car online-scoring slot ids, the same
        // "invalid index" sentinel the sibling arrays use). The rest of the interface is
        // covered by Construct's zero-fill. The interior is not named yet (its own TU owns
        // the layout), so the seed is written through the payload by offset [FLAG].
        void Construct();
        u8 maData[164];      // X360 SetOnlineScoringInterface copies 164 bytes
    };

    // The traffic-network input interface is the real BrnTraffic::BrnTrafficIO one (queue of
    // ActivateHullEvent + mbDiverged); SetTrafficNetworkInterface clear-merges the queue and
    // copies the flag by name.
    typedef BrnTraffic::BrnTrafficIO::TrafficNetworkInputInterface TrafficNetworkInputInterface;

    // CrashNetworkInputInterface: canonical home is committed
    // (GameSource/World/CrashModule/SharedIO/BrnCrashModuleNetworkIOInterfaces.h). X360
    // SetCrashNetworkInterface forwards to BrnWorld::CrashIO::NetworkInputInterface::operator=
    // (bitset copy + per-race-car queue clear+merge), which is the committed type's own
    // operator=.
    typedef BrnWorld::CrashIO::NetworkInputInterface CrashNetworkInputInterface;

    // The player controls are the real 60-byte BrnWorld::PlayerVehicleControls.
    typedef BrnWorld::PlayerVehicleControls PlayerVehicleControls;

    // DebugController (X360 Get const at +317324 read-lock, Get non-const at +317324 write-lock): the camera utilities' controller
    // snapshot (PS3 BridgeControllerToWorld ends in BrnDebugController.h:172 SetControllerInfo on the getter's result), 172 bytes,
    // +317324..+317496.
    typedef BrnDirector::Camera::Utils::DebugController DebugController;

    // ReplayStatusInterface: canonical home is committed (GameSource/Replays/
    // BrnReplayStatusInterface.h). X360 SetReplayStatusInterface forwards to
    // BrnReplays::ReplayIO::StatusInterface::operator= (member-wise copy: status flags, all 6
    // reels, the two current-reel indices, and the trailing debug alpha), the committed type's
    // own operator=.
    typedef BrnReplays::ReplayIO::StatusInterface ReplayStatusInterface;

    // RequestInterface (mWorldEntityRequestInterface; X360 returns &member, both const R and
    // non-const W overloads). The canonical home IS committed
    // (BrnWorld::WorldEntityIO::RequestInterface == two bools, mbInvalidateCollisionWorld /
    // mbValidateCollisionWorld) and the X360 pins it EXACTLY: GetWorldEntityRequestI
    // @0x823B4D48 returns this+320273 and UpdateInputBuffer::Construct @0x827C9E90 zeroes
    // precisely the two bytes +320273/+320274 right after the mbControllerActive byte at
    // +320272. Retyped from the old opaque 64-byte slice (which also retires the
    // WorldBridgeInputToEntityModules cross-home cast).
    typedef BrnWorld::WorldEntityIO::RequestInterface WorldEntityRequestInterface;

    // GameActionQueue / TakedownEventQueue are large variable-size queues whose Append merges a
    // source queue. GameActionQueue = VariableEventQueue<13312,16> (X360 +147572 Append).
    // The game state's own queue type: DWARF lists AddGameAction<..> on UpdateInputBuffer::GetGameActionQueue()'s result
    // (TranslateNetworkEventsToWorld, GameBridgeNetworkToX.cpp:359).
    typedef BrnGameState::GameStateModuleIO::BaseGameActionQueue<13312> GameActionQueue;

    // TakedownEventQueue: X360 +160952 Append dispatches BrnGameState::TakedownEvent_::Append,
    // which is the committed CgsModule::EventQueue<BrnGameState::TakedownEvent, 8> instantiation's
    // (== BaseEventQueue<TakedownEvent>) own Append merge (GameSource/GameState/TakedownManager/
    // BrnTakedownManagerTypes.h + EventQueue_TakedownEvent_8.cpp). Reused by name.
    typedef CgsModule::EventQueue<BrnGameState::TakedownEvent, 8> TakedownEventQueue;

    // ========================================================================
    // BrnWorldIO::UpdateInputBuffer  (DWARF BrnWorldModuleIO.h:184)
    // ========================================================================
    struct UpdateInputBuffer : public CgsModule::IOBuffer
    {
        // ---- DWARF typedef spellings (class-local) --------------------------------
        // :342 mInWorldEventQueue == VariableEventQueue<4096,16> (DWARF :91).
        typedef CgsModule::VariableEventQueue<KI_WORLD_EVENT_QUEUE_MAX_SIZE, 16> InWorldEventQueue;
        // :352 mAudioCarDataLoadedQueue == EventQueue<AudioCarDataLoadedEvent,16> (DWARF :173).
        typedef CgsModule::EventQueue<BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent, 16>
                                                                   AudioCarLoadedDataQueue;
        // :353 mRaceRouteRequestQueue -- DWARF InputBuffer::RaceRouteRequestQueue aliases the
        // committed BrnAI::RouteMapModuleIO::RaceRouteRequestQueue (== EventQueue<RaceRouteRequest,1>,
        // BrnRouteMapModuleIO.h:231).
        typedef BrnAI::RouteMapModuleIO::RaceRouteRequestQueue     RaceRouteRequestQueue;

        // ---- lifecycle (X360 0x827C9E90; the IOBufferStack CreateIOBuffer<T> path runs it) --
        // NOTE: the address is NOT in the .ida-exports name index -- it is named in the
        // xrefs of CgsModule::IOBufferStack::CreateIOBuffer<BrnWorldIO::UpdateInputBuffer>
        // @0x823AD5F8 (which also gives the X360 sizeof: 322560) and recovered by headless
        // IDA over the ARTIST database.
        void Construct();   // X360 0x827C9E90
        // The IOBufferStack DestroyIOBuffer<T> path runs it (body BrnWorldModuleIO_wBT_01.cpp).
        void Destruct();

        // ---- AI race-route-request queue (consumed by WorldModule::BridgeInputToAIModule) ----
        const RaceRouteRequestQueue* GetRaceRouteRequestQueue() const;                           // :255 R (0x827A3510, "Upda")

        // ---- per-active-race-car colour / paint / contact / select state -----------
        void SetRaceCarColourIndex(EActiveRaceCarIndex leActiveRaceCarIndex, u16 lu16ColourIndex);       // :203 (W store-only)
        void SetRaceCarPaintFinishIndex(EActiveRaceCarIndex leActiveRaceCarIndex, u16 lu16PaintIndex);   // :216 (W store-only)
        void SetLostContact(EActiveRaceCarIndex leActiveRaceCarIndex);                                   // :228 (W store-only)
        void SetRegainedContact(EActiveRaceCarIndex leActiveRaceCarIndex);                               // :236 (W store-only)
        void SetCarSelectStatus(EActiveRaceCarIndex leActiveRaceCarIndex, bool lbStatus);                // :245 (W store-only)

        // ---- vehicle input interfaces ---------------------------------------------
        const BrnWorldIO::VehicleInputInterface*       GetVehicleInputInterface() const;                // :259 R (inlined; provided for completeness)
        void                                           AppendVehicleInputInterface(const BrnWorldIO::VehicleInputInterface*);       // :260 W
        const BrnWorldIO::VehicleDriverInputInterface* GetVehicleDriverInputInterface() const;           // :262 R (0x827A3660 GetVehicl)
        void                                           AppendVehicleDriverInputInterface(const BrnWorldIO::VehicleDriverInputInterface*); // :263 W

        // ---- game-action queue ----------------------------------------------------
        GameActionQueue*       GetGameActionQueue();                                                     // :266 W (0x823B4738 GetG)
        void                   AppendGameActionQueue(const GameActionQueue*);                            // :267 W (0x823C8B80)

        // ---- timer status ---------------------------------------------------------
        void                   SetTimerStatusInterface(const TimerStatusInterface*);                     // :270 W

        // ---- takedown event queue -------------------------------------------------
        void                   AppendTakedownEventQueue(const TakedownEventQueue*);                      // :273 W (0x823C8C38)

        // ---- trigger management interface ------------------------------------------
        // X360 0x823DB778 (:276 W, "Not locked for writing"). Body is the aggregate's own
        // two-queue merge: VariableEventQueue<131072,16>::Append on the add queue (this+161288)
        // then InRemoveTriggerEvent_::Append on the remove queue (this+292376 == +161288+131088)
        // from source+131088. Producer: BridgeGameStateToWorld @0x823E1890.
        void                   AppendTriggerManagementInputInterface(const TriggerManagementInputInterface*); // :276 W (0x823DB778)

        // ---- trigger query interface ----------------------------------------------
        void                   AppendTriggerQueryInputInterface(const TriggerQueryInputInterface*);      // :279 W (0x823C8CF0)

        // ---- traffic / crash network interfaces -----------------------------------
        const TrafficNetworkInputInterface* GetTrafficNetworkInterface() const;                         // :284 R (0x827A3AF8 Get)
        void                                SetTrafficNetworkInterface(const TrafficNetworkInputInterface*); // :285 W (0x823C8DA8)
        const CrashNetworkInputInterface*   GetCrashNetworkInterface() const;                            // :287 R (0x827A3BA0 GetCrashNetworkIn)
        void                                SetCrashNetworkInterface(const CrashNetworkInputInterface*); // :288 W (0x823C8E70)

        // ---- debug controller -----------------------------------------------------
        const DebugController* GetDebugController() const;                                               // :290 R (0x827BBE48 GetDebugContro)
        DebugController*       GetDebugController();                                                     // :291 W (0x823B49B0)

        // ---- race-car race-distance interface -------------------------------------
        const RaceCarRaceDistanceInterface* GetRaceCarRaceDistanceInterface() const;                     // :294 R (0x827A3C48, "UpdateInputBuff")
        void                   SetRaceCarRaceDistanceInterface(const RaceCarRaceDistanceInterface*);     // :295 W (0x823B4A58)

        // ---- scoring interfaces ---------------------------------------------------
        const ScoringInterface* GetScoringInterface() const;                                            // :297 R (0x827A3CF0 Ge)
        void                    SetScoringInterface(const ScoringInterface*);                            // :298 W (0x823B4B28)
        void                    SetOnlineScoringInterface(const OnlineScoringInterface*);                // :301 W (0x823B4BE0)

        // ---- controller-active flag -----------------------------------------------
        bool GetControllerActive() const;                                                               // :303 R (0x827A3E40)
        void SetControllerActive(bool);                                                                 // :304 W (0x823B4C98)

        // ---- world-entity request interface ---------------------------------------
        WorldEntityRequestInterface*       GetWorldEntityRequestInterface();                            // :307 W (0x823B4D48 GetWorldEntityRequestI)
        const WorldEntityRequestInterface* GetWorldEntityRequestInterface() const;                      // :308 R (0x827A3EF0 GetWorldEntityRe)

        // ---- replay status interface ----------------------------------------------
        const ReplayStatusInterface* GetReplayStatusInterface() const;                                  // :310 R (0x827A3F98 GetReplayStatusInter)
        void                         SetReplayStatusInterface(const ReplayStatusInterface*);             // :311 W (0x823B4DF0)

        // ---- player vehicle controls ----------------------------------------------
        void SetPlayerVehicleControls(const PlayerVehicleControls*);                                    // :282 W (0x823B48F8)

        // ---- active payback -------------------------------------------------------
        void SetActivePaybackType(BrnNetwork::EPaybackType);                                            // :317 W (0x823B4F50)
        void SetActivePaybackAggressor(EActiveRaceCarIndex);                                            // :319 W (0x823B5000)

        // ---- ADDITIVE GROW (WorldBridgeInputToEntityModules TU): the consumer-side --
        // getters BridgeInputToEntityModules @0x827ADF88 drains the buffer through.
        //
        // (a) Out-of-line const (read-lock) getters -- real X360 symbols, their own
        //     ledger functions (declaration-only here). Truncated Hex-Rays names are
        //     resolved by the member each returns / the setter each pairs with.
        const TimerStatusInterface*             GetTimerStatusInterface() const;             // :271 R (asm-named)
        const PlayerVehicleControls*            GetPlayerVehicleControls() const;            // :283 R (asm-named)
        BrnNetwork::EPaybackType                GetActivePaybackType() const;                // :316 R (0x827A40E8, asm-named)
        EActiveRaceCarIndex                     GetActivePaybackAggressor() const;           // :318 R (0x827A4198, X360 baked line 319)
        const TakedownEventQueue*               GetTakedownEventQueue() const;               // :272 R (IDA "UpdateInputBuffer_")
        const OnlineScoringInterface*           GetOnlineScoringInterface() const;           // :300 R (IDA sub_827A3D98)
        const TriggerManagementInputInterface*  GetTriggerManagementInputInterface() const;  // :276 R (IDA "UpdateInputB")
        const TriggerQueryInputInterface*       GetTriggerQueryInputInterface() const;       // :278 R (IDA sub_827A39A8)
        const GameActionQueue*                  GetGameActionQueue() const;                  // :265 R (IDA "UpdateInputBuffer")
        // X360 0x827A4040 (IDA sub_827A4040; returns this+321840 == &mAudioCarDataLoadedQueue,
        // asserting THIS header's read lock). Second half of
        // WorldModule::BridgeActionsToRaceCarModule @0x827ABF40.
        const AudioCarLoadedDataQueue*          GetAudioCarDataLoadedQueue() const;          // R (IDA sub_827A4040)
        AudioCarLoadedDataQueue*                GetAudioCarDataLoadedQueue();                // W (the IDA-truncated sub_823B4EA8 -- BridgeSoundToWorld @0x823CDC98's write-side twin; phase C3)

        // (b) Per-active-race-car getters -- X360 HEADER-INLINES (the bridge's asm has
        //     no bl for them, only the range-assert pairs citing THIS header's X360
        //     lines, folded to static text below per the project assert convention).
        u16 GetRaceCarColourIndex(EActiveRaceCarIndex leActiveRaceCarIndex) const            // X360 h:696/:697
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 696);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 697);
            return mau16RaceCarColourIndex[leActiveRaceCarIndex];
        }
        bool IsRaceCarColourIndexValid(EActiveRaceCarIndex leActiveRaceCarIndex) const       // X360 h:715/:716
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 715);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 716);
            return mabRaceCarColourIndexValid[leActiveRaceCarIndex];
        }
        u16 GetRaceCarPaintFinishIndex(EActiveRaceCarIndex leActiveRaceCarIndex) const       // X360 h:752/:753
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 752);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 753);
            return mau16RaceCarPaintFinishIndex[leActiveRaceCarIndex];
        }
        bool IsRaceCarPaintFinishValid(EActiveRaceCarIndex leActiveRaceCarIndex) const       // X360 h:771/:772 (PS3 DWARF name)
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 771);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 772);
            return mabRaceCarPaintFinishIndexValid[leActiveRaceCarIndex];
        }
        bool GetLostContact(EActiveRaceCarIndex leActiveRaceCarIndex) const                  // X360 h:791 (combined form)
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT && leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID,
                       "( leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT ) && ( leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID )", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 791);
            return mabLostContactThisFrame[leActiveRaceCarIndex];
        }
        bool GetRegainedContact(EActiveRaceCarIndex leActiveRaceCarIndex) const              // X360 h:809 (combined form)
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT && leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID,
                       "( leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT ) && ( leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID )", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 809);
            return mabRegainedContactThisFrame[leActiveRaceCarIndex];
        }
        bool GetCarSelectStatus(EActiveRaceCarIndex leActiveRaceCarIndex) const              // X360 h:829/:830
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 829);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 830);
            return mabCarSelectStatus[leActiveRaceCarIndex];
        }
        bool IsCarSelectStatusValid(EActiveRaceCarIndex leActiveRaceCarIndex) const          // X360 h:839/:840
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 839);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_WORLD_MODULE_IO_H_FILE, 840);
            return mabCarSelectStatusValid[leActiveRaceCarIndex];
        }

    private:
        // ---- FROZEN LAYOUT (DWARF :324..354 order; leading arrays X360-offset-proven) ----
        u16  mau16RaceCarColourIndex[8];        // :324  this+2
        u16  mau16RaceCarPaintFinishIndex[8];   // :325  this+18
        bool mabRaceCarColourIndexValid[8];     // :326  this+34
        bool mabRaceCarPaintFinishIndexValid[8];// :327  this+42
        bool mabLostContactThisFrame[8];        // :328  this+50
        bool mabRegainedContactThisFrame[8];    // :329  this+58
        bool mabCarSelectStatus[8];             // :330  this+66
        bool mabCarSelectStatusValid[8];        // :331  this+74
        VehicleInputInterface        mVehicleInputInterface;        // :332
        VehicleDriverInputInterface  mVehicleDriverInputInterface;  // :333
        s32                          miPlayerRaceCarIndex;          // :334
        GameActionQueue              mGameActionQueue;              // :335
        TimerStatusInterface         mTimerStatusInterface;         // :336
        TakedownEventQueue           mTakedownEventQueue;           // :337
        TriggerManagementInputInterface mTriggerManagementInputInterface; // :338
        TriggerQueryInputInterface   mTriggerQueryInputInterface;   // :339
        BrnNetwork::EPaybackType     meActivePaybackType;           // :340
        EActiveRaceCarIndex          meActivePaybackAggressor;      // :341
        InWorldEventQueue            mInWorldEventQueue;            // :342  (added: was dropped from frozen layout)
        TrafficNetworkInputInterface mTrafficNetworkInterface;      // :343
        CrashNetworkInputInterface   mCrashNetworkInterface;        // :344
        PlayerVehicleControls        mPlayerVehicleControls;        // :345
        DebugController              mDebugController;              // :346
        RaceCarRaceDistanceInterface mRaceCarRaceDistanceInterface; // :347
        ScoringInterface             mScoringInterface;             // :348
        bool                         mbControllerActive;            // :349
        WorldEntityRequestInterface  mWorldEntityRequestInterface;  // :350
        ReplayStatusInterface        mReplayStatusInterface;        // :351
        AudioCarLoadedDataQueue      mAudioCarDataLoadedQueue;      // :352  (added: was dropped from frozen layout)
        RaceRouteRequestQueue        mRaceRouteRequestQueue;        // :353  X360 +322240 (added)
        OnlineScoringInterface       mOnlineScoringInterface;       // :354

        // Pin the X360-proven leading-array byte offsets (store-for-store load-bearing).
        // Defined non-inline in BrnWorldModuleIO.cpp so the static_asserts are always compiled
        // (a never-ODR-used inline member would be skipped by MSVC); it is a private member so the
        // offsetof()s have legal access to the private array members.
        static void _AssertLayout();
    };

    // ========================================================================
    // BrnWorldIO::UpdateOutputBuffer  (DWARF BrnWorldModuleIO.h:499)
    //
    // The World module's per-frame "Update" OUTPUT IO-buffer: aggregates the ~25
    // output interfaces/queues the world publishes each frame (vehicle/race-car
    // snapshots, AI route responses, traffic/crash/deformation/effects payloads,
    // the resource/attrib-sys/replay request queues and the game-event queue).
    //
    // LAYOUT (FROZEN, DWARF member order :621-:659; X360 byte offsets attested by
    // the 46 out-of-line accessor bodies -- each member's console offset is cited
    // on its declaration; on this LLP64 host the offsets differ, so only the
    // pointer-invariant leading offset is static_assert-pinned in _AssertLayout()).
    // Every member type is a committed home reused BY NAME (see the include list);
    // the in-class typedefs reproduce the DWARF typedef spellings (:115-:171).
    // Sibling-buffer typedefs the DWARF routes through (OutputBuffer::,
    // OutputBuffer_PostPhysics::, InputBuffer::, PropOutputInterface::) are not
    // committed yet, so those typedefs alias the underlying committed queue types
    // directly, each citing its DWARF line.
    //
    // ACCESSOR SHAPE (X360 binary, authoritative) == the UpdateInputBuffer contract
    // above: ">>3 &1" write-lock => mutable getter / Append / Set,
    // "Not locked for writing"; ">>4 &1" read-lock => const getter,
    // "Not locked for reading".
    // ========================================================================
    struct UpdateOutputBuffer : public CgsModule::IOBuffer
    {
        // ---- DWARF typedef spellings (class-local, :115-:171 + sibling-buffer aliases) ----
        typedef BrnPhysics::Vehicle::VehicleOutputInterface        VehicleOutputInterface;         // :132
        typedef BrnPhysics::Vehicle::VehicleManagerOutputInterface VehicleManagerOutputInterface;  // :133
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface
                                                                   RCEntityActiveRaceCarOutputInterface; // :149
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface
                                                                   RCEntityGlobalOutputInterface;  // :150
        typedef BrnWorld::TriggerEntityModuleIO::TriggerEntityModuleOutputInterface
                                                                   TriggerEntityModuleOutputInterface;  // :153
        typedef BrnDirector::BrnDirectorVehicleInputInterface      DirectorVehicleInputInterface;  // :159
        typedef BrnAI::AIModuleIO::AICarOutputInterface            AICarOutputInterface;           // :156
        typedef BrnPhysics::ContactSpy::ContactSpyInterface        ContactSpyInterface;            // :161
        // :629 spells OutputBuffer::RouteResponseQueue -- the BrnWorldIO::OutputBuffer sibling is
        // not committed; alias the underlying committed queue (BrnRouteMapModuleIO.h typedef).
        typedef BrnAI::RouteMapModuleIO::RouteResponseQueue        RouteResponseQueue;
        // :630 -> :173 -> EventQueue<AudioCarDataLoadedEvent,16> (DWARF BrnWorldModuleIO.h:1505).
        typedef CgsModule::EventQueue<BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent, 16>
                                                                   AudioCarLoadedDataQueue;
        // :115 spells RequestInterface<4096> (== KI_WORLD_EVENT_QUEUE_MAX_SIZE).
        typedef BrnResource::GameDataIO::RequestInterface<KI_WORLD_EVENT_QUEUE_MAX_SIZE>
                                                                   WorldResourceRequestInterface;
        // :118 spells AttribSysRequestInterface<2048>; the committed home is the
        // <2048>-shaped (VariableEventQueue<2048,16>-backed) templated interface.
        typedef CgsAttribSys::AttribSysIO::AttribSysRequestInterface<2048> AttribSysVaultRequestInterface;
        typedef BrnTraffic::BrnTrafficIO::TrafficNetworkOutputInterface TrafficNetworkOutputInterface; // :122
        typedef BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface   TrafficSoundOutputInterface;   // :123
        typedef BrnTraffic::BrnTrafficIO::TrafficDirectorOutputInterface TrafficDirectorOutputInterface; // :632 member type
        // :124 spells OutputBuffer_PostPhysics::TrafficTypeResponseQueue (sibling not committed);
        // capacity 32 == the committed EventQueue_TrafficTypeResponse_32 instantiation and the
        // X360 528-byte member span (16 hdr + 32*16).
        typedef CgsModule::EventQueue<BrnTraffic::BrnTrafficIO::TrafficTypeResponse, 32>
                                                                   TrafficTypeResponseQueue;
        typedef BrnWorld::CrashIO::NetworkOutputInterface          CrashNetworkOutputInterface;    // :128
        typedef BrnPhysics::Deformation::DeformationOutputInterface DeformationOutputInterface;    // :138
        typedef BrnEffects::EffectsEnvironmentInterface            EffectsEnvironmentInterface;    // :164
        typedef BrnWorld::WorldEntityIO::StatusInterface           StatusInterface;                // :644 member type
        // BrnSoundRootSharedIO.h:145
        typedef CgsModule::EventQueue<BrnSound::Module::Io::SoundWorldLoadEvent, 25>
                                                                   SoundWorldLoadInterface;
        typedef BrnReplays::ReplayIO::RequestInterface             ReplayRequestInterface;         // :171
        // :647 spells OutputBuffer_PostPhysics::PropVFXLocatorQueue (sibling not committed);
        // capacity 10 == the committed EventQueue_PropVFXLocatorEvent_10 instantiation and the
        // X360 816-byte member span (16 hdr + 10*80).
        typedef CgsModule::EventQueue<BrnWorld::PropEntityIO::PropVFXLocatorEvent, 10>
                                                                   PropVFXLocatorQueue;
        // :648 spells InputBuffer::GuiEventInputQueue, which DWARF's CgsModelModuleIO.h:22 defines as
        // GuiEventQueueBase<32768,16>; the X360 member span 170176..202960 == 32784 ==
        // VariableEventQueue<32768,16> (KI_WORLD_RENDER_EVENT_QUEUE_MAX_SIZE + the 16-byte VEQ header).
        // The GUI queue type is what the bridges' AddGuiEvent<T> (DWARF call list of
        // BridgeTrafficEntityInfoToOutput_PreScene) is a member of.
        typedef CgsGui::GuiEventQueueBase<KI_WORLD_RENDER_EVENT_QUEUE_MAX_SIZE, 16>
                                                                   GuiEventInputQueue;
        // :650 spells OutputBuffer_PostPhysics::PropBecamePhysicalEventQueue (sibling not
        // committed); capacity 20 == the committed EventQueue_PropBecamePhysicalEvent_20
        // instantiation and the X360 336-byte member span (16 hdr + 20*16).
        typedef CgsModule::EventQueue<BrnWorld::PropEntityIO::PropBecamePhysicalEvent, 20>
                                                                   PropBecamePhysicalEventQueue;
        // :651 spells PropOutputInterface::PropUpdateNotificationQueue == EventQueue<
        // PropUpdateNotification,200> (DWARF BrnPropOutputInterface.h:19; X360 span 12816
        // == 16 hdr + 200*64).
        typedef CgsModule::EventQueue<BrnPhysics::Props::PropUpdateNotification, 200>
                                                                   PropUpdateNotificationQueue;
        typedef CgsSceneManager::SceneManagerIO::TriangleCacheInterface OutTriangleCacheInterface; // :167
        // :141 `typedef GameEventQueue GameEventQueue` resolves to BrnGameState::GameStateModuleIO::GameEventQueue
        // (DWARF BrnGameEvents.h:314, `: public VariableEventQueue<1536,16>`, the AddGameEvent<T> home); the X360
        // AppendGameEventQueue dispatches VariableEventQueue<1536,16>::Append<1536,16>.
        typedef BrnGameState::GameStateModuleIO::GameEventQueue    GameEventQueue;

        // ---- lifecycle (own TUs; declared for the IOBufferStack Create/Destroy path) ----
        void Construct();   // :504  X360 0x827CA0F8 (own TU)
        void Destruct();    // :508  X360 0x827C4A08 (own TU)

        // ---- player race-car indices ----
        EActiveRaceCarIndex GetPlayerActiveRaceCarIndex() const;   // :511 R (0x823B6D80, own TU)
        EGlobalRaceCarIndex GetPlayerGlobalRaceCarIndex() const;   // :514 R (0x823B6E58)

        // ---- triangle cache (vehicle input mirror) ----
        // DWARF :518 spells the param const VehicleInputInterface::InTriangleCacheInterface*
        // (a typedef of the same CgsSceneManager type routed through the not-yet-committed
        // BrnPhysics::Vehicle::VehicleInputInterface); no lock-bit test in the X360 body.
        void AppendTriangleCacheInterface(const OutTriangleCacheInterface* lpTriangleCacheInterface); // :518 (0x8279BAF8)
        // The read-locked getter (X360 sub_823B6938, the unnamed const half: asserts the read
        // lock, returns &mTriangleCacheInterface). Its one caller is BrnGameModule::
        // BridgeEntityToEffects @0x823CDF00 (-> EffectsIO::InputBuffer::SetTriangleCacheInterface).
        const OutTriangleCacheInterface* GetTriangleCacheInterface() const;                   // (0x823B6938)

        // ---- resource request interface ----
        // X360 ledger names both getters GetResourceRequestResourceInterface (a post-FIGS
        // rename; the PS3 DWARF :520/:521 still spells GetResourceRequestInterface).
        const WorldResourceRequestInterface* GetResourceRequestResourceInterface() const; // :520 R (0x823B5780, "GetResour")
        WorldResourceRequestInterface*       GetResourceRequestResourceInterface();       // :521 W (0x827A4440)
        void AppendResourceRequestInterface(const WorldResourceRequestInterface* lpInterface); // :522 W (0x827AD0E8)

        // ---- attrib-sys vault request interface ----
        const AttribSysVaultRequestInterface* GetAttribSysVaultRequestInterface() const;   // :524 R (0x823B5828, "UpdateOutputBuffer")
        AttribSysVaultRequestInterface* GetAttribSysVaultRequestInterface();               // :525 W (0x827BCAD0, "GetA")

        // ---- vehicle output interfaces ----
        const VehicleOutputInterface* GetVehicleOutputInterface() const;                   // :528 R (0x823B58D0, "GetVehicleOut")
        VehicleOutputInterface*       GetVehicleOutputInterface();                         // :529 W (0x827A44E8, "GetVehicleOutputInt")
        const VehicleManagerOutputInterface* GetVehicleManagerOutputInterface() const;     // :531 R (0x823B5978, "GetVeh")
        // [road-rage wave 2026-09-02] the WRITE half (DWARF :532; X360 symbol truncated to
        // "BrnWorldIO::UpdateOutputBuffer::GetVehicleMa", the `bl` @0x827AEBB0 in BridgePhysicsToOutput
        // whose result is the destination of VehicleManagerOutputInterface::operator= @0x827A9B20).
        VehicleManagerOutputInterface*       GetVehicleManagerOutputInterface();           // :532 W

        // ---- director vehicle input interface ----
        const DirectorVehicleInputInterface* GetDirectorVehicleInputInterface() const;     // :535 R (0x823B5A20, "GetDirector")
        void SetDirectorVehicleInputInterface(const DirectorVehicleInputInterface* lpInterface); // :536 W (0x827AD1A0)

        // ---- race-car entity / trigger output interfaces ----
        const RCEntityGlobalOutputInterface* GetRaceCarGlobalOutputInterface() const;      // :538 R (0x823B5AC8, "UpdateO")
        void SetRaceCarGlobalOutputInterface(const RCEntityGlobalOutputInterface* lpInterface);   // :539 W (0x827A4638)
        const TriggerEntityModuleOutputInterface* GetTriggerEntityOutputInterface() const; // :541 R (0x823B5B70, "UpdateOut")
        void SetTriggerEntityOutputInterface(const TriggerEntityModuleOutputInterface* lpInterface); // :542 W (0x827A46F0)
        void SetActiveRaceCarOutputInterface(const RCEntityActiveRaceCarOutputInterface* lpInterface); // :545 W (0x827A47A8)
        void SetReplayActiveRaceCarOutputInterface(const RCEntityActiveRaceCarOutputInterface* lpInterface); // :548 W (0x827A4860)
        // The two const race-car output getters WorldModule::Update's tail reads the
        // player car through (the replay one is selected when the update set carries
        // 0x100 -- X360 h:544/:547, bodies @0x823B5C18/@0x823B5CC0).
        const RCEntityActiveRaceCarOutputInterface* GetActiveRaceCarOutputInterface() const;       // :544 R (0x823B5C18, +29856)
        const RCEntityActiveRaceCarOutputInterface* GetReplayActiveRaceCarOutputInterface() const; // :547 R (0x823B5CC0, +40336)

        // ---- contact spy ----
        const ContactSpyInterface* GetContactSpyInterface() const;                         // :550 R (0x823B5D68, "GetContactSpy")
        ContactSpyInterface*       GetContactSpyInterface();                               // :551 W (0x827A4918, "GetContactSpyInterf")

        // ---- AI car output ----
        const AICarOutputInterface* GetAICarOutputInterface() const;                       // :554 R (0x823B5E10, "GetAICarOutputInt")
        void SetAICarOutputInterface(const AICarOutputInterface* lpInterface);             // :555 W (0x827A49C0)

        // ---- player vehicle controls ----
        const PlayerVehicleControls* GetPlayerVehicleControls() const;                     // :557 R (0x823B5EB8)
        void SetPlayerVehicleControls(const PlayerVehicleControls* lpControls);            // :558 W (0x827BCB78)

        // ---- AI route responses ----
        const RouteResponseQueue* GetRouteResponseQueue() const;                           // :560 R (0x823B5F60, "Update")
        void AppendRouteResponseQueue(const RouteResponseQueue* lpQueue);                  // :561 W (0x827AA5A0)

        // ---- traffic network / sound / director ----
        const TrafficNetworkOutputInterface* GetTrafficNetworkOutputInterface() const;     // :563 R (0x823B6008, "G")
        void SetTrafficNetworkOutputInterface(const TrafficNetworkOutputInterface* lpInterface); // :564 W (0x827AD258)
        const TrafficSoundOutputInterface* GetTrafficSoundOutputInterface() const;         // :566 R (0x823B60B0, "Get")
        void SetTrafficSoundOutputInterface(const TrafficSoundOutputInterface* lpInterface); // :567 W (0x827A4A78)
        const TrafficDirectorOutputInterface* GetTrafficDirectorOutputInterface() const;   // :569 R (0x823B6158, "::")
        void SetTrafficDirectorOutputInterface(const TrafficDirectorOutputInterface* lpInterface); // :570 W (0x827A8AB0)

        // ---- crash network ----
        const CrashNetworkOutputInterface* GetCrashNetworkOutputInterface() const;         // :572 R (0x823B6200, "GetCrashNetwork")
        void SetCrashNetworkOutputInterface(const CrashNetworkOutputInterface* lpInterface); // :573 W (0x827AD310)

        // ---- game event queue ----
        const GameEventQueue* GetGameEventQueue() const;                                   // :575 R (0x823B62A8, "GetGameEv")
        GameEventQueue*       GetGameEventQueue();                                         // :576 W (0x827A4B30, "GetGameEventQue")
        void AppendGameEventQueue(const GameEventQueue* lpQueue);                          // :577 W (0x827AD3C8)

        // ---- deformation ----
        const DeformationOutputInterface* GetDeformationOutputInterface() const;           // :579 R (0x823B6350, "GetDe")
        void SetDeformationOutputInterface(const DeformationOutputInterface* lpInterface); // :580 W (0x827AA658)

        // ---- traffic type responses ----
        void AppendTrafficTypeResponseQueue(const TrafficTypeResponseQueue* lpQueue);      // :586 W (0x827AA710)
        // [takedown wave 2026-09-02] the const READ half the console calls from BridgeWorldToGameState
        // leg 3 (X360 0x823B63F8 -> +155616, BrnWorldModuleIO.h:585).
        const TrafficTypeResponseQueue* GetTrafficTypeResponseQueue() const;                 // :585 R (0x823B63F8)

        // ---- effects environment ----
        const EffectsEnvironmentInterface* GetEffectsEnvironmentInterface() const;         // :588 R (0x823B64A0, "GetEffectsEnviron")
        EffectsEnvironmentInterface*       GetEffectsEnvironmentInterface();               // :589 W (0x827BCC30, "GetEffectsEnvironmentIn")

        // ---- world entity status ----
        const StatusInterface* GetWorldEntityStatusInterface() const;                      // :591 R (0x823B6548, "GetWorldEntitySt")
        void SetWorldEntityStatusInterface(const StatusInterface* lpInterface);            // :592 W (0x827A4BD8)

        // ---- world-wants-debug-controller-focus flag ----
        // WorldModule::Update @0x827D63E8 copies the debug component's focus byte
        // straight into +217668 under the write lock (`stbx` at 0x827D69D8). ARTIST holds no
        // out-of-line copy of the setter (DWARF h:673 declares it), so the body is the member
        // store and nothing else.
        bool GetWorldWantsDebugControllerFocus() const { return mbWorldWantsDebugControllerFocus; }
        void SetWorldWantsDebugControllerFocus(bool lbWantsFocus) { mbWorldWantsDebugControllerFocus = lbWantsFocus; }   // (Update @0x827D63E8 store)

        // ---- sound world load ----
        const SoundWorldLoadInterface* GetSoundWorldLoadInterface() const;                 // :694 R (0x823B65F0, "Upd")
        void AppendSoundWorldLoadInterface(const SoundWorldLoadInterface* lpInterface);    // :595 W (0x827AA7C8)

        // ---- replay requests ----
        const ReplayRequestInterface* GetReplayRequestInterface() const;                   // :597 R (0x823B6698, "GetReplayRequestIn")
        void AppendReplayRequestInterface(const ReplayRequestInterface* lpInterface);      // :598 W (0x827A4CA8)

        // ---- prop VFX locators ----
        const PropVFXLocatorQueue* GetPropVFXLocatorQueue() const;                         // :712 R (0x823B6740, "U")
        void SetPropVFXLocatorQueue(const PropVFXLocatorQueue* lpQueue);                   // :600 W (0x827AA880)

        // ---- gui events (+170176; :607 read-lock, :608 write-lock) ----
        const GuiEventInputQueue* GetGuiEventQueue() const
        {
            CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
                "Not locked for reading\n",
                "..\\..\\..\\GameSource\\World/BrnWorldModuleIO.h", 607);
            return &mGuiEventQueue;
        }
        GuiEventInputQueue* GetGuiEventQueue();                                           // X360 0x827A4E08

        // ---- prop physical/update notifications ----
        void AppendPropBecamePhysicalEventQueue(const PropBecamePhysicalEventQueue* lpQueue); // :614 W (0x827AA938)
        const PropUpdateNotificationQueue* GetPropUpdateNotificationQueue() const;            // :739 R (0x823B6A88, "Up")
        // phase C3b -- the two remaining BridgeWorldToSound @0x823CD580 read accessors:
        const AudioCarLoadedDataQueue*     GetAudioCarLoadedDataQueue() const;                 // :604 R (0x823B67E8, +142632)
        AudioCarLoadedDataQueue*           GetAudioCarLoadedDataQueue();                       // :605 W (0x827A4D60, +142632)
        const PropBecamePhysicalEventQueue* GetPropBecamePhysicalEventQueue() const;           // :612 R (0x823B69E0, +202960)
        void AppendPropUpdateNotificationQueue(const PropUpdateNotificationQueue* lpQueue);   // :618 W (0x827AA9F0)

    private:
        // ---- FROZEN LAYOUT (DWARF :621-:659 order; X360 byte offsets attested by the
        //      accessor bodies cited above; console spans noted where the asm proves them) ----
        VehicleOutputInterface               mVehicleOutputInterface;              // :621  X360 +16      (27664 B)
        VehicleManagerOutputInterface        mVehicleManagerOutputInterface;       // :622  X360 +27680   (2176 B)
        RCEntityActiveRaceCarOutputInterface mActiveRaceCarOutputInterface;        // :623  X360 +29856   (10480 B, XMemCpy @0x827A47A8)
        RCEntityActiveRaceCarOutputInterface mReplayActiveRaceCarOutputInterface;  // :624  X360 +40336   (10480 B, XMemCpy @0x827A4860)
        TriggerEntityModuleOutputInterface   mTriggerEntityOutputInterface;        // :625  X360 +50816   (1040 B, memcpy @0x827A46F0)
        DirectorVehicleInputInterface        mDirectorVehicleInputInterface;       // :626  X360 +51856   (816 B)
        RCEntityGlobalOutputInterface        mRaceCarGlobalOutputInterface;        // :627  X360 +52672   (2416 B, XMemCpy @0x827A4638)
        AICarOutputInterface                 mAICarOutputInterface;                // :628  X360 +55088   (5352 B, memcpy @0x827A49C0)
        RouteResponseQueue                   mRouteResponseQueue;                  // :629  X360 +60440
        AudioCarLoadedDataQueue              mAudioCarLoadedDataQueue;             // :630  X360 +142632
        TrafficDirectorOutputInterface       mTrafficDirectorOutputInterface;      // :632  X360 +143040  (3616 B)
        ContactSpyInterface                  mContactSpyInterface;                 // :634  X360 +146656  (4 B)
        WorldResourceRequestInterface        mResourceRequestInterface;            // :635  X360 +146660  (4112 B)
        PlayerVehicleControls                mPlayerVehicleControls;               // :636  X360 +150772  (60 B, memcpy @0x827BCB78)
        AttribSysVaultRequestInterface       mAttribSysVaultRequestInterface;      // :637  X360 +150832  (2064 B)
        TrafficNetworkOutputInterface        mTrafficNetworkOutputInterface;       // :638  X360 +152896  (144 B)
        TrafficSoundOutputInterface          mTrafficSoundOutputInterface;         // :639  X360 +153040  (2576 B)
        TrafficTypeResponseQueue             mTrafficTypeResponseQueue;            // :640  X360 +155616  (528 B)
        CrashNetworkOutputInterface          mCrashNetworkOutputInterface;         // :641  X360 +156144  (1936 B)
        DeformationOutputInterface           mDeformationOutputInterface;          // :642  X360 +158080  (10992 B)
        EffectsEnvironmentInterface          mEffectsEnvironmentInterface;         // :643  X360 +169072  (16 B)
        StatusInterface                      mWorldEntityStatusInterface;          // :644  X360 +169088  (5 B, 5-byte copy @0x827A4BD8)
        SoundWorldLoadInterface              mSoundWorldLoadInterface;             // :645  X360 +169096  (212 B)
        ReplayRequestInterface               mReplayRequestInterface;              // :646  X360 +169308
        PropVFXLocatorQueue                  mPropVFXLocatorQueue;                 // :647  X360 +169360  (816 B)
        GuiEventInputQueue                   mGuiEventQueue;                       // :648  X360 +170176  (32784 B)
        PropBecamePhysicalEventQueue         mPropBecamePhysicalEventQueue;        // :650  X360 +202960  (336 B)
        PropUpdateNotificationQueue          mPropUpdateNotificationQueue;         // :651  X360 +203296  (12816 B)
        OutTriangleCacheInterface            mTriangleCacheInterface;              // :654  X360 +216112  (4 B, ptr store @0x8279BAF8)
        GameEventQueue                       mGameEventQueue;                      // :658  X360 +216116  (1552 B)
        bool                                 mbWorldWantsDebugControllerFocus;     // :659  X360 +217668

        // Pin the pointer-invariant X360-proven facts (see BrnWorldModuleIO_UpdateOutputBuffer.cpp).
        static void _AssertLayout();
    };
}
