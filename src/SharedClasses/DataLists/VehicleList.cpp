// VehicleList.cpp
// BrnResource::VehicleList -- Construct / Destruct / AddListResource / GetVehicleData
// (GetVehicleIndex and the three counters are in-class in VehicleList.h),
// plus VehicleListResource::GetEntry.
//
// Reconstructed from the X360 ARTIST build:
//   VehicleList::Construct       @ 0x82677850
//   VehicleList::Destruct        @ 0x82677CC0
//   VehicleList::AddListResource @ 0x8267B158
//   VehicleList::GetVehicleData  @ 0x822187E0
//   VehicleListResource::GetEntry (inlined into GetVehicleData as `*(res+4) + 240*idx`)
//   the KAPC_SPONSOR_CAR dynamic initialiser @ 0x82C60928 (12 CgsIDCompress stores into
//     the zero-initialised table at 0x82FFB290, stride 16)
//
// Direct structural sibling of BrnResource::WheelList; Construct/Destruct/AddListResource
// mirror that TU's shape exactly (re-rolled marching-pointer loops over named members --
// semantic parity). The X360 "return" of each of those is the last assignment result, a
// fastcall register artifact, not a real return value; all three are void.
//
// The X360 inlined BaseResourcePtr::CreateFromHandle(&maStaticDataLists[i], &sentinel) at
// each Construct/Destruct iteration; the DecFIGS DWARF renders the pre-inline call as
// ResourcePtr<VehicleListResource>::operator=(...), i.e. the source was
// `maStaticDataLists[i] = CgsResource::NULLResourcePtr;`. That public assignment is the faithful
// source-level form and the exact observable operation; reconstructed as such.
#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS // ARTIST 0x82210B08 and 0x82678EE0 use the relative ResourcePtr assertion path.
#include "SharedClasses/DataLists/VehicleList.h"
#include "SharedClasses/DataLists/VehicleListEntry.h"   // VehicleListEntry (complete)
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"  // ResourceHandle by value
#include "GameShared/GameClasses/Core/CgsAssert.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"                         // CgsIDCompress
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"            // CGS_FAIL_AT
#include "GameShared/GameClasses/Development/CgsStrStream.h"           // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"             // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/System/CgsHardwareSku.h"              // HardwareSku::GetSku
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
// ARTIST 0x820A7ED0.
#define CGS_ARTIST_VEHICLELIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/DataLists/VehicleList.cpp"

