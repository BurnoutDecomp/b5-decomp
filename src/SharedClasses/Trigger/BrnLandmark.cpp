// BrnLandmark.cpp -- DWARF home of the landmark and starting-grid fix-ups (cpp:46 / :67 / :89 / :116).
//
// ARTIST inlines all of them into TriggerData::FixDown (0x8267F800) and TriggerData::FixUp (0x8267FC08); only the rebase of
// mpaStartingGrids is left there, because the grids' field swaps are empty on the console. DWARF's shared-class unit lists rw::EndianSwap for a StartingGrid
// pointer and for a Vector3, which are the swaps below.

#include "SharedClasses/Trigger/BrnLandmark.h"
#include "rw/core/base/endianswap.h"   // rw::EndianSwap
#include "rw/core/base/rwptr/ptrnative.h"

namespace BrnTrigger
{
    // DWARF cpp:46.
    void StartingGrid::FixDown()
    {
        int32_t liPositionIndex;

        for ( liPositionIndex = 0; liPositionIndex < KI_STARTING_POINT_COUNT; ++liPositionIndex )
        {
            rw::EndianSwap( maStartingPositions[liPositionIndex] );
            rw::EndianSwap( maStartingDirections[liPositionIndex] );
        }
    }

    // DWARF cpp:67.
    void StartingGrid::FixUp()
    {
        int32_t liPositionIndex;

        for ( liPositionIndex = 0; liPositionIndex < KI_STARTING_POINT_COUNT; ++liPositionIndex )
        {
            rw::EndianSwap( maStartingPositions[liPositionIndex] );
            rw::EndianSwap( maStartingDirections[liPositionIndex] );
        }
    }

    // DWARF cpp:89.
    void Landmark::FixDown( void* lpBaseData )
    {
        int32_t liStartingGridIndex;

        for ( liStartingGridIndex = 0; liStartingGridIndex < miStartingGridCount; ++liStartingGridIndex )
        {
            mpaStartingGrids[liStartingGridIndex].FixDown();
        }

        mpaStartingGrids = rw::RwPtrSubtractBasePtr( mpaStartingGrids, lpBaseData );
        rw::EndianSwap( mpaStartingGrids );
    }

    // DWARF cpp:116.
    void Landmark::FixUp( void* lpBaseData )
    {
        int32_t liStartingGridIndex;

        rw::EndianSwap( mpaStartingGrids );

        mpaStartingGrids = rw::RwPtrAddBasePtr( mpaStartingGrids, lpBaseData );

        for ( liStartingGridIndex = 0; liStartingGridIndex < miStartingGridCount; ++liStartingGridIndex )
        {
            mpaStartingGrids[liStartingGridIndex].FixUp();
        }
    }
}
