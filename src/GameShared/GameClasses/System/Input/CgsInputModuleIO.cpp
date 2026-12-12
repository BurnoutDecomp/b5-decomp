#include "GameShared/GameClasses/System/Input/CgsInputModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\input\\CgsInputModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"     // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h" // streamed assert message buffer
#include "GameShared/GameClasses/Module/CgsEventQueue.h" // CgsModule::EventQueue<T,N>

#include <cstddef>   // offsetof
#include <cstring>   // std::memcpy (models the X360 inlined field-by-field block copy)
#define CGS_ARTIST_CGSINPUTMODULEIO_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\input\\CgsInputModuleIO.cpp"
// Pin the X360-proven PadOutputInformation field offsets (the controller bridges read these by
// name; the record must stay 932 bytes so OutputBuffer::maPadOutputInformation[KU_NUMBER_OF_PADS] does not move).
namespace CgsInput { namespace InputIO {
CGS_STATIC_ASSERT((sizeof(PadOutputInformation) == 932), "PadOutputInformation must be 0x3A4 bytes");
CGS_STATIC_ASSERT((offsetof(PadOutputInformation, mAxisInfo)       == 0x00),  "axis block @ +0x00");
CGS_STATIC_ASSERT((sizeof(AnalogueAxisInformation) == 0x18), "six X360 axes end at +0x18");
CGS_STATIC_ASSERT((offsetof(PadOutputInformation, maActionInfo)    == 0x18),  "action table @ +0x18");
CGS_STATIC_ASSERT((offsetof(PadOutputInformation, muConnectionWord) == 0x18 + 112 * sizeof(ActionInfo)),
                  "112 ActionInfo slots end at +0x398");
CGS_STATIC_ASSERT((offsetof(PadOutputInformation, muConnectionWord)== 0x398), "connection word @ +0x398");
CGS_STATIC_ASSERT((offsetof(PadOutputInformation, meControllerState)==0x39C), "controller state @ +0x39C");
CGS_STATIC_ASSERT((offsetof(PadOutputInformation, mbDisconnected)  == 0x3A0), "disconnected flag @ +0x3A0");
CGS_STATIC_ASSERT((sizeof(ActionInfo) == 8), "ActionInfo must be 8 bytes");

// Pin the sizes of the two record types the Set/Get accessors below copy.
CGS_STATIC_ASSERT((sizeof(CgsInput::Device::WheelFFSpring) == 8), "WheelFFSpring must be 8 bytes");
CGS_STATIC_ASSERT((sizeof(CgsSystem::TimerStatusInterface) == 48), "TimerStatusInterface must be 48 bytes");
} }

// =============================================================================
// CgsInput::InputIO IO-buffer accessors (the genuine "class layout" of this TU).
// Each lock-guarded accessor asserts the IOBuffer lock (read-lock bit 4 for const
// getters, write-lock bit 3 for non-const getters) then returns &member-at-X360-offset.
// Owner / full-name / return-type / const-ness for each derived strictly from the
// DecFIGS DWARF (CgsInputModuleIO.h) cross-checked against return-offset + lock-direction.
// =============================================================================

