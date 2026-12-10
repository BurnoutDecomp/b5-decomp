// BrnAbstractPool.h
// Director object-pool primitives. This slice homes two pieces:
//   * BrnDirector::IAbstractPoolFreeObject -- the abstract "free this slot" callback
//     interface an AbstractPool implements (vptr-only base; DWARF BrnAbstractPool.h).
//   * BrnDirector::AbstractPoolVoidHandle -- the type-erased handle a pool hands back
//     from AllocateVoid<T>(): a (object, owning-pool, slot-index, slot-size) tuple.
//
// Layout authority: the X360 BURNOUT_X360_ARTIST.XEX. AbstractPoolVoidHandle::Prepare
// @0x821F76C0 stores its four arguments store-for-store into offsets +0/+4/+8/+0xC,
// which fixes the member order/offsets below (and matches the DECFIGS DWARF member list
// mpObject/mpFreeObjectInterface/miIndex/miSize at BrnAbstractPool.h:77-80).
//
// The AbstractPool<N,ALIGN,T> template itself (and BrnDirector::MomentController, which
// drives these pools) is NOT homed here -- see BrnAbstractPool.cpp / the keystone note.

#pragma once

#include "types.hpp"   // s32, bool
#include <cstddef>
#include <new>         // placement new (AbstractPool::AllocateVoid constructs in-slot)
#include "GameShared/GameClasses/Containers/CgsObjectPool.h" // CgsContainers::ObjectPool
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h" // ARTIST streamed assert (AllocateVoid)

namespace BrnDirector
{

// Abstract callback an AbstractPool implements so a handle can release its slot back to
// the owning pool. vptr-only base (no data members); DWARF BrnAbstractPool.h. Modeled as
// an abstract interface; the pool template (out of scope here) provides FreeObject.
class IAbstractPoolFreeObject
{
public:
    // The pool frees the object occupying slot liIndex. Pure virtual: every concrete
    // AbstractPool<N,ALIGN,T> overrides it. (Signature is the minimal shape the handle
    // needs; the concrete arity lives with the pool template.)
    virtual void FreeObject(s32 liIndex) = 0;
};

// Type-erased allocation handle. sizeof == 0x10 (four 4-byte words); members at the
// X360-attested offsets +0/+4/+8/+0xC. "Void" == the object pointer is stored as void*
// (the templated AllocateVoid<T> casts on the way out).
class AbstractPoolVoidHandle
{
public:
    // X360 @0x821F76C0. Initialise the handle from a fresh allocation: stash the object
    // pointer, the owning pool's free-object interface, and the slot index/size. Each
    // argument is CGS_ASSERT range/null-guarded (non-fatal: the X360 still stores and
    // returns true even on a failed guard). Returns true.
    bool Prepare(IAbstractPoolFreeObject* lpFreeObjectInterface, void* lpObject,
                 s32 liIndex, s32 liSize);

    // Hand the slot back to the owning pool. X360-attested from
    // BehaviourManager::ReleaseBehaviours @0x8221FDE8, which inlines it as
    //     freeIface = handle.mpFreeObjectInterface;  (*(*freeIface))(freeIface, handle.miIndex)
    // -- i.e. a virtual FreeObject on the owning pool with the slot index. (The console's
    // interface has FreeObject in vtable slot0, with no virtual destructor.) The console
    // does NOT clear the handle afterwards, so neither does this.
    // ARTIST tests nothing before the virtual call (MomentController::MomentHandle::Release
    // 0x821F73F0..0x821F7404: `lwz r3,8(r31); lwz r4,0xc(r31); lwz r11,0(r3); lwz r11,0(r11); bctrl`).
    bool Release()
    {
        mpFreeObjectInterface->FreeObject(miIndex);
        return true;
    }

    // The pooled object / slot size. The X360 reads both as plain field loads at every call
    // site (`lwz r3, 0(handle)` / `lwz rN, 0xC(handle)`); named here so no consumer does.
    void*       Get()             { return mpObject; }
    const void* Get() const       { return mpObject; }
    s32         GetSize() const   { return miSize; }

    bool        operator==(const AbstractPoolVoidHandle& lrOther) const;

protected:
    // ---- layout (X360 store offsets; DWARF BrnAbstractPool.h:77-80) ----
    void*                    mpObject;              // +0x00  the pooled object
    IAbstractPoolFreeObject* mpFreeObjectInterface; // +0x04  owning pool (free callback)
    s32                      miIndex;               // +0x08  slot index within the pool
    s32                      miSize;                // +0x0C  slot/object byte size

    static void AssertNativeLayout()
    {
        CGS_STATIC_ASSERT((sizeof(IAbstractPoolFreeObject) == 4), "ARTIST pool callback");
        CGS_STATIC_ASSERT((sizeof(AbstractPoolVoidHandle) == 16), "ARTIST pool handle");
        CGS_STATIC_ASSERT((offsetof(AbstractPoolVoidHandle, mpObject) == 0), "pool object");
        CGS_STATIC_ASSERT((offsetof(AbstractPoolVoidHandle, mpFreeObjectInterface) == 4), "pool callback");
        CGS_STATIC_ASSERT((offsetof(AbstractPoolVoidHandle, miIndex) == 8), "pool index");
        CGS_STATIC_ASSERT((offsetof(AbstractPoolVoidHandle, miSize) == 12), "pool object size");
    }
};

// Fixed-capacity typed object pool, modelled on the LegacySrc BrnAbstractPool.h template
// but updated to the SHIPPED X360 shape: it derives the IAbstractPoolFreeObject interface
// (so a handed-out AbstractPoolVoidHandle can free its slot back through FreeObject) and
// AllocateVoid<T> returns the four-word AbstractPoolVoidHandle (object, free-interface,
// index, size) rather than the old nested VoidHandle.
//
// Storage is one CgsContainers::ObjectPool of `num_buckets` buckets, each bucket a
// `unit_type[units_in_bucket]` blob big enough to hold the largest object the pool stores.
// DWARF (BrnAbstractPool.h): MomentController's pool is AbstractPool<70,20,Vector4>, i.e.
// ObjectPool<rw::math::vpu::Vector4[70],20,int32_t>.
//
// The Xbox pool keeps its four-byte callback vptr before the aligned object pool.
template <u32 units_in_bucket, u32 num_buckets, class unit_type = char>
class AbstractPool : public IAbstractPoolFreeObject
{
public:
    typedef s32 IndexType;

