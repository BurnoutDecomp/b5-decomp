// =====================================================================================
// rw::physics::SimulationWorkspace::GetResourceDescriptor -- build-time sizer for the
// physics-step scratch workspace.
//
// EATech RenderWare physics. Reconstructed from BURNOUT_X360_ARTIST.XEX @0x82BC4090; the
// PowerPC asm is authoritative. No reference source and no DecFIGS DWARF exist.
//
// Store-for-store from the asm (r3 = result, r4 = a1, r5 = a2, r6 = a3):
//
//   ; three unrolled {0,1}-pair fills into a 40-byte stack scratch (back_chain) -- the
//   ; compiler materialised the descriptor on the stack twice before writing it through
//   ; the return pointer; those scratch stores are never read, so only the result fill is
//   ; observable.
//   ; fill result[0..4] with { m_size = 0, m_alignment = 1 }:
//   for i in 4..0:  stw 0,0(result) ; stw 1,4(result) ; result += 8
//
//   r11 = a1 + a2
//   r10 = a3 << 8
//   r11 = r11 * 0x180                 ; 384 * (a1 + a2)
//   r9  = r11 + r10                   ; + (a3 << 8)
//   r9  = r9 + 0x7F
//   r9  = r9 & ~0x7F                  ; round up to a multiple of 128
//
//   ; std of the {size, 128} qword over result[0]: big-endian +0 = size, +4 = 128:
//   var = (u64(r9) << 32) | 0x80
//   std var, 0(result)               ; result[0] = { m_size = size, m_alignment = 128 }
//   return result
// =====================================================================================

#include "rw/physics/SimulationWorkspace.h"

#include "vendor/renderware/physics/Jacobian.hpp"   // JacobianStride()
#include "rw/physics/contact.h"                     // sizeof(Contact) -- the contact term

namespace rw
{
namespace physics
{

ResourceDescriptor SimulationWorkspace::GetResourceDescriptor(u32 luMaxJoints, u32 luMaxDrives, u32 luMaxContacts)
{
    // ARTIST 0x82BC4090..0x82BC40E8 default-constructs three five-lane descriptors on one dead stack slot before it sums the
    // block; the PS3 body (DecFIGS 0xE64E94) names their lane 0: the joint jacobian block {384, 128}, the drive jacobian
    // block {384, 16} and the contact jacobian block {256, 128}, and rounds the sum up to the first one's alignment.
    const ResourceDescriptor lJointJacobianDescriptor(0x180u, 128u);
    const ResourceDescriptor lDriveJacobianDescriptor(0x180u, 16u);
    const ResourceDescriptor lContactJacobianDescriptor(0x100u, 128u);

    const u32 luAlignment = lJointJacobianDescriptor.GetAlignment();
    const u32 luSize = (lJointJacobianDescriptor.GetSize() * luMaxJoints
                        + lDriveJacobianDescriptor.GetSize() * luMaxDrives
                        + lContactJacobianDescriptor.GetSize() * luMaxContacts
                        + luAlignment - 1u) & ~(luAlignment - 1u);

    // {size, 128}: ARTIST 0x82BC4120..0x82BC4130.
    return ResourceDescriptor(luSize, luAlignment);
}// -------------------------------------------------------------------------------------
// SimulationWorkspace::Initialize @ 0x82AD5060
//
// ⭐ THIS FUNCTION IS AN IDA NAMING COLLISION, NOT A MISSING SYMBOL. Its call site inside
// CgsPhysics::PhysicsSimulationModule::AllocateMemoryAndInitialiseRW @0x828A2320 disassembles
// as `bl AptDisplayListState__GetFirstItem` -- IDA folded it onto an identical two-instruction
// function elsewhere in the image and kept the other name. Three things identify it: the call
// sits between the workspace's GetResourceDescriptor and the Simulation Initialize that
// consumes its result, it is handed (blockArray, 36, 1, 1024) -- the workspace's own three
// counts -- and its result is what SetWorkspace is given.
//
// The whole body is:
//     0x82AD5060  lwz  r3, 0(r3)
//     0x82AD5064  blr
// i.e. return the first block of the Resource array. The workspace is a bare bump arena with
// no header of its own: SetWorkspace carves the three jacobian buffers straight off the base.
// The three counts are consumed by the sizer, not here -- they are still in the signature
// because the console really does pass them (r4/r5/r6 are live at the call).
// -------------------------------------------------------------------------------------
SimulationWorkspace* SimulationWorkspace::Initialize(
    const Resource& lrMemory, int /*luCountA*/, int /*luCountB*/, int /*luCountC*/)
{
    return static_cast<SimulationWorkspace*>(lrMemory.GetMemoryResource());
}

} // namespace physics
} // namespace rw