namespace CgsInput
{
namespace InputIO
{

// =====================  PostWorldInputBuffer  =====================

// ARTIST 0x828F8578. Construct the owned 8/8/4 queues before the first post,
// then clear their lengths and initialize the two wheel-spring values.
void PostWorldInputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();
    mBindRequestQueue.Construct();
    mUnBindRequestQueue.Construct();
    mPadMappingQueue.Construct();
    mBindRequestQueue.Clear();
    mUnBindRequestQueue.Clear();
    mPadMappingQueue.Clear();
    mWheelFFSpring.Construct();
}

// ARTIST 0x828EF880. The original clears the three lengths in reverse order
// before retiring the IOBuffer status; queue backing remains owned by this object.
void PostWorldInputBuffer::Destruct()
{
    mPadMappingQueue.Destruct();
    mUnBindRequestQueue.Destruct();
    mBindRequestQueue.Destruct();
    CgsModule::IOBuffer::Destruct();
}

// X360 0x828E6A88 - read-lock accessor for the bind-request queue (this+4).
// Caller: CgsInput::InputModule::ProcessBindRequestQueue.
const PostWorldInputBuffer::BindRequestQueue* PostWorldInputBuffer::GetBindRequestQueue() const
{
    // ARTIST 0x828E6B0C `li r5, 0x438`: the streamed assert of the header's accessor (CgsInputModuleIO.h:1080).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 1080);
    return &mBindRequestQueue;
}

// Read-lock accessor for the unbind-request queue (this+80, assert).
// Caller: CgsInput::InputModule::ProcessUnbindRequestQueue.
const PostWorldInputBuffer::UnBindRequestQueue* PostWorldInputBuffer::GetUnBindRequestQueue() const
{
    // ARTIST 0x828E6BB4 `li r5, 0x446` (CgsInputModuleIO.h:1094).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 1094);
    return &mUnBindRequestQueue;
}

// X360 0x828E6BD8 - read-lock accessor for the pad-mapping queue (this+156).
// Caller: CgsInput::InputModule::ProcessMappingQueue.
const PostWorldInputBuffer::PadMappingQueue* PostWorldInputBuffer::GetPadMappingQueue() const
{
    // ARTIST 0x828E6C5C `li r5, 0x454` (CgsInputModuleIO.h:1108).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 1108);
    return &mPadMappingQueue;
}

// Write-locked (assert): queue a {player, port} bind request.
// Callers: BrnGameModule::BindInputToPort / BridgeGameStateToController.
void PostWorldInputBuffer::PostBindRequest(s32 liPlayer, s32 liPort)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 326);
    BaseInputEvent lRequest;
    lRequest.miPlayer = liPlayer;
    lRequest.miPort   = liPort;
    mBindRequestQueue.AddEvent(lRequest);
}

// Write-locked (assert): queue an unbind request for the player (port word 0).
// Callers: BrnGameModule::BridgeGameStateToController / DoUpdate_InputPostWorld.
void PostWorldInputBuffer::PostUnbindRequest(s32 liPlayer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 364);
    BaseInputEvent lRequest;
    lRequest.miPlayer = liPlayer;
    lRequest.miPort   = 0;
    mUnBindRequestQueue.AddEvent(lRequest);
}

// Write-locked (assert): queue a pad-mapping request -- the port word, then the caller's
// whole action-mapping table copied in (PadMapping::Construct, inlined). The only caller,
// BrnGameModule::PrepareInitialInputMapping, passes port -1 (every pad).
void PostWorldInputBuffer::PostMappingRequest(const ActionMapping* lpMapping, s32 liPortId)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 384);
    PadMapping lMapping;
    std::memcpy(lMapping.maMapping, lpMapping, sizeof(lMapping.maMapping));
    // ARTIST 0x828EFABC: `li r11,-1` is stored as the port word; liPortId (DWARF h:807's second parameter) is never read.
    lMapping.miPortId = -1;
    mPadMappingQueue.AddEvent(lMapping);
}

// X360 0x828E6C80 - read-lock accessor returning the published wheel FFB spring (this+632).
// Caller: CgsInput::InputModule::PostWorldUpdate (copies the two spring words into its module state).
const CgsInput::Device::WheelFFSpring* PostWorldInputBuffer::GetWheelFFSpring() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 1122);
    return &mWheelFFSpring;
}

// X360 0x823B0F80 - write-lock accessor that copies a WheelFFSpring into the buffer (this+632).
// Caller: BrnGame::BrnGameModule::DoUpdate_InputPostWorld (passes the vehicle output interface's
// WheelFFSpring sub-record). The X360 body copies the two source words verbatim into this+632/+636.
void PostWorldInputBuffer::SetWheelFFSpring(const CgsInput::Device::WheelFFSpring& lSpring)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 1137);
    mWheelFFSpring = lSpring;
}