    // One pool slot: a bucket of `units_in_bucket` unit_type units (the X360 sizes a slot
    // to hold the largest moment/behaviour the pool serves).
    typedef unit_type Bucket[units_in_bucket];

    // Lifecycle. X360-attested from the two owners that inline the pool init:
    //   * BehaviourManager::Construct @0x82251778 -- ONE zero store per pool, landing on the
    //     underlying ObjectPool's occupancy word (manager +32056 / +64168 / +75048, each
    //     exactly `freeQueue + N*4 + 4` for its pool) and NOTHING else. That is
    //     ObjectPool::Construct()'s documented shape (occupancy only, no free-queue refill).
    //   * BehaviourManager::Prepare @0x8223DBE0 -- per pool: zero the same occupancy word,
    //     refill the free queue DESCENDING (N-1 .. 0 stored front-to-back), then store the
    //     count N. That is exactly ObjectPool::Clear().
    // Forwarded to the named ObjectPool operations so no owner reaches the queue by offset.
    void Construct() { mObjectPool.Construct(); }
    bool Prepare()   { mObjectPool.Clear(); return true; }
    bool Release()   { return true; }
    void Destruct()  { mObjectPool.Construct(); }   // the owner's Destruct clears occupancy only

    bool IsObjectAllocated(IndexType liIndex) { return mObjectPool.IsObjectAllocated(liIndex); }

    // Free-slot count of the underlying object pool. The X360 reads this word directly for its
    // pre-allocation "ran out of slots" guard (BehaviourManager::AllocateBehaviour); forwarded
    // to the ObjectPool's named counter so callers never reach it by raw offset.
    s32 GetNumFreeObjects() const { return mObjectPool.GetNumFreeObjects(); }

    // DWARF BrnAbstractPool.h:192 `bool IsFull() const`. BehaviourManager::AllocateBehaviour
    // tests it as a materialised bool (AllocateBehaviour<BehaviourHeliCam> 0x8223076C..0x8223077C:
    // li 1 / ble / li 0 / clrlwi / cmplwi on the pool's free count <= 0).
    bool IsFull() const { return mObjectPool.GetNumFreeObjects() <= 0; }

    void*       operator[](IndexType liIndex)       { return mObjectPool[liIndex]; }
    const void* operator[](IndexType liIndex) const { return mObjectPool[liIndex]; }

    // The slot-release callback the AbstractPoolVoidHandle calls (IAbstractPoolFreeObject).
    void FreeObject(s32 liIndex)  { mObjectPool.FreeObject(static_cast<IndexType>(liIndex)); }

    // Allocate a slot, construct a T in it, and hand back a type-erased handle. Faithful to
    // the SHIPPED X360 AllocateVoid<T> shape (returns AbstractPoolVoidHandle): assert the
    // object fits the bucket, pop a free slot (asserting space), construct the object in the
    // bucket, and Prepare the handle with (this-as-free-interface, object, index, sizeof(T)).
    template <class T>
    AbstractPoolVoidHandle AllocateVoid()
    {
        // A compile-time-true condition, so ARTIST's AllocateVoid<T> keeps no copy of it (0x82214864 holds only the
        // line-170 assert). Its line is 163: DWARF declares AllocateVoid at :161 and the two asserts sit seven lines
        // apart (LegacySrc BrnAbstractPool.h:109 / :116), with ARTIST's out-of-space assert on :170.
        CGS_ASSERT_AT(sizeof(Bucket) >= sizeof(T), "AbstractPool : object is too large", "..\\..\\..\\GameSource\\Director/Utils/BrnAbstractPool.h", 163);

        const IndexType liIndex = mObjectPool.AllocateObject();
        // ARTIST streams this message (AllocateVoid<BehaviourHeliCam> 0x82214864..0x822148D8:
        // StrStream over gpcMessageBuffer, FireAssert at BrnAbstractPool.h:170).
        CGS_ASSERT_STREAM_AT(liIndex >= 0, "AbstractPool : out of space", "..\\..\\..\\GameSource\\Director/Utils/BrnAbstractPool.h", 170);

        // The handle takes the slot itself, not the new-expression's result: ARTIST passes
        // the operator[] result to Prepare in r5 and tests that same register before the
        // in-place construction (AllocateVoid<BehaviourHeliCam> 0x822148E8..0x82214900).
        void* lpObject = static_cast<void*>(mObjectPool[liIndex]);
        new (lpObject) T;     // native default initialization, no slot-wide zero fill

        AbstractPoolVoidHandle lHandle;
        lHandle.Prepare(this, lpObject, liIndex, static_cast<s32>(sizeof(T)));
        return lHandle;
    }

private:
    CgsContainers::ObjectPool<Bucket, static_cast<s32>(num_buckets), IndexType> mObjectPool;
};

} // namespace BrnDirector
