#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_InputBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT
#include <cstring>                                    // std::memcpy (the console's XMemCpy / memcpy setters)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\effects\\EffectsModuleIO.h"
// ============================================================================
// BrnEffects::EffectsIO::InputBuffer -- lifecycle + accessors, reconstructed from
// BURNOUT_X360_ARTIST.XEX. Every accessor shares the recurring CgsModule::IOBuffer
// lock-guard prologue: read the status byte, test one lock bit -- const getters test
// bit 4 (eStatusLockedForRead, "Not locked for reading\n"), the write-side getter
// and every setter test bit 3 (eStatusLockedForWrite, "Not locked for writing\n") --
// then touch one named member. The Effects lock strings carry the trailing \n per
// the X360 rodata.
//
// 2026-09-02 (tyre-mark wave): the members are REAL TYPES now (see the header), so
// each setter is the type's own copy: operator= where the console calls one
// (Camera / DeformationOutputInterface / ReplayIO::StatusInterface), a bitwise copy
// where the console XMemCpy's / memcpy's (the active-race-car interface, the timer
// status, the audio message queue), one-word stores for the two pointer-sized
// interfaces, and Clear + Append for the two fixed-capacity event queues.
// ============================================================================

namespace BrnEffects
{
namespace EffectsIO
{

// ---- Construct @ 0x82293618 ----------------------------------------------------------
// The console order, store for store:
//   *this = 1 (IOBuffer::Construct)                 mInEventQueue.Construct()     [+292]
//   mContactSpyInterface.Construct()      [+31632]  mDeformationInterface.Construct() [+31648]
//   mGameActionQueue.Construct()          [+42640]
//   mReplayStatusInterface.Construct() [+55984] (header-inline: the flags word, the six reels'
//     mbUsed (the 257-byte stride loop from +56244), then -1 / -1 / 0.0 at +57532 / +57536 /
//     +57540)
//   mPropVFXLocatorQueue.Construct()      [+57552]  mVehiclePhysicalStateQueue.Construct() [+14896]
//   mActiveRaceCarInterface.Clear()       [+4416]   mCameraInput.Clear()           [+31232]
//   mTimerStatusInterface.Clear()         [+31584]  mbSuspendEffects = 0           [+58516]
// maBoostInfos / mEffectsEnvironmentInterface / mTriangleCacheInterface /
// mAudioEffectsMessageQueue are NOT initialised by the console's Construct (the bridge
// writes every one of them before Update reads them); reproduced.
void InputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();
    mInEventQueue.Construct();
    mContactSpyInterface.Construct();
    mDeformationInterface.Construct();
    mGameActionQueue.Construct();

    mReplayStatusInterface.Construct();

    mPropVFXLocatorQueue.Construct();
    mVehiclePhysicalStateQueue.Construct();
    mActiveRaceCarInterface.Clear();
    mCameraInput.Clear();
    mTimerStatusInterface.Clear();
    mbSuspendEffects = false;
}

}   // namespace EffectsIO
}   // namespace BrnEffects

// DecFIGS EffectsModuleIO.cpp:67: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<InputBuffer> @0x823AFAA0 calls.
void BrnEffects::EffectsIO::InputBuffer::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

#undef CGS_ARTIST_FILE
