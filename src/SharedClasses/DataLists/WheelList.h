#ifndef SHAREDCLASSES_DATALISTS_WHEELLIST_H
#define SHAREDCLASSES_DATALISTS_WHEELLIST_H

// WheelList.h
// BrnResource::WheelList -- the runtime aggregation of loaded wheel-list resources
// plus the per-wheel "slot" table the profile uses to track which wheels exist and
// whether their content has been bought. Direct structural sibling of
// BrnResource::ChallengeList (same maStaticDataLists[]/maSlots[]/miCount/miListCount
// shape, same Construct/Destruct/AddListResource trio).
//
// Shape recovered from the DecFIGS DWARF (SharedClasses/DataLists/WheelList.h);
// behaviour of the three reconstructed methods (Construct/Destruct/AddListResource)
// verified against the X360 pseudocode/asm
//   Construct        @ 0x82677DB8  (executed in the boot trace)
//   Destruct         @ 0x82677E30
//   AddListResource  @ 0x8267BFC0
// Every other method is declared-only and lands in its own TU.

#include "types.hpp"                                                        // s32, bool widths
#include "BrnCommonTypes.h"                                                 // CgsID (typedef u64)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"          // CgsResource::ResourcePtr<T>, BaseResourcePtr, ResourceHandle
#include "GameShared/GameClasses/Development/CgsStrStream.h"

namespace BrnResource
{

// DecFIGS WheelListResourceType.h:43-48. ARTIST 0x822CD4AC reads mpEntries at +0x04.
struct WheelListEntry;

class WheelListResource
{
public:
    u32 GetNumWheels() const;   // X360: *BrnResource::WheelListResource_::(a2) -- count @+0x00

    u32 muNumWheels;       // +0x00  wheel count
    WheelListEntry* mpEntries; // +0x04, DecFIGS WheelListResourceType.h:47
    u64 mu16BytePad;       // +0x08
};
CGS_STATIC_ASSERT(offsetof(WheelListResource, mpEntries) == 4, "ARTIST wheel resource entry slot");
CGS_STATIC_ASSERT(sizeof(WheelListResource) == 16, "ARTIST wheel resource header");

// WheelListEntry -- one wheel record inside a WheelListResource. Owned here in the
// DataLists family (no other TU defines it). sizeof == 72 (0x48) is X360-proven by
// the GetWheelData @ 0x822CD3E8 stride (`base + 72*index`); the name C-string at
// +0x08 is proven by FindWheelIndexFromName @ 0x822CD4D8 (`stricmp(entry+8, name)`).
// FLAG: only the +0x08 name field and the 72-byte footprint are attested by the asm
// in this group's TUs. The leading 8 bytes (modeled as the wheel's CgsID hash, the
// canonical first member of these *Entry records -- cf. ChallengeListEntry) and the
// trailing bytes after the name are HONEST opaque padding sized to the proven 72-byte
// record; replace with the fully-decoded members when a WheelListEntry-detail TU lands.
struct WheelListEntry
{
    const char* GetWheelName() const { return macName; }   // DWARF WheelListEntry.h:113, in the call list of OnChangeCarSelection 0x82376F80
    CgsID GetId() const { return mID; }   // DWARF WheelListEntry.h, inlined at 0x822FE990 (PS3 h:107)

    CgsID mID;                  // +0x00  wheel id/hash (modeled; sibling-pattern)
    char  macName[72 - 8];      // +0x08  name C-string (stricmp target); fills to sizeof 72
};

// WheelList.h:45 -- one per-wheel runtime slot. POD; DWARF offsets:
// mbBought @+0, miListIndex @+4, miEntryIndex @+8. Namespace-scope sibling of
// WheelList (DWARF qualifies it BrnResource::WheelSlot, not nested), exactly like
// ChallengeSlot.
struct WheelSlot
{
    bool mbBought;       // :47  @+0
    s32  miListIndex;    // :48  @+4
    s32  miEntryIndex;   // :49  @+8
};

// WheelList.h:61
class WheelList
{
public:
    static const s32 KI_MAX_WHEEL_LISTS = 32;  // :66
    static const s32 KI_MAX_WHEELS      = 256; // :67

    void Construct();   // :70  RECONSTRUCTED @0x82677DB8
    void Destruct();    // :73  RECONSTRUCTED @0x82677E30

    // :76  RECONSTRUCTED @0x8267BFC0
    void AddListResource(CgsResource::ResourcePtr<WheelListResource>& lrResource);

    // ---- declared-only (each reconstructed in its own TU) ----
    s32                    GetWheelCount() const;                       // :79
    const WheelListEntry*  GetWheelData(s32 liIndex) const;            // :82
    const WheelListEntry*  GetWheelData(CgsID lID) const;             // :85
    s32                    GetWheelIndex(CgsID lID) const;            // :88
    s32                    FindWheelIndexFromName(const char* lpcName) const; // :91
    bool                   IsWheelContentBought(s32 liIndex) const;    // :94
    bool                   IsWheelContentBought(CgsID lID) const;     // :97
    void                   SetWheelContentBought(s32 liIndex, bool lbBought); // :100
    void                   SetWheelContentBought(CgsID lID, bool lbBought);   // :103

private:
    // ---- layout (DWARF offsets, proven by X360 pseudocode) ----
    CgsResource::ResourcePtr<WheelListResource> maStaticDataLists[KI_MAX_WHEEL_LISTS]; // :106  @+0x000 (32-byte stride -> 0x400 total)
    WheelSlot                                   maSlots[KI_MAX_WHEELS];                 // :107  @+0x400 (12-byte stride)
    s32                                         miCount;                                // :108  @+0x1000 total wheels registered
    s32                                         miListCount;                            // :109  @+0x1004 num lists added (<= KI_MAX_WHEEL_LISTS)
};

// DecFIGS WheelList.h:141. ARTIST 0x822CD480 streams the diagnostic and caller 0x822CD504 branches here.
inline const WheelListEntry* WheelList::GetWheelData(s32 liIndex) const
{
    CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < miCount, "Index out of range\n",
        "..\\..\\..\\SharedClasses\\Datalists/WheelList.h", 141);
    return &maStaticDataLists[maSlots[liIndex].miListIndex]->mpEntries[maSlots[liIndex].miEntryIndex];
}

} // namespace BrnResource


namespace BrnResource {
// WheelList::GetWheelCount @ WheelList.h:79 (inlined on the console; the count word at
// +0x1000 that GetWheelData/FindWheelIndexFromName bound their loops with).
inline s32 WheelList::GetWheelCount() const
{
    return miCount;
}
}

#endif // SHAREDCLASSES_DATALISTS_WHEELLIST_H