// =====================  OutputBuffer  =====================

// X360 0x828F85E0 - bring the buffer up. Store-for-store:
//   1. status byte = 1 (eStatusConstructed);
//   2. Construct the bind-result (+4), unbind-result (+112) and pad-disconnected (+220)
//      event queues;
//   3. for the FIRST FOUR pad records (the scan loop runs 4, not the full 7-slot array):
//      mbDisconnected = 1 (record +0x3A0; no pad seen this scan yet), zero the 6 leading
//      stick/axis words (+0x00..+0x17), then zero all 112 ActionInfo pairs from +0x18 to +0x398;
//      muConnectionWord/meControllerState are left to the pad scan.
void OutputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();
    mBindResultQueue.Construct();
    mUnBindResultQueue.Construct();
    mPadDisconnectedQueue.Construct();
    // No DWARF entry covers this function (the PS3 body differs); ARTIST's loop runs the first four records with
    // PadOutputInformation::Construct (DWARF :350) inlined, so the pad index is the one loop variable.
    for (u32 liPad = 0; liPad < KU_NUMBER_OF_PADS; ++liPad)
        maPadOutputInformation[liPad].Construct();
}

// X360 0x828EFAD8: stw 0 at +0xE4 / +0x78 / +0xC (the pad-disconnected, unbind and bind queues' lengths, in that order),
// then a tail branch to IOBuffer::Destruct.
void OutputBuffer::Destruct()
{
    mPadDisconnectedQueue.Destruct();
    mUnBindResultQueue.Destruct();
    mBindResultQueue.Destruct();
    CgsModule::IOBuffer::Destruct();
}

// X360 0x823B1038 (ledger "OutputBuf") - read-lock accessor for the bind-result queue (this+4).
const OutputBuffer::BindResultQueue* OutputBuffer::GetBindResultQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 1153);   // ARTIST 0x823B10BC li r5,0x481
    return &mBindResultQueue;
}

// X360 0x828E6D28 (export hole; ppcdis) - write-lock accessor for the bind-result queue (this+4):
// `lbz r11,0(this) ; rlwinm ..,0x1d,0x1f,0x1f` (bit 3, write lock) -> "Not locked for writing\n"
// (CgsInputModuleIO.h:1223) -> `addi r3,this,4`. Caller: CgsInput::InputModule::PreWorldUpdate
// @0x82903328 (0x82903388), which Appends the module's bind results into it.
OutputBuffer::BindResultQueue* OutputBuffer::GetBindResultQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 1223);   // ARTIST 0x828E6DAC li r5,0x4c7
    return &mBindResultQueue;
}

// X360 0x823B10E0 (ledger "OutputB") - read-lock accessor for the unbind-result queue (this+112).
const OutputBuffer::UnBindResultQueue* OutputBuffer::GetUnbindResultQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 1169);   // ARTIST 0x823B1164 li r5,0x491
    return &mUnBindResultQueue;
}

// X360 0x823B1188 (ledger "Outpu") - read-lock accessor for the pad-disconnected queue (this+220).
const OutputBuffer::PadDisconnectedQueue* OutputBuffer::GetPadDisconnectedQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
        "Not locked for reading\n",
        CGS_ARTIST_FILE, 1185);
    return &mPadDisconnectedQueue;
}

// X360 0x828E6DD0 (ledger "OutputBuffer_") - write-lock accessor for the unbind-result queue (this+112).
// Caller: CgsInput::InputModule::PreWorldUpdate. (DWARF spells the name "Unbind".)
OutputBuffer::UnBindResultQueue* OutputBuffer::GetUnbindResultQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 1239);   // ARTIST 0x828E6E54 li r5,0x4d7
    return &mUnBindResultQueue;
}

