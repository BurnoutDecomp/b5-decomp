// WheelList.cpp
// BrnResource::WheelList -- Construct / Destruct / AddListResource / GetWheelData /
// FindWheelIndexFromName.
//
// Reconstructed from the X360 ARTIST build:
//   WheelList::Construct              @ 0x82677DB8  (executed in the boot trace)
//   WheelList::Destruct               @ 0x82677E30
//   WheelList::AddListResource        @ 0x8267BFC0
//   WheelList::GetWheelData(s32)      @ 0x822CD3E8
//   WheelList::FindWheelIndexFromName @ 0x822CD4D8
//   WheelListResource::GetEntry       (inlined as `*(resource+4) + 72*idx`)
//
// Direct structural sibling of BrnResource::ChallengeList; Construct/Destruct mirror
// that TU exactly (re-rolled marching-pointer loops over named members -- semantic
// parity). The X360 "return" of each function is the last assignment result -- a
// fastcall register artifact, not a real return value; all three methods are void.
//
// The X360 inlined BaseResourcePtr::CreateFromHandle(&maStaticDataLists[i],
// &sentinel) at each Construct/Destruct iteration; the DecFIGS DWARF renders the
// pre-inline call as ResourcePtr<WheelListResource>::operator=(...), i.e. the source
// was `maStaticDataLists[i] = CgsResource::NULLResourcePtr;` (assign-from-ResourceHandle, which
// resets the ResourcePtr). That public assignment is the faithful source-level form
// and the exact observable operation; reconstructed as such rather than calling the
// protected CreateFromHandle.

#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS // ARTIST 0x8267914C uses the relative header path.
#include "SharedClasses/DataLists/WheelList.h"
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"  // CgsResource::ResourceHandle (used by value below)
#include "GameShared/GameClasses/Core/CgsAssert.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <string.h>                                                    // _stricmp

#define CGS_ARTIST_WHEEL_LIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/DataLists/WheelList.cpp"

namespace BrnResource
{

// WheelList::Construct @ 0x82677DB8
void WheelList::Construct()
{
    // X360: 32x reset of each static-data-list ResourcePtr to the invalid handle
    // (marching pointer v2 += 8 dwords == 32-byte ResourcePtr stride).
    for ( s32 liIndex = 0; liIndex < KI_MAX_WHEEL_LISTS; ++liIndex )
    {
        maStaticDataLists[ liIndex ] = CgsResource::NULLResourcePtr;
    }

    // ARTIST 0x82677E08-0x82677E10 writes the entry, list, then bought flag.
    for ( s32 liIndex = 0; liIndex < KI_MAX_WHEELS; ++liIndex )
    {
        maSlots[ liIndex ].miEntryIndex = -1;
        maSlots[ liIndex ].miListIndex  = -1;
        maSlots[ liIndex ].mbBought     = false;
    }

    // X360: a1[1024] = 0; a1[1025] = 0;  (miCount @+0x1000, miListCount @+0x1004)
    miCount     = 0;
    miListCount = 0;
}

// WheelList::Destruct @ 0x82677E30
void WheelList::Destruct()
{
    // X360: 32x reset of each static-data-list ResourcePtr to the invalid handle
    // (marching pointer a1 += 32 bytes per iteration).
    for ( s32 liIndex = 0; liIndex < KI_MAX_WHEEL_LISTS; ++liIndex )
    {
        maStaticDataLists[ liIndex ] = CgsResource::NULLResourcePtr;
    }
}

// WheelList::AddListResource @ 0x8267BFC0
// Assert there is room for another list and for all of the resource's wheels, store
// the resource in the next list slot, register each of its wheels into the slot
// table (entry index = wheel ordinal, list index = this list), and advance the
// counts.
// ARTIST calls the mutable ResourcePtr::operator-> at 0x8267C060 and 0x8267C140.
void WheelList::AddListResource(CgsResource::ResourcePtr<WheelListResource>& lResource)
{
    // X360 @0x8267BFE0: if (miListCount >= 32) fire assert (line 63).
    CGS_ASSERT_STREAM_AT(miListCount < KI_MAX_WHEEL_LISTS, "No space for more wheel lists\n",
                        CGS_ARTIST_WHEEL_LIST_FILE, 63);

    // X360 @0x8267C064: numWheels = *WheelListResource_(a2); if (numWheels + miCount > 256)
    // fire assert (line 64).
    // ARTIST 0x8267C068-0x8267C074 compares the sum as signed.
    CGS_ASSERT_STREAM_AT(static_cast<s32>(lResource->GetNumWheels()) + miCount <= KI_MAX_WHEELS,
                        "Not enough space for that many more wheels\n", CGS_ARTIST_WHEEL_LIST_FILE, 64);

    // X360 @0x8267C0D4: CreateFromHandle(&maStaticDataLists[miListCount], a2 + 0x14) --
    // the inlined form of the public ResourcePtr assignment (a2+0x14 is the handle
    // inside the passed ResourcePtr). Restored as operator= (DWARF shows
    // ResourcePtr::operator=), the faithful source-level write.
    maStaticDataLists[ miListCount ] = lResource;

    // X360 @0x8267C0F8..0x8267C14C: register each wheel of the resource into the next
    // free slots. Per the asm offsets the WHEEL ORDINAL goes into miEntryIndex
    // (*(12*(miCount+86)+a1) == &maSlots[miCount].miEntryIndex, since
    // 12*(miCount+86) = 0x400 + 12*miCount + 8) and the LIST INDEX goes into
    // miListIndex (*(12*miCount + a1 + 0x404) == &maSlots[miCount].miListIndex, since
    // 0x404 = 0x400 + 4). mbBought is left untouched here (only Construct zeroes it).
    for ( u32 liIndex = 0; liIndex < lResource->GetNumWheels(); ++liIndex )
    {
        maSlots[ miCount ].miEntryIndex = liIndex;
        maSlots[ miCount ].miListIndex  = miListCount;
        ++miCount;
    }

    // X360 @0x8267C150: ++miListCount.
    ++miListCount;
}

// WheelListResource::GetNumWheels -- the count word at +0x00 (X360 reads it directly
// inside AddListResource through the truncated accessor BrnResource::WheelListResource_::()).
u32 WheelListResource::GetNumWheels() const
{
    return muNumWheels;
}

// WheelList::GetWheelCount @ WheelList.h:79 (inlined on the console; the count word at
// +0x1000 that GetWheelData/FindWheelIndexFromName bound their loops with).
s32 WheelList::GetWheelCount() const
{
    return miCount;
}

// WheelList::FindWheelIndexFromName @ 0x822CD4D8
// Linear scan of all registered wheels; return the index of the first whose name
// matches lpcName case-insensitively, or -1 if none.
s32 WheelList::FindWheelIndexFromName(const char* lpcName) const
{
    // X360 @0x822CD4F4: loop liIndex 0..miCount (the count at +0x1000). For each,
    // GetWheelData(liIndex) then _stricmp(entry->macName, lpcName) -- the name field
    // sits at +0x08 of the WheelListEntry (asm `addi r3, r3, 8` before the compare).
    // The early `if (miCount <= 0) return -1` is the loop guard.
    for ( s32 liIndex = 0; liIndex < miCount; ++liIndex )
    {
        const WheelListEntry* lpEntry = GetWheelData( liIndex );
        if ( _stricmp( lpEntry->macName, lpcName ) == 0 )
        {
            return liIndex;
        }
    }

    return -1;
}

} // namespace BrnResource

#undef CGS_ARTIST_WHEEL_LIST_FILE
