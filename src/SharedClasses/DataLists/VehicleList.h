#ifndef SHAREDCLASSES_DATALISTS_VEHICLELIST_H
#define SHAREDCLASSES_DATALISTS_VEHICLELIST_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "BrnCommonTypes.h"                                          // CgsID
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"   // CgsResource::ResourcePtr<T>
#include "SharedClasses/DataLists/VehicleListEntry.h"                 // VehicleListEntry::GetId (GetVehicleIndex)

// ============================================================================
// BrnResource::VehicleList -- the runtime aggregation of loaded vehicle-list
// resources plus the per-vehicle "slot" table that maps a global vehicle index
// onto (which loaded list, which entry inside it) and tracks whether the car's
// content has been bought. Direct structural sibling of BrnResource::WheelList
// and BrnResource::ChallengeList (same maStaticDataLists[]/maSlots[]/miCount/
// miListCount shape, same Construct/Destruct/AddListResource trio).
//
// GROWN 2026-07-31 from the earlier two-accessor minimal slice into the real
// class. Shape is the DecFIGS DWARF (SharedClasses/DataLists/VehicleList.h:76),
// and every offset it implies is independently confirmed by the X360 asm:
//   GetVehicleData @0x822187E0
//       `lwz r11, 0x404(this + 12*i)`      -> maSlots[i].miListIndex  @ 0x400+12i+4
//       `slwi r11,r11,5; add r3,r11,this`  -> maStaticDataLists[]     @ 0x000, stride 32
//       `lwz r10, 4(resource)`             -> VehicleListResource::entry-array slot @+4
//       `lwzx r11, 12*(i+0x56), this`      -> maSlots[i].miEntryIndex @ 0x400+12i+8
//       `mulli r11,r11,0xF0`               -> sizeof(VehicleListEntry) == 240
//   GetVehicleIndex @0x822188C8            -> the loop bound is read at +0x3400 == miCount
//   Construct @0x82677850                  -> 32 ResourcePtr resets (stride 32) then
//                                             1024 slot resets (stride 12) then FOUR
//                                             counters at +0x3400/04/08/0C
//   AddListResource @0x8267B158            -> `>= 32` list guard @+0x3404, `> 1024`
//                                             vehicle guard @+0x3400
// so maStaticDataLists[32] @0x000, maSlots[1024] @0x400, the four counters @0x3400.
// ============================================================================

namespace BrnResource
{
struct VehicleListEntry;   // SharedClasses/DataLists/VehicleListEntry.h (full home)

// The SERIALISED vehicle-list resource (CgsResource type 65541), i.e. the payload of
// VEHICLELIST.BUNDLE's `B5VehicleList` resource. Single home; VehicleListResourceType.cpp
// includes this header rather than re-declaring the record.
//
// LAYOUT (X360-proven + measured against the shipped bundle):
//   +0x00 u32 muNumVehicles   -- GetSerialisedResourceDescriptor @0x8267B540 multiplies it
//                                by 240 and adds the 16-byte header; AddListResource reads it
//   +0x04 u32 muEntriesOffset -- the entry-array base, stored in a THIRTY-TWO-BIT slot and
//                                rebased by VehicleListResourceType::FixUp (+= load base).
//                                Kept a u32 + PointerFromU32 deliberately: the shipped
//                                payload really is 4 bytes wide here (16-byte header +
//                                240*430 == 103216 == the measured payload size exactly),
//                                so widening it to a host pointer would desynchronise the
//                                struct from the data. Safe because the GameData root is
//                                carved below 4 GB (BrnGameDataModule Construct logs it).
//   +0x08 u64 -- the 16-byte header's tail padding.
class VehicleListResource
{
public:
    u32               muNumVehicles;   // +0x00 (DWARF VehicleListResourceType.h:46)
    VehicleListEntry* mpEntries;       // +0x04 (:47), an offset until FixUp
    u64               muHeaderPad;        // +0x08  (the header is 16 bytes)
};

// VehicleList.h:45 (DWARF) -- one per-vehicle runtime slot. Namespace-scope sibling of
// VehicleList (the DWARF qualifies it BrnResource::VehicleSlot, not nested), exactly like
// WheelSlot/ChallengeSlot.
struct VehicleSlot
{
    bool mbBought;       // :47  @+0
    s32  miListIndex;    // :48  @+4
    s32  miEntryIndex;   // :49  @+8
};

// VehicleList.h:61 (DWARF) -- one entry of the sponsor/bonus-car table.
struct SponsorCarSlot
{
    CgsID mCarId;        // :63
    bool  mbAvailable;   // :64
};

// VehicleList.h:76 (DWARF)
// CLASS KEY: `struct`, matching the ten forward declarations across the tree
// (BrnGameStateModule.h, BrnCarSelectManager.h, BrnRaceCarEntityModule.h, ...).
// MSVC mangles the key, so a `class` definition against `struct` declarations makes
// two TUs emit different symbols for the same function -- it surfaced as an LNK2019
// on RaceCarStreamer::Prepare/GetVehicleList the moment two such TUs cross-called.
struct VehicleList
{
public:
    static const s32 KI_MAX_VEHICLE_LISTS = 32;    // :81
    static const s32 KI_MAX_VEHICLES      = 1024;  // :82
    static const u32 KI_SPONSOR_CAR_COUNT = 12;    // :84
    static SponsorCarSlot KAPC_SPONSOR_CAR[KI_SPONSOR_CAR_COUNT];   // :85

