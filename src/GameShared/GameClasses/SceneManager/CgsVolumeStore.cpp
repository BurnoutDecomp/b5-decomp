#include "GameShared/GameClasses/SceneManager/CgsVolumeStore.h"
#include "rw/rwcore_structs.h"                     // rw::BaseResourceDescriptor
#include "SDKs/EATech/rwcollision/volume_debug_access.h" // rw::collision::Volume::GetType
#include "GameShared/GameClasses/Core/CgsAssert.h"

// CgsSceneManager::VolumeStore<4608> + VolumeSlot -- reconstructed from
// BURNOUT_X360_ARTIST.XEX.
//
// Out-of-line X360 bodies:
//   VolumeStore<4608>::RemoveVolume                @ 0x828C4108 (36)
//   VolumeStore<4608>::GetVolumeResourceDescriptor @ 0x828C5A98
//   VolumeStore<4608>::ReplaceVolume               @ 0x828CC1D8 (74)
//
// Header-inline on the console (no export of their own); recovered from the two bodies
// that inlined them, and de-inlined back into their DWARF-declared homes here:
//   VolumeStore<4608>::Construct   (h:172)  <- DWARF VolumeManager::Construct call list
//   VolumeStore<4608>::Prepare     (h:208)  \_ VolumeManager::Prepare @0x828CFD38 emits
//   VolumeStore<4608>::Clear       (h:227)  /  ObjectPool<VolumeSlot,4608,int>::Clear TWICE
//   VolumeStore<4608>::AddVolume   (h:267)  <- VolumeManager::AddDynamicVolume @0x828D1CB8..
//   VolumeStore<4608>::GetVolume   (h:421)  <- VolumeManager::GetRwVolume     @0x828C5F04..
//   VolumeSlot::SetVolume          (h:56)   <- VolumeStore::ReplaceVolume     @0x828CC1D8
//   VolumeSlot::GetVolume          (h:59)   <- VolumeManager::GetRwVolume tail call
//
// mVolumePool is the store's FIRST (and only) member, so the console passes the store's
// own `this` straight into every pool call -- that is why the disassembly shows
// `VolumeSlot,4608,int>::Clear(store)` rather than `(store+offset)`.

// ARTIST's __FILE__ for these asserts (string @0x82002350): the template bodies are the
// header's (CgsVolumeStore.h), emitted out of line.
#define CGS_ARTIST_VOLUME_STORE_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsVolumeStore.h"

