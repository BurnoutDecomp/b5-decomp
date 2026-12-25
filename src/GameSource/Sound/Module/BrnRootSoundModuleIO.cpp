#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Sound/Module/BrnRootSoundModuleIo.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT (lock-state guards)

#include <cstring>   // std::memcpy (PreUpdateOutput POD-span copies; models the Xbox block copy)
#define CGS_ARTIST_BRNRACECARENTITYMODULEOUTPUTINTERFACE_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
// =============================================================================
// BrnSound::Module::Io buffer accessors (this group's two TU functions).
//
// Each body asserts the buffer's lock state (read-lock bit 4 for the const getter,
// write-lock bit 3 for the mutable getter) then returns &member-at-X360-offset.
// The assert message strings ("Not locked for reading\n" / "Not locked for
// writing\n") match the X360 build's baked strings; see BrnRootSoundModuleIo.h.
// =============================================================================

namespace BrnSound
{
namespace Module
{
namespace Io
{

// @ 0x826C81D8 -- the REAL console RootInputBuffer::Construct (phase C4; decoded whole
// when the first live BridgeWorldToSound append hit the missing 1536-queue Construct).
// Console call/store order, reproduced below where the member is typed and FLAG-noted
// where it is still opaque storage with no PC reader:
//   stb 1,0(this)                                  -> IOBuffer base Construct
//   RCEntityActiveRaceCarOutputInterface::Clear @0x8227D550 (this+0x620)
//   Camera::Construct @0x82255E68 (this+0x2F20)    [FLAG deferred: mDirectorCamera is
//     opaque u8[4]+pad; no PC reader until the DoUpdate_Sound leg installs a real one]
//   ContactSpyInterface::Construct @0x82A61A18 (this+0x3080) [deferred: opaque u32,
//     overwritten by SetContactSpyQueueInterface each bridged frame]
//   VEQ<13312,16>::Construct @0x82211348 (this+0x3084)
//   VEQ<1536,16>::Construct  @0x822C6F78 (this+0x6494)
//   DeformationOutputInterface::Construct @0x8228F1B0 (this+0xB490)
//   SoundWorldLoadEvent,25::Construct @0x822E50D0 (this+0xEAD4)     [deferred: opaque]
//   inline: this+0xEBA8 ptr := 0; this+0xEBAC..BB8 := -1 x4 words; this+0x4 := 0;
//     six string-head clears at +0x108 stride 0x101 + {-1,-1,flt_82001CC0} at
//     +0x610/+0x614/+0x618  [FLAG deferred: un-modelled members inside maPad1 --
//     no PC accessor reads that span yet]; sth 0 @+0x6AB0; stb 0 @+0xEBBC
//   PhysicalTrafficState,20::Construct @0x8228DB90 (this+0x74C0)    [deferred: opaque]
//   AudioCarDataLoadedEvent,16::Construct @0x822E3670 (this+0xED50)
//   PropBecamePhysicalEvent,20::Construct @0x822E4F10 (this+0x103D0)
//   PropUpdateNotification,200::Construct @0x825A80D8 (this+0x10520)
//   35x { flt_82F2E758 -> AICar+0x140C+4i ; 0x7FFF -> AICar+0x1498+2i } [FLAG deferred:
//     inside the opaque AICarOutputInterface; SetAICarOutputInterface's 0x14E8 copy
//     overwrites the whole span on every bridged frame]
//   this+0x13730 := 0 (u32) + flt_82001CC0 @+0x13734 [BOTH slots, and the FLAG that
//     used to stand here is retired: GuiAudioEventResults is the 8-byte pair above,
//     and the memset below now covers the float as the console's store does]
//   stw 0, this+0x2F10                              -> mePlayerActiveRaceCarIndex
void RootInputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();
    mVehicleInterface.Clear();                  // @0x8227D550 -- the interface's own Clear
    mDirectorCamera.Construct();                 // Camera::Construct(this+0x2F20)
    mContactSpyQueueInterface.Construct();       // ContactSpyInterface::Construct(this+0x3080)
    mGameActionQueue.Construct();               // VEQ Construct runs Clear() itself
    mGameEventQueue.Construct();                // the C4 fix: BridgeWorldToSound's append target
    mDeformationInterface.Construct();          // DeformationOutputInterface::Construct @0x8228F1B0 (this+0xB490)
    mWorldLoadInterface.Construct();            // EventQueue<SoundWorldLoadEvent,25>
    mpGuiEventQueue = 0;                                                   // stwx 0 @+0xEBA8
    mGameModeInterface.Construct();                                        // -1 x4 words @+0xEBAC
    // The replay status interface's own DWARF Construct (BrnReplayStatusInterface.h:52), inlined
    // by ARTIST at 0x826C8274..0x826C82A0: flags 0, the six reels' mbUsed, both reels -1, 0.0f.
    mReplayStatusInterface.Construct();
    mTrafficOutputInterface.mu16EntityCount = 0;                          // sth 0 @+0x6AB0
    // ARTIST constructs the traffic-state queue only here, after the inline stores (0x826C82A8).
    mPhysicalTrafficStates.Construct();         // PhysicalTrafficState,20 @0x8228DB90
    mUpdateInfo.mData[0] = 0;                                             // stb 0 @+0xEBBC
    mAudioCarDataLoadedQueue.Construct();
    mPropBecamePhysicalEventQueue.Construct();
    mPropUpdateNotificationQueue.Construct();
    // ARTIST then inlines AICarOutputInterface::Construct on mAICarOutputInterface (35 x
    // {FLT_MAX 0x82F2E758, 0x7FFF}, 0x826C82DC..0x826C8314); the member is opaque storage here
    // (its type is the world lane's BrnAI::AIModuleIO::AICarOutputInterface): not reproduced.
    mGuiAudioEventResults.miStuntResultScore = 0;                         // stw 0 @+0x13730
    mGuiAudioEventResults.mfShowtimeScore    = 0.0f;                      // stfs 0.0 @+0x13734
    // ⚠️ CORRECTED (C4): the console stores literal 0 here (`li r30,0` ... `stw r30,
    // 0x2F10(r31)`) == E_ACTIVE_RACE_CAR_INDEX_0 -- NOT the -1 INVALID sentinel the
    // C3b bring-up seeded. SetVehicleData republishes the live value each bridged frame.
    mePlayerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;                // stw 0 @+0x2F10
}

// ARTIST 0x826AF448; DWARF BrnRootSoundModuleIO.cpp:83.
void RootOutputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();

