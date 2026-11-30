#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (DebugLinkedList guards)

#include <new>   // placement-new (the pools default-construct their backing elements)
#define CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/CgsDebugCollections.h"

// CgsDev::Internal debug collection templates - the three container shapes the whole debug-UI
// runtime is built from. Recovered from the DecFIGS DWARF
// (Development/DebugSystem/Core/CgsDebugCollections.h), which lists them per-instantiation
// (DebugStaticPool<Menu>, DebugStaticPool<Variable>, ...); the implementation is a single
// template per shape.
//
//   DebugStaticArray<T> : a fixed-capacity array of T* (built once from a resource allocator).
//   DebugStaticPool<T>  : a free-list pool of T, layered over two DebugStaticArray<T> (active +
//                         free) plus the backing T[] block (mpItemsArray).
//   DebugLinkedList<T>  : an intrusive singly-linked list threaded through T::mpDebugLinkedListNext.
//
// Every element type (Variable / Function / Menu / MenuItem / ...) is held BY POINTER (T** / T*),
// so this header needs only a forward declaration of T.
//
// Body status (X360 ARTIST):
//   * DebugStaticPool<T>::Allocate is GROUNDED in the X360 (DebugStaticPool<Variable>::Allocate
//     0x82827908): pop the last free slot (free is a LIFO stack), push it onto active, return it.
//     Layout verified there: DebugStaticArray = {i16 miMaxSize@0, i16 miCount@2, T** mppItems@4};
//     DebugStaticPool = {mActive@0, mFree@8, T* mpItemsArray@16}.
//   * The Array append/accessors + the Pool free/queries are reconstructed over that verified
//     layout + the LIFO mechanics Allocate attests (the Pool is built purely on the Array public
//     API, so no cross-type friendship is needed).
//   * DebugLinkedList<T> is now defined inline: an intrusive singly-linked list using
//     T::mpDebugLinkedListNext (so each element type friends DebugLinkedList<itself>). Add (append
//     to tail) + AddAfter are GROUNDED in the X360 (DebugLinkedList<MenuItem>::Add 0x828211B8,
//     ::AddAfter 0x828282B0 - link at the element's mpDebugLinkedListNext, e.g. MenuItem+12); the
//     remaining ops (Remove/GetPrevious/Replace/wrap/queries) follow that same attested link layout.
//   * Construct/Clear (they take rw::IResourceAllocator and build/zero the backing block) are the
//     next grounding step - declared here, defined alongside the allocator wiring.

namespace rw { struct IResourceAllocator; }   // struct (matches rwcore_structs.h) so the placement new[] mangles consistently with callers

namespace CgsDev { namespace Internal {
    // Allocation tag for the debug pools' backing blocks (DWARF CgsDebugCollections.h:30).
    enum AllocationType { E_ALLOCATION_NORMAL = 0 };
} }

// Custom array-new the debug pools allocate their backing blocks through (DWARF
// CgsDebugCollections.h:45), using the supplied rw resource allocator.
void* operator new[](size_t size, rw::IResourceAllocator* lpAllocator, CgsDev::Internal::AllocationType leAllocation);

namespace CgsDev
{
    namespace Internal
    {
        // ARTIST array-new callers saturate overflowing 32-bit byte counts.
        inline size_t DebugArrayAllocationSize(u32 luCount, size_t luElementSize)
        {
            const u32 luMaxSize = 0xffffffffu;
            return luCount > luMaxSize / luElementSize
                ? static_cast<size_t>(luMaxSize)
                : static_cast<size_t>(luCount) * luElementSize;
        }

        // Fixed-capacity array of T* (DWARF CgsDebugCollections.h:87).
        template <class T>
        struct DebugStaticArray
        {
            s16 miMaxSize;
            s16 miCount;
            T** mppItems;

            // X360 (DebugStaticArray<T>::Construct): allocate the T* slot array from the allocator,
            // set capacity, start empty, null the slots.
            void Construct(int liMaxSize, rw::IResourceAllocator* lpAllocator)
            {
                mppItems  = static_cast<T**>(::operator new[](DebugArrayAllocationSize(static_cast<u32>(liMaxSize), sizeof(T*)), lpAllocator, E_ALLOCATION_NORMAL));
                miMaxSize = static_cast<s16>(liMaxSize);
                miCount   = 0;
                for (s32 liIndex = 0; liIndex < miMaxSize; ++liIndex)
                    mppItems[liIndex] = 0;
            }

            void Clear() { miCount = 0; }

            // X360 0x82821588: bounds-checked append. Overflow fires CGS_ASSERT("pool overflow") and
            // stores nothing (the store + increment live solely on the miCount < miMaxSize branch).
            void Add(T* lpItem)
            {
                CGS_ASSERT(miCount < miMaxSize, "pool overflow");
                if (miCount < miMaxSize)
                {
                    mppItems[miCount] = lpItem;
                    ++miCount;
                }
            }