    void Construct();   // :88  RECONSTRUCTED @0x82677850
    void Destruct();    // :91  RECONSTRUCTED @0x82677CC0

    // :94  RECONSTRUCTED @0x8267B158
    void AddListResource(CgsResource::ResourcePtr<VehicleListResource>& lrResource);

    // DWARF h:97 / :100 / :103, in-class: ARTIST has no copy of any of the three and reads the
    // count word in line (DerivedCarArray::ConstructColourLiveryList 0x823750F8 `lwz 0x3400`).
    s32 GetVehicleCount() const { return miCount; }
    s32 GetSelectableVehicleCount() const { return miSelectableVehicleCount; }
    s32 GetSponsorVehicleCount() const { return miSponsorVehicleCount; }
    const VehicleListEntry* GetVehicleData(s32 liIndex) const;   // :106 RECONSTRUCTED @0x822187E0
    // DWARF h:112, header-inline (PS3 VehicleList.h:231..233): CrashNavSettings::OnInputSponsorProductCode expands the scan
    // (0x824CD470..0x824CD4C0); 0x822188C8 is the COMDAT copy. The bound is re-read at +0x3400 every pass.
    s32 GetVehicleIndex(CgsID lId) const
    {
        for ( s32 liIndex = 0; liIndex < GetVehicleCount(); ++liIndex )
        {
            if ( GetVehicleData( liIndex )->GetId() == lId )
            {
                return liIndex;
            }
        }

        return -1;
    }

    // ---- declared-only (each reconstructed in its own TU) ----
    // DWARF h:109, header-inline: CarSelectManager::SaveChosenLiveryForCar 0x82379F3C..50 inlines it
    // (GetVehicleIndex, < 0 -> NULL, the out-of-line int overload); 0x82233A28 is a COMDAT copy.
    const VehicleListEntry* GetVehicleData(CgsID lID) const
    {
        const s32 liIndex = GetVehicleIndex(lID);
        if (liIndex >= 0)
        {
            return GetVehicleData(liIndex);
        }
        return 0;
    }
    // DWARF h:115, header-inline: FindVehicleTypeAttribKey_EXPENSIVE 0x8273F10C..0x8273F11C.
    bool IsVehicleInList(CgsID lID) const { return GetVehicleIndex(lID) >= 0; }
    bool IsVehicleSponsorVehicle(CgsID lID) const;             // :119
    bool IsVehicleContentBought(s32 liIndex) const;            // :122
    bool IsVehicleContentBought(CgsID lID) const;              // :125
    void SetVehicleContentBought(s32 liIndex, bool lbBought);  // :128
    void SetVehicleContentBought(CgsID lID, bool lbBought);    // :131

private:
    void SetSponserVehicleAvailable(CgsID lCarId);   // :136 [sic -- DWARF spelling]

    // ---- layout (DWARF offsets, every one confirmed by the X360 asm above) ----
    CgsResource::ResourcePtr<VehicleListResource> maStaticDataLists[KI_MAX_VEHICLE_LISTS]; // :138 @+0x0000
    VehicleSlot                                   maSlots[KI_MAX_VEHICLES];                // :139 @+0x0400
    s32                                           miCount;                                 // :140 @+0x3400
    s32                                           miListCount;                             // :141 @+0x3404
    s32                                           miSelectableVehicleCount;                // :144 @+0x3408
    s32                                           miSponsorVehicleCount;                   // :147 @+0x340C
};

// VehicleList.h:259 (DWARF, local liIndex), as inlined at ARTIST 0x8267B358-0x8267B388.
inline bool VehicleList::IsVehicleSponsorVehicle(CgsID lID) const
{
    for (u32 liIndex = 0; liIndex < KI_SPONSOR_CAR_COUNT; ++liIndex)
    {
        if (lID == KAPC_SPONSOR_CAR[liIndex].mCarId)
        {
            return true;
        }
    }

    return false;
}
}

namespace BrnResource {
// VehicleList::GetVehicleData(s32) @ 0x822187E0
// Bounds-assert the vehicle index against miCount, then resolve the record: the slot names
// which loaded list owns the vehicle (miListIndex) and its ordinal within that list's
// resource (miEntryIndex); instance that list's resource and return its entry.
inline const VehicleListEntry* VehicleList::GetVehicleData(s32 liIndex) const
{
    CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < miCount, "Index out of range\n",
                         "..\\..\\..\\SharedClasses\\DataLists/VehicleList.h", 191);
    return &maStaticDataLists[maSlots[liIndex].miListIndex]->mpEntries[maSlots[liIndex].miEntryIndex];
}
}

#endif // SHAREDCLASSES_DATALISTS_VEHICLELIST_H