    CgsModule::VariableEventQueue<4096, 16>* lpResourceQueue =
        reinterpret_cast<CgsModule::VariableEventQueue<4096, 16>*>(mResourceRequestInterfaceStorage);
    lpResourceQueue->Construct();
    lpResourceQueue->Clear();

    CgsModule::VariableEventQueue<2048, 16>* lpAttribSysQueue =
        reinterpret_cast<CgsModule::VariableEventQueue<2048, 16>*>(mAttribSysRequestInterfaceStorage);
    lpAttribSysQueue->Construct();
    lpAttribSysQueue->Clear();

    for (u32 luSerialiser = 0;
         luSerialiser < sizeof(mReplayRequestInterface.mapSerialisers) / sizeof(mReplayRequestInterface.mapSerialisers[0]);
         ++luSerialiser)
        mReplayRequestInterface.mapSerialisers[luSerialiser] = 0;
}

// ARTIST 0x826C8348; DWARF BrnRootSoundModuleIO.cpp:103. Inlined from CreateIOBuffer<LogicPreUpdateOutputBuffer>:
// base Construct, then PreUpdateOutput::Construct (the GuiOut queue, the car-data EventQueue, the effects queue).
void RootPreUpdateOutputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();
    mPreUpdateOutput.Construct();
}

