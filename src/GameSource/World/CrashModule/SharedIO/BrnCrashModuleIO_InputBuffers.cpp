#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\crashmodule\\BrnCrashModuleIO.h"
#include <cstddef>   // offsetof
#include <cstring>   // memcpy (the blind-copy setters model the Xbox XMemCpy intrinsic)

// class:BrnWorld::CrashIO group -- the crash module's input-buffer accessors.
// Reconstructed from BURNOUT_X360_ARTIST.XEX + the
// DecFIGS DWARF. Every accessor tests a lock bit on the IOBuffer status byte:
//   read-lock  (`lbz r11,0(this); extrwi r11,r11,1,27` == bit 4 == IsBufferLockedForReading())
//              -> on failure streams "Not locked for reading\n";
//   write-lock (`extrwi r11,r11,1,28` == bit 3 == IsBufferLockedForWriting())
//              -> on failure streams "Not locked for writing\n".
// The streamed-message asserts map to the house CGS_ASSERT (the trailing "\n" is dropped from
// the stringized condition).
//
// InputBuffer_PostPhysics / InputBuffer_PreScene are now the DWARF-authoritative full-member
// buffers (see BrnCrashModuleIO.h). Their read getters return &member (const, read-lock) and
// their setters copy a source view into the matching member (write-lock): embedded interface
// members are assigned via the member type's own operator= (per-instance queue copy, not a raw
// memberwise copy); the blind-copied opaque members are XMemCpy'd. _AssertLayout pins only the
// pointer-free prefix offset of each buffer (the embedded EventQueue-bearing interfaces widen on
// this PC build, so the later members' absolute offsets are host-unstable and documented in the
// header comments instead).

namespace BrnWorld
{
namespace CrashIO
{
    // ====================================================================================
    // InputBuffer_PreScene (DWARF BrnCrashModuleIO.h:63)
    // ====================================================================================
    void InputBuffer_PreScene::_AssertLayout()
    {
        // Pointer-free prefix only: mTimerStatusInterface is 48 bytes of PODs (no host widening),
        // landing at +0x4 after the 1-byte IOBuffer status. The following members embed/precede
        // host-widening EventQueue storage, so their X360 offsets are documented (header) not pinned.
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PreScene, mTimerStatusInterface) == 0x4),
                      "InputBuffer_PreScene::mTimerStatusInterface @0x4");
        // SetVehicleDriverInterface's whole-object copy (the console's XMemCpy) keeps the driver
        // queue's address-dependent first-event offset valid only because source and destination
        // share the queue's alignment: the interface is 16-aligned (Vector3 members) and the
        // queue sits at its +0.
        CGS_STATIC_ASSERT((__alignof(VehicleDriverInterface) == 16),
                      "VehicleDriverInputInterface must stay 16-aligned (SetVehicleDriverInterface copy)");
    }

    // ====================================================================================
    // InputBuffer_PreScene::Construct   (no out-of-line X360 symbol -- inlined by
    // CgsIOBufferStack::CreateIOBuffer<BrnWorld::CrashIO::InputBuffer_PreScene> @0x827CEB30)
    //
    //   0x827CEBD8  bl Alloc(0xAE90)            ; r31 = the new buffer
    //   0x827CEBEC  li r11,1 ; 0x827CEBF4 stb r11,0(r31)          -- IOBuffer::Construct (status = constructed)
    //   0x827CEBF8  bl CgsSystem::TimerStatusInterface::Clear            (r31 + 0x4)
    //   0x827CEC00  bl BrnWorld::CrashIO::NetworkInputInterface::Construct (r31 + 0x40)
    //   0x827CEC08  bl BrnPhysics::Vehicle::VehicleDriverInputInterface::Construct (r31 + 0x3CD0)
    //   0x827CEC10  bl RCEntityActiveRaceCarOutputInterface::Clear       (r31 + 0x5180)
    //   0x827CEC18  bl CgsModule::VariableEventQueue<13312,16>::Construct (r31 + 0x7A70)
    // and nothing else: mbPlayerPressingBoost (+0xAE80) is left as allocated (BridgeInputToCrashModule
    // writes it every frame before any reader).
    //
    // Crash parity FOLLOWUPS 19: CgsIOBufferStack::CreateIOBuffer<T> calls T::Construct() statically,
    // and with no InputBuffer_PreScene::Construct it bound to the base IOBuffer::Construct -- the
    // status bit only. The crash-side NetworkInputInterface queues and the driver-update queue were
    // SetGameActionQueue), which is what kept BridgeInputToCrashModule's network leg parked: its
    // operator= Clear()+Append()s into those queues.
    // ====================================================================================
    void InputBuffer_PreScene::Construct()
    {
        CgsModule::IOBuffer::Construct();

        mTimerStatusInterface.Clear();
        mNetworkInputInterface.Construct();
        mVehicleDriverInterface.Construct();
        mActiveRaceCarInterface.Clear();
        mGameActionQueue.Construct();
    }

    // ====================================================================================
    // InputBuffer_PostPhysics (DWARF BrnCrashModuleIO.h:156)
    // ====================================================================================
    void InputBuffer_PostPhysics::_AssertLayout()
    {
        // Pointer-free prefix only: mTrafficInputInterface is align-8 (no vector member) and lands
        // at +0x8 after the 1-byte IOBuffer status. mVehicleOutputInterface (@+0xDA0) and
        // mVehicleManagerOutputInterface (@+0x79B0) sit past host-widening EventQueue storage, so
        // their X360 offsets are documented (header) not pinned.
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PostPhysics, mTrafficInputInterface) == 0x8),
                      "InputBuffer_PostPhysics::mTrafficInputInterface @0x8");
    }

    // ====================================================================================
    // InputBuffer_PostPhysics::Construct   X360 0x827CEA58
    //
    //   *this = 1                                    -- IOBuffer::Construct (the status bit)
    //   TrafficInputInterface::Construct(this + 8)                       -- mTrafficInputInterface
    //   PhysicalTrafficState_20_::Construct(this + 13248)   \
    //   ImpactEvent_16_::Construct(this + 12464)             |  all four inside
    //   VariableEventQueue<1536,16>::Construct(this + 29584) |  mVehicleOutputInterface (+0xDA0),
    //   the +3488 qword zero and the five +31136..+31140 bytes /  == its own Construct
    //   VehicleManagerOutputInterface::Construct(this + 31152)  -- mVehicleManagerOutputInterface
    //
    // Reproduced BY NAME: both embedded interfaces already own a Construct() that does exactly
    // the console's inlined work over their own members (VehicleOutputInterface::Construct is
    // itself X360-attested as the inlined body of PhysicsModuleIO::OutputBuffer::Construct over
    // the same seat, and VehicleManagerOutputInterface::Construct is the out-of-line 0x822E6790).
    // See the header banner for why this being absent was fatal rather than merely incomplete.
    // ====================================================================================
    void InputBuffer_PostPhysics::Construct()
    {
        CgsModule::IOBuffer::Construct();

        mTrafficInputInterface.Construct();
        mVehicleOutputInterface.Construct();
        mVehicleManagerOutputInterface.Construct();
    }

}
}

#undef CGS_ARTIST_FILE
