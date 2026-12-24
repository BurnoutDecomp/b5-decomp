#pragma once

#include "types.hpp"
#include "vendor/renderware/collision/BitTable.hpp"   // rw::BitTable::Storage

namespace rw { struct IResourceAllocator; }

// ===========================================================================
// CgsSceneManager::CullingGroupManager
//   Home: GameShared/GameClasses/SceneManager/CgsCullingGroupManager.{h,cpp}
//
// Maps every volume instance to a "culling group" (a small group id stored per
// instance) and holds an NxN symmetric adjacency bit grid telling whether two
// culling groups are allowed to test against each other. Embedded by value in
// CgsSceneManager::SceneManagerModule (mCullingGroupManager).
//
// LAYOUT (CgsSceneManagerModule.h DWARF + X360 asm @ 0x828AA580):
//   +0x0000  maVolumeInstanceCullingGroup[5051]  (uint8_t)  -- per-instance group id
//   +0x13BC  mpCullingTable                      (rw::BitTable::Storage*)
// The 5051-byte array rounds up to 5052 (0x13BC) so the pointer is 4-aligned --
// matching the asm's `lwz r11, 0x13BC(r3)`.
//
// The culling table is a flat packed bit grid (rw::BitTable backing store):
//   header { muWidth, muHeight, muWordCount } then maBits[]. The pair test uses
//   muHeight (+4) as the row stride: bit index = muHeight * groupA + groupB, then
//   word = maBits[index >> 5], bit = 1 << (index & 0x1F).
//
// Only SetCullingGroupPair is this TU's ledger function (reached from
// SceneManagerModule::BridgeInputSceneUpdateInterfaceToSubModules). The remaining
// members are declared for layout fidelity and bodied in their own TUs.
// ===========================================================================

namespace CgsSceneManager
{
    class CullingGroupManager
    {
    public:
        // A culling-group id (InEventAddForCollision::CullingGroup is a small int).
        typedef u32 CullingGroup;

        // @ X360 0x828AA580 -- set or clear the (liGroupA, liGroupB) adjacency bit.
        // The grid is symmetric: both (A,B) and (B,A) bits are written so the pair
        // test is order-independent.
        void SetCullingGroupPair(CullingGroup lCullGroupA, CullingGroup lCullGroupB, bool lbCullCollisions);

        // @ X360 0x828BAB48 -- allocate the culling table backing store through the
        // scene resource allocator and build a 0x54 x 4 (84-group) bit grid, then
        // clear every bit. Bodied in CgsSceneManagerModule.cpp (this TU). The X360
        // pseudocode returns the backing-store pointer; the public API is void.
        void CreateCullingTable(rw::IResourceAllocator* lpSceneAllocator);

        // The built culling-table backing store (null until CreateCullingTable).
        rw::BitTable::Storage* GetCullingTable() { return mpCullingTable; }

        // Per-volume-instance culling-group id array (one byte per instance). The
        // SceneManager writes an instance's group here on a SetVolumeInstanceCullingGroup
        // event (DWARF CgsSceneManagerModule.h:129).
        u8* GetVolumeInstanceCullingGroup() { return maVolumeInstanceCullingGroup; }

        // DWARF CgsSceneManagerModule.h:135, body :831 / :838 (two uint32_t i loops). ARTIST expands it at 0x828D3190..0x828D31EC and
        // reads the table pointer again for every word.
        void ClearCullingTable(bool mbCullAll)
        {
            if (mbCullAll)
            {
                for (u32 i = 0; i < mpCullingTable->muWordCount; ++i)
                {
                    mpCullingTable->maBits[i] = 0xFFFFFFFF;
                }
            }
            else
            {
                for (u32 i = 0; i < mpCullingTable->muWordCount; ++i)
                {
                    mpCullingTable->maBits[i] = 0;
                }
            }
        }

    private:
        u8                    maVolumeInstanceCullingGroup[5051];   // +0x0000
        rw::BitTable::Storage* mpCullingTable;                      // +0x13BC
    };
}
