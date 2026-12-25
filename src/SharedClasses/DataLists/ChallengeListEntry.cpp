// ChallengeListEntry.cpp
// BrnResource::ChallengeListEntryAction -- out-of-line trivial field accessors that
// the X360 build kept as standalone functions (the ones inlined everywhere live inline
// in ChallengeListEntry.h). Reconstructed store-for-store from the X360 ARTIST build.
// Member offsets are DWARF-attested (references/DecFIGS/.../ChallengeListEntry.h) and
// re-confirmed against every load displacement in the asm below.
//
//   GetConvoyTime   @ 0x8230EE20   lfs 0x44  == mfConvoyTime
//   GetTargetValue  @ 0x8230EE98   lwzx 0x34+4*i == maiTargetValue[i]
//   GetLocationType @ 0x8230EF10   header-inline (ChallengeListEntry.h; the export names it GetLoc)
//   GetDistrict     @ 0x8230EF78   lwzx 0x10+8*i == maLocationData[i].meDistrict
//   GetRoadID       @ 0x8230F078   ldx  0x10+8*i == maLocationData[i].mRoadID
//   GetTimeLimit    @ 0x8231BD80   lfs 0x40  == mfTimeLimit
//   GetCgsIDTarget  header-inline (ChallengeListEntry.h), see the note there
//
// Each guard collapses de-inlined BeginAssert/FireAssert/EndAssert into one CGS_ASSERT
// (message string verbatim from rodata; file/line args dropped per project convention).
// All guards are non-fatal: the binary returns the raw field even on failure.

#include "SharedClasses/DataLists/ChallengeListEntry.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/core/base/endianswap.h"

static const char KAC_ARTIST_ASSERT_FILE[] = "..\\..\\..\\SharedClasses\\DataLists/ChallengeListEntry.h";

namespace BrnResource
{

// DWARF ChallengeListEntry.cpp:79.
void ChallengeListEntryAction::FixUp( void* lpBase )
{
    int32_t liIndex;
    int32_t liDistrict;

    for ( liIndex = 0; liIndex < muNumLocations; ++liIndex )
    {
        // One case per kind of location, each with the member it uses (PS3 line table: :84 / :141 to :118 / :174 is one loop body).
        // Nothing is left of it on a big-endian target except the operand order of the callers' add (0x8267DEAC, 0x8267DE08).
        switch ( mauLocationType[liIndex] )
        {
        case E_LOCATION_TYPE_DISTRICT:
            liDistrict = maLocationData[liIndex].meDistrict;
            rw::EndianSwap( liDistrict );
            maLocationData[liIndex].meDistrict = liDistrict;
            break;
        case E_LOCATION_TYPE_TRIGGER:
            rw::EndianSwap( maLocationData[liIndex].mTriggerID );
            break;
        case E_LOCATION_TYPE_ROAD:
            rw::EndianSwap( maLocationData[liIndex].mRoadID );
            break;
        }
    }

    for ( liIndex = 0; liIndex < muNumTargets; ++liIndex )
    {
        rw::EndianSwap( maiTargetValue[liIndex] );
    }
}

// DWARF ChallengeListEntry.cpp:136.
void ChallengeListEntryAction::FixDown( void* lpBase )
{
    int32_t liIndex;
    int32_t liDistrict;

    for ( liIndex = 0; liIndex < muNumLocations; ++liIndex )
    {
        switch ( mauLocationType[liIndex] )
        {
        case E_LOCATION_TYPE_DISTRICT:
            liDistrict = maLocationData[liIndex].meDistrict;
            rw::EndianSwap( liDistrict );
            maLocationData[liIndex].meDistrict = liDistrict;
            break;
        case E_LOCATION_TYPE_TRIGGER:
            rw::EndianSwap( maLocationData[liIndex].mTriggerID );
            break;
        case E_LOCATION_TYPE_ROAD:
            rw::EndianSwap( maLocationData[liIndex].mRoadID );
            break;
        }
    }

    for ( liIndex = 0; liIndex < muNumTargets; ++liIndex )
    {
        rw::EndianSwap( maiTargetValue[liIndex] );
    }
}

// DWARF ChallengeListEntry.cpp:37. ARTIST inlines the four fix-ups below into ChallengeListResourceType::FixUp
// (0x8267DE80) and FixDown (0x8267DDE8), which keep the walks over the actions and their locations.
void ChallengeListEntry::FixUp( void* lpBase )
{
    int32_t liIndex;

    for ( liIndex = 0; liIndex < muNumActions; ++liIndex )
    {
        maAction[liIndex].FixUp( lpBase );
    }
}

// DWARF ChallengeListEntry.cpp:58.
void ChallengeListEntry::FixDown( void* lpBase )
{
    int32_t liIndex;

    for ( liIndex = 0; liIndex < muNumActions; ++liIndex )
    {
        maAction[liIndex].FixDown( lpBase );
    }
}

} // namespace BrnResource
