// PlayerCarColours.cpp -- DWARF home of the car-colour palette fix-ups (cpp:52 / :85). ARTIST inlines both into
// PlayerCarColoursResourceType::FixUp (0x8267E058), FixDown (0x8267E090) and Serialise (0x8267DF80).

#include "SharedClasses/Graphics/BrnGlobalColourPalette.h"
#include "rw/core/base/rwptr/ptrnative.h"

namespace BrnWorld
{
    // DWARF cpp:52.
    void GlobalColourPalette::FixUp( void* lpBaseAddress )
    {
        for ( uint32_t luIndex = 0; luIndex < E_NUM_PALETTES; ++luIndex )
        {
            maPalettes[luIndex].mpPaintColours = rw::RwPtrAddBasePtr( maPalettes[luIndex].mpPaintColours, lpBaseAddress );
            maPalettes[luIndex].mpPearlColours = rw::RwPtrAddBasePtr( maPalettes[luIndex].mpPearlColours, lpBaseAddress );

            // The colour swaps are empty on the console (PS3 :68 still counts them).
            for ( int32_t luPointIndex = 0; luPointIndex < maPalettes[luIndex].miNumColours; ++luPointIndex )
            {
            }
        }
    }

    // DWARF cpp:85.
    void GlobalColourPalette::FixDown( void* lpBaseAddress )
    {
        for ( uint32_t luIndex = 0; luIndex < E_NUM_PALETTES; ++luIndex )
        {
            for ( int32_t luPointIndex = 0; luPointIndex < maPalettes[luIndex].miNumColours; ++luPointIndex )
            {
            }

            maPalettes[luIndex].mpPaintColours = rw::RwPtrSubtractBasePtr( maPalettes[luIndex].mpPaintColours, lpBaseAddress );
            maPalettes[luIndex].mpPearlColours = rw::RwPtrSubtractBasePtr( maPalettes[luIndex].mpPearlColours, lpBaseAddress );
        }
    }
}
