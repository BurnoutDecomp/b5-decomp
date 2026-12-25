#ifndef BRN_SOUND_MODULE_BRN_ROOT_SOUND_MODULE_IO_H
#define BRN_SOUND_MODULE_BRN_ROOT_SOUND_MODULE_IO_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstddef>   // offsetof (buffer layout asserts)
#include "types.hpp"
#include "GameSource/BurnoutConstants.h"                 // ::EActiveRaceCarIndex (mePlayerActiveRaceCarIndex)
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"   // CgsModule::IOBuffer (base; lock state machine)
#include "GameShared/GameClasses/Module/CgsEventQueue.h" // CgsModule::EventQueue<T,N> (AudioCarLoadedDataQueue)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // CgsModule::VariableEventQueue<N,16> (RootOutputBuffer::Construct)
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"      // CgsGui::GuiEventQueueBase<256,16> (PreUpdateOutput::GuiOutEventQueue)
#include <cstring>                                      // memset (RootOutputBuffer::Construct trailing-state clear)
#include "GameSource/Sound/Module/SharedIO/BrnPreUpdateSharedIo.h" // AudioEffectsMessageQueue (adopted real type)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // AudioCarDataLoadedEvent (queue element)
#include "GameSource/Sound/Module/SharedIO/BrnSoundRootSharedIO.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"   // GameStateModuleIO::ScoringOutputInterface / OnlineScoringOutputInterface (the DWARF typedefs' targets)
#include "GameSource/Replays/BrnReplayRequestInterface.h" // BrnReplays::ReplayIO::RequestInterface
#include "GameSource/Replays/BrnReplayStatusInterface.h"  // BrnReplays::ReplayIO::StatusInterface
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModuleIO.h" // CgsAttribSys::AttribSysIO::AttribSysRequestInterface<N> (the DWARF typedef's target)
#include "GameSource/Director/Camera/Camera.h"            // BrnDirector::Camera::Camera (mDirectorCamera)
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficSoundInterfaces.h" // BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface (mTrafficOutputInterface)
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h" // BrnPhysics::Deformation::DeformationOutputInterface (mDeformationInterface)

// =============================================================================
// BrnSound::Module::Io buffer accessors
//   GameSource/Sound/Module/BrnRootSoundModuleIo.h (DWARF home) +
//   GameSource/Sound/Module/BrnRootSoundModuleIO.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The BrnSound::Module::Io buffers
// (LogicInputBuffer, RootInputBuffer, ...) derive from CgsModule::IOBuffer: the
// status flag byte sits at offset 0, and the lock-guarded Get* accessors assert
// the right lock (read-lock bit 4 for const getters, write-lock bit 3 for the
// mutable getters) then return &member-at-X360-offset. Same shape as the
// committed BrnGameState::GameStateModuleIO buffers.
//
// This group lands exactly two of those accessors (the two TU functions):
//   * LogicInputBuffer::GetVehicleInterface() const  (X360 0x82694D30, truncated
//     to "BrnSound::Module::I" in the IDA export) -- read-locked, returns the
//     embedded vehicle (active-race-car output) interface at this+0x620. Proven
//     by VehicleStateManager::OnAssetLoaded: it calls this on GetBrnInputStructure()
//     (a LogicInputBuffer*) and feeds the result to
//     RCEntityActiveRaceCarOutputInterface::GetPlay(...).
//   * RootInputBuffer::GetPropUpdateNotificationQueue()  (X360 0x823B8518,
//     truncated to "BrnSound::Module::Io") -- write-locked, returns the
//     prop-update notification queue at this+0x10520. Proven by
//     BrnGameModule::BridgeWorldToSound: the result is passed straight to
//     PropUpdateNotification_::Append(...).
//
// MINIMAL SLICE: each buffer models only its touched member, pinned to its exact
// X360 byte offset with explicit u8 storage for the gap (the BrnGameStateModuleIO
// precedent). The member types are forward-declared incomplete classes; the
// touched member is named opaque storage of the correct width at the correct
// offset, so the buffer's later full reconstruction can replace the storage with
// the real typed member without moving anything. Offsets ARE asserted here: only
// the IOBuffer base + u8 storage precede each touched member (no host-width
// pointers), so offsetof is byte-faithful on the 64-bit gate.
// FLAG: the IDA-truncated method names (GetVehicleInterface / GetPropUpdate-
// NotificationQueue) are inferred from the call-site usage + the DWARF method list
// (BrnRootSoundModuleIo.h lines 108 / 226); the X360 bodies (lock assert + return
// &member-at-offset) are exact.
// =============================================================================

// The vehicle interface returned by LogicInputBuffer::GetVehicleInterface is the
// race-car active-output interface; only a pointer/reference is handed out, so an
// incomplete forward declaration suffices (its full layout lives in its own TU).
namespace BrnWorld { namespace RaceCarEntityModuleIO { struct RCEntityActiveRaceCarOutputInterface; } }

namespace BrnSound
{
namespace Module
{
namespace Io
{
    // The prop-update notification queue handed out (by pointer) from
    // RootInputBuffer::GetPropUpdateNotificationQueue. Opaque storage viewed by the
    // appenders through the world's typed EventQueue<PropUpdateNotification,200>.
    // (phase C3b: WIDTH ATTESTED -- the +0x10520..+0x13730 span == 0x3210 == 12816
    // == the world UpdateOutputBuffer's own PropUpdateNotificationQueue width; the
    // old nominal 0x40 under-sized the append target.)
    // The host header shape of CgsModule::BaseEventQueue<T> -- {T* mpEvents; s32
    // miMaxLength; s32 miLength;} with the 16-aligned inline maEvents landing at +16
    // (8+4+4 == 16 on host; 4+4+4+pad == 16 on console). This is the SAME layout
    // identity the typed appender views (BridgeWorldToSound's world-side EventQueue
    // casts over these spans) already rely on; it lets the opaque twins below
    // reproduce the console's three Construct stores (BaseEventQueue::Construct ==
    // {mpEvents = &maEvents; miMaxLength = N; miLength = 0}, attested at 0x822E4F10)
    // without dragging the element-type headers into this shared header.
    struct EventQueueHeaderView { void* mpEvents; s32 miMaxLength; s32 miLength; };

    struct PropUpdateNotificationQueue
    {
        u8 mData[0x3210];
        // @0x825A80D8 -- EventQueue<PropUpdateNotification,200>::Construct, called by
        // the console RootInputBuffer::Construct @0x826C82D8 (phase C4).
        void Construct()
        {
            EventQueueHeaderView* lpView = reinterpret_cast<EventQueueHeaderView*>(mData);
            lpView->mpEvents    = mData + 16;
            lpView->miMaxLength = 200;
            lpView->miLength    = 0;
        }
    };

    // The prop-became-physical event queue handed out (by pointer) from
    // RootInputBuffer::GetPropBecamePhysicalEventQueue @ +0x103D0. Opaque, correctly
    // sized to its X360-attested span (+0x103D0 .. +0x10520 == 0x150 bytes) so the
    // following PropUpdateNotificationQueue keeps its +0x10520 offset.
    struct PropBecamePhysicalEventQueue
    {
        u8 mData[0x10520 - 0x103D0];   // 0x150 attested span
        // @0x822E4F10 -- EventQueue<PropBecamePhysicalEvent,20>::Construct, called by
        // the console RootInputBuffer::Construct @0x826C82CC (phase C4).
        void Construct()
        {
            EventQueueHeaderView* lpView = reinterpret_cast<EventQueueHeaderView*>(mData);
            lpView->mpEvents    = mData + 16;
            lpView->miMaxLength = 20;
            lpView->miLength    = 0;
        }
    };

