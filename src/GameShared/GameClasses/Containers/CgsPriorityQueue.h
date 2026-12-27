#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (queue-full tripwire)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // Push's queue-full print

#include <cstring>   // std::memcpy (PriorityQueue<T,N>::Push element copy)

namespace CgsContainers
{
// Minimal owning slice for the non-templated base shared by all PriorityQueue<T,N>. Member
// names/types/order are from the DecFIGS DWARF and match the X360 pseudocode word indices
// (a1[0]=muMaxEntries .. a1[4]=mpiEntryPriorities). No vtable (non-polymorphic base). The
// methods defined in CgsPriorityQueue.cpp are owned by this TU; the rest are declared-only.
struct BasePriorityQueue
{
public:
    void Tick(s32 liPriorityDelta);
    void Clear();
    s32 GetLength() const { return static_cast<s32>(muNumEntries); }

    // Read accessors for the parallel arrays, both bounds-checked against the LIVE entry count
    // (muNumEntries), not capacity. Signed index compare mirrors the X360 cmpw (static_cast<s32>
    // on the u32 count). Called by CgsResource::DebugComponent::RenderHUD to render the queue
    // contents, so they must be public. CgsPriorityQueue.h:220/236.
    u32 GetEntryIndex(s32 liIndex) const;    // X360 0x828D6490 -> mpuEntryIndices[liIndex]
    s32 GetEntryPriority(s32 liIndex) const; // X360 0x828D6540 -> mpiEntryPriorities[liIndex]

protected:
    // DecFIGS CgsPriorityQueue.h:166..:175, header-inline: ARTIST expands it at 0x828EBB48..0x828EBB7C and holds no copy.
    void Construct(u32 luMaxEntries, u32 luNumberToCheck, u32* lpuEntryIndices, s32* lpiEntryPriorities)
    {
        u32 luIndex;   // DWARF :163; the statements in the PS3's order (:166..:175)

        muMaxEntries = luMaxEntries;
        muNumberToCheck = luNumberToCheck;
        mpuEntryIndices = lpuEntryIndices;
        mpiEntryPriorities = lpiEntryPriorities;
        muNumEntries = 0;
        for (luIndex = 0; luIndex < muMaxEntries; ++luIndex)
            mpuEntryIndices[luIndex] = luIndex;
    }
    u32  AddEntry(s32 liPriority);
    void RemoveEntry(u32 luEntryIndex);
    bool GetNextIndexByPriority(u32* lpuIndexOut) const;

protected:
    u32 muMaxEntries;   // +0x00
    u32 muNumEntries;   // +0x04
private:
    u32  muNumberToCheck;     // +0x08
    u32* mpuEntryIndices;     // +0x0C  parallel index array
    s32* mpiEntryPriorities;  // +0x10  parallel priority array
    // The host widens both backing pointers. Callers use named members.
};

// PriorityQueue<T,N> -- the priority-ordered request queue used by the resource IO module.
// It derives from BasePriorityQueue (whose parallel index/priority arrays + AddEntry/RemoveEntry/
// GetNextIndexByPriority/Tick/Clear it inherits) and adds an element-buffer pointer + an inline
// element store of N T's. Push asks the base for the next free slot index (AddEntry) and writes
// the element there. The X360 emits one out-of-line copy of Push per <T,N> using-TU; the generic
// body is inline here and the per-instantiation thin .cpp files force the emission.
//
// LAYOUT (X360 authoritative): BasePriorityQueue (20B) then mpEntries @ +0x14 (the first derived
// member, the element-buffer pointer) then the inline arrays. Push @ 0x828DF858
// (PriorityQueue<CgsResource::Events::LoadBundleRequest,128>) confirms: full check
// `muNumEntries == muMaxEntries`, then `memcpy(sizeof(T)*AddEntry(liPriority) + a1[5], lpItem,
// sizeof(T))` where a1[5] (+0x14) == mpEntries.
template <typename T, u32 KU_MAX_ENTRIES>
class PriorityQueue : public BasePriorityQueue
{
public:
    // DecFIGS CgsPriorityQueue.h:256. ARTIST 0x828EBB3C..0x828EBB90 stores the element pointer after the base's index loop.
    void Construct(u32 luNumberToCheck, u32* lpuEntryIndices, s32* lpiEntryPriorities, T* lpEntries)
    {
        BasePriorityQueue::Construct(KU_MAX_ENTRIES, luNumberToCheck, lpuEntryIndices, lpiEntryPriorities);
        mpEntries = lpEntries;
    }

