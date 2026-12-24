// SharedClasses/Trigger/BrnKillzone.cpp
//
// [gateui] NEW TU, 2026-08-20. One body: `BrnTrigger::Killzone::GetTrigger`.
//
// WHY IT EXISTS AS A .cpp RATHER THAN A HEADER INLINE: the accessor returns a
// `const GenericRegion*` out of the killzone's pointer table, and BrnKillzone.h
// deliberately only FORWARD-DECLARES GenericRegion (its own banner says
// "body needs complete GenericRegion -> declaration only"). Reading the element is
// fine with an incomplete type, so this could have been inlined by including
// BrnGenericRegion.h from BrnKillzone.h -- that is not done, to keep the header's
// include graph (which BrnTriggerData.h and the whole trigger family sit on)
// untouched.
//
// LINK EVIDENCE: `?GetTrigger@Killzone@BrnTrigger@@QEBAPEBUGenericRegion@2@H@Z`
// is a measured UNDEF external in BrnTriggerQueryManager.obj, and it is one of the
// thirteen unresolved externals build_game_exe.bat:2369-2375 lists as the reason
// that TU is not mounted.
//
// SHAPE: DWARF references/DecFIGS/dwarfdump/SharedClasses/Trigger/BrnKillzone.h:33
//   `const GenericRegion * GetTrigger(int32_t) const;`
// -- reproduced verbatim by the committed declaration.
//
// NO ASSERT IS ADDED. The accessor is header-inlined on the console (there is no
// `Killzone::GetTrigger` entry in progress/identity.json), so no assert text or
// line number is recoverable, and its bodied sibling GetRegionId() in the same
// header carries none either. Inventing one would be a fabrication.

#include "SharedClasses/Trigger/BrnKillzone.h"
#include "SharedClasses/Trigger/BrnGenericRegion.h"   // completes the returned type
#include "rw/core/base/endianswap.h"
#include "rw/core/base/rwptr/ptrnative.h"

namespace BrnTrigger
{

const GenericRegion*
Killzone::GetTrigger( int32_t liIndex ) const
{
    return mppTriggers[liIndex];
}

// DWARF cpp:68. ARTIST inlines both fix-ups into TriggerData::FixDown (0x8267F800) and TriggerData::FixUp (0x8267FC08).
void
Killzone::FixDown( void* lpBaseData )
{
    int32_t liTriggerIndex;
    int32_t liRegionIdIndex;

    for ( liTriggerIndex = 0; liTriggerIndex < miTriggerCount; ++liTriggerIndex )
    {
        mppTriggers[liTriggerIndex] = rw::RwPtrSubtractBasePtr( mppTriggers[liTriggerIndex], lpBaseData );
    }

    // The id swaps are empty on the console (PS3 :79 still counts them).
    for ( liRegionIdIndex = 0; liRegionIdIndex < miRegionIdCount; ++liRegionIdIndex )
    {
    }

    mppTriggers = rw::RwPtrSubtractBasePtr( mppTriggers, lpBaseData );
    mpRegionIds = rw::RwPtrSubtractBasePtr( mpRegionIds, lpBaseData );
}

// DWARF cpp:105.
void
Killzone::FixUp( void* lpBaseData )
{
    int32_t liTriggerIndex;
    int32_t liRegionIdIndex;

    rw::EndianSwap( mppTriggers );
    rw::EndianSwap( miTriggerCount );
    rw::EndianSwap( mpRegionIds );
    rw::EndianSwap( miRegionIdCount );

    mppTriggers = rw::RwPtrAddBasePtr( mppTriggers, lpBaseData );
    mpRegionIds = rw::RwPtrAddBasePtr( mpRegionIds, lpBaseData );

    for ( liTriggerIndex = 0; liTriggerIndex < miTriggerCount; ++liTriggerIndex )
    {
        rw::EndianSwap( mppTriggers[liTriggerIndex] );
        mppTriggers[liTriggerIndex] = rw::RwPtrAddBasePtr( mppTriggers[liTriggerIndex], lpBaseData );
    }

    // The id swaps are empty on the console (PS3 :125 still counts them).
    for ( liRegionIdIndex = 0; liRegionIdIndex < miRegionIdCount; ++liRegionIdIndex )
    {
        rw::EndianSwap( mpRegionIds[liRegionIdIndex] );
    }
}

} // namespace BrnTrigger