    // =========================================================================
    // BrnSound::Module::Io::PreUpdateOutput -- MINIMAL SLICE (canonical home is
    // GameSource/Sound/Module/SharedIO/BrnPreUpdateSharedIo.h:149; reproduced here
    // only as far as RootPreUpdateOutputBuffer::SetPreUpdateOutput touches it).
    //
    // DWARF member order (BrnPreUpdateSharedIo.h:212-214):
    //   +0x000  GuiOutEventQueue (GuiEventQueueBase<256,16>)  mGuiOutEventQueue
    //   +0x110  EventQueue<AudioCarDataLoadedEvent,16>        mAudioCarDataLoadedQueue
    //   +0x2A0  AudioEffectsMessageQueue (VariableEventQueue<128,16>) mAudioEffectsMessageQueue
    //   sizeof == 0x330 (816)
    //
    // The X360 SetPreUpdateOutput (0x826E0C10) copies this struct in three steps,
    // which fixes the offsets:
    //   memcpy(dst+0x000, src+0x000, 0x110)   -> the GuiOut queue region
    //   dst.mAudioCarDataLoadedQueue.miLength = 0; Append(src.mAudioCarDataLoadedQueue)
    //   memcpy(dst+0x2A0, src+0x2A0, 0x090)   -> the AudioEffects queue region
    // The middle queue is copied via Clear()+Append (NOT memcpy) because it owns a
    // self-referential mpEvents pointer into its own inline buffer.
    //
    // Both pointer-free variable queues use their genuine engine types. Their
    // leading flags start unconstructed; the car-data queue is bound by Construct.
    // =========================================================================
    typedef CgsModule::EventQueue<BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent, 16>
        AudioCarLoadedDataQueue;   // BrnWorldModuleIO.h:1505 (DWARF typedef)

    struct PreUpdateOutput
    {
        // DWARF BrnPreUpdateSharedIo.h:45: `typedef GuiEventQueueBase<256,16> GuiOutEventQueue`. MusicEffect::ProcessUpdate
        // 0x826F6D70 queues its GuiVideoVolumeEvent through GuiEventQueueBase::AddGuiEvent<T> (CgsGuiEvent.h:378).
        typedef CgsGui::GuiEventQueueBase<256,16> GuiOutEventQueue;

        // BrnPreUpdateSharedIo.h:158. ARTIST inlines this into
        // RootPreUpdateOutputBuffer::Construct at 0x826C835C.
        void Construct()
        {
            mGuiOutEventQueue.Construct();
            mAudioCarDataLoadedQueue.Construct();
            mAudioEffectsMessageQueue.Construct();
        }
        // BrnPreUpdateSharedIo.h:336 (PS3 line table), header-inline: SoundLogicModule::Update expands it at 0x82702A78.
        void Clear()
        {
            mGuiOutEventQueue.Clear();
            mAudioCarDataLoadedQueue.Clear();
            mAudioEffectsMessageQueue.Clear();
        }

        // GetCarDataLoadedQueue() const (BrnPreUpdateSharedIo.h:193); referenced by
        // SetPreUpdateOutput to merge the source's audio-car-loaded events.
        const AudioCarLoadedDataQueue& GetCarDataLoadedQueue() const { return mAudioCarDataLoadedQueue; }
        AudioCarLoadedDataQueue&       GetCarDataLoadedQueue()       { return mAudioCarDataLoadedQueue; }

        // GetAudioEffectsMessageQueue (BrnPreUpdateSharedIo.h:200/:206) -- X360
        // header-inlines (BrnGame::BrnGameModule::BridgeSoundToTraining @0x823C63C0
        // folds the const one to GetPreUpdateOutput()+0x2A0).
        const AudioEffectsMessageQueue& GetAudioEffectsMessageQueue() const { return mAudioEffectsMessageQueue; }
        AudioEffectsMessageQueue&       GetAudioEffectsMessageQueue()       { return mAudioEffectsMessageQueue; }

        GuiOutEventQueue mGuiOutEventQueue;                          // @ +0x000 mGuiOutEventQueue
        AudioCarLoadedDataQueue mAudioCarDataLoadedQueue;            // @ +0x110 (0x190 wide)
        // Adopted real type (was named opaque u8[0x90] storage): the committed
        // AudioEffectsMessageQueue (SharedIO/BrnPreUpdateSharedIo.h) is pointer-free
        // (inline buffer + s32 cursors), so its host sizeof stays the X360 0x90 and
        // SetPreUpdateOutput's whole-region memcpy remains valid.
        AudioEffectsMessageQueue mAudioEffectsMessageQueue;          // @ +0x2A0 mAudioEffectsMessageQueue

        static void _AssertLayout()
        {
            // X360 byte-faithful up to the audio-car-loaded queue: the leading GuiOut
            // region is pure POD storage (no host-wider members), so the queue's start
            // is asserted at its exact X360 offset (load-bearing for the memcpy split).
            CGS_STATIC_ASSERT((offsetof(PreUpdateOutput, mAudioCarDataLoadedQueue) == 0x110),
                          "PreUpdateOutput.mAudioCarDataLoadedQueue @ +0x110");
            // X360-32bit vs host-64bit divergence: AudioCarDataLoadedEvent embeds a
            // host-wider pointer (mpVehicleListEntry: 4B on X360, 8B on host) and the
            // queue's mpEvents pointer is likewise host-wider, so the queue is larger on
            // the 64-bit gate than the X360 0x190. The trailing AudioEffects region and
            // total size therefore CANNOT be asserted at the X360 offsets 0x2A0 / 0x330;
            // members are pinned BY NAME and SEQUENCE only past the queue. The three-step
            // SetPreUpdateOutput copy stays correct because it copies each region by its
            // named bounds (sizeof storage / Clear()+Append), never by absolute offset.
        }
    };

    // (2026-08-25, faithful-audio-engine phase C3b): the former separate
    // `struct LogicInputBuffer` (with its 0x40-byte vehicle-interface storage --
    // an under-sized reinterpret hazard) is RETIRED. The DWARF proves the
    // identity: `typedef RootInputBuffer LogicInputBuffer;`
    // (BrnCollisionStateManager.h:402) -- the logic module's input IS the root
    // input buffer, which is exactly what RootSoundModule::Update passes the
    // engine. GetVehicleInterface lives on RootInputBuffer now (the real
    // by-value mVehicleInterface member); the typedef follows the struct below.

    // =========================================================================
    // BrnSound::Module::Io::RootInputBuffer -- the root sound module input payload
    // the BridgeWorldToSound bridge fills. Derives from CgsModule::IOBuffer.
    //
    // Grown from the minimal slice to the full byte-exact DWARF layout
    // (BrnRootSoundModuleIo.h member decls) this wave's 19 RootInputBuffer accessors +
    // the 6 folded bare-class accessors run. Each member is pinned to its X360-attested
    // byte offset; members whose own offset is not attested by an accessor are placed by
    // DWARF name+sequence and absorbed by named pad spans. Member-interface types are
    // DWARF-named, correctly-sized opaque storage (sizes from the attested memcpy widths
    // where available, else nominal + absorbed by the following pad).
    //
    // FLAG(sizes): where a setter copies via operator= (no asm-attested width) the
    // interface struct is a nominal opaque size and the NEXT member's exact X360 offset
    // is preserved by the explicit pad -- the member's own start offset is always exact.
    // The queue setters (SetPhysicalTrafficStates/SetWorldLoadInterface) model a
    // reset-count-then-Append as a wholesale memcpy over pointer-free inline queue
    // storage; stride/capacity not attested (start offset exact).
    // =========================================================================

    struct RootInputBuffer : public CgsModule::IOBuffer
    {
        // ⭐ ADDED 2026-08-17 (boot audit F-P6-7). This struct had no Construct of its own, so
        // CreateIOBuffer<RootInputBuffer> ran only the IOBuffer base and left the embedded
        // queues unconstructed -- harmless while every member was opaque storage, immediately
        // fatal once mGameActionQueue became a real VariableEventQueue (it asserts
        // "Not Constructed" on the first AddEvent). BrnSound::Module::Io::RootInputBuffer::
        // Construct exists on the console -- EventQueue_PropBecamePhysicalEvent_20_Construct.cpp
        // names it as one of the three callers of the shared queue Construct.
        // Defined in BrnRootSoundModuleIO.cpp (DWARF BrnRootSoundModuleIO.cpp:44; ARTIST 0x826C81D8).
        void Construct();