namespace BrnResource
{


// DWARF VehicleList.h:85 `extern SponsorCarSlot[12] KAPC_SPONSOR_CAR`. ARTIST's table at 0x82FFB290
// (stride 16, _cinit slot 0x82CD1CA0) is zero in the image and filled by the start-up initializer
// @0x82C60928: twelve `mCarId = CgsIDCompress("<id>"); mbAvailable = false;` pairs, in this order
// (eleven of the twelve ids also appear in the shipped 430-entry vehicle list; CARBEAGT does not).
// Readers in ARTIST: AddListResource 0x8267B298 (the sponsor test above), Construct 0x82677850 (the inlined
// SetSponserVehicleAvailable scans) and CrashNavSettings::OnInputSponsorProductCode 0x824CD030.
SponsorCarSlot VehicleList::KAPC_SPONSOR_CAR[VehicleList::KI_SPONSOR_CAR_COUNT] =
{
    { CgsIDCompress("PSPBEST"),  false }, { CgsIDCompress("PSPBZ"),   false },
    { CgsIDCompress("PSPCIR"),   false }, { CgsIDCompress("PSPGAS"),  false },
    { CgsIDCompress("PSPT"),     false }, { CgsIDCompress("PSPMETL"), false },
    { CgsIDCompress("PSPTS"),    false }, { CgsIDCompress("PSPWAL"),  false },
    { CgsIDCompress("PSPYODO"),  false }, { CgsIDCompress("PSPMICR"), false },
    { CgsIDCompress("PSPCHRO"),  false }, { CgsIDCompress("CARBEAGT"), false }
};

// VehicleList::SetSponserVehicleAvailable [sic -- DWARF spelling, VehicleList.h:136]
// Mark the sponsor slot whose car id matches as available. The X360 inlines this at each of
// the SKU switch's call sites (stride-16 scan of KAPC_SPONSOR_CAR, `if (slot.mCarId == id)
// slot.mbAvailable = 1;` with NO early-out).
void VehicleList::SetSponserVehicleAvailable(CgsID lCarId)
{
    for ( u32 liIndex = 0; liIndex < KI_SPONSOR_CAR_COUNT; ++liIndex )   // DWARF VehicleList.cpp:189 `uint32_t liIndex`
    {
        if ( KAPC_SPONSOR_CAR[ liIndex ].mCarId == lCarId )
        {
            KAPC_SPONSOR_CAR[ liIndex ].mbAvailable = true;
        }
    }
}

// VehicleList::Construct @ 0x82677850
void VehicleList::Construct()
{
    // X360: 32x reset of each static-data-list ResourcePtr to the invalid handle
    // (marching pointer v2 += 8 dwords == 32-byte ResourcePtr stride).
    for ( s32 liIndex = 0; liIndex < KI_MAX_VEHICLE_LISTS; ++liIndex )
    {
        maStaticDataLists[ liIndex ] = CgsResource::NULLResourcePtr;
    }

    // X360: each slot's bought-flag <- 0, both indices <- -1 (marching pointer v4 walks the
    // 12-byte VehicleSlot stride over 1024 slots).
    for ( s32 liIndex = 0; liIndex < KI_MAX_VEHICLES; ++liIndex )
    {
        maSlots[ liIndex ].miEntryIndex = -1;
        maSlots[ liIndex ].miListIndex  = -1;
        maSlots[ liIndex ].mbBought     = false;
    }

    miCount                  = 0;
    miListCount              = 0;
    miSelectableVehicleCount = 0;
    miSponsorVehicleCount    = 0;

    // ARTIST 0x826778C8-0x82677C94: which sponsor cars the disc's region offers.
    switch ( CgsSystem::HardwareSku::GetSku() )
    {
    case CgsLanguage::E_SKU_US:
        SetSponserVehicleAvailable( CgsIDCompress( "PSPBEST" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPCIR" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPGAS" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPMETL" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPWAL" ) );
        break;

    case CgsLanguage::E_SKU_EURO_1:
        SetSponserVehicleAvailable( CgsIDCompress( "PSPMETL" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPGAS" ) );
        break;

    case CgsLanguage::E_SKU_EURO_2:
        break;

    case CgsLanguage::E_SKU_JAPAN:
        SetSponserVehicleAvailable( CgsIDCompress( "PSPBZ" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPMETL" ) );
        break;

    case CgsLanguage::E_SKU_KOREA:
        break;

    case CgsLanguage::E_SKU_ROA:
        break;

    case CgsLanguage::E_SKU_DEFAULT:
        SetSponserVehicleAvailable( CgsIDCompress( "PSPBEST" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPBZ" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPCIR" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPGAS" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPMETL" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPMICR" ) );
        SetSponserVehicleAvailable( CgsIDCompress( "PSPWAL" ) );
        break;

    default:
        CGS_FAIL_AT( "Unrecognised SKU code", CGS_ARTIST_VEHICLELIST_FILE, 127 );
        break;
    }
}

// VehicleList::Destruct @ 0x82677CC0
void VehicleList::Destruct()
{
    // X360: 32x reset of each static-data-list ResourcePtr to the invalid handle.
    for ( s32 liIndex = 0; liIndex < KI_MAX_VEHICLE_LISTS; ++liIndex )
    {
        maStaticDataLists[ liIndex ] = CgsResource::NULLResourcePtr;
    }
}

// VehicleList::AddListResource @ 0x8267B158 (DWARF VehicleList.cpp:146, local liIndex :156).
// Stores the resource in the next list slot, registers each of its vehicles (mbBought is Construct's) and keeps the
// selectable and sponsor counts.
void VehicleList::AddListResource(CgsResource::ResourcePtr<VehicleListResource>& lResource)
{
    CGS_ASSERT_STREAM_AT(miListCount < KI_MAX_VEHICLE_LISTS, "No space for more vehicle lists\n",
                         CGS_ARTIST_VEHICLELIST_FILE, 148);
    CGS_ASSERT_STREAM_AT(static_cast<s32>(lResource->muNumVehicles) + miCount <= KI_MAX_VEHICLES,
                         "Not enough space for that many more vehicles\n", CGS_ARTIST_VEHICLELIST_FILE, 149);

    maStaticDataLists[ miListCount ] = lResource;

    for ( u32 liIndex = 0; liIndex < lResource->muNumVehicles; ++liIndex )
    {
        maSlots[ miCount ].miEntryIndex = liIndex;
        maSlots[ miCount ].miListIndex  = miListCount;
        ++miCount;

        if ( GetVehicleData( miCount - 1 )->IsSelectable() )
        {
            ++miSelectableVehicleCount;

            if ( IsVehicleSponsorVehicle( GetVehicleData( miCount - 1 )->GetId() ) )
            {
                ++miSponsorVehicleCount;
            }
        }
    }

    ++miListCount;

    if ( ( CgsDev::Message::gxMessageFilterFlags & 1 ) != 0 )
    {
        *CgsDev::Log::gpDebugPrint << "*** VehicleList *** Count=" << miCount
                                   << "; SelectableCount=" << miSelectableVehicleCount
                                   << "; SponsorCount=" << miSponsorVehicleCount << " ***\n";
    }
}

// VehicleList::GetVehicleData(s32) @ 0x822187E0
// Bounds-assert the vehicle index against miCount, then resolve the record: the slot names
// which loaded list owns the vehicle (miListIndex) and its ordinal within that list's
// resource (miEntryIndex); instance that list's resource and return its entry.
const VehicleListEntry* VehicleList::GetVehicleData(s32 liIndex) const
{
    CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < miCount, "Index out of range\n",
                         "..\\..\\..\\SharedClasses\\DataLists/VehicleList.h", 191);
    return &maStaticDataLists[maSlots[liIndex].miListIndex]->mpEntries[maSlots[liIndex].miEntryIndex];
}

} // namespace BrnResource

#undef CGS_ARTIST_VEHICLELIST_FILE
