#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Containers/CgsBitArray.h"   // CgsContainers::BitArray<N>

#define CGS_ARTIST_CGSOBJECTPOOL_FILE "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsObjectPool.h"

namespace BrnGameState { class HUDMessageLogic; class ChallengeManager; class StuntModeScoringOnline; }

namespace CgsSceneManager
{
    struct SceneManagerEntity;
    struct VolumeInstance;
    struct VolumeManagerVolume;
    struct VolumeSlot;
}

namespace CgsContainers
{
// Fixed-capacity object pool: N inline objects, a LIFO free-index queue, and an occupancy
// BitArray. Recovered from the X360 spine (CgsObjectPool.h) with member names from DWARF.
// Empty base carries attested per-instantiation alignment, without storage.
template <typename T, s32 N, typename TIndex> struct ObjectPoolAlignment {};
template <typename T, s32 N, typename TIndex>
class ObjectPool : private ObjectPoolAlignment<T, N, TIndex>
{
    // ARTIST mode owners defer their pool seed to two-phase Construct/Prepare.
    friend class BrnGameState::HUDMessageLogic;
    friend class BrnGameState::ChallengeManager;
    friend class BrnGameState::StuntModeScoringOnline;
    struct ModeOwnerNoInitTag {};
    explicit ObjectPool(ModeOwnerNoInitTag) {}
public:
    static const s32 KI_CAPACITY = N;

    // DWARF CgsObjectPool.h:55: constructs the elements and nothing else; the owner runs Construct and Prepare
    // (StateManager::StateManager 0x826FAA18, whose PS3 copy calls both after its own assignments).
    ObjectPool() {}

    // Reset the pool to its all-free state. X360 (SceneManagerEntity<10000,s32>::Clear
    // @0x828B8E30 / VolumeInstance<5048,s32>::Clear, both called by EntityManager::Prepare
    // @0x828C5FC8): memset the occupancy BitArray to 0, refill the free queue DESCENDING
    // (maiObjectFreeQueue[i] = N-1-i, i.e. N-1 down to 0 stored front-to-back so AllocateObject
    // hands out slot 0 first), then miNumObjectsFree = N. INLINE because Clear() is called from
    // multiple separate instantiation TUs (EntityManager::Prepare instantiates both
    // <SceneManagerEntity,10000> and <VolumeInstance,5048>); an out-of-line body in one .cpp
    // would not be visible to the other TU.
    // The refill loop is DWARF's one local, `int32_t liI` (CgsObjectPool.h:176, _compile/BrnDirectorUnity.cpp:6399),
    // indexing the queue; ARTIST's inlined copy in ICEMoviePlaylist::Construct (0x8223BE20, exact with this form)
    // sets its counter before the queue address, which the pointer-walking form did not.
    void Clear()
    {
        mObjectsAllocated.UnSetAll();
        for (s32 liI = 0; liI < N; ++liI)
        {
            maiObjectFreeQueue[liI] = static_cast<TIndex>(N - 1 - liI);
        }
        miNumObjectsFree = N;
    }

    // Lifecycle-Construct (engine two-phase init): clear ONLY the occupancy BitArray -- no
    // free-queue refill, no counter write. X360-attested: ChallengeManager::Construct
    // (0x82332DB0) / Destruct (0x8233A9C0) inline exactly one `std r0(0), +0x100` over the
    // embedded ObjectPool<StoredLeapingData,7,s32>'s occupancy word (Clear()'s queue refill +
    // miNumObjectsFree store are absent there; the owner Clear()s via Prepare before use).
    void Construct()
    {
        mObjectsAllocated.UnSetAll();
    }

    void Destruct()
    {
        mObjectsAllocated.Destruct();
    }

    // DWARF CgsObjectPool.h:157 `bool Prepare()` (:143 Construct, :150 Destruct, :165 Release, :172 Clear). The
    // pass ARTIST runs between Construct and Clear in HUDMessageLogic::Construct (0x8236F580..0x8236F5AC: the
    // occupancy clear, the descending free-queue refill and the free count) is Clear()'s own sequence.
    // Written out rather than calling Clear: where an owner runs Prepare, ARTIST keeps the fill as a loop however small N
    // is (4 at 0x826FAA98, 7 at 0x82338B68, 8 at 0x8223DBF8), while every Clear of a small pool is unrolled into N stores
    // (0x8232D0AC, 0x82366558). The XDK leaves a loop alone when its bound stands on the left of the comparison.
    bool Prepare()
    {
        mObjectsAllocated.UnSetAll();
        for (s32 liI = 0; N > liI; ++liI)
        {
            maiObjectFreeQueue[liI] = static_cast<TIndex>(N - 1 - liI);
        }
        miNumObjectsFree = N;
        return true;
    }

    // Lowest ALLOCATED slot index, or -1 when the pool is empty. The X360 body
    // (0x828C3538) inlines the occupancy-BitArray lowest-set-bit scan; forwarding to
    // BitArray<N>::GetFirstNonZeroBit is value-identical. DWARF CgsObjectPool.h:298.
    s32 GetFirstObjectIndex() const
    {
        return mObjectsAllocated.GetFirstNonZeroBit();
    }

    // Lowest ALLOCATED slot index strictly greater than liCurrentIndex, or -1 when none
    // remains. The X360 body (0x828C35A0) inlines the same scan starting after
    // liCurrentIndex; forwarding to BitArray<N>::GetNextNonZeroBit is value-identical.
    // DWARF CgsObjectPool.h:306.
    s32 GetNextObjectIndex(s32 liCurrentIndex) const
    {
        return mObjectsAllocated.GetNextNonZeroBit(liCurrentIndex);
    }

