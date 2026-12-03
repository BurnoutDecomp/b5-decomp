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
        // The bodies below follow LegacySrc's CgsDebugCollections.h (the partial source this header's
        // line layout and ARTIST's baked assert lines agree with: pool overflow :209, item not found :235,
        // DebugLinkedList :338..:499, DebugStaticPool::Free :672). Its asserts are PrintStringed blocks
        // (a bare block for an unconditional failure, `if (!(cond))` otherwise); here they are the
        // matching CGS_FAIL_AT / CGS_ASSERT_AT forms with ARTIST's file string and lines.

        // Fixed-capacity array of T* (DWARF CgsDebugCollections.h:87).
        template <class T>
        struct DebugStaticArray
        {
            s16 miMaxSize;
            s16 miCount;
            T** mppItems;

            // DWARF :185. `new(lpAllocator, E_ALLOCATION_NORMAL) T*[n]` is the placement array-new the
            // XDK expands with its own overflow saturation (ARTIST 0x8281A970).
            void Construct(int liSize, rw::IResourceAllocator* lpAllocator)
            {
                mppItems = new (lpAllocator, E_ALLOCATION_NORMAL) T*[liSize];
                miMaxSize = static_cast<s16>(liSize);
                Clear();
            }

            void Clear()
            {
                miCount = 0;

                s32 liIndex;
                for (liIndex = 0; liIndex < miMaxSize; liIndex++)
                {
                    mppItems[liIndex] = 0;
                }
            }

            // DWARF :205; the failure arm leaves without storing (ARTIST 0x828213D8).
            void Add(T* lpItem)
            {
                if (miCount >= miMaxSize)
                {
                    CGS_FAIL_AT("pool overflow", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 209);
                    return;
                }

                mppItems[miCount++] = lpItem;
            }

            // DWARF :217; compacts the tail over the removed slot (ARTIST 0x82821470).
            void Remove(T* lpItem)
            {
                s32 liIndex;
                for (liIndex = 0; liIndex < miCount; liIndex++)
                {
                    if (mppItems[liIndex] == lpItem)
                    {
                        for (; liIndex < miCount - 1; liIndex++)
                        {
                            mppItems[liIndex] = mppItems[liIndex + 1];
                        }
                        mppItems[liIndex] = 0;
                        miCount--;
                        return;
                    }
                }
                CGS_FAIL_AT("item not found", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 235);
            }

            T* GetFirst() const
            {
                if (miCount == 0)
                {
                    return 0;
                }
                else
                {
                    return mppItems[0];
                }
            }

            T* GetFree()
            {
                if (miCount <= 0)
                {
                    return 0;
                }

                return mppItems[--miCount];
            }

            bool IsEmpty() const    { return miCount == 0; }
            s32  GetMaxSize() const { return miMaxSize; }
            s32  GetCount() const   { return miCount; }
            T*   GetAt(s32 liIndex) const      { return mppItems[liIndex]; }
            T*   operator[](int liIndex) const { return mppItems[liIndex]; }
        };

        // Free-list pool of T (DWARF CgsDebugCollections.h:147), built on two DebugStaticArray<T>.
        template <class T>
        struct DebugStaticPool
        {
            DebugStaticArray<T> mActive;
            DebugStaticArray<T> mFree;
            T*                  mpItemsArray;

            void Construct(int liSize, rw::IResourceAllocator* lpAllocator)
            {
                mpItemsArray = new (lpAllocator, E_ALLOCATION_NORMAL) T[liSize];
                mActive.Construct(liSize, lpAllocator);
                mFree.Construct(liSize, lpAllocator);
            }

            void Clear()
            {
                mActive.Clear();
                mFree.Clear();

                s32 liIndex;
                for (liIndex = 0; liIndex < GetMaxSize(); liIndex++)
                {
                    mFree.Add(&mpItemsArray[liIndex]);
                }
            }

            s32 GetMaxSize() const { return mActive.GetMaxSize(); }

            T* Allocate()
            {
                T* lpNew = mFree.GetFree();
                if (lpNew == 0)
                {
                    return 0;
                }

                mActive.Add(lpNew);
                return lpNew;
            }

            void Free(T* lpItem)
            {
                CGS_ASSERT_AT(IsFromPool(lpItem), "IsFromPool(lpItem)", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 672);

                mActive.Remove(lpItem);
                mFree.Add(lpItem);
            }

            T*  GetFreeAt(s32 liIndex) const { return mFree.GetAt(liIndex); }
            T*  GetFirstFree() const         { return mFree.GetFirst(); }
            s32 GetFreeCount() const         { return mFree.GetCount(); }

            T*  GetActiveAt(s32 liIndex) const { return mActive.GetAt(liIndex); }
            T*  GetFirstActive() const         { return mActive.GetFirst(); }
            s32 GetActiveCount() const         { return mActive.GetCount(); }

            bool IsFromPool(T* lpItem) const
            {
                s32 liIndex;
                for (liIndex = 0; liIndex < GetMaxSize(); liIndex++)
                {
                    if (&mpItemsArray[liIndex] == lpItem)
                    {
                        return true;
                    }
                }
                return false;
            }
        };

        // Intrusive singly-linked list (DWARF CgsDebugCollections.h:116): a head pointer; the next
        // link lives in T (T::mpDebugLinkedListNext). Each element type friends DebugLinkedList<itself>
        // so these bodies can thread that private link. Methods instantiate only where T is complete.
        template <class T>
        struct DebugLinkedList
        {
            T* mpList;

            void Clear()
            {
                mpList = 0;
            }

            void Add(T* lpItem)
            {
                CGS_ASSERT_AT(lpItem, "lpItem", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 338);
                CGS_ASSERT_AT(!IsAdded(lpItem), "!IsAdded( lpItem )", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 339);

                if (mpList == 0)
                {
                    mpList = lpItem;
                }
                else
                {
                    T* lpTemp = mpList;
                    CGS_ASSERT_AT(lpTemp, "lpTemp", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 351);
                    while (lpTemp->mpDebugLinkedListNext != 0)
                    {
                        lpTemp = lpTemp->mpDebugLinkedListNext;
                    }
                    CGS_ASSERT_AT(lpTemp, "lpTemp", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 358);
                    lpTemp->mpDebugLinkedListNext = lpItem;
                }
                lpItem->mpDebugLinkedListNext = 0;
            }

            void AddAfter(T* lpItemReference, T* lpItem)
            {
                CGS_ASSERT_AT(lpItem, "lpItem", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 372);
                CGS_ASSERT_AT(lpItemReference, "lpItemReference", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 373);
                CGS_ASSERT_AT(mpList, "mpList", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 374);
                CGS_ASSERT_AT(IsAdded(lpItemReference), "IsAdded(lpItemReference)", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 375);

                if (IsAdded(lpItem))
                {
                    Remove(lpItem);
                }

                lpItem->mpDebugLinkedListNext = lpItemReference->mpDebugLinkedListNext;
                lpItemReference->mpDebugLinkedListNext = lpItem;
            }

            void Remove(T* lpItem)
            {
                CGS_ASSERT_AT(lpItem, "lpItem", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 392);
                CGS_ASSERT_AT(IsAdded(lpItem), "IsAdded( lpItem )", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 393);

                if (mpList == lpItem)
                {
                    mpList = lpItem->mpDebugLinkedListNext;
                }
                else
                {
                    T* lpTemp = mpList;
                    while (lpTemp != 0 && lpTemp->mpDebugLinkedListNext != lpItem)
                    {
                        lpTemp = lpTemp->mpDebugLinkedListNext;
                    }
                    CGS_ASSERT_AT(lpTemp, "lpTemp", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 409);
                    lpTemp->mpDebugLinkedListNext = lpItem->mpDebugLinkedListNext;
                }
                lpItem->mpDebugLinkedListNext = 0;
            }

            void Replace(T* lpItemOld, T* lpItemNew)
            {
                lpItemNew->mpDebugLinkedListNext = lpItemOld->mpDebugLinkedListNext;
                lpItemOld->mpDebugLinkedListNext = 0;

                if (lpItemOld == mpList)
                {
                    mpList = lpItemNew;
                }
                else
                {
                    T* lpOldPrev = GetPrevious(lpItemOld);
                    CGS_ASSERT_AT(lpOldPrev, "lpOldPrev", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 438);
                    lpOldPrev->mpDebugLinkedListNext = lpItemNew;
                }
            }

            bool IsAdded(const T* lpItem) const
            {
                T* lpTemp;
                for (lpTemp = mpList; lpTemp != 0; lpTemp = lpTemp->mpDebugLinkedListNext)
                {
                    if (lpTemp == lpItem)
                    {
                        return true;
                    }
                }
                return false;
            }

            T* GetNext(const T* lpItem) const
            {
                if (lpItem == 0)
                {
                    return mpList;
                }
                return lpItem->mpDebugLinkedListNext;
            }

            T* GetPrevious(const T* lpItem) const
            {
                if (lpItem == 0)
                {
                    return mpList;
                }

                CGS_ASSERT_AT(IsAdded(lpItem), "IsAdded( lpItem )", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 484);

                if (lpItem == mpList)
                {
                    return 0;
                }
                else
                {
                    T* lpTemp = mpList;
                    while (lpTemp && lpTemp->mpDebugLinkedListNext != lpItem)
                    {
                        lpTemp = lpTemp->mpDebugLinkedListNext;
                    }
                    CGS_ASSERT_AT(lpTemp, "lpTemp", CGS_ARTIST_DEBUG_COLLECTIONS_H_FILE, 499);
                    return lpTemp;
                }
            }

            T* GetNextWrap(const T* lpItem) const
            {
                T* lpNext = GetNext(lpItem);
                if (lpNext == 0)
                {
                    return GetFirst();
                }
                else
                {
                    return lpNext;
                }
            }

            T* GetPreviousWrap(const T* lpItem) const
            {
                T* lpNext = GetPrevious(lpItem);
                if (lpNext == 0)
                {
                    return GetLast();
                }
                else
                {
                    return lpNext;
                }
            }

            T* GetFirst() const
            {
                return mpList;
            }

            T* GetLast() const
            {
                T* lpTemp = mpList;
                while (lpTemp && lpTemp->mpDebugLinkedListNext != 0)
                {
                    lpTemp = lpTemp->mpDebugLinkedListNext;
                }
                return lpTemp;
            }

            bool IsEmpty() const
            {
                return (mpList == 0);
            }

            s32 GetCount() const
            {
                s32 liCount = 0;
                T* lpTemp;
                for (lpTemp = mpList; lpTemp != 0; lpTemp = lpTemp->mpDebugLinkedListNext)
                {
                    liCount++;
                }
                return liCount;
            }
        };
    }
}
