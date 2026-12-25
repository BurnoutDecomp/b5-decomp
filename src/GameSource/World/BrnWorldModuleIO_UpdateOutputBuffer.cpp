// ============================================================================
// b5-decomp/src/GameSource/World/BrnWorldModuleIO_UpdateOutputBuffer.cpp
//
// Out-of-line bodies for the 46 class:BrnWorldIO::UpdateOutputBuffer accessors the
// X360 build emitted out-of-line. Each body tests the buffer status flag (write-lock
// status>>3&1 / read-lock status>>4&1) then acts on the named member:
//   - const getters assert read-lock  ("Not locked for reading")  and return &member;
//   - mutable getters / Append / Set mutators assert write-lock ("Not locked for
//     writing") and return &member or perform the store-for-store mutation.
// ARTIST compiled these accessors from BrnWorldModuleIO.h (one line each), so every copy bakes
// that header's path and the accessor's header line, and streams its "Not locked for ...\n"
// message through StrStream (r3 = gpcMessageBuffer): StreamMessageAt reproduces that, with the
// line read from each copy's `li r5` (e.g. GetControllerActive li r5,0x12F == h:303 at
// 0x827A3EC4). Offsets are layout-derived (member-by-name), not hardcoded.
// Sibling file of BrnWorldModuleIO.cpp (the UpdateInputBuffer bodies).
#include "GameSource/World/BrnWorldModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the accessors' streamed lock asserts
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World/BrnWorldModuleIO.h"
#include <cstring>   // memcpy

namespace BrnWorldIO
{

// Pin the pointer-invariant X360-proven layout facts. The X360 places
// mVehicleOutputInterface at +16 (GetVehicleOutputInterface @0x823B58D0 returns
// this+16 after the 1-byte IOBuffer status base -- i.e. the first member is
// 16-aligned); no pointer-bearing member precedes it, so the offset holds on this
// LLP64 host too. Every later member sits behind pointer-width-dependent payloads
// (queue mpEvents pointers, serialiser pointer arrays), so their console offsets
// are documented on the member declarations instead of being pinned.
void UpdateOutputBuffer::_AssertLayout()
{
    CGS_STATIC_ASSERT((offsetof(UpdateOutputBuffer, mVehicleOutputInterface) == 16), "vehicleOutput@16");
}

// ---- lifecycle -----------------------------------------------------------------

// @ 0x827CA0F8 -- the IOBuffer status, then every member in ARTIST's order. Members the console leaves unwritten stay unwritten.
void UpdateOutputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();

    mVehicleOutputInterface.Construct();                    // +0x10
    mVehicleManagerOutputInterface.Construct();             // +27680 (0x827CA14C)
    mActiveRaceCarOutputInterface.Clear();                  // +29856
    mReplayActiveRaceCarOutputInterface.Clear();            // +40336
    mTriggerEntityOutputInterface.Construct();              // VEQ<1024,16> +50816 (Construct+Clear)
    mTriggerEntityOutputInterface.Clear();
    mDirectorVehicleInputInterface.Construct();             // NewVehicleEvent<50> +51856
    mRaceCarGlobalOutputInterface.Clear();                  // +52672
    mAICarOutputInterface.Construct();                      // +55088
    mRouteResponseQueue.Construct();                        // RouteResponse<16> +60440
    mContactSpyInterface.Construct();                       // +146656
    mResourceRequestInterface.Construct();                  // VEQ<4096,16> +146660 (Construct+Clear)
    mPlayerVehicleControls.Construct();                     // +150772
    mAttribSysVaultRequestInterface.mRequestQueue.Construct(); // VEQ<2048,16> +150832 (Construct+Clear)
    mAttribSysVaultRequestInterface.mRequestQueue.Clear();
    mTrafficNetworkOutputInterface.Construct();             // +152896 (0x827CA280)
    mTrafficSoundOutputInterface.Construct();               // +153040
    mTrafficDirectorOutputInterface.Construct();            // +143040
    mTrafficTypeResponseQueue.Construct();                  // TrafficTypeResponse<32> +155616
    mCrashNetworkOutputInterface.Construct();               // CrashingTrafficUpdateEvent<24> +156144
    mDeformationOutputInterface.Construct();                // +158080 (0x827CA2C4)
    mEffectsEnvironmentInterface.Clear();                   // +169072
    mWorldEntityStatusInterface.Construct();                // +169088
    mSoundWorldLoadInterface.Construct();                   // SoundWorldLoadEvent<25> +169096
    mReplayRequestInterface.Construct();                    // +169308
    mGameEventQueue.Construct();                            // VEQ<1536,16> +216116
    mPropVFXLocatorQueue.Construct();                       // PropVFXLocatorEvent<10> +169360
    mbWorldWantsDebugControllerFocus = false;               // +217668
    mAudioCarLoadedDataQueue.Construct();                   // AudioCarDataLoadedEvent<16> +142632
    mTriangleCacheInterface.mpTriangleCacheManager = 0;     // +216112
    mPropBecamePhysicalEventQueue.Construct();              // PropBecamePhysicalEvent<20> +202960
    mPropUpdateNotificationQueue.Construct();               // PropUpdateNotification<200> +203296
    mGuiEventQueue.Construct();                             // VEQ<32768,16> +170176
}

// @ 0x827C4A08 -- tear the buffer down. BODIED 2026-08-15 (IO-buffer zero-fill removal
// audit): CgsIOBufferStack.h's DestroyIOBuffer<T> is the console's mirror now and calls
// T::Destruct, so this declaration-only ledger function had to become a real body or the
// link would break at every DestroyIOBuffer<UpdateOutputBuffer> site (BrnGameModule.cpp
// :2514/:2553, BrnGameMainFlowStates.cpp, the console instantiation @0x823AD1D8 which
// frees 0x35250 bytes). The console body is four acts, in this order:
//   VariableEventQueue<1536,16>::Destruct(this+216116)   == mGameEventQueue
//   *(this+169104) = 0                                   -- inside mSoundWorldLoadInterface
//   *(this+216112) = 0                                   == mTriangleCacheInterface's manager ptr
//   CgsModule::IOBuffer::Destruct(this)                  -- asserts !IsBufferLocked(), status = 0
void UpdateOutputBuffer::Destruct()
{
    mGameEventQueue.Destruct();

    // DWARF (BrnWorldModuleIO.cpp UpdateOutputBuffer::Destruct) calls
    // BaseEventQueue<SoundWorldLoadEvent>::Destruct here: the miLength store at this+0x29490
    // (mSoundWorldLoadInterface +8, ARTIST 0x827C4A40).
    mSoundWorldLoadInterface.Destruct();
    mTriangleCacheInterface.mpTriangleCacheManager = 0;   // TriangleCacheInterface::Destruct (DWARF)

    CgsModule::IOBuffer::Destruct();
}

}   // namespace BrnWorldIO

#undef CGS_ARTIST_FILE