        // DWARF-named member-interface types (nested so accessor bodies name them
        // RootInputBuffer::X). Sizes are the X360-attested copy widths where available,
        // else nominal (absorbed by pads).
        // ARTIST 0x823B7F64 calls ReplayIO::StatusInterface::operator= on this member.
        typedef BrnReplays::ReplayIO::StatusInterface ReplayStatusInterface;
        // DWARF BrnSoundLogicSharedIO.h:48 `typedef RCEntityActiveRaceCarOutputInterface VehicleInterface;`.
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface VehicleInterface;
        typedef BrnDirector::Camera::Camera DirectorCamera;
        typedef BrnPhysics::ContactSpy::ContactSpyInterface
            InputContactSpyQueueInterface;
        // ⭐ TYPED (faithful-audio-engine phase C4; was opaque u8[4] + pad). Two-source
        // attestation, same arithmetic as GameActionQueue below: the console
        // RootInputBuffer::Construct @0x826C81D8 calls VariableEventQueue<1536,16>::
        // Construct @0x822C6F78 on this+0x6494, and BridgeWorldToSound's append twin
        // named the same template arguments (its Append<1536,16> fired the "Not
        // Constructed" assert the moment the C4 spine went live -- the queue was real,
        // the Construct was missing). Span 0x610 = 1536+16 inside the 0x6494..0x6AB0 gap.
        typedef CgsModule::VariableEventQueue<1536, 16> GameEventQueue;
        // ⭐ TYPED 2026-09-24 (crash parity FX-CRASHSND2; was opaque `u8 mData[4]` + pad). The
        // DWARF (BrnRootSoundModuleIo.h:50) makes it the traffic module's own output type,
        // `typedef TrafficSoundOutputInterface TrafficSoundOutputInterface;`, and the console
        // setter @0x823B8710 copies it with that type's operator= @0x823A7F18. Its span,
        // 0x6AB0..0x74C0 == 0xA10 == 16 + 32 x 80, is exactly the real type's size (no
        // pointers: the host size is the console size). The Game bridge already handed the
        // real object's address in; the 4-byte copy dropped everything past the count, so
        // MapEntityIdToMaterial / FindEntity / TrafficStateManager read no traffic.
        typedef BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface TrafficSoundOutputInterface;
        typedef CgsModule::EventQueue<BrnPhysics::Vehicle::PhysicalTrafficState, 20>
                                                PhysicalTrafficStateQueue;
        // ⭐ TYPED 2026-09-24 (crash parity FX-CRASHSND2; was opaque `u8 mData[4]` + pad). DWARF
        // BrnRootSoundModuleIo.h:64 `typedef DeformationOutputInterface DeformationInterface;` -- the
        // deformation manager's per-frame output, which the setter @0x823C91F0 copies with
        // DeformationOutputInterface::operator= @0x823C8900 (the Game bridge already passed the real
        // object; the 4-byte copy kept none of it). The collision sound reads it every frame:
        // +0x70 mpDeformationState (RaceCarCache::Update, 0x826F91EC), +0x74 the jointed-part queue
        // (UpdateHingingBodyParts), +0x3A0 / +0x9F0 the detached-part / broken-joint notifications,
        // +0x1AF0 the glass queue (UpdateGlass).
        typedef BrnPhysics::Deformation::DeformationOutputInterface DeformationInterface;
        // DWARF BrnRootSoundModuleIo.h:71 / :78 `typedef ScoringOutputInterface ScoringOutputInterface;`
        // and `typedef OnlineScoringOutputInterface OnlineScoringOutputInterface;`: the scoring
        // snapshots the game state publishes (0xAB0 / 0xA4 bytes, the widths SetScoringInterface /
        // SetOnlineScoringInterface copy), named by their members instead of as opaque blocks.
        typedef BrnGameState::GameStateModuleIO::ScoringOutputInterface        ScoringOutputInterface;
        typedef BrnGameState::GameStateModuleIO::OnlineScoringOutputInterface  OnlineScoringOutputInterface;
        typedef CgsModule::EventQueue<BrnSound::Module::Io::SoundWorldLoadEvent, 25>
                                                SoundWorldLoadInterface;
        typedef CgsGui::GuiEventQueueBase<18432, 16> GuiEventQueue;   // ProcessGuiEvents walks it as VariableEventQueue<18432,16> (0x826ED6E8)
        // DWARF BrnRootSoundModuleIo.h:91 `typedef GameModeOutputInterface GameModeOutputInterface;` (source
        // BrnSoundLogicSharedIO.h:64): the sound side's name for GameStateModuleIO::GameModeOutputInterface,
        // the 16-byte record {mPreviousState, mCurrentState} the game state publishes (same pattern as the
        // scoring typedefs above). Readers go through GetCurrentState()->GetGameModeType() / GetGameModeState().
        typedef BrnGameState::GameStateModuleIO::GameModeOutputInterface GameModeOutputInterface;
        struct UpdateInfo                    { u8 mData[1]; };       // single-byte copy (SetUpdateInfo)
        struct AICarOutputInterface          { u8 mData[0x14E8]; };  // memcpy 0x14E8 (SetAICarOutputInterface)
        // ⭐ GROWN 2026-09-16 from the nominal `u8 mData[4]`: it is EIGHT bytes, and this
        // header's own Construct note already said so and FLAG'd it -- the console's
        // RootInputBuffer::Construct writes `0` as a u32 at this+0x13730 AND flt_82001CC0
        // (0.0f) at this+0x13734. Both slots have readers: HUDEffect::UpdateStuntRun
        // @0x82701598 takes the s32 at +0x00 as the live stunt-run result score, and
        // HUDEffect::UpdateShowtime @0x82701830 takes the f32 at +0x04 as the showtime
        // score. It is the LAST member of RootInputBuffer, so widening it moves nothing.
        struct GuiAudioEventResults
        {
            s32 miStuntResultScore;   // +0x00
            f32 mfShowtimeScore;      // +0x04
        };

        // InputBuffer::GameActionQueue typedef (BrnRootSoundModuleIo.h:49). Modelled as
        // correctly-sized opaque storage: its span is +0x3084 .. +0x6494 (internal layout
        // unattested here). Returned by reference from GetGameActionQueue().
        // ⭐ TYPED 2026-08-17 (boot audit F-P6-7). This was "correctly-sized opaque storage,
        // internal layout unattested here". It is attested, by the one caller that posts to
        // it: LoadingScriptedState::Update's scripted stage 6 @0x823F2668 calls
        // `CgsModule::VariableEventQueue<13312,16>::AddEvent` on the pointer this getter
        // returns -- the queue's template arguments are in the symbol. And the span confirms
        // it independently: 0x6494-0x3084 = 0x3410 = 13312+16, and VariableEventQueue<N,16>
        // is exactly N+16 bytes. Same two-source arithmetic that pinned the request
        // interfaces above.
        typedef BrnGameState::GameStateModuleIO::GameActionQueue GameActionQueue;   // @ +0x03084 (0x3410 wide)