            // X360 0x82821620: linear-scan for the slot, then COMPACT the tail down over it (preserving
            // order), zero the vacated last slot and decrement. A missing item fires
            // CGS_ASSERT("item not found") and leaves the array untouched.
            void Remove(T* lpItem)
            {
                s32 liIndex = 0;
                while (liIndex < miCount && mppItems[liIndex] != lpItem)
                    ++liIndex;

                CGS_ASSERT(liIndex < miCount, "item not found");
                if (liIndex >= miCount)
                    return;

                for (s32 liShift = liIndex; liShift < miCount - 1; ++liShift)
                    mppItems[liShift] = mppItems[liShift + 1];
                mppItems[miCount - 1] = 0;
                --miCount;
            }

            // X360-inlined LIFO pop (used by DebugStaticPool::Allocate @0x82827908): decrement the
            // count and return the formerly-last entry. The caller guards miCount > 0.
            T* PopBack()
            {
                --miCount;
                return mppItems[miCount];
            }

            T*   GetFree();
            T*   GetFirst() const  { return (miCount > 0) ? mppItems[0] : 0; }
            bool IsEmpty() const   { return miCount == 0; }
            s32  GetMaxSize() const{ return miMaxSize; }
            s32  GetCount() const  { return miCount; }
            T*   GetAt(int liIndex) const       { return mppItems[liIndex]; }
            T*   operator[](int liIndex) const  { return mppItems[liIndex]; }
        };

        // Free-list pool of T (DWARF CgsDebugCollections.h:147), built on two DebugStaticArray<T>.
        template <class T>
        struct DebugStaticPool
        {
            DebugStaticArray<T> mActive;
            DebugStaticArray<T> mFree;
            T*                  mpItemsArray;

            // X360 (DebugStaticPool<T>::Construct, sub_8281B1C0): allocate the backing T[] block from
            // the allocator, then build the active + free index arrays over it.
            void Construct(int liMaxSize, rw::IResourceAllocator* lpAllocator)
            {
                mpItemsArray = static_cast<T*>(::operator new[](DebugArrayAllocationSize(static_cast<u32>(liMaxSize), sizeof(T)), lpAllocator, E_ALLOCATION_NORMAL));
                // The X360 allocates the backing block with array-new, which default-constructs every
                // element (CgsVariableManager.cpp:60 / CgsMenuManager.cpp:59 list the element ctor -
                // Variable()/Menu()/MenuItemVariable()/MenuWindow()/... - inside Construct). The
                // menu-item element types carry a vtable and the managers invoke their virtual Prepare
                // on a freshly pooled element, so the elements MUST be constructed here, not merely
                // allocated.
                if (mpItemsArray)
                {
                    // The original array-construction loop decrements a 32-bit count
                    // before its signed test, including its wrap at INT_MIN.
                    u32 luRemaining = static_cast<u32>(liMaxSize) - 1u;
                    T* lpItem = mpItemsArray;
                    while (static_cast<s32>(luRemaining) >= 0)
                    {
                        ::new (static_cast<void*>(lpItem)) T();
                        ++lpItem;
                        --luRemaining;
                    }
                }
                mActive.Construct(liMaxSize, lpAllocator);
                mFree.Construct(liMaxSize, lpAllocator);
            }

            // Reset to all-free: empty the active list and push every backing item onto free (the X360
            // manager Construct calls Construct then Clear; Construct leaves free empty, Clear fills it).
            void Clear()
            {
                mActive.Clear();
                mFree.Clear();
                const s32 liMaxSize = mActive.GetMaxSize();
                for (s32 liIndex = 0; liIndex < liMaxSize; ++liIndex)
                    mFree.Add(&mpItemsArray[liIndex]);
            }

            s32 GetMaxSize() const { return mActive.GetMaxSize(); }

            // X360 0x82827908: pop the last free item (free is a LIFO stack) onto the active list.
            // The asm decrement-pops mFree inline (it does NOT scan/Remove) and null-checks the slot.
            T* Allocate()
            {
                if (mFree.GetCount() <= 0)
                    return 0;

                T* lpItem = mFree.PopBack();
                if (!lpItem)
                    return 0;

                mActive.Add(lpItem);
                return lpItem;
            }

            // X360 0x82827780: assert the item belongs to this pool, then move it active -> free.
            void Free(T* lpItem)
            {
                // ARTIST line 672 (DebugStaticPool<VariableMetadata>::Free 0x82827E10).
                CGS_ASSERT_AT(IsFromPool(lpItem), "IsFromPool(lpItem)", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 672);
                mActive.Remove(lpItem);
                mFree.Add(lpItem);
            }

            T*   GetFirstFree() const          { return mFree.GetFirst(); }
            T*   GetFreeAt(int liIndex) const  { return mFree.GetAt(liIndex); }
            s32  GetFreeCount() const          { return mFree.GetCount(); }
            T*   GetFirstActive() const        { return mActive.GetFirst(); }
            T*   GetActiveAt(int liIndex) const{ return mActive.GetAt(liIndex); }
            s32  GetActiveCount() const        { return mActive.GetCount(); }

            bool IsFromPool(T* lpItem) const
            {
                return lpItem >= mpItemsArray && lpItem < (mpItemsArray + mActive.GetMaxSize());
            }
        };