// X360 0x828E6E78 (ledger "OutputBuffe") - write-lock accessor for the pad-disconnected queue (this+220).
// Caller: CgsInput::InputPads::Update.
OutputBuffer::PadDisconnectedQueue* OutputBuffer::GetPadDisconnectedQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 1255);   // ARTIST 0x828E6EFC li r5,0x4e7
    return &mPadDisconnectedQueue;
}

// X360 0x823B1230 - read-lock accessor returning the iPort-th pad output record (this+296+932*iPort).
// Callers: BrnGame::BrnGameModule::{GetPadInfoForPlayer0, BridgeControllerToDirector,
// DoUpdate_InputPreWorld, BridgeControllerToWorld, DoUpdate_Effects, BridgeControllerToGui}.
// Both overloads preserve ARTIST's pad-range checks [0,4) and exact messages after their
// respective lock-direction assert.
const PadOutputInformation* OutputBuffer::GetPadInfo(s32 iPort) const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 1203);
    CGS_ASSERT_STREAM_AT(iPort < 4, "Invalid pad specified\n", CGS_ARTIST_FILE, 1204);
    CGS_ASSERT_STREAM_AT(iPort >= 0, "Port must me positive\n", CGS_ARTIST_FILE, 1205);
    return &maPadOutputInformation[iPort];
}

// X360 0x828E6F20 - write-lock accessor used by InputPads::Update; this+0x128+0x3A4*iPort.
PadOutputInformation* OutputBuffer::GetPadInfo(s32 iPort)
{
    if (!IsBufferLockedForWriting())
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                   CgsDev::Assert::giMessageBufferSize);
        lMessage << "Not locked for writing\n";
        CgsDev::Assert::FireAssert(
            CgsDev::Assert::gpcMessageBuffer,
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
            1273));
        CgsDev::Assert::EndAssert();
    }
    if (iPort >= 4)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                   CgsDev::Assert::giMessageBufferSize);
        lMessage << "Invalid pad specified\n";
        CgsDev::Assert::FireAssert(
            CgsDev::Assert::gpcMessageBuffer,
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
            1274));
        CgsDev::Assert::EndAssert();
    }
    if (iPort < 0)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                   CgsDev::Assert::giMessageBufferSize);
        lMessage << "Port must me positive\n";
        CgsDev::Assert::FireAssert(
            CgsDev::Assert::gpcMessageBuffer,
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
            1275));
        CgsDev::Assert::EndAssert();
    }
    return &maPadOutputInformation[iPort];
}

// =====================  PreWorldInputBuffer  =====================

// X360 0x828F8500 (DWARF CgsInputModuleIO.h:643), the body CreateIOBuffer<PreWorldInputBuffer>
// @0x823AEE18 runs after its Alloc(920):
//   0x828F8518..0x828F8520  stb 1,0(this)             -- IOBuffer::Construct (status = constructed)
//   0x828F8524..0x828F853C  the four EventQueue<...,4>::Construct at +0x4 / +0x100 / +0x21C / +0x328
//   0x828F8544..0x828F8548  stb 1 -> +0x395 (enable), +0x396 (force feedback)
//   0x828F854C..0x828F8558  stw 0 -> the four lengths (+0xC / +0x108 / +0x224 / +0x330)
//   0x828F855C              stb 0 -> +0x394 (pause)
void PreWorldInputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();
    mPlayJoltEffectEventQueue.Construct();
    mPlayRumbleEffectEventQueue.Construct();
    mChangeVolumeRumbleEffectEventQueue.Construct();
    mStopRumbleEffectEventQueue.Construct();
    mbEnableRumble  = true;
    mbForceFeedback = true;
    mPlayJoltEffectEventQueue.Clear();
    mPlayRumbleEffectEventQueue.Clear();
    mChangeVolumeRumbleEffectEventQueue.Clear();
    mStopRumbleEffectEventQueue.Clear();
    mbPauseRumble = false;
}