        // ---- read-lock const getters (this wave) ------------------------------------
        // X360 0x82694940 / 0x823B83C8 -- the game event queue @ +0x6494.
        const GameEventQueue* GetGameEventQueue() const;
        GameEventQueue*       GetGameEventQueue();
        // X360 0x82695128 -- the gui-audio event results @ +0x13730.
        const GuiAudioEventResults* GetGuiAudioEventResults() const;
        void SetGuiAudioEventResults(const GuiAudioEventResults& arResults) { mGuiAudioEventResults = arResults; }
        // X360 0x82695078 -- the gui event queue pointer @ +0xEBA8.
        const GuiEventQueue* GetGuiEventQueue() const;
        // X360 0x82694F28 -- the player's active-race-car slot index @ +0x2F10.
        EActiveRaceCarIndex GetPlayerActiveRaceCarIndex() const;
        // X360 0x82694550 -- the per-frame update info @ +0xEBBC.
        const UpdateInfo* GetUpdateInfo() const;
        const SoundWorldLoadInterface* GetWorldLoadInterface() const;
        // X360 0x826947F0 -- the online-scoring output interface @ +0xEA30 (folded bare class).
        const OnlineScoringOutputInterface* GetOnlineScoringInterface() const;
        // X360 0x826945F8 -- the game-mode output interface @ +0xEBAC (folded bare class).
        const GameModeOutputInterface* GetGameModeInterface() const;
        // X360 0x82694B38 -- the complete director camera copied into the
        // sound root input at +0x2F20.
        const DirectorCamera* GetDirectorCamera() const;
        // X360 0x82694748 -- the scoring output interface @ +0xDF80 (folded bare class).
        const ScoringOutputInterface* GetScoringInterface() const;
        // X360 0x82694E80 -- the deformation output interface @ +0xB490 (by reference, folded bare class).
        const DeformationInterface& GetDeformationInterface() const;
        // X360 0x82694DD8 -- the traffic sound output interface @ +0x6AB0 (read-lock, the
        // "Not locked for reading" tripwire at h:423; by reference, DWARF :163). Readers:
        // MapEntityIdToMaterial, CollisionStateManager::FindEntity, TrafficStateManager::
        // UpdateParams, AmbienceControl::SelectSpecialAmbience / DrawDebug.
        const TrafficSoundOutputInterface& GetTrafficOutputInterface() const;
        const PhysicalTrafficStateQueue* GetPhysicalTrafficStates() const;
        const InputContactSpyQueueInterface& GetContactSpyQueueInterface() const;
        // X360 0x82694C88 (read) / 0x823B8668 (write) -- the game-action queue @ +0x3084 (by reference).
        const GameActionQueue& GetGameActionQueue() const;
        GameActionQueue&       GetGameActionQueue();
        // X360 0x823B8518 (write-lock) -- the prop-update notification queue @ +0x10520.
        PropUpdateNotificationQueue* GetPropUpdateNotificationQueue();
        // X360 0x826949E8 (read-lock) -- CONST overload of the prop-update notification queue @ +0x10520.
        const PropUpdateNotificationQueue* GetPropUpdateNotificationQueue() const;
        // X360 0x823B8470 (write-lock) -- the prop-became-physical event queue @ +0x103D0.
        PropBecamePhysicalEventQueue* GetPropBecamePhysicalEventQueue();

        // ---- write-lock setters (this wave) -----------------------------------------
        void SetReplayStatusInterface(const ReplayStatusInterface* lpInterface);            // X360 0x823B7EC0 @ +0x0004
        void SetCameraInput(const DirectorCamera* lpCamera);                                // X360 0x823C9140 @ +0x2F20
        void SetContactSpyQueueInterface(const InputContactSpyQueueInterface* lpInterface); // X360 0x823B8908 @ +0x3080
        void SetTrafficOutputInterface(const TrafficSoundOutputInterface* lpInterface);     // X360 0x823B8710 @ +0x6AB0
        void SetPhysicalTrafficStates(const PhysicalTrafficStateQueue* lpStates);           // X360 0x823C9088 @ +0x74C0
        void SetDeformationInterface(const DeformationInterface* lpInterface);              // X360 0x823C91F0 @ +0xB490
        void SetScoringInterface(const ScoringOutputInterface* lpInterface);                // X360 0x823B81A0 @ +0xDF80
        void SetOnlineScoringInterface(const OnlineScoringOutputInterface* lpInterface);    // X360 0x823B8258 @ +0xEA30
        void SetWorldLoadInterface(const SoundWorldLoadInterface* lpInterface);             // X360 0x823C92A8 @ +0xEAD4
        void SetGuiEventQueue(const GuiEventQueue* lpQueue);                                // X360 0x823B89B8 @ +0xEBA8
        void SetGameModeInterface(const GameModeOutputInterface* lpInterface);              // X360 0x823B8028 @ +0xEBAC
        void SetUpdateInfo(const UpdateInfo* lpInfo);                                       // X360 0x823B7F70 @ +0xEBBC
        void SetAICarOutputInterface(const AICarOutputInterface* lpInterface);              // X360 0x823B8310 @ +0xEEE0

        // ---- phase C3b (BridgeWorldToSound's remaining surface) ---------------------
        // X360 0x823B87C0 (write-lock; h:466): copy the 10480-byte active-race-car
        // output interface into mVehicleInterface, then publish the buffer's own
        // mePlayerActiveRaceCarIndex from the copied interface's player index
        // (guarded by its mbIsPlayerCarActive flag + the h:967/:980 asserts).
        void SetVehicleData(const VehicleInterface& lrVehicleData);   // DWARF h:96 takes a reference

        // X360 0x82694D30 (read-lock; h:405; was on the retired separate
        // LogicInputBuffer): the embedded vehicle interface, for the logic side.
        // DWARF BrnRootSoundModuleIo.h:108: `const RootInputBuffer::VehicleInterface & GetVehicleInterface() const`.
        const VehicleInterface& GetVehicleInterface() const;

        // X360 0x823B80F8 (write-lock; h:186; the IDA-truncated "BrnSou"): the
        // root input's own audio-car-loaded queue @ +0xED50 -- BridgeWorldToSound's
        // append target. DWARF name GetAudioCarLoadedDataQueue (h:186).
        AudioCarLoadedDataQueue* GetAudioCarLoadedDataQueue();
        const AudioCarLoadedDataQueue* GetAudioCarLoadedDataQueue() const;

    private:
        u8 maPad0[0x004 - sizeof(CgsModule::IOBuffer)];                               // base end -> +0x00004
        ReplayStatusInterface         mReplayStatusInterface;      // @ +0x00004
        u8 maPad1[0x620 - (0x004 + sizeof(ReplayStatusInterface))];               // -> +0x00620
        // The vehicle (active-race-car output) data, REAL and by value (phase C3b):
        // SetVehicleData @0x823B87C0 XMemCpy's the console 10480-byte interface in
        // here (+0x620 .. +0x2F10 -- the copy width abuts the next member exactly),
        // and GetVehicleInterface @0x82694D30 hands it out to the logic side.
        // HOST-WIDTH NOTE: the interface widens on x64 (handles/queues), so every
        // member BELOW this line is pinned by NAME + SEQUENCE with the console
        // inter-member gaps as pads; the absolute-offset static_asserts past here
        // are retired (the same precedent as PreUpdateOutput's queue note).
        VehicleInterface              mVehicleInterface;           // @ +0x00620 (console; 10480 wide; DWARF h:248)
        EActiveRaceCarIndex           mePlayerActiveRaceCarIndex;  // @ +0x02F10
        u8 maPad2[0x2F20 - (0x2F10 + sizeof(EActiveRaceCarIndex))];
        DirectorCamera                mDirectorCamera;             // @ +0x02F20
        InputContactSpyQueueInterface mContactSpyQueueInterface;   // @ +0x03080
        GameActionQueue               mGameActionQueue;            // @ +0x03084 (carved from the old pad)
        // (no pad: GameActionQueue is sized 0x3084..0x6494 exactly, so mGameEventQueue @ +0x06494)
        GameEventQueue                mGameEventQueue;             // @ +0x06494
        u8 maPad5[0x6AB0 - (0x6494 + sizeof(GameEventQueue))];
        TrafficSoundOutputInterface   mTrafficOutputInterface;     // @ +0x06AB0
        // (no pad: TrafficSoundOutputInterface is 0xA10, filling 0x6AB0..0x74C0 exactly)
        PhysicalTrafficStateQueue     mPhysicalTrafficStates;      // @ +0x074C0
        // The console queue exactly fills 0x74C0..0xB490. On x64 its BaseEventQueue
        // pointer widens by four bytes and the base is padded to eight-byte alignment,
        // making the typed host queue eight bytes wider; there is therefore no host pad
        // before the next by-name member.
        DeformationInterface          mDeformationInterface;       // @ +0x0B490
        // The console type exactly fills 0xB490..0xDF80 (0x2A04 + 28 x 8 locators, 16-aligned ->
        // 0x2AF0). On x64 its queue headers and pointers widen, so the typed host member is wider
        // than that span; there is no host pad before the next by-name member (the
        // mPhysicalTrafficStates precedent above).
        ScoringOutputInterface        mScoringInterface;           // @ +0x0DF80
        // (no pad: ScoringOutputInterface is 0xAB0, filling 0xDF80..0xEA30 exactly)
        OnlineScoringOutputInterface  mOnlineScoringInterface;     // @ +0x0EA30
        // (no pad: OnlineScoringOutputInterface is 0xA4, filling 0xEA30..0xEAD4 exactly)
        SoundWorldLoadInterface       mWorldLoadInterface;         // @ +0x0EAD4
        const GuiEventQueue*          mpGuiEventQueue;             // @ +0x0EBA8 (host-widens past here)
        GameModeOutputInterface       mGameModeInterface;          // @ +0x0EBAC
        UpdateInfo                    mUpdateInfo;                 // @ +0x0EBBC
        u8 maPad12[0xED50 - (0xEBBC + sizeof(UpdateInfo))];                       // -> +0xED50
        // The root input's OWN audio-car-loaded queue (phase C3b): the write
        // accessor @0x823B80F8 (h:186) returns +0xED50, and BridgeWorldToSound
        // @0x823CD580 appends the world's loaded-car events into it each frame;
        // 0xED50 + 0x190 == 0xEEE0 abuts mAICarOutputInterface exactly.
        AudioCarLoadedDataQueue       mAudioCarDataLoadedQueue;    // @ +0x0ED50 (console; 0x190 wide)
        AICarOutputInterface          mAICarOutputInterface;       // @ +0x0EEE0
        u8 maPad13[0x103D0 - (0xEEE0 + sizeof(AICarOutputInterface))];
        PropBecamePhysicalEventQueue  mPropBecamePhysicalEventQueue; // @ +0x103D0 (0x150)
        PropUpdateNotificationQueue   mPropUpdateNotificationQueue;// @ +0x10520 (0x3210 -- fills to +0x13730 exactly; phase C3b)
        GuiAudioEventResults          mGuiAudioEventResults;       // @ +0x13730