        // Intrusive singly-linked list (DWARF CgsDebugCollections.h:116): a head pointer; the next
        // link lives in T (T::mpDebugLinkedListNext). Each element type friends DebugLinkedList<itself>
        // so these bodies can thread that private link. Methods instantiate only where T is complete.
        template <class T>
        struct DebugLinkedList
        {
            T* mpList;

            void Clear() { mpList = 0; }

            bool IsEmpty() const  { return mpList == 0; }
            T*   GetFirst() const { return mpList; }
            // DecFIGS CgsDebugCollections.h:463. ARTIST 828179DC uses the head for a null item.
            T*   GetNext(const T* lpItem) const { return !lpItem ? GetFirst() : lpItem->mpDebugLinkedListNext; }

            T* GetLast() const
            {
                T* lpNode = mpList;
                if (lpNode)
                    while (lpNode->mpDebugLinkedListNext)
                        lpNode = lpNode->mpDebugLinkedListNext;
                return lpNode;
            }

            s32 GetCount() const
            {
                s32 liCount = 0;
                for (const T* lpNode = mpList; lpNode; lpNode = lpNode->mpDebugLinkedListNext)
                    ++liCount;
                return liCount;
            }

            bool IsAdded(const T* lpItem) const
            {
                for (const T* lpNode = mpList; lpNode; lpNode = lpNode->mpDebugLinkedListNext)
                    if (lpNode == lpItem)
                        return true;
                return false;
            }

            // X360 0x828211B8: append to the tail; the new item terminates the list.
            void Add(T* lpItem)
            {
                // ARTIST lines 338/339 (DebugLinkedList<Window>::Add 0x82820FD0 / 0x82821028).
                CGS_ASSERT_AT(lpItem, "lpItem", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 338);
                CGS_ASSERT_AT(!IsAdded(lpItem), "!IsAdded( lpItem )", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 339);

                if (IsEmpty())
                    mpList = lpItem;
                else
                    GetLast()->mpDebugLinkedListNext = lpItem;
                lpItem->mpDebugLinkedListNext = 0;
            }

            // X360 0x828282B0: splice lpItem in directly after lpItemReference.
            void AddAfter(T* lpItemReference, T* lpItem)
            {
                CGS_ASSERT_AT(lpItem, "lpItem", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 372);
                CGS_ASSERT_AT(lpItemReference, "lpItemReference", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 373);
                CGS_ASSERT_AT(mpList, "mpList", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 374);
                CGS_ASSERT_AT(IsAdded(lpItemReference), "IsAdded(lpItemReference)", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 375);

                if (IsAdded(lpItem))
                    Remove(lpItem);

                lpItem->mpDebugLinkedListNext = lpItemReference->mpDebugLinkedListNext;
                lpItemReference->mpDebugLinkedListNext = lpItem;
            }

            // ARTIST 0x82821090 and 0x828212B0 validate the item and its predecessor.
            void Remove(T* lpItem)
            {
                CGS_ASSERT_AT(lpItem, "lpItem", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 392);
                CGS_ASSERT_AT(IsAdded(lpItem), "IsAdded( lpItem )", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 393);

                T* lpTemp = mpList;
                if (lpTemp == lpItem)
                {
                    mpList = lpItem->mpDebugLinkedListNext;
                    lpItem->mpDebugLinkedListNext = 0;
                    return;
                }

                while (lpTemp && lpTemp->mpDebugLinkedListNext != lpItem)
                    lpTemp = lpTemp->mpDebugLinkedListNext;
                CGS_ASSERT_AT(lpTemp, "lpTemp", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 409);
                lpTemp->mpDebugLinkedListNext = lpItem->mpDebugLinkedListNext;
                lpItem->mpDebugLinkedListNext = 0;
            }

            void Replace(T* lpOld, T* lpNew)
            {
                if (mpList == lpOld)
                {
                    lpNew->mpDebugLinkedListNext = lpOld->mpDebugLinkedListNext;
                    mpList = lpNew;
                }
                else
                {
                    T* lpPrevious = GetPrevious(lpOld);
                    if (lpPrevious)
                    {
                        lpNew->mpDebugLinkedListNext = lpOld->mpDebugLinkedListNext;
                        lpPrevious->mpDebugLinkedListNext = lpNew;
                    }
                }
                lpOld->mpDebugLinkedListNext = 0;
            }

            T* GetPrevious(const T* lpItem) const
            {
                for (T* lpNode = mpList; lpNode; lpNode = lpNode->mpDebugLinkedListNext)
                    if (lpNode->mpDebugLinkedListNext == lpItem)
                        return lpNode;
                return 0;
            }

            T* GetNextWrap(const T* lpItem) const
            {
                T* lpNext = lpItem->mpDebugLinkedListNext;
                return lpNext ? lpNext : mpList;
            }

            T* GetPreviousWrap(const T* lpItem) const
            {
                T* lpPrevious = GetPrevious(lpItem);
                return lpPrevious ? lpPrevious : GetLast();
            }
        };
    }
}