// X360 0x82694D30 (IDA-truncated "BrnSound::Module::I"). Read-lock accessor for the
// embedded vehicle (active-race-car output) interface at this+0x620. (Phase C3b:
// moved onto RootInputBuffer -- the DWARF typedef identity -- and now returns the
// REAL by-value member (a reference, DWARF h:108), retiring the under-sized reinterpret storage.)
const RootInputBuffer::VehicleInterface& RootInputBuffer::GetVehicleInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 405);
    return mVehicleInterface;
}

// X360 0x82694B38. Read-lock accessor for the complete director camera copied
// into the root sound input at +0x2F20.
const RootInputBuffer::DirectorCamera* RootInputBuffer::GetDirectorCamera() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 374);
    return &mDirectorCamera;
}

// X360 0x82694898. Read-lock accessor for the physical-traffic state queue.
const RootInputBuffer::PhysicalTrafficStateQueue*
RootInputBuffer::GetPhysicalTrafficStates() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 206);
    return &mPhysicalTrafficStates;
}

const RootInputBuffer::InputContactSpyQueueInterface&
RootInputBuffer::GetContactSpyQueueInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 381);   // X360 0x82694BE0
    return mContactSpyQueueInterface;
}

// X360 0x823B87C0 (write-lock; h:466; bodied 2026-08-25, faithful-audio-engine
// phase C3b). Copy the active-race-car output interface in (the console
// XMemCpy(this+0x620, src, 10480) == the host by-value assign), re-check the
// copied player index (the h:967 range tripwire), then publish the buffer's own
// mePlayerActiveRaceCarIndex: the index when the interface says the player car
// is set AND active (the h:980 "Player car index hasn't been set" guard is the
// console's vacuous-but-faithful re-test), else INVALID.
void RootInputBuffer::SetVehicleData(const VehicleInterface& lrVehicleData)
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
AudioCarLoadedDataQueue* RootInputBuffer::GetAudioCarLoadedDataQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 186);
    return &mAudioCarDataLoadedQueue;
}

// X360 0x823B8518 (IDA-truncated "BrnSound::Module::Io"). Write-lock accessor for the
// prop-update notification queue at this+0x10520 (the caller appends to it).
PropUpdateNotificationQueue* RootInputBuffer::GetPropUpdateNotificationQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 226);
    return &mPropUpdateNotificationQueue;
}

// X360 0x826949E8 (IDA-truncated "BrnSound::Modu"). Read-lock CONST overload of the
// prop-update notification queue accessor at this+0x10520 (DWARF BrnRootSoundModuleIo.h:225).
// Pairs with the non-const write-lock overload at X360 0x823B8518.
const PropUpdateNotificationQueue* RootInputBuffer::GetPropUpdateNotificationQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 225);
    return &mPropUpdateNotificationQueue;
}

// X360 0x823B8470 (IDA-truncated "BrnSound::Modul"). Write-lock NON-CONST accessor for the
// prop-became-physical event queue at this+0x103D0 (DWARF BrnRootSoundModuleIo.h:222).
PropBecamePhysicalEventQueue* RootInputBuffer::GetPropBecamePhysicalEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 222);
    return &mPropBecamePhysicalEventQueue;
}

// X360 0x823B8BB8 ("BrnSound::Module::Io::RootPreUpdateOutputBuffer::Ge[tPreUpdateOutput]",
// IDA-truncated). Read-lock accessor: assert read-locked ("Not locked for reading\n",
// BrnRootSoundModuleIo.h:590 in the X360 baked string -> the DWARF method is :338), then
// return &mPreUpdateOutput (this+0x08).
const PreUpdateOutput& RootPreUpdateOutputBuffer::GetPreUpdateOutput() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 590);
    return mPreUpdateOutput;
}

