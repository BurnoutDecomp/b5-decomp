#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationModuleIO.h"

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT

#include <cstddef>   // offsetof

// CgsPhysics::PhysicsSimulationIO::OutputBuffer member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. Every accessor is a header inline in the original: each out-of-line
// copy asserts with CgsPhysicsSimulationModuleIO.h and the accessor's header line, as ARTIST bakes
// them (li r5; the file spelling per copy, see the header). The assert strings are X360 rodata,
// reproduced verbatim (including the trailing newline on the lock-status messages).
//
//   GetTimeStepUsed()       const  @ 0x825BD0A8
//       -> read-lock (bit 4) guard, return mfTimeStepUsed (this+4)
//   SetMaxIterationsUsed(u32)      @ 0x8289F088
//       -> write-lock (bit 3) guard, store muMaxIterationsUsed (this+8)
//   SetTimeStepUsed(f32)           @ 0x8289EFD8
//       -> write-lock (bit 3) guard, store mfTimeStepUsed (this+4)
//
// X360 lock-bit notes (faithful to asm):
//   - read lock  : lbz 0(this); extrwi r11,r11,1,27 -> MSB0 bit 27 == LSB bit 4 == eStatusLockedForRead.
//   - write lock : lbz 0(this); extrwi r11,r11,1,28 -> MSB0 bit 28 == LSB bit 3 == eStatusLockedForWrite.

namespace CgsPhysics
{
namespace PhysicsSimulationIO
{
    void OutputBuffer::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mfTimeStepUsed)        == 0x0004),  "mfTimeStepUsed @ +0x0004");
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, muMaxIterationsUsed)   == 0x0008),  "muMaxIterationsUsed @ +0x0008");
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mUpdateRigidBodyQueue) == 0x0010),  "mUpdateRigidBodyQueue @ +0x0010");
        // ⚠️ ADJACENCY PINS from here on (2026-08-06): OutUpdateRigidBody carries a full
        // rw::physics::RigidBody whose five pointer lanes widen on x64, so the queues after it
        // sit at console +0x9620/+0x1F430/+0x20040 ONLY on a 4-byte-pointer target. Each pin
        // states the console chain in host-tracking form; a transposed pair still fails.
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mContactSpyQueue) ==
                      offsetof(OutputBuffer, mUpdateRigidBodyQueue) + sizeof(OutUpdateRigidBodyQueue)),
                      "mContactSpyQueue right after mUpdateRigidBodyQueue (console +0x9620 == 0x10 + 16+200*192)");
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mJointSpyQueue) ==
                      offsetof(OutputBuffer, mContactSpyQueue) + sizeof(OutContactSpyQueue)),
                      "mJointSpyQueue right after mContactSpyQueue (console +0x1F430 == 0x9620 + 16+800*112; GetJointSpyQueue @0x8259F1C8)");
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mDriveSpyQueue) ==
                      offsetof(OutputBuffer, mJointSpyQueue) + sizeof(OutJointSpyQueue)),
                      "mDriveSpyQueue right after mJointSpyQueue (console +0x20040 == 0x1F430 + 16+64*48; GetDriveSpyQueue @0x8259F270)");
    }

    // ---------------------------------------------------------------------------------------------
    // Construct @0x828A72E8 -- LANDED 2026-08-11 (create-drain wave, conductor). The InputBuffer
    // sibling's story exactly (see its banner in ..._InputBuffer.cpp): the "future OutputBuffer::
    // Construct TU" was never written, the call resolved to the base IOBuffer::Construct, and the
    // first live AddActiveBodiesToOutputQueue hit NULL mpEvents (tripwires "mpEvents != NULL" /
    // "Reached Max length", then an AV writing 0 at AddActiveBodiesToOutputQueue+0x1C7 --
    // BrnCrash.png banked). Console body verbatim: status byte = 1, four queue Constructs
    // (console +16 / +38432 / +128048 / +131136, reached BY NAME -- host offsets differ because
    // OutUpdateRigidBody widened), then the scalar+length zeroing tail
    // (+4 mfTimeStepUsed, +131144 / +24 / +38440 / +128056 == the four miLengths, +8
    // muMaxIterationsUsed).
    // ---------------------------------------------------------------------------------------------
    void OutputBuffer::Construct()
    {
        IOBuffer::Construct();                 // *this = 1 (clear flags + eStatusConstructed)

        mUpdateRigidBodyQueue.Construct();     // console +16
        mContactSpyQueue.Construct();          // console +38432
        mJointSpyQueue.Construct();            // console +128048
        mDriveSpyQueue.Construct();            // console +131136

        mfTimeStepUsed = 0.0f;                 // *(a1+4)      = 0.0
        mDriveSpyQueue.Clear();                // *(a1+131144) = 0
        mUpdateRigidBodyQueue.Clear();         // *(a1+24)     = 0
        mJointSpyQueue.Clear();                // *(a1+128056) = 0
        mContactSpyQueue.Clear();              // *(a1+38440)  = 0
        muMaxIterationsUsed = 0;               // *(a1+8)      = 0
    }
}
}