        static void _AssertLayout()
        {
            // Byte-faithful up to mVehicleInterface (+0x620): only the 1-byte IOBuffer base
            // + POD opaque storage precede it. mVehicleInterface is the real host-width
            // interface (phase C3b), so every member after it is pinned by DWARF name
            // + SEQUENCE with the console inter-member gaps as pads; the old absolute
            // offsetof asserts past +0x620 are retired (console offsets stay in the
            // member comments).
            CGS_STATIC_ASSERT((sizeof(ReplayStatusInterface) == 0x618), "ARTIST replay status extent");
            CGS_STATIC_ASSERT((offsetof(RootInputBuffer, mReplayStatusInterface)  == 0x00004), "mReplayStatusInterface @ +0x004");
            CGS_STATIC_ASSERT((offsetof(RootInputBuffer, mVehicleInterface)       == 0x00620), "mVehicleInterface @ +0x620");
        }
    };

    // The DWARF identity (BrnCollisionStateManager.h:402): the logic module's input
    // buffer IS the root input buffer (phase C3b -- see the note above).
    typedef RootInputBuffer LogicInputBuffer;

    // BrnSound::Module::Io::RootPreUpdateOutputBuffer (DWARF BrnRootSoundModuleIo.h:322)
    // -- the root sound module's pre-update output payload. Derives from CgsModule::
    // IOBuffer and holds a single PreUpdateOutput. The X360 places mPreUpdateOutput at
    // this+0x08: the 1-byte IOBuffer status base pads up to the PreUpdateOutput's
    // 8-byte alignment (its leading queue member is 8-aligned). Confirmed by the two
    // accessor bodies returning/operating at this+0x08:
    //   * GetPreUpdateOutput() const  (X360 0x823B8BB8, read-lock "Not locked for
    //     reading", BrnRootSoundModuleIo.h:338) -- returns &mPreUpdateOutput.
    //   * SetPreUpdateOutput(const PreUpdateOutput&)  (X360 0x826E0C10, write-lock
    //     "Not locked for writing", BrnRootSoundModuleIo.h:346) -- copies the source
    //     PreUpdateOutput into mPreUpdateOutput (POD spans by memcpy, the
    //     audio-car-loaded queue by Clear()+Append).

    struct RootPreUpdateOutputBuffer : public CgsModule::IOBuffer
    {
        // BrnRootSoundModuleIo.h:331 (DWARF). Bodied 2026-08-25 (faithful-audio-engine
        // phase C1) from the CreateIOBuffer<LogicPreUpdateOutputBuffer> inline
        // (Alloc 824 == 8 + the 816-byte PreUpdateOutput): base Construct, then the
        // three queue Constructs -- the GuiOut storage IS VariableEventQueue<256,16>
        // (256+16 == 0x110, now attested by the console's Construct call), the
        // car-data EventQueue, and the effects queue (VariableEventQueue<128,16>
        // base).
        // Defined in BrnRootSoundModuleIO.cpp (DWARF BrnRootSoundModuleIO.cpp:103; ARTIST 0x826C8348).
        void Construct();

        // BrnRootSoundModuleIo.h:338 (DWARF). X360 0x823B8BB8.
        const PreUpdateOutput& GetPreUpdateOutput() const;

        // The GuiOut event-queue view (faithful-audio-engine phase C4). The X360 body
        // is the SAME code as GetPreUpdateOutput (assert read-locked, return this+0x8 --
        // the PreUpdateOutput's leading member IS the queue), so the linker folds both
        // onto 0x823B8BB8; DoPreUpdate_Sound @0x823EE4D8 consumes this typed view for
        // its VariableEventQueue<32768,16>::Append<256,16> into the GUI input buffer.
        const CgsModule::VariableEventQueue<256, 16>& GetGuiEventQueue() const
        {
            return *(&GetPreUpdateOutput().mGuiOutEventQueue);
        }

        // BrnRootSoundModuleIo.h:346 (DWARF). X360 0x826E0C10.
        void SetPreUpdateOutput(const PreUpdateOutput& lPreUpdateOutput);

    private:
        PreUpdateOutput mPreUpdateOutput;   // @ +0x08 (X360)

        static void _AssertLayout()
        {
            CGS_STATIC_ASSERT((offsetof(RootPreUpdateOutputBuffer, mPreUpdateOutput) == 0x08),
                          "RootPreUpdateOutputBuffer.mPreUpdateOutput @ +0x08");
        }
    };

    // =========================================================================
    // BrnSound::Module::Io::RootOutputBuffer (DWARF BrnRootSoundModuleIo.h:270) -- the root
    // sound module's output payload the load path forwards into the GameData input queue.
    // Grown from the empty minimal slice to the DWARF shape this wave's request-interface
    // accessors (funcs 00-03, 12, 13) run.
    //
    // X360-ATTESTED OFFSETS (this wave's asm return tails):
    //   ::G          0x823B8A68 -> this+0x04    => mResourceRequestInterface @ +0x0004 (read-lock)
    //   ::GetReso    0x826951D0 -> this+0x04    (write-lock, same member)
    //   ::RootOutp   0x823B8B10 -> this+0x1014  => mAttribSysRequestInterface @ +0x1014 (read-lock)
    //   ::RootOutputBuff 0x82695278 -> this+0x1014 (write-lock, same member)
    //   ::GetReplayR 0x823B85C0 -> this+0x1824  => mReplayRequestInterface  @ +0x1824 (read-lock)
    //   ::GetReplayRequest 0x82694A90 -> this+0x1824  (write-lock, same member)
    // Spans: mResourceRequestInterface = 0x1014-0x04 = 0x1010 (RequestInterface<4096>);
    //        mAttribSysRequestInterface = 0x1824-0x1014 = 0x0810 (AttribSysRequestInterface<2048>).
    //
    // MINIMAL SLICE: the request-interface members are modelled as named opaque byte storage
    // of their exact X360 widths, pinned to their X360 offsets, rather than pulling in the
    // RequestInterface<>/AttribSysRequestInterface<> template layouts (not needed to satisfy
    // these accessors, which only assert a lock bit and return &member). When
    // RootSoundModule::Prepare consumes the real interface operations, replace each *Storage
    // with its committed typed member without moving anything. The forward-declared typedefs
    // give the accessor return types their DWARF names.
    // The replay member is the canonical eleven-pointer RequestInterface. Its
    // console width is 44 bytes; native pointer alignment and width apply on PC.
    //
    // The nested typedefs are PUBLIC because LogicOutputBuffer's members reference them
    // (RootOutputBuffer::AttribSysRequestInterface / ::SoundResourceRequestInterface).
    // =========================================================================