// ARTIST 0x826E0C10 copies the two variable queues by value and inlines
// EventQueue::operator= for the car-data queue, preserving its own event storage.
void RootPreUpdateOutputBuffer::SetPreUpdateOutput(const PreUpdateOutput& lPreUpdateOutput)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 609);

    mPreUpdateOutput = lPreUpdateOutput;
}

// =============================================================================
// BrnSound::Module::Io::RootInputBuffer accessors (wave 7).
// Read-lock const getters assert bit 4; write-lock setters/getters assert bit 3.
// Each getter returns &member-at-X360-offset; each setter memcpys the source
// interface over the embedded member (the X360 operator=/queue-Append semantics).
// =============================================================================

// X360 0x82694940 -- read-lock accessor for the game event queue @ +0x6494.
const RootInputBuffer::GameEventQueue* RootInputBuffer::GetGameEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 218);
    return &mGameEventQueue;
}

// X360 0x823B83C8 -- write-lock accessor for the SAME game event queue @ +0x6494.
RootInputBuffer::GameEventQueue* RootInputBuffer::GetGameEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 219);
    return &mGameEventQueue;
}

// X360 0x82695128 -- read-lock accessor for the gui-audio event results @ +0x13730.
const RootInputBuffer::GuiAudioEventResults* RootInputBuffer::GetGuiAudioEventResults() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 538);
    return &mGuiAudioEventResults;
}

// X360 0x82695078 -- read-lock accessor for the gui event queue pointer @ +0xEBA8.
const RootInputBuffer::GuiEventQueue* RootInputBuffer::GetGuiEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 511);
    return mpGuiEventQueue;
}

// X360 0x82694F28 -- read-lock accessor for the player's active-race-car slot @ +0x2F10.
EActiveRaceCarIndex RootInputBuffer::GetPlayerActiveRaceCarIndex() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 456);
    return mePlayerActiveRaceCarIndex;
}

// X360 0x82694550 -- read-lock accessor for the per-frame update info @ +0xEBBC.
const RootInputBuffer::UpdateInfo* RootInputBuffer::GetUpdateInfo() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 165);
    return &mUpdateInfo;
}

// X360 0x826946A0 -- the read-lock twin of the write-lock accessor above (DWARF BrnRootSoundModuleIo.h:208).
const AudioCarLoadedDataQueue* RootInputBuffer::GetAudioCarLoadedDataQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 185);
    return &mAudioCarDataLoadedQueue;
}

// X360 0x82694FD0 (unnamed in the ledger; DWARF RootInputBuffer::GetWorldLoadInterface) -- the same
// read-lock accessor as GetUpdateInfo: streamed assert at BrnRootSoundModuleIo.h line 0x1F7 (0x82694FF0..0x82695064).
const RootInputBuffer::SoundWorldLoadInterface* RootInputBuffer::GetWorldLoadInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 503);
    return &mWorldLoadInterface;
}

// X360 0x826947F0 (folded bare BrnSound::Module::Io::RootI) -- read-lock accessor for the
// online-scoring output interface @ +0xEA30.
const RootInputBuffer::OnlineScoringOutputInterface* RootInputBuffer::GetOnlineScoringInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 199);
    return &mOnlineScoringInterface;
}

// X360 0x826945F8 (folded bare BrnSound::Module::Io::RootInputB) -- read-lock accessor for
// the game-mode output interface @ +0xEBAC.
const RootInputBuffer::GameModeOutputInterface* RootInputBuffer::GetGameModeInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 172);
    return &mGameModeInterface;
}

// X360 0x82694748 (folded bare BrnSound::Module::Io::RootInputBu) -- read-lock accessor for
// the scoring output interface @ +0xDF80.
const RootInputBuffer::ScoringOutputInterface* RootInputBuffer::GetScoringInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 192);
    return &mScoringInterface;
}

// X360 0x82694E80 (folded bare BrnSound::Module::Io::RootInputBuffer) -- read-lock accessor
// for the deformation output interface @ +0xB490 (returns by reference, DWARF :129).
const RootInputBuffer::DeformationInterface& RootInputBuffer::GetDeformationInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 439);
    return mDeformationInterface;
}