namespace CgsSceneManager
{

// ---------------------------------------------------------------------------
// VolumeStore<N>
// ---------------------------------------------------------------------------

// h:172 (store-for-store with the DWARF call list of VolumeManager::Construct, whose two
// calls are VolumeStore<4608>::Construct and ObjectPool<VolumeManagerVolume,5048,int>::
// Construct). ObjectPool::Construct is the lifecycle half of Clear -- occupancy bits only,
// no free-queue refill (the owner Clear()s through Prepare before first use).
template <s32 tiCapacity>
void VolumeStore<tiCapacity>::Construct()
{
    mVolumePool.Construct();
}

// h:267 (inlined into VolumeManager::AddDynamicVolume @0x828D1CB8-0x828D1CEC, recovered
// store-for-store):
//     bl  ObjectPool<VolumeSlot,4608,int>::AllocateObject   ; r29 = slot
//     cmpwi r29,-1 ; beq  -> loc_828D1CE8
//     bl  VolumeStore<4608>::ReplaceVolume(store, r29, volume)
//     clrlwi/cmplwi ; bne -> keep r29
//   loc_828D1CE8: li r29,-1
// i.e. take a free slot, copy the volume into it, and hand back the slot index; -1 when
// the pool is exhausted OR the copy was refused (an aggregate/unsupported volume).
// ⚠️ FAITHFUL: the refusal path does NOT free the slot it just allocated. The console
// leaks it exactly like this; not "fixed" here.
template <s32 tiCapacity>
s32 VolumeStore<tiCapacity>::AddVolume(const VolRef::Volume* lpVolume)
{
    s32 liVolumeIndex = mVolumePool.AllocateObject();
    if (liVolumeIndex == KI_INVALID_VOLUME_INDEX)
    {
        return KI_INVALID_VOLUME_INDEX;
    }

    if (!ReplaceVolume(liVolumeIndex, lpVolume))
    {
        liVolumeIndex = KI_INVALID_VOLUME_INDEX;
    }
    return liVolumeIndex;
}

// h:295 @ 0x828C4108 (store-for-store). Free the pooled slot at liVolumeIndex. Two gating
// tripwire asserts (index-in-range and slot-currently-allocated) precede the pool free.
// The X360 body passes the store `this` straight into the pool calls because mVolumePool
// is the store's first member (offset 0), so &mVolumePool == this.
template <s32 tiCapacity>
void VolumeStore<tiCapacity>::RemoveVolume(s32 liVolumeIndex)
{
    CGS_ASSERT_AT(liVolumeIndex >= 0 && liVolumeIndex < tiCapacity,
                  "liVolumeIndex >= 0 && liVolumeIndex < BufferSize", CGS_ARTIST_VOLUME_STORE_FILE, 297);
    CGS_ASSERT_AT(mVolumePool.IsObjectAllocated(liVolumeIndex),
                  "mVolumePool.IsObjectAllocated( liVolumeIndex )", CGS_ARTIST_VOLUME_STORE_FILE, 298);
    mVolumePool.FreeObject(liVolumeIndex);
}

// h:421 (inlined into VolumeManager::GetRwVolume @0x828C5F04-0x828C5F40):
//     lwz    r31, 0x14(r3)                ; the caller's miVolumeStoreIndex
//     cmplwi r31, 0x11FF ; bgt -> return 0    (UNSIGNED: catches both < 0 -- i.e. the
//                                              KI_INVALID_VOLUME_INDEX sentinel -- and
//                                              >= 4608)
//     bl     ObjectPool<VolumeSlot,4608,int>::IsObjectAllocated ; beq -> return 0
//     bl     ObjectPool<VolumeSlot,4608,int>::operator[]        ; tail-returned
// ⚠️ The console inlined this into its single caller, so the SOURCE-LEVEL side of the
// range test (here vs. in GetRwVolume) is not separately attested. Both placements are
// behaviour-identical for that one caller, and the DWARF gives this method a
// plain `int` index parameter with no assert of its own, which is what a gating
// (rather than asserting) test looks like -- unlike its RemoveVolume sibling above.
template <s32 tiCapacity>
const VolRef::Volume* VolumeStore<tiCapacity>::GetVolume(s32 liVolumeIndex) const
{
    if (static_cast<u32>(liVolumeIndex) >= static_cast<u32>(tiCapacity))
    {
        return NULL;
    }
    if (!mVolumePool.IsObjectAllocated(liVolumeIndex))
    {
        return NULL;
    }
    return mVolumePool[liVolumeIndex].GetVolume();
}

// h:350 @ 0x828C5A98 (store-for-store). Returns the serialised resource descriptor
// (rw::BaseResourceDescriptors<5>, five {u32 size, u32 align} entries) for the collision
// volume referenced by lpVolume. The X360 body reads the volume's RW collision type via
// the pointer at VolRef::Volume+0x40 (lwz r11,0x40(r5); lwz r11,0(r11)) and switches on
// it: the six primitive volume types (1..6) all size to a single {0x60, 0x10} block; any
// other type trips the "Volume type not supported" assert and falls back to the identity
// {0, 1}. Entries 1..4 are always {0, 1}. DWARF (CgsVolumeStore.h:350) attests this method
// NON-const.
namespace
{
    // File-local stand-in for the ResourceDescriptor construction of the six rw::collision
    // XVolume::GetResourceDescriptor statics the DWARF call list of ReplaceVolume names (Sphere, Capsule,
    // Triangle, Box, Cylinder, Aggregate; SDK code this tree does not carry). Each returns a descriptor
    // whose entry 0 is the type's serialised size and alignment (ARTIST 0x828C5AF0: {0x60, 0x10} for all
    // six) and whose other four entries keep their identity {0, 1}.
    CgsResource::ResourceDescriptor MakeVolumeDescriptor(u32 luSize, u32 luAlignment)
    {
        CgsResource::ResourceDescriptor lDescriptor;
        lDescriptor.m_baseResourceDescriptors[0] = rw::BaseResourceDescriptor(luSize, luAlignment);
        return lDescriptor;
    }
}

template <s32 tiCapacity>
CgsResource::ResourceDescriptor
VolumeStore<tiCapacity>::GetVolumeResourceDescriptor(const VolRef::Volume* lpVolume)
{
    // DWARF CgsVolumeStore.h:355 (local lVolumeType), the call list of ReplaceVolume (one XVolume::
    // GetResourceDescriptor per type). ARTIST 0x828C5AA8: the descriptor pointer at +0x40 owns the type
    // word; the six cases are separate arms (a six-entry jump table, all landing on one {0x60, 0x10}
    // block that is copied over entry 0 at 0x828C5B6C); any other type trips the tripwire at line 366
    // and returns the identity descriptor.
    const rw::collision::VolumeType lVolumeType =
        reinterpret_cast<const rw::collision::Volume*>(lpVolume)->GetType();

    switch (lVolumeType)
    {
    case rw::collision::VOLUMETYPESPHERE:
        return MakeVolumeDescriptor(0x60u, 0x10u);
    case rw::collision::VOLUMETYPECAPSULE:
        return MakeVolumeDescriptor(0x60u, 0x10u);
    case rw::collision::VOLUMETYPETRIANGLE:
        return MakeVolumeDescriptor(0x60u, 0x10u);
    case rw::collision::VOLUMETYPEBOX:
        return MakeVolumeDescriptor(0x60u, 0x10u);
    case rw::collision::VOLUMETYPECYLINDER:
        return MakeVolumeDescriptor(0x60u, 0x10u);
    case rw::collision::VOLUMETYPEAGGREGATE:
        return MakeVolumeDescriptor(0x60u, 0x10u);
    default:
        CGS_FAIL_AT("Volume type not supported by CgsVolumeManager", CGS_ARTIST_VOLUME_STORE_FILE, 366);
        return MakeVolumeDescriptor(0u, 1u);
    }
}

// h:386 (local lVolumeType at :389). The primitive-volume predicate: the RW collision-volume type comes
// from the double indirection at VolRef::Volume+0x40 (lwz r11,0x40; lwz r11,0(r11)) and the five
// primitive types (SPHERE, CAPSULE, TRIANGLE, BOX, CYLINDER) answer true, the aggregate and anything
// else false. ARTIST inlines it into ReplaceVolume (0x828CC224..0x828CC244: the range test of types
// 1..5 materialised as a bool, then compared with zero).
template <s32 tiCapacity>
bool VolumeStore<tiCapacity>::IsPrimitiveVolume(const VolRef::Volume* lpVolume) const
{
    const rw::collision::VolumeType lVolumeType =
        reinterpret_cast<const rw::collision::Volume*>(lpVolume)->GetType();

    switch (lVolumeType)
    {
    case rw::collision::VOLUMETYPESPHERE:
    case rw::collision::VOLUMETYPECAPSULE:
    case rw::collision::VOLUMETYPETRIANGLE:
    case rw::collision::VOLUMETYPEBOX:
    case rw::collision::VOLUMETYPECYLINDER:
        return true;
    default:
        return false;
    }
}

// h:318 @ 0x828CC1D8 (store-for-store). Overwrite the pooled slot at liVolumeIndex with a
// fresh copy of lpVolume. The X360 body inlines both IsPrimitiveVolume and
// VolumeSlot::SetVolume (neither has its own ledger symbol); both are called by name here.
// mVolumePool is the store's first member (offset 0), so the X360 passes `this` straight
// into the pool call.
template <s32 tiCapacity>
bool VolumeStore<tiCapacity>::ReplaceVolume(s32 liVolumeIndex, const VolRef::Volume* lpVolume)
{
    CGS_ASSERT_AT(liVolumeIndex >= 0 && liVolumeIndex < tiCapacity,
                  "liVolumeIndex >= 0 && liVolumeIndex < BufferSize", CGS_ARTIST_VOLUME_STORE_FILE, 320);

    // DWARF CgsVolumeStore.h:323 / :324 (locals lDesc, liVolumeSize in the primitive arm; the streamed
    // refusal in the other). ARTIST 0x828CC244 branches past the primitive arm to the refusal, whose
    // tripwire carries line 331; the size tripwire of the primitive arm line 325.
    if (IsPrimitiveVolume(lpVolume))
    {
        CgsResource::ResourceDescriptor lDesc = GetVolumeResourceDescriptor(lpVolume);
        const s32 liVolumeSize = static_cast<s32>(lDesc.m_baseResourceDescriptors[0].m_size);
        CGS_ASSERT_AT(liVolumeSize <= KI_VOLUME_SLOT_SIZE,
                      "liVolumeSize <= KI_VOLUME_SLOT_SIZE", CGS_ARTIST_VOLUME_STORE_FILE, 325);

        mVolumePool[liVolumeIndex].SetVolume(lpVolume, liVolumeSize);
        return true;
    }
    CGS_FAIL_AT("Aggregate volumes are not supported by the scene manager", CGS_ARTIST_VOLUME_STORE_FILE, 331);
    return false;
}

// Explicit instantiations for the 4608-slot store (the X360 ledger symbols + the
// header-inline members VolumeManager's TU calls across the TU boundary).
template void VolumeStore<4608>::Construct();
template bool VolumeStore<4608>::Prepare();
template void VolumeStore<4608>::Clear();
template s32  VolumeStore<4608>::AddVolume(const VolRef::Volume*);
template void VolumeStore<4608>::RemoveVolume(s32);
template bool VolumeStore<4608>::ReplaceVolume(s32, const VolRef::Volume*);
template const VolRef::Volume* VolumeStore<4608>::GetVolume(s32) const;
template CgsResource::ResourceDescriptor
VolumeStore<4608>::GetVolumeResourceDescriptor(const VolRef::Volume*);
template bool VolumeStore<4608>::IsPrimitiveVolume(const VolRef::Volume*) const;

}