    // Return-type name tags for the accessors (DWARF typedefs; full template layouts land
    // with the request-interface TUs). Incomplete forward declarations suffice: the accessors
    // only hand out a pointer to embedded storage.
    // ⭐ DEFINED 2026-08-17 (boot audit F-P6-17 / F-P5-10). These were forward declarations
    // only -- "full template layouts land with the request-interface TUs" -- which meant the
    // accessors below returned pointers to INCOMPLETE types and LoadSoundModule's forwarding
    // arm could not be written at all: the sound module's initial-load resource requests had
    // nowhere to go.
    //
    // The layout is derived, not guessed, and three sources agree:
    //   1. the sibling interfaces (GameDataIO::RequestInterface<N>,
    //      AttribSysIO::AttribSysRequestInterface<N>) each hold their queue -- a
    //      VariableEventQueue<N,16> -- at offset 0, and nothing else;
    //   2. the X360 spans measured from this buffer's own accessor return tails:
    //      RequestInterface<4096> = 0x1014-0x04 = 0x1010, AttribSysRequestInterface<2048>
    //      = 0x1824-0x1014 = 0x810. VariableEventQueue<BUFSIZE,16> is BUFSIZE+16 bytes by
    //      its documented layout (+0 bool, +1 macData[BUFSIZE], +BUFSIZE+4/+8/+12 the three
    //      s32s), so 4096+16 == 0x1010 and 2048+16 == 0x810 exactly;
    //   3. RootOutputBuffer::Construct in this very header already reinterpret_casts the two
    //      storage blocks to VariableEventQueue<4096,16> and VariableEventQueue<2048,16>.
    //
    // The opaque *Storage members stay exactly where they are, so no offset moves; these
    // types are the typed view the accessors hand out.
    // (The former local `template <int N> struct AttribSysRequestInterface` was a reduced fork of the engine's
    // CgsAttribSys::AttribSysIO::AttribSysRequestInterface<N>, which DWARF's call list names for
    // LogicOutputBuffer::Construct: RootOutputBuffer::AttribSysRequestInterface is a typedef of that type.)

    struct RootOutputBuffer : public CgsModule::IOBuffer
    {
        typedef BrnResource::GameDataIO::RequestInterface<4096> SoundResourceRequestInterface;
        typedef CgsAttribSys::AttribSysIO::AttribSysRequestInterface<2048> AttribSysRequestInterface;     // BrnSoundLogicSharedIO.h:47
        // (2026-08-25, faithful-audio-engine phase C1: the provisional RequestInterface<4096>
        // guess is RETIRED -- BridgeLogicToRoot @0x826EBF18 appends this member through
        // BrnReplays::ReplayIO::RequestInterface::Append @0x823A6868, and the 11-word
        // (44-byte on X360) trailing clear at +0x1824 IS the 11 serialiser slots.)
        typedef BrnReplays::ReplayIO::RequestInterface ReplayRequestInterface;  // BrnRootSoundModuleIo.h:56

        // Defined in BrnRootSoundModuleIO.cpp (DWARF BrnRootSoundModuleIO.cpp:83; ARTIST 0x826AF448).
        void Construct();

        // X360 ::G 0x823B8A68 (read-lock, DWARF :289) / ::GetReso 0x826951D0 (write-lock, DWARF :292)
        // -> &mResourceRequestInterface (+0x04).
        const SoundResourceRequestInterface* GetResourceRequestInterface() const;
        SoundResourceRequestInterface*       GetResourceRequestInterface();

        // X360 ::RootOutp 0x823B8B10 (read-lock const, DWARF :295) / ::RootOutputBuff 0x82695278
        // (write-lock non-const, DWARF :298) -> &mAttribSysRequestInterface (+0x1014).
        const AttribSysRequestInterface* GetAttribSysRequestInterface() const;
        AttribSysRequestInterface*       GetAttribSysRequestInterface();

        // X360 ::GetReplayR 0x823B85C0 (read-lock const, DWARF :300) / ::GetReplayRequest 0x82694A90
        // (write-lock non-const, DWARF false-negative) -> &mReplayRequestInterface (+0x1824).
        const ReplayRequestInterface* GetReplayRequestInterface() const;
        ReplayRequestInterface*       GetReplayRequestInterface();

        // BrnRootSoundModuleIo.h:301 (DWARF; own TU, declared-only here).
        void SetReplayRequestInterface(const ReplayRequestInterface* lpReplayRequestInterface);

    private:
        // Byte widths of each opaque interface span (derived from the attested X360 offsets).
        static const int KI_ResourceInterfaceBytes  = 0x1010; // +0x0004 .. +0x1014 (RequestInterface<4096>)
        static const int KI_AttribSysInterfaceBytes = 0x0810; // +0x1014 .. +0x1824 (AttribSysRequestInterface<2048>)

        // IOBuffer base is a single status byte; u8 storage is 1-byte aligned, so the first
        // member sits at +0x04 with an explicit 3-byte gap.
        u8 maStatusPad[0x04 - sizeof(CgsModule::IOBuffer)];               // base end -> +0x0004
        u8 mResourceRequestInterfaceStorage[KI_ResourceInterfaceBytes];  // @ +0x0004 (0x1010 wide)
        u8 mAttribSysRequestInterfaceStorage[KI_AttribSysInterfaceBytes];// @ +0x1014 (0x0810 wide)
        // ARTIST 826AF490..4A8 clears eleven pointer slots. Keeping the console's
        // 44-byte storage here lets Append read/write the next IO allocation on x64.
        ReplayRequestInterface mReplayRequestInterface;                // X360 +0x1824

        static void _AssertLayout()
        {
            // The byte-backed queues retain their offsets. The final pointer
            // array follows native alignment and doubles in width on x64.
            CGS_STATIC_ASSERT((offsetof(RootOutputBuffer, mResourceRequestInterfaceStorage) == 0x0004),
                          "RootOutputBuffer.mResourceRequestInterface @ +0x04");
            CGS_STATIC_ASSERT((offsetof(RootOutputBuffer, mAttribSysRequestInterfaceStorage) == 0x1014),
                          "RootOutputBuffer.mAttribSysRequestInterface @ +0x1014");
            CGS_STATIC_ASSERT((sizeof(void*) != 4 || offsetof(RootOutputBuffer, mReplayRequestInterface) == 0x1824),
                          "RootOutputBuffer.mReplayRequestInterface @ +0x1824");
        }
    };

} // namespace Io
} // namespace Module
} // namespace BrnSound

#ifndef CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE
#define CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE "..\\..\\..\\GameSource\\Sound/Module/BrnRootSoundModuleIo.h"   // the path these bodies' asserts carry in ARTIST
#endif
#ifndef CGS_ARTIST_BRNRACECARENTITYMODULEOUTPUTINTERFACE_H_FILE
#define CGS_ARTIST_BRNRACECARENTITYMODULEOUTPUTINTERFACE_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnSound { namespace Module { namespace Io {
// X360 0x82694D30 (IDA-truncated "BrnSound::Module::I"). Read-lock accessor for the
// embedded vehicle (active-race-car output) interface at this+0x620. (Phase C3b:
// moved onto RootInputBuffer -- the DWARF typedef identity -- and now returns the
// REAL by-value member (a reference, DWARF h:108), retiring the under-sized reinterpret storage.)
inline const RootInputBuffer::VehicleInterface& RootInputBuffer::GetVehicleInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 405);
    return mVehicleInterface;
}