    // Enqueue one element at the priority-ordered slot the base hands back. Returns false WITHOUT
    // storing when the queue is already full (muNumEntries == muMaxEntries); otherwise reserves a
    // slot via AddEntry and copies the element into it. X360 0x828DF858: the full path logs
    // "Unable to add entry. Queue is full." through the debug print when the message filter's bit 0 is set.
    bool Push(const T* lpItem, s32 liPriority)
    {
        if (muNumEntries == muMaxEntries)
        {
            using namespace CgsDev::Message;   // DecFIGS CgsPriorityQueue.h:281
            if (gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << "Unable to add entry. Queue is full.\n";   // 0x828DF888..0x828DF8A8
            }
            return false;
        }

        u32 luIndex = AddEntry(liPriority);
        std::memcpy(mpEntries + luIndex, lpItem, sizeof(T));
        return true;
    }

    // Inlined by ARTIST CheckForLoads828FB758 and CheckForUnloads828FB308.
    bool Peek(T* lpItem)
    {
        if (muNumEntries == 0) return false;
        u32 luIndex;
        GetNextIndexByPriority(&luIndex);   // result ignored: ARTIST 0x828FB81C.. tests only the count
        *lpItem = mpEntries[luIndex];
        return true;
    }

    bool Pop(T* lpItem)
    {
        if (muNumEntries == 0) return false;   // ARTIST 0x828FB3A0..0x828FB3B0 (DecFIGS CgsPriorityQueue.h:313)
        u32 luIndex;
        GetNextIndexByPriority(&luIndex);   // result ignored (h:318)
        *lpItem = mpEntries[luIndex];
        RemoveEntry(luIndex);
        return true;
    }

    // DecFIGS CgsPriorityQueue.h:371. ARTIST RenderHUD828E3844 first
    // resolves the priority-order index, then reads mpEntries[that index].
    const T& GetEntry(s32 liIndex) const
    {
        return mpEntries[GetEntryIndex(liIndex)];
    }

private:
    T*  mpEntries;               // +0x14  the element array
};

// DecFIGS CgsPriorityQueue.h:127: the queue with its own storage. ARTIST binds the indices at +0x18, the priorities at
// +0x218 and the elements at +0x418 (0x828EBB40, 0x828EBB44, 0x828EBB80 for the 128-entry load queue).
template <typename T, u32 KU_MAX_ENTRIES, s32 KI_NUMBER_TO_CHECK>
class FixedLengthPriorityQueue : public PriorityQueue<T, KU_MAX_ENTRIES>
{
public:
    // DecFIGS CgsPriorityQueue.h:387.
    void Construct()
    {
        PriorityQueue<T, KU_MAX_ENTRIES>::Construct(KI_NUMBER_TO_CHECK, mauEntryIndices, maiEntryPriorities, maEntries);
    }

private:
    u32 mauEntryIndices[KU_MAX_ENTRIES];      // h:135
    s32 maiEntryPriorities[KU_MAX_ENTRIES];   // h:136
    T   maEntries[KU_MAX_ENTRIES];            // h:137
};
}

#ifndef CGS_ARTIST_CGSPRIORITYQUEUE_H_FILE
#define CGS_ARTIST_CGSPRIORITYQUEUE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsPriorityQueue.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsContainers {
// X360 0x828D6490. Read the stored entry-index at slot liIndex (parallel index array). Bounds
// check is against the live-entry count (muNumEntries), not capacity. CgsPriorityQueue.h:220.
inline u32 BasePriorityQueue::GetEntryIndex(s32 liIndex) const
{
    CGS_ASSERT_STREAM_AT(liIndex < static_cast<s32>(muNumEntries), "Index out of range\n", CGS_ARTIST_CGSPRIORITYQUEUE_H_FILE, 220);
    return mpuEntryIndices[liIndex];
}

// X360 0x828D6540. Read the stored priority at slot liIndex (parallel priority array). Same
// live-count bounds check as GetEntryIndex. CgsPriorityQueue.h:236.
inline s32 BasePriorityQueue::GetEntryPriority(s32 liIndex) const
{
    CGS_ASSERT_STREAM_AT(liIndex < static_cast<s32>(muNumEntries), "Index out of range\n", CGS_ARTIST_CGSPRIORITYQUEUE_H_FILE, 236);
    return mpiEntryPriorities[liIndex];
}
}