// X360 0x828EF358 (DWARF :647), the body DestroyIOBuffer<PreWorldInputBuffer> @0x823AEEE8 runs before
// its Free(920): the four queue lengths (words 3 / 66 / 137 / 204 == +0xC / +0x108 / +0x224 / +0x330)
// to 0, then a tail call to IOBuffer::Destruct.
void PreWorldInputBuffer::Destruct()
{
    mPlayJoltEffectEventQueue.Clear();
    mPlayRumbleEffectEventQueue.Clear();
    mChangeVolumeRumbleEffectEventQueue.Clear();
    mStopRumbleEffectEventQueue.Clear();
    CgsModule::IOBuffer::Destruct();
}

// X360 0x828EF370 (export hole; ppcdis) - DWARF :661. Write-lock assert (CgsInputModuleIO.cpp:114),
// "Player must be greater than -1\n" (:115), then the event {miPlayer, miPort = -1, miRumblePriority}
// (`stw r22,0x70 ; stw -1,0x74 ; stw r21,0x78`) + a 0x30-byte copy of the jolt effect, AddEvent(this+4)
// (EventQueue<PlayJoltEffectEvent,4>::AddEvent @0x828EA6E0 -- the asserting one).
void PreWorldInputBuffer::PostPlayJoltEffectByPlayer(s32 liPlayer, s32 liRumblePriority,
                                                     const JoltEffect& lJoltEffect)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 114);
    CGS_ASSERT_STREAM_AT(liPlayer >= 0, "Player must be greater than -1\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 115);
    PlayJoltEffectEvent lEvent;
    lEvent.miPlayer         = liPlayer;
    lEvent.miPort           = -1;
    lEvent.miRumblePriority = liRumblePriority;
    lEvent.mJoltEffect      = lJoltEffect;
    mPlayJoltEffectEventQueue.AddEvent(lEvent);
}

// X360 0x828EF4B0 - DWARF :683. Asserts at :165 / :166; event {player, -1, priority, jolt (memcpy 0x30),
// rumble id, volume (f1)} -> EventQueue<PlayRumbleEffectEvent,4>::AddEvent @0x82367AC0 on this+256.
void PreWorldInputBuffer::PostPlayRumbleEffectByPlayer(s32 liPlayer, s32 liRumblePriority,
                                                       const JoltEffect& lJoltEffect, s32 liRumbleId,
                                                       f32 lfRumbleVolume)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 165);
    CGS_ASSERT_STREAM_AT(liPlayer >= 0, "Player must be greater than -1\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 166);
    PlayRumbleEffectEvent lEvent;
    lEvent.miPlayer         = liPlayer;
    lEvent.miPort           = -1;
    lEvent.miRumblePriority = liRumblePriority;
    lEvent.mJoltEffect      = lJoltEffect;
    lEvent.miRumbleId       = liRumbleId;
    lEvent.mfRumbleVolume   = lfRumbleVolume;
    mPlayRumbleEffectEventQueue.AddEvent(lEvent);
}

// X360 0x828EF608 - DWARF :703. Asserts at :214 / :215; event {player, -1, jolt (memcpy 0x30), rumble id,
// volume (f1)} -> EventQueue<ChangeVolumeRumbleEffectEvent,4>::AddEvent @0x82367C00 on this+540.
void PreWorldInputBuffer::PostChangeVolumeRumbleEffectByPlayer(s32 liPlayer, const JoltEffect& lJoltEffect,
                                                               s32 liRumbleId, f32 lfRumbleVolume)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 214);
    CGS_ASSERT_STREAM_AT(liPlayer >= 0, "Player must be greater than -1\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 215);
    ChangeVolumeRumbleEffectEvent lEvent;
    lEvent.mfRumbleVolume = lfRumbleVolume;
    lEvent.miPlayer = liPlayer;
    lEvent.miRumbleId = liRumbleId;
    lEvent.miPort = -1;
    lEvent.mJoltEffect = lJoltEffect;
    mChangeVolumeRumbleEffectEventQueue.AddEvent(lEvent);
}