// X360 0x82694B38. Read-lock accessor for the complete director camera copied
// into the root sound input at +0x2F20.
inline const RootInputBuffer::DirectorCamera* RootInputBuffer::GetDirectorCamera() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 374);
    return &mDirectorCamera;
}

// X360 0x82694898. Read-lock accessor for the physical-traffic state queue.
inline const RootInputBuffer::PhysicalTrafficStateQueue*
RootInputBuffer::GetPhysicalTrafficStates() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 206);
    return &mPhysicalTrafficStates;
}

inline const RootInputBuffer::InputContactSpyQueueInterface&
RootInputBuffer::GetContactSpyQueueInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 381);   // X360 0x82694BE0
    return mContactSpyQueueInterface;
}

// X360 0x823B87C0 (write-lock; h:466; bodied 2026-08-25, faithful-audio-engine
// phase C3b). Copy the active-race-car output interface in (the console
// XMemCpy(this+0x620, src, 10480) == the host by-value assign), re-check the
// copied player index (the h:967 range tripwire), then publish the buffer's own
// mePlayerActiveRaceCarIndex: the index when the interface says the player car
// is set AND active (the h:980 "Player car index hasn't been set" guard is the
// console's vacuous-but-faithful re-test), else INVALID.
inline void RootInputBuffer::SetVehicleData(const VehicleInterface& lrVehicleData)
{
    CGS_ASSERT(IsBufferLockedForWriting(), "Not locked for writing\n");

    mVehicleInterface = lrVehicleData;

    CGS_ASSERT_AT(mVehicleInterface.GetPlayerActiveRaceCarIndex() < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNRACECARENTITYMODULEOUTPUTINTERFACE_H_FILE, 967);

    bool lbPlayerCarLive = false;
    if (mVehicleInterface.GetPlayerActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID)
        lbPlayerCarLive = mVehicleInterface.IsPlayerCarActive();

    if (lbPlayerCarLive)
    {
        CGS_ASSERT_AT(mVehicleInterface.GetPlayerActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID,
                   "Player car index hasn't been set", CGS_ARTIST_BRNRACECARENTITYMODULEOUTPUTINTERFACE_H_FILE, 980);
        mePlayerActiveRaceCarIndex = mVehicleInterface.GetPlayerActiveRaceCarIndex();
    }
    else
    {
        mePlayerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
    }
}

// X360 0x823B80F8 (write-lock; h:186; the IDA-truncated "BrnSou"; phase C3b).
// The root input's own audio-car-loaded queue @ +0xED50.
inline AudioCarLoadedDataQueue* RootInputBuffer::GetAudioCarLoadedDataQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 186);
    return &mAudioCarDataLoadedQueue;
}

// X360 0x823B8518 (IDA-truncated "BrnSound::Module::Io"). Write-lock accessor for the
// prop-update notification queue at this+0x10520 (the caller appends to it).
inline PropUpdateNotificationQueue* RootInputBuffer::GetPropUpdateNotificationQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 226);
    return &mPropUpdateNotificationQueue;
}

// X360 0x826949E8 (IDA-truncated "BrnSound::Modu"). Read-lock CONST overload of the
// prop-update notification queue accessor at this+0x10520 (DWARF BrnRootSoundModuleIo.h:225).
// Pairs with the non-const write-lock overload at X360 0x823B8518.
inline const PropUpdateNotificationQueue* RootInputBuffer::GetPropUpdateNotificationQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 225);
    return &mPropUpdateNotificationQueue;
}

// X360 0x823B8470 (IDA-truncated "BrnSound::Modul"). Write-lock NON-CONST accessor for the
// prop-became-physical event queue at this+0x103D0 (DWARF BrnRootSoundModuleIo.h:222).
inline PropBecamePhysicalEventQueue* RootInputBuffer::GetPropBecamePhysicalEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 222);
    return &mPropBecamePhysicalEventQueue;
}

// X360 0x823B8BB8 ("BrnSound::Module::Io::RootPreUpdateOutputBuffer::Ge[tPreUpdateOutput]",
// IDA-truncated). Read-lock accessor: assert read-locked ("Not locked for reading\n",
// BrnRootSoundModuleIo.h:590 in the X360 baked string -> the DWARF method is :338), then
// return &mPreUpdateOutput (this+0x08).
inline const PreUpdateOutput& RootPreUpdateOutputBuffer::GetPreUpdateOutput() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 590);
    return mPreUpdateOutput;
}

// ARTIST 0x826E0C10 copies the two variable queues by value and inlines
// EventQueue::operator= for the car-data queue, preserving its own event storage.
inline void RootPreUpdateOutputBuffer::SetPreUpdateOutput(const PreUpdateOutput& lPreUpdateOutput)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 609);

    mPreUpdateOutput = lPreUpdateOutput;
}

// X360 0x82694940 -- read-lock accessor for the game event queue @ +0x6494.
inline const RootInputBuffer::GameEventQueue* RootInputBuffer::GetGameEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 218);
    return &mGameEventQueue;
}

// X360 0x823B83C8 -- write-lock accessor for the SAME game event queue @ +0x6494.
inline RootInputBuffer::GameEventQueue* RootInputBuffer::GetGameEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 219);
    return &mGameEventQueue;
}

// X360 0x82695128 -- read-lock accessor for the gui-audio event results @ +0x13730.
inline const RootInputBuffer::GuiAudioEventResults* RootInputBuffer::GetGuiAudioEventResults() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 538);
    return &mGuiAudioEventResults;
}

// X360 0x82695078 -- read-lock accessor for the gui event queue pointer @ +0xEBA8.
inline const RootInputBuffer::GuiEventQueue* RootInputBuffer::GetGuiEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 511);
    return mpGuiEventQueue;
}

// X360 0x82694F28 -- read-lock accessor for the player's active-race-car slot @ +0x2F10.
inline EActiveRaceCarIndex RootInputBuffer::GetPlayerActiveRaceCarIndex() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 456);
    return mePlayerActiveRaceCarIndex;
}

// X360 0x82694550 -- read-lock accessor for the per-frame update info @ +0xEBBC.
inline const RootInputBuffer::UpdateInfo* RootInputBuffer::GetUpdateInfo() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 165);
    return &mUpdateInfo;
}

// X360 0x826946A0 -- the read-lock twin of the write-lock accessor above (DWARF BrnRootSoundModuleIo.h:208).
inline const AudioCarLoadedDataQueue* RootInputBuffer::GetAudioCarLoadedDataQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 185);
    return &mAudioCarDataLoadedQueue;
}

// X360 0x82694FD0 (unnamed in the ledger; DWARF RootInputBuffer::GetWorldLoadInterface) -- the same
// read-lock accessor as GetUpdateInfo: streamed assert at BrnRootSoundModuleIo.h line 0x1F7 (0x82694FF0..0x82695064).
inline const RootInputBuffer::SoundWorldLoadInterface* RootInputBuffer::GetWorldLoadInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 503);
    return &mWorldLoadInterface;
}

// X360 0x826947F0 (folded bare BrnSound::Module::Io::RootI) -- read-lock accessor for the
// online-scoring output interface @ +0xEA30.
inline const RootInputBuffer::OnlineScoringOutputInterface* RootInputBuffer::GetOnlineScoringInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 199);
    return &mOnlineScoringInterface;
}

// X360 0x826945F8 (folded bare BrnSound::Module::Io::RootInputB) -- read-lock accessor for
// the game-mode output interface @ +0xEBAC.
inline const RootInputBuffer::GameModeOutputInterface* RootInputBuffer::GetGameModeInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 172);
    return &mGameModeInterface;
}

