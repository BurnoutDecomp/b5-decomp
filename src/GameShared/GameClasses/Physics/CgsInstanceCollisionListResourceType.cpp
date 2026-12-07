#include "GameShared/GameClasses/Physics/CgsInstanceCollisionListResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsPhysics::InstanceCollisionListResourceType::GetTypeID                       @ 0x8289D568
//   CgsPhysics::InstanceCollisionListResourceType::GetSerialisedResourceDescriptor @ 0x828A5FA8
//   CgsPhysics::InstanceCollisionListResourceType::FixDown                         @ 0x828A7380
//   CgsPhysics::InstanceCollisionListResourceType::FixUp                           @ 0x828A73A0
//
// FixUp/FixDown rebase the leading pointer of the resource (when non-null) by the
// delta (the rw::Resource's load base), then (re)construct/destruct the embedded
// BaseCollisionGenerator at dword offset 2. BaseCollisionGenerator is its own TU.
//
// 2026-08-24 (physics mount wave B1): this TU used to carry a DECLARE-ONLY shadow
// `struct BaseCollisionGenerator { BaseCollisionGenerator* Destruct(); }` -- the standing
// shadowing-redeclaration defect: it mangled the two call sites below to a pointer-returning
// symbol NO TU can define (the real, mounted CgsCollisionGenerator.cpp defines
// `void Destruct()`, the empty ICF-folded teardown @0x8284CB38). The link caught it
// (LNK2019 from this TU). Fixed by including the real class header instead.
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/CgsCollisionGenerator.h"

namespace CgsPhysics
{
    typedef CgsSceneManager::CgsCollision::BaseCollisionGenerator Generator;

    static const uint32_t KU_INSTANCE_COLLISION_LIST_RESOURCE_TYPE_ID = 38;

    struct InstanceCollision;   // DWARF CgsInstanceCollision.h: one 64-byte Matrix44Affine per instance

    // DWARF CgsInstanceCollisionList.h:45: the serialised list header. The instance count at +4 is read by
    // GetSerialisedResourceDescriptor (X360 `lwz r9, 4(r5)`); the leading pointer is the one FixUp / FixDown rebase
    // through rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr<InstanceCollision> (PS3 0xC30E88 / 0xC30948, cpp:79..:97 /
    // :113..:131; the per-instance counted loops at :88 / :119 are empty on both consoles and the X360 drops them).
    // The remaining members (ID at +8, two pad words) are not read here. FixUp / FixDown are member functions of the class
    // in the PS3 source (CgsInstanceCollisionList.cpp); ARTIST inlines both into the resource type's own pair.
    struct InstanceCollisionList
    {
        InstanceCollision* mpaInstanceCollisions;   // +0  :92
        u32 muNumInstances;                         // +4  :93
        u32 mIdListResourceId[2];                   // +8  :94 (its teardown is the ICF-folded empty Destruct)

        u32 GetNumInstances() const { return muNumInstances; }

        void FixUp(void* lpBase)
        {
            if (mpaInstanceCollisions)
            {
                mpaInstanceCollisions = rw::RwPtrAddBasePtr(mpaInstanceCollisions, lpBase);
                // PS3 :88: the counted loop after the rebase; its body is empty.
                for (u32 luI = 0; luI < muNumInstances; ++luI)
                {
                }
            }
            reinterpret_cast<Generator*>(mIdListResourceId)->Destruct();
        }

        void FixDown(void* lpBase)
        {
            if (mpaInstanceCollisions)
            {
                // PS3 :119: the counted loop runs before the rebase here (after it in FixUp, :88); its body is empty.
                for (u32 luI = 0; luI < muNumInstances; ++luI)
                {
                }
                mpaInstanceCollisions = rw::RwPtrSubtractBasePtr(mpaInstanceCollisions, lpBase);
            }
            reinterpret_cast<Generator*>(mIdListResourceId)->Destruct();
        }
    };

    uint32_t InstanceCollisionListResourceType::GetTypeID() const
    {
        return KU_INSTANCE_COLLISION_LIST_RESOURCE_TYPE_ID;
    }

    // X360 0x828A5FA8: DWARF's locals luSize (:69) and lResourceDescriptor (:72, the returned slot): entry 0 is
    // { (muNumberOfInstances << 6) + 0x20, 16 }, the other four the seeded identity { 0, 1 }; ARTIST copies the
    // temporary into the result block with one ld / std. The named local keeps ARTIST's store set (entry 0's seed
    // stores are dead). Remaining difference (73.7): ARTIST emits the shift and add after the four alignment stores,
    // ours before them.
    CgsResource::ResourceDescriptor InstanceCollisionListResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        u32 luSize = CalculateSizeOfResource(lpResource);

        CgsResource::ResourceDescriptor lResourceDescriptor(luSize, 16);
        return lResourceDescriptor;
    }

    // DWARF CgsInstanceCollisionListResourceType.cpp:211 (lpList) / :213, :234 / :236: the list's own FixDown / FixUp with the
    // resource's base (PS3 0xC30F48 / 0xC30F00 `lwz r4, 0(lBaseResource)` before the call, which ARTIST's FixDown keeps
    // ahead of the null test).
    void InstanceCollisionListResourceType::FixDown(void* lpResource, const rw::Resource& lBaseResource) const
    {
        InstanceCollisionList* lpList = static_cast<InstanceCollisionList*>(lpResource);
        lpList->FixDown(lBaseResource.GetMemoryResource());
    }

    void InstanceCollisionListResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        InstanceCollisionList* lpList = static_cast<InstanceCollisionList*>(lpResource);
        lpList->FixUp(lBaseResource.GetMemoryResource());
    }

    // DWARF CgsInstanceCollisionListResourceType.cpp:253: the serialised size, the list header (32 bytes) plus one
    // 64-byte InstanceCollision (a Matrix44Affine) per instance.
    uint32_t InstanceCollisionListResourceType::CalculateSizeOfResource(const void* lpResource) const
    {
        const InstanceCollisionList* lpList = static_cast<const InstanceCollisionList*>(lpResource);

        return (lpList->GetNumInstances() << 6) + 0x20;
    }
}