// X360 0x82694DD8 -- read-lock accessor for the traffic sound output interface @ +0x6AB0
// (`lbz 0(this) ; extrwi 1,27` read-lock bit, the "Not locked for reading" tripwire at h:423,
// then `addi r3, this, 0x6AB0`; by reference, DWARF :163).
const RootInputBuffer::TrafficSoundOutputInterface& RootInputBuffer::GetTrafficOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 423);
    return mTrafficOutputInterface;
}

// X360 0x82694C88 (folded bare BrnSound::Module::Io::RootInp) -- read-lock accessor for the
// game-action queue @ +0x3084 (returns by reference, DWARF :90). Const overload.
const RootInputBuffer::GameActionQueue& RootInputBuffer::GetGameActionQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 396);
    return mGameActionQueue;
}

// X360 0x823B8668 (folded bare BrnSound::Module::Io::RootInputBuff) -- write-lock accessor
// for the SAME game-action queue @ +0x3084 (returns by reference, DWARF :87). Non-const.
RootInputBuffer::GameActionQueue& RootInputBuffer::GetGameActionQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 389);
    return mGameActionQueue;
}

// --- write-lock setters --------------------------------------------------------

// X360 0x823B7EC0 @ +0x0004.
void RootInputBuffer::SetReplayStatusInterface(const ReplayStatusInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 163);
    mReplayStatusInterface = *lpInterface;
}

// X360 0x823C9140 @ +0x2F20.
void RootInputBuffer::SetCameraInput(const DirectorCamera* lpCamera)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 366);
    mDirectorCamera = *lpCamera;
}

// X360 0x823B8908 @ +0x3080.
void RootInputBuffer::SetContactSpyQueueInterface(const InputContactSpyQueueInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 485);
    mContactSpyQueueInterface = *lpInterface;
}

// X360 0x823B8710 @ +0x6AB0: the write-lock tripwire, then
// BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface::operator= @0x823A7F18 (the count and all
// 32 entity records). The member is the real type now, so the copy is the typed assignment.
void RootInputBuffer::SetTrafficOutputInterface(const TrafficSoundOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 414);
    mTrafficOutputInterface = *lpInterface;
}

// X360 0x823C9088 @ +0x74C0: clear the destination queue then append the
// source's live PhysicalTrafficState events.  A raw aggregate copy would retain
// the source queue's backing pointer on the 64-bit host.
void RootInputBuffer::SetPhysicalTrafficStates(const PhysicalTrafficStateQueue* lpStates)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 207);
    mPhysicalTrafficStates = *lpStates;   // EventQueue::operator= (CgsEventQueue.h:194)
}

// X360 0x823C91F0 @ +0xB490: the write-lock tripwire (h:431), then
// BrnPhysics::Deformation::DeformationOutputInterface::operator= @0x823C8900 -- the id and locator
// arrays, mpDeformationState, and the five event queues (Clear + Append each).
void RootInputBuffer::SetDeformationInterface(const DeformationInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 431);
    mDeformationInterface = *lpInterface;
}

// X360 0x823B81A0 @ +0xDF80.
void RootInputBuffer::SetScoringInterface(const ScoringOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 193);
    // ARTIST copies the 0xAB0 bytes through the XDK's XMemCpy (bl 0x82926BA0 at 0x823B824C); a
    // struct assignment compiles to the CRT memcpy (checked with the XDK compiler).
    XMemCpy(&mScoringInterface, lpInterface, sizeof(ScoringOutputInterface));
}

// X360 0x823B8258 @ +0xEA30.
void RootInputBuffer::SetOnlineScoringInterface(const OnlineScoringOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 200);
    std::memcpy(&mOnlineScoringInterface, lpInterface, sizeof(OnlineScoringOutputInterface));
}