// X360 0x82694748 (folded bare BrnSound::Module::Io::RootInputBu) -- read-lock accessor for
// the scoring output interface @ +0xDF80.
inline const RootInputBuffer::ScoringOutputInterface* RootInputBuffer::GetScoringInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 192);
    return &mScoringInterface;
}

// X360 0x82694E80 (folded bare BrnSound::Module::Io::RootInputBuffer) -- read-lock accessor
// for the deformation output interface @ +0xB490 (returns by reference, DWARF :129).
inline const RootInputBuffer::DeformationInterface& RootInputBuffer::GetDeformationInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 439);
    return mDeformationInterface;
}

// X360 0x82694DD8 -- read-lock accessor for the traffic sound output interface @ +0x6AB0
// (`lbz 0(this) ; extrwi 1,27` read-lock bit, the "Not locked for reading" tripwire at h:423,
// then `addi r3, this, 0x6AB0`; by reference, DWARF :163).
inline const RootInputBuffer::TrafficSoundOutputInterface& RootInputBuffer::GetTrafficOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 423);
    return mTrafficOutputInterface;
}

// X360 0x82694C88 (folded bare BrnSound::Module::Io::RootInp) -- read-lock accessor for the
// game-action queue @ +0x3084 (returns by reference, DWARF :90). Const overload.
inline const RootInputBuffer::GameActionQueue& RootInputBuffer::GetGameActionQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 396);
    return mGameActionQueue;
}

// X360 0x823B8668 (folded bare BrnSound::Module::Io::RootInputBuff) -- write-lock accessor
// for the SAME game-action queue @ +0x3084 (returns by reference, DWARF :87). Non-const.
inline RootInputBuffer::GameActionQueue& RootInputBuffer::GetGameActionQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 389);
    return mGameActionQueue;
}

// X360 0x823B7EC0 @ +0x0004.
inline void RootInputBuffer::SetReplayStatusInterface(const ReplayStatusInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 163);
    mReplayStatusInterface = *lpInterface;
}

// X360 0x823C9140 @ +0x2F20.
inline void RootInputBuffer::SetCameraInput(const DirectorCamera* lpCamera)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 366);
    mDirectorCamera = *lpCamera;
}

// X360 0x823B8908 @ +0x3080.
inline void RootInputBuffer::SetContactSpyQueueInterface(const InputContactSpyQueueInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 485);
    mContactSpyQueueInterface = *lpInterface;
}

// X360 0x823B8710 @ +0x6AB0: the write-lock tripwire, then
// BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface::operator= @0x823A7F18 (the count and all
// 32 entity records). The member is the real type now, so the copy is the typed assignment.
inline void RootInputBuffer::SetTrafficOutputInterface(const TrafficSoundOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 414);
    mTrafficOutputInterface = *lpInterface;
}

// X360 0x823C9088 @ +0x74C0: clear the destination queue then append the
// source's live PhysicalTrafficState events.  A raw aggregate copy would retain
// the source queue's backing pointer on the 64-bit host.
inline void RootInputBuffer::SetPhysicalTrafficStates(const PhysicalTrafficStateQueue* lpStates)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 207);
    mPhysicalTrafficStates = *lpStates;   // EventQueue::operator= (CgsEventQueue.h:194)
}

// X360 0x823C91F0 @ +0xB490: the write-lock tripwire (h:431), then
// BrnPhysics::Deformation::DeformationOutputInterface::operator= @0x823C8900 -- the id and locator
// arrays, mpDeformationState, and the five event queues (Clear + Append each).
inline void RootInputBuffer::SetDeformationInterface(const DeformationInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 431);
    mDeformationInterface = *lpInterface;
}

// X360 0x823B81A0 @ +0xDF80.
inline void RootInputBuffer::SetScoringInterface(const ScoringOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 193);
    // ARTIST copies the 0xAB0 bytes through the XDK's XMemCpy (bl 0x82926BA0 at 0x823B824C); a
    // struct assignment compiles to the CRT memcpy (checked with the XDK compiler).
    XMemCpy(&mScoringInterface, lpInterface, sizeof(ScoringOutputInterface));
}

// X360 0x823B8258 @ +0xEA30.
inline void RootInputBuffer::SetOnlineScoringInterface(const OnlineScoringOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 200);
    std::memcpy(&mOnlineScoringInterface, lpInterface, sizeof(OnlineScoringOutputInterface));
}

// X360 0x823C92A8 @ +0xEAD4: reset the destination count, then append the source.
inline void RootInputBuffer::SetWorldLoadInterface(const SoundWorldLoadInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 495);
    mWorldLoadInterface = *lpInterface;   // EventQueue::operator= (CgsEventQueue.h:194)
}

// X360 0x823B89B8 @ +0xEBA8 -- stores the caller's queue pointer (not a copy).
inline void RootInputBuffer::SetGuiEventQueue(const GuiEventQueue* lpQueue)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 521);
    mpGuiEventQueue = lpQueue;
}

// X360 0x823B8028 @ +0xEBAC.
inline void RootInputBuffer::SetGameModeInterface(const GameModeOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 173);
    std::memcpy(&mGameModeInterface, lpInterface, sizeof(GameModeOutputInterface));
}

// X360 0x823B7F70 @ +0xEBBC. DWARF UpdateInfo (BrnSoundRootSharedIO.h:107) is a one-bool struct
// (mbRenderStalled) copied by its implicit assignment: ARTIST stbx through lis/ori 0xEBBC.
inline void RootInputBuffer::SetUpdateInfo(const UpdateInfo* lpInfo)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 166);
    mUpdateInfo = *lpInfo;
}

// X360 0x823B8310 @ +0xEEE0.
inline void RootInputBuffer::SetAICarOutputInterface(const AICarOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 213);
    std::memcpy(&mAICarOutputInterface, lpInterface, sizeof(AICarOutputInterface));
}

// X360 0x823B8A68 -- read-lock accessor for the sound resource request interface @ +0x04.
inline const RootOutputBuffer::SoundResourceRequestInterface*
RootOutputBuffer::GetResourceRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 548);
    return reinterpret_cast<const SoundResourceRequestInterface*>(&mResourceRequestInterfaceStorage);
}

// X360 0x826951D0 -- write-lock accessor for the SAME sound resource request interface @ +0x04.
inline RootOutputBuffer::SoundResourceRequestInterface*
RootOutputBuffer::GetResourceRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 564);
    return reinterpret_cast<SoundResourceRequestInterface*>(&mResourceRequestInterfaceStorage);
}

// X360 0x823B8B10 (folded bare BrnSound::Module::Io::RootOutp) -- read-lock accessor for the
// AttribSys request interface @ +0x1014.
inline const RootOutputBuffer::AttribSysRequestInterface* RootOutputBuffer::GetAttribSysRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 556);
    return reinterpret_cast<const AttribSysRequestInterface*>(&mAttribSysRequestInterfaceStorage);
}

// X360 0x82695278 (folded bare BrnSound::Module::Io::RootOutputBuff) -- write-lock accessor
// for the SAME AttribSys request interface @ +0x1014.
inline RootOutputBuffer::AttribSysRequestInterface* RootOutputBuffer::GetAttribSysRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 572);
    return reinterpret_cast<AttribSysRequestInterface*>(&mAttribSysRequestInterfaceStorage);
}

// X360 0x823B85C0 -- read-lock accessor for the replay request interface @ +0x1824.
inline const RootOutputBuffer::ReplayRequestInterface*
RootOutputBuffer::GetReplayRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 300);
    return &mReplayRequestInterface;
}

// X360 0x82694A90 -- write-lock accessor for the SAME replay request interface @ +0x1824
// (non-const overload; DWARF false-negative on non-const getters).
inline RootOutputBuffer::ReplayRequestInterface*
RootOutputBuffer::GetReplayRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNROOTSOUNDMODULEIO_H_FILE, 302);
    return &mReplayRequestInterface;
}
}}}

#endif // BRN_SOUND_MODULE_BRN_ROOT_SOUND_MODULE_IO_H
