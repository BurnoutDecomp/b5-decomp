// BrnSignatureStunt.cpp -- DWARF home of the signature stunt fix-ups (cpp:47 / :76). ARTIST inlines both into
// TriggerData::FixDown (0x8267F800) and TriggerData::FixUp (0x8267FC08).

#include "SharedClasses/Trigger/BrnSignatureStunt.h"
#include "SharedClasses/Trigger/BrnGenericRegion.h"
#include "rw/core/base/endianswap.h"
#include "rw/core/base/rwptr/ptrnative.h"

namespace BrnTrigger
{
    // DWARF cpp:47.
    void SignatureStunt::FixDown( void* lpBaseData )
    {
        int32_t liStuntElementIndex;

        for ( liStuntElementIndex = 0; liStuntElementIndex < miStuntElementCount; ++liStuntElementIndex )
        {
            mppStuntElements[liStuntElementIndex] = rw::RwPtrSubtractBasePtr( mppStuntElements[liStuntElementIndex], lpBaseData );
        }

        mppStuntElements = rw::RwPtrSubtractBasePtr( mppStuntElements, lpBaseData );
    }

    // DWARF cpp:76.
    void SignatureStunt::FixUp( void* lpBaseData )
    {
        int32_t liStuntIndex;

        rw::EndianSwap( mId );
        rw::EndianSwap( miCamera );
        rw::EndianSwap( mppStuntElements );
        rw::EndianSwap( miStuntElementCount );
        mppStuntElements = rw::RwPtrAddBasePtr( mppStuntElements, lpBaseData );

        for ( liStuntIndex = 0; liStuntIndex < miStuntElementCount; ++liStuntIndex )
        {
            rw::EndianSwap( mppStuntElements[liStuntIndex] );
            mppStuntElements[liStuntIndex] = rw::RwPtrAddBasePtr( mppStuntElements[liStuntIndex], lpBaseData );
        }
    }
}