// X360 0x828EF758 - DWARF :719. Asserts at :259 / :260; event {player, -1, rumble id} ->
// EventQueue<StopRumbleEffectEvent,4>::AddEvent @0x82367D40 on this+808.
void PreWorldInputBuffer::PostStopRumbleEffectByPlayer(s32 liPlayer, s32 liRumbleId)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 259);
    CGS_ASSERT_STREAM_AT(liPlayer >= 0, "Player must be greater than -1\n", CGS_ARTIST_CGSINPUTMODULEIO_FILE, 260);
    StopRumbleEffectEvent lEvent;
    lEvent.miPlayer   = liPlayer;
    lEvent.miPort     = -1;
    lEvent.miRumbleId = liRumbleId;
    mStopRumbleEffectEventQueue.AddEvent(lEvent);
}

// X360 0x828E6740 - read-lock accessor for the play-jolt-effect event queue (this+4).
// Caller chain: CgsInput::InputModule::ProcessRumbleRequests.
const PreWorldInputBuffer::PlayJoltEffectEventQueue* PreWorldInputBuffer::GetPlayJoltEffectEventQueue() const
{
    // ARTIST 0x828E67C4 `li r5, 0x391` (CgsInputModuleIO.h:913).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 913);
    return &mPlayJoltEffectEventQueue;
}

// X360 0x828E6890 - read-lock accessor for the change-volume queue (this+540; CgsInputModuleIO.h:941).
// Caller: CgsInput::InputModule::ProcessRumbleRequests (0x828FFFCC / 0x828FFFEC).
const PreWorldInputBuffer::ChangeVolumeRumbleEffectEventQueue*
PreWorldInputBuffer::GetChangeVolumeRumbleEffectEventQueue() const
{
    // ARTIST 0x828E6914 `li r5, 0x3AD` (CgsInputModuleIO.h:941).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 941);
    return &mChangeVolumeRumbleEffectEventQueue;
}

// X360 0x828E6938 - read-lock accessor for the stop queue (this+808; CgsInputModuleIO.h:955).
// Caller: CgsInput::InputModule::ProcessRumbleRequests (0x828FFEB4 / 0x828FFED0).
const PreWorldInputBuffer::StopRumbleEffectEventQueue*
PreWorldInputBuffer::GetStopRumbleEffectEventQueue() const
{
    // ARTIST 0x828E69BC `li r5, 0x3BB` (CgsInputModuleIO.h:955).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 955);
    return &mStopRumbleEffectEventQueue;
}

// X360 0x828E69E0 - read-lock accessor returning the published timer snapshot (this+868).
// Caller: CgsInput::InputModule::ProcessRumbleRequests. (DWARF abbreviates the name to
// "GetTimerStatusInt"; it returns the TimerStatusInterface pointer at this+868.)
const CgsSystem::TimerStatusInterface* PreWorldInputBuffer::GetTimerStatusInt() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 969);
    return &mTimerStatusInterface;
}

// X360 0x82362418 - write-lock accessor copying a TimerStatusInterface into the buffer (this+868).
// Caller: BrnGameState::RumbleManager::BridgeRumbleToInput. The X360 body copies the source
// interface's game and simulation TimerStatus blocks through their memberwise assignment.
void PreWorldInputBuffer::SetTimerStatusInterface(const CgsSystem::TimerStatusInterface& lTimerStatus)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n",
                         "..\\..\\..\\GameShared\\GameClasses\\System/Input/CgsInputModuleIO.h", 984);
    mTimerStatusInterface = lTimerStatus;
}

}
}

#undef CGS_ARTIST_FILE
