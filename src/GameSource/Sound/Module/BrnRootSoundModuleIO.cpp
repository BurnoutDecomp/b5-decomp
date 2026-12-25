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

// =============================================================================
// BrnSound::Module::Io::RootInputBuffer accessors (wave 7).
// Read-lock const getters assert bit 4; write-lock setters/getters assert bit 3.
// Each getter returns &member-at-X360-offset; each setter memcpys the source
// interface over the embedded member (the X360 operator=/queue-Append semantics).
// --- write-lock setters --------------------------------------------------------

// =============================================================================
// BrnSound::Module::Io::RootOutputBuffer accessors (wave 7).
// Read-lock const getters assert bit 4; write-lock non-const getters assert bit 3.
// Each returns &member-at-X360-offset (embedded request-interface storage).
} // namespace Io
} // namespace Module
} // namespace BrnSound

#undef CGS_ARTIST_FILE
