#include "GameShared/GameClasses/SceneManager/Zones/ZoneList.h"
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr

// CgsSceneManager::ZoneList relocation helpers, reconstructed from BURNOUT_X360_ARTIST.XEX.
// This TU homes the two pointer-(de)relocation functions:
//
//   ZoneList::FixUp   @ 0x828D05B8  -- serialise-IN  (base-relative -> absolute)
//   ZoneList::FixDown @ 0x828D0640  -- serialise-OUT (absolute -> base-relative)
//
// X360 store-for-store notes:
//   - The four stored pointers (mpPoints @+0, mpZones @+4, mpuZonePointStarts @+8,
//     mpiZonePointCounts @+0xC) are each adjusted by the load base; muTotalZones (@+0x10)
//     is the embedded-Zone loop count and is NOT relocated.
//   - FixUp adds the base to the four pointers FIRST, then walks the (now absolute) zone
//     array and calls Zone::FixUp(base) on each (stride 0x30 == sizeof(Zone)).
//   - FixDown walks the zone array FIRST (while mpZones is still absolute), calling
//     Zone::FixDown(base) on each, THEN subtracts the base from the four pointers.
//   - All adjustments are 32-bit add/subf of the byte base address: DWARF's
//     rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr (the _compile call lists of CgsSceneManagerUnity
//     instantiate them for Vector2, Zone, uint32_t and int16_t).
//   - DWARF ZoneList.cpp:59 / :110 give each body two locals, luZoneIndex and luPointIndex.

namespace CgsSceneManager
{
    // X360 0x828D05B8.
    void ZoneList::FixUp(void* lpBaseAddress)
    {
        // DWARF ZoneList.cpp:61 / :62.
        u32 luZoneIndex;
        u32 luPointIndex;

        // Add the base to each stored pointer (serialise-in: file-relative -> absolute).
        mpPoints = rw::RwPtrAddBasePtr(mpPoints, lpBaseAddress);

        // PS3 keeps this per-point loop (line 75, `mtctr ; bdnz` at 0xC4D9A0) with nothing left in its body.
        for (luPointIndex = 0; luPointIndex < muTotalPoints; ++luPointIndex)
        {
        }

        mpZones = rw::RwPtrAddBasePtr(mpZones, lpBaseAddress);
        mpuZonePointStarts = rw::RwPtrAddBasePtr(mpuZonePointStarts, lpBaseAddress);
        mpiZonePointCounts = rw::RwPtrAddBasePtr(mpiZonePointCounts, lpBaseAddress);

        // Fix up every embedded zone (mpZones is now absolute).
        for (luZoneIndex = 0; luZoneIndex < muTotalZones; ++luZoneIndex)
        {
            mpZones[luZoneIndex].FixUp(lpBaseAddress);
        }
    }

    // X360 0x828D0640.
    void ZoneList::FixDown(void* lpBaseAddress)
    {
        // DWARF ZoneList.cpp:112 / :113: luZoneIndex and luPointIndex. There is no zero-count guard in ARTIST (the loop's own first
        // test is the `cmplwi 0 ; ble` at 0x828D065C) and the index is cleared before it (0x828D0654).
        u32 luZoneIndex;
        u32 luPointIndex;

        // Fix down every embedded zone first (mpZones is still absolute here).
        for (luZoneIndex = 0; luZoneIndex < muTotalZones; ++luZoneIndex)
        {
            mpZones[luZoneIndex].FixDown(lpBaseAddress);
        }

        // Subtract the base from each stored pointer (serialise-out: absolute -> file-relative).
        mpZones = rw::RwPtrSubtractBasePtr(mpZones, lpBaseAddress);
        mpuZonePointStarts = rw::RwPtrSubtractBasePtr(mpuZonePointStarts, lpBaseAddress);
        mpiZonePointCounts = rw::RwPtrSubtractBasePtr(mpiZonePointCounts, lpBaseAddress);

        // PS3 keeps this per-point loop (line 134, `mtctr ; bdnz` at 0xCA6788) with nothing left in its body.
        for (luPointIndex = 0; luPointIndex < muTotalPoints; ++luPointIndex)
        {
        }

        mpPoints = rw::RwPtrSubtractBasePtr(mpPoints, lpBaseAddress);
    }
}