    // Pop the next free slot index, mark it allocated, and return it (-1 when the pool is empty).
    // DWARF CgsObjectPool.h: `int32_t AllocateObject()` for every TIndex (the
    // <BehaviourHelper,28,BehaviourHelperIndex> pool too): ARTIST 0x821FC2B8 returns the
    // index in r3, where a class-typed return would go through a hidden result slot.
    s32 AllocateObject()
    {
        if (miNumObjectsFree > 0)
        {
            const s32 liFreeObjectIndex = maiObjectFreeQueue[--miNumObjectsFree];
            CGS_ASSERT_STREAM_AT(liFreeObjectIndex < N, "Array index out of bounds: " << liFreeObjectIndex,
                                 CGS_ARTIST_CGSOBJECTPOOL_FILE, 193);
            mObjectsAllocated.SetBit(static_cast<u32>(liFreeObjectIndex));
            return liFreeObjectIndex;
        }
        return -1;
    }

    // Number of currently-free slots (the pool's own running free counter). The X360 reads
    // this word directly before allocating (e.g. BehaviourManager::AllocateBehaviour's
    // out-of-slots pre-check) -- exposed by name so callers never poke the counter by offset.
    s32 GetNumFreeObjects() const { return miNumObjectsFree; }
    // DWARF CgsObjectPool.h:243 (PS3 line table: body at :245).
    s32 GetNumAllocatedSlots() const
    {
        return N - miNumObjectsFree;
    }

    // True when the slot at liIndex is currently allocated.
    bool IsObjectAllocated(TIndex liIndex) const
    {
        CGS_ASSERT_AT(liIndex < N, "Array index out of bounds", CGS_ARTIST_CGSOBJECTPOOL_FILE, 260);
        return mObjectsAllocated.IsBitSet(static_cast<u32>(liIndex));
    }

    // Index of the first allocated slot whose object compares equal to lObject (T::operator==),
    // or -1. DWARF CgsObjectPool.h:276 `int32_t FindObject(const T& lObject) const`, one local
    // `int32_t liIndex` (:278), calls GetFirstNonZeroBit / GetNextNonZeroBit / T::operator==.
    // ARTIST <DebugMenuRemoveData,20,int> 0x8222E198 (exact with this form): the only range test
    // is GetFirstNonZeroBit's own (cmpwi 0x14, 0x8222E208); the back-edge (0x8222E464) tests the
    // index against 0 only, and the slot is read without operator[]'s asserts.
    int32_t FindObject(const T& lObject) const
    {
        for (int32_t liIndex = mObjectsAllocated.GetFirstNonZeroBit();
             liIndex >= 0;
             liIndex = mObjectsAllocated.GetNextNonZeroBit(liIndex))
        {
            if (maObjectPool[liIndex] == lObject)
            {
                return liIndex;
            }
        }
        return -1;
    }

    void FreeObject(TIndex liIndex)
    {
        CGS_ASSERT_AT(liIndex < N, "Array index out of bounds", CGS_ARTIST_CGSOBJECTPOOL_FILE, 205);
        CGS_ASSERT_AT(miNumObjectsFree < N, "miNumObjectsFree < PoolSize", CGS_ARTIST_CGSOBJECTPOOL_FILE, 206);
        maiObjectFreeQueue[miNumObjectsFree] = liIndex;
        ++miNumObjectsFree;
        CGS_ASSERT_AT(mObjectsAllocated.IsBitSet(static_cast<u32>(liIndex)), "The object isn't allocated", CGS_ARTIST_CGSOBJECTPOOL_FILE, 209);
        mObjectsAllocated.UnSetBit(static_cast<u32>(liIndex));
    }

    // Reach the inline object at a pool slot index (callers resolve a slot via the free
    // queue / their own order array, then index the pool by that slot). The X360 body
    // (e.g. 0x8231A2E8, the ObjectPool<StoredLeapingData,7,s32>::operator[] instantiation in the
    // class:BrnGameState catch-all TU) bounds-checks the index ("Array index out of bounds",
    // CgsObjectPool.h:218) AND verifies the slot is currently allocated ("The referenced object has
    // not been allocated", CgsObjectPool.h:219) before returning the object -- both are non-gating
    // tripwire asserts. The allocated-bit check is an ADDITIVE tripwire here (it never changes the
    // happy-path result); the existing single-bounds-check users are behaviour-unaffected.
    T& operator[](TIndex liIndex)
    {
        CGS_ASSERT_AT(liIndex < N, "Array index out of bounds", CGS_ARTIST_CGSOBJECTPOOL_FILE, 218);
        CGS_ASSERT_AT(mObjectsAllocated.IsBitSet(static_cast<u32>(liIndex)), "The referenced object has not been allocated", CGS_ARTIST_CGSOBJECTPOOL_FILE, 219);
        return maObjectPool[static_cast<s32>(liIndex)];
    }
    const T& operator[](TIndex liIndex) const
    {
        CGS_ASSERT_AT(liIndex < N, "Array index out of bounds", CGS_ARTIST_CGSOBJECTPOOL_FILE, 228);
        CGS_ASSERT_AT(mObjectsAllocated.IsBitSet(static_cast<u32>(liIndex)), "The referenced object has not been allocated", CGS_ARTIST_CGSOBJECTPOOL_FILE, 229);
        return maObjectPool[static_cast<s32>(liIndex)];
    }

private:
    T                  maObjectPool[N];
    TIndex             maiObjectFreeQueue[N];
    s32                miNumObjectsFree;
    CgsContainers::BitArray<N> mObjectsAllocated;
};
}

#undef CGS_ARTIST_CGSOBJECTPOOL_FILE