// X360 0x823C92A8 @ +0xEAD4: reset the destination count, then append the source.
void RootInputBuffer::SetWorldLoadInterface(const SoundWorldLoadInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 495);
    mWorldLoadInterface = *lpInterface;   // EventQueue::operator= (CgsEventQueue.h:194)
}

// X360 0x823B89B8 @ +0xEBA8 -- stores the caller's queue pointer (not a copy).
void RootInputBuffer::SetGuiEventQueue(const GuiEventQueue* lpQueue)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 521);
    mpGuiEventQueue = lpQueue;
}

// X360 0x823B8028 @ +0xEBAC.
void RootInputBuffer::SetGameModeInterface(const GameModeOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 173);
    std::memcpy(&mGameModeInterface, lpInterface, sizeof(GameModeOutputInterface));
}

// X360 0x823B7F70 @ +0xEBBC. DWARF UpdateInfo (BrnSoundRootSharedIO.h:107) is a one-bool struct
// (mbRenderStalled) copied by its implicit assignment: ARTIST stbx through lis/ori 0xEBBC.
void RootInputBuffer::SetUpdateInfo(const UpdateInfo* lpInfo)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 166);
    mUpdateInfo = *lpInfo;
}

// X360 0x823B8310 @ +0xEEE0.
void RootInputBuffer::SetAICarOutputInterface(const AICarOutputInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 213);
    std::memcpy(&mAICarOutputInterface, lpInterface, sizeof(AICarOutputInterface));
}

// =============================================================================
// BrnSound::Module::Io::RootOutputBuffer accessors (wave 7).
// Read-lock const getters assert bit 4; write-lock non-const getters assert bit 3.
// Each returns &member-at-X360-offset (embedded request-interface storage).
// =============================================================================

// X360 0x823B8A68 -- read-lock accessor for the sound resource request interface @ +0x04.
const RootOutputBuffer::SoundResourceRequestInterface*
RootOutputBuffer::GetResourceRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 548);
    return reinterpret_cast<const SoundResourceRequestInterface*>(&mResourceRequestInterfaceStorage);
}

// X360 0x826951D0 -- write-lock accessor for the SAME sound resource request interface @ +0x04.
RootOutputBuffer::SoundResourceRequestInterface*
RootOutputBuffer::GetResourceRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 564);
    return reinterpret_cast<SoundResourceRequestInterface*>(&mResourceRequestInterfaceStorage);
}

// X360 0x823B8B10 (folded bare BrnSound::Module::Io::RootOutp) -- read-lock accessor for the
// AttribSys request interface @ +0x1014.
const RootOutputBuffer::AttribSysRequestInterface* RootOutputBuffer::GetAttribSysRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 556);
    return reinterpret_cast<const AttribSysRequestInterface*>(&mAttribSysRequestInterfaceStorage);
}

// X360 0x82695278 (folded bare BrnSound::Module::Io::RootOutputBuff) -- write-lock accessor
// for the SAME AttribSys request interface @ +0x1014.
RootOutputBuffer::AttribSysRequestInterface* RootOutputBuffer::GetAttribSysRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 572);
    return reinterpret_cast<AttribSysRequestInterface*>(&mAttribSysRequestInterfaceStorage);
}

// X360 0x823B85C0 -- read-lock accessor for the replay request interface @ +0x1824.
const RootOutputBuffer::ReplayRequestInterface*
RootOutputBuffer::GetReplayRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 300);
    return &mReplayRequestInterface;
}

// X360 0x82694A90 -- write-lock accessor for the SAME replay request interface @ +0x1824
// (non-const overload; DWARF false-negative on non-const getters).
RootOutputBuffer::ReplayRequestInterface*
RootOutputBuffer::GetReplayRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 302);
    return &mReplayRequestInterface;
}

} // namespace Io
} // namespace Module
} // namespace BrnSound

#undef CGS_ARTIST_FILE
