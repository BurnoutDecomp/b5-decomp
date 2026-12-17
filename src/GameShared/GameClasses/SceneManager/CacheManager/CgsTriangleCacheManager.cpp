#include "GameShared/GameClasses/SceneManager/CacheManager/CgsTriangleCacheManager.h"

#include "rw/rwcore_structs.h"                       // rw::IResourceAllocator / Resource / ResourceDescriptor
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "SDKs/EATech/include/rw/math/vpu/constants.h"  // rw::math::vpu::GetVecFloat_Zero (Construct)
#define CGS_ARTIST_CGSTRIANGLECACHEMANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CacheManager/CgsTriangleCacheManager.cpp"
// ARTIST 0x828BE738 and DecFIGS CgsTriangleCacheManager.cpp:138-169.
// Prepare allocates the typed slot table and gives every CacheSlot its own 44-batch window.
// The SDK setters express the two native packed-sphere merges from CacheSlot::Construct.

namespace CgsSceneManager
{
    // CgsTriangleCacheManager.cpp:57. The DWARF call list names BitArray<298>::UnSetAll and
    // rw::math::vpu::GetVecFloat_Zero; the rest is plain member stores (ARTIST 0x828D0A9C..0x828D0AE0:
    // +0x00 / +0x04, the bit array, +0x34 / +0x30, the zero vector at +0x40, the debug flag at +0x50).
    void TriangleCacheManager::Construct()
    {
        mTrianglesForCachedObjects.mpaTriangleCache = NULL;
        mpaCachedObjectSlots = NULL;
        // PS3 line table (CgsTriangleCacheManager.cpp:111 .. :121): BitArray<298>::Construct (out of line there, inlined on X360)
        // and a separate UnSetAll (CgsBitArray.h:326): ARTIST stores the five zero doublewords twice (0x828D0AA4..0x828D0AC8).
        mUsedCacheSlots.Construct();
        mUsedCacheSlots.UnSetAll();
        mvfMaxRadiusSoFar = rw::math::vpu::GetVecFloat_Zero();                  // :114
        mbDEBUGForceAllDirty = false;                                           // :117
        mpUpdateTriangleCacheJob = NULL;                                        // :120 (+0x34)
        mpUpdateTriangleCacheStream = NULL;                                     // :121 (+0x30)
    }

    bool TriangleCacheManager::Prepare(rw::IResourceAllocator* lpAllocator)
    {
        CGS_ASSERT_AT(lpAllocator != NULL, "lpAllocator != NULL", CGS_ARTIST_CGSTRIANGLECACHEMANAGER_FILE, 140);

        mTrianglesForCachedObjects.Prepare(lpAllocator,
                                           KU_MAX_CACHED_OBJECTS * KU_TRIANGLE_BATCHES_PER_CACHED_OBJECT);

        {
            const s32 liCachedObjSlotsSize = KU_MAX_CACHED_OBJECTS * sizeof(CacheSlot);
            const rw::ResourceDescriptor lCachedObjSlotsResDesc(liCachedObjSlotsSize, 16);
            rw::Resource lCachedObjSlotsRes = lpAllocator->Allocate(lCachedObjSlotsResDesc, "CachedObjectSlots");
            mpaCachedObjectSlots = static_cast<CacheSlot*>(lCachedObjSlotsRes.GetMemoryResource());
        }

        CGS_ASSERT_AT(mpaCachedObjectSlots != NULL, "mpaCachedObjectSlots != NULL", CGS_ARTIST_CGSTRIANGLECACHEMANAGER_FILE, 164);

        for (s32 liSlot = 0; liSlot < static_cast<s32>(KU_MAX_CACHED_OBJECTS); ++liSlot)
        {
            CacheSlot& lrSlot = mpaCachedObjectSlots[liSlot];
            const VecFloat lvfZero(__vspltisw(0));
            lrSlot.mLastCachedSphere.mData.SetVector3(Vector3(lvfZero.mV));
            lrSlot.mLastCachedSphere.mData.SetPlus(lvfZero);
            lrSlot.miIndexIntoTriangleCache   = liSlot * KU_TRIANGLE_BATCHES_PER_CACHED_OBJECT;
            lrSlot.miNumCachedTriangleBatches = 0;
            lrSlot.miOverflow                 = 0;
        }

        return true;
    }

    // Reconstructed from BURNOUT_X360_ARTIST.XEX
    //   CgsSceneManager::TriangleCacheManager::GetTrianglesForCachedObject  @ 0x82277790
    //   (IDA symbol truncated to ...CachedObjec by name-length limits)
    //
    // Returns the first cached SoA triangle-batch for cached-object slot
    // liObjectIndex. The X360 body is a single leaf that inlines
    // CachedTriangleList::GetCachedTriangle:
    //   1. v3 = mpaCachedObjectSlots[liObjectIndex].miIndexIntoTriangleCache
    //      (lwz r30, 0x24(base) with base = mpaCachedObjectSlots + index*48 -- slot
    //      stride 48 = slwi/add producing index*3<<4, +0x24 = miIndexIntoTriangleCache).
    //   2. CGS_ASSERT(mpaTriangleCache != NULL)  (baked CgsCachedTriangleList.h:153;
    //      the inlined GetCachedTriangle guard; tests mTrianglesForCachedObjects's
    //      first member at this+0).
    //   3. return mpaTriangleCache + v3   (mulli r11, r30, 0xE0 -> v3 * sizeof(Triangle4)
    //      == 224, added to the cache base).
    //
    // NOTE: the assert reads the cache pointer AFTER the slot index is loaded, matching
    // the asm (`lwz r30, 0x24(r11)` precedes the NULL test on `0(this)`); expressed here
    // as the two-step inlined form via GetCachedTriangle so the guard + base+index math
    // live in their DWARF home (CachedTriangleList).
    const CgsGeometric::Triangle4* TriangleCacheManager::GetTrianglesForCachedObject(s32 liObjectIndex) const
    {
        s32 liIndexIntoTriangleCache = mpaCachedObjectSlots[liObjectIndex].miIndexIntoTriangleCache;
        return mTrianglesForCachedObjects.GetCachedTriangle(liIndexIntoTriangleCache);
    }
}
