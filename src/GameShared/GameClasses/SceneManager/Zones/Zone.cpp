#include "GameShared/GameClasses/SceneManager/Zones/Zone.h"
#define CGS_ARTIST_ZONE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\Zones/Zone.cpp"
// CgsSceneManager::Zone / Neighbour out-of-line member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU homes the X360-emitted functions:
//
//   Neighbour::GetZone() const                 @ 0x828AC430 -> mpZone (Neighbour +0)
//   Neighbour::IsFlagSet(eNeighbourFlags) const @ 0x828AC438 -> flag == (muFlags & flag)
//   Neighbour::FixUp(void*)                    (X360 inlines it; DecFIGS PS3 @ 0xC4D7DC, home Zone.cpp)
//   Zone::FixUp(void*)                         @ 0x828CBA20 -> rebase the zone's pointers up by
//                                                              lpBaseAddress (serialise-in fixup)
//   Zone::FixDown(void*)                       @ 0x828CBAE8 -> rebase the zone's pointers down by
//                                                              lpBaseAddress (serialise-out fixup)
//
// X360 store-for-store notes:
//   - GetZone: `lwz r3,0(r3); blr` -> returns mpZone (the neighbouring Zone* at Neighbour +0).
//   - IsFlagSet: `lwz r11,4(r3); and r11,r11,r4; subf; cntlzw; extrwi r3,r11,1,26` computes the
//     boolean `(muFlags & flag) == flag` -- i.e. ALL bits of the flag mask are set (NOT a !=0
//     any-bit test). muFlags is Neighbour +4.
//   - FixDown: the serialise-OUT pointer fixup (the inverse of FixUp). Asserts mpPoints != 0
//     ("Points have not yet been specified for zone so can't fix it down!\n", Zone.cpp:164), then
//     subtracts the base address from mpPoints. If mpSafeNeighbours is non-null, it walks the
//     safe-neighbour array (stride 16 == sizeof(Neighbour), miNumSafeNeighbours @ +0x1C) and rebases
//     each element's mpZone (only when non-null: Neighbour::FixDown, inlined), then rebases
//     mpSafeNeighbours itself. The same is done for mpUnsafeNeighbours (miNumUnsafeNeighbours @
//     +0x1E). Every rebase is DWARF's rw::RwPtrSubtractBasePtr / RwPtrAddBasePtr (the _compile
//     call lists of CgsSceneManagerUnity instantiate them for Vector2, Zone and Neighbour); each is
//     one 32-bit `subf` / `add` of the base address.
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed assert messages
#include "rw/core/base/rwptr/ptrnative.h"                       // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr
namespace CgsSceneManager
{
    // X360 0x828AC430.
    const Zone* Neighbour::GetZone() const
    {
        return mpZone;
    }

    // X360 0x828AC438. True iff every bit of the flag mask is set in muFlags.
    u8 Neighbour::IsFlagSet(eNeighbourFlags lxNeighbourFlag) const
    {
        const u32 luFlag = static_cast<u32>(lxNeighbourFlag);
        return (muFlags & luFlag) == luFlag;
    }

    // Zone::FixUp @ 0x828CBA20 has no ARTIST export JSON (the gap between 0x828CB9A0 and
    // 0x828CBAE8); its behaviour is DecFIGS PS3 Zone::FixUp @0xC4D820 (DWARF Zone.cpp:113, locals
    // liIndex :130 / :142): rebase mpPoints, then for each neighbour array rebase the array pointer
    // FIRST and delegate each element to Neighbour::FixUp (Zone.cpp:55).

    // DWARF Zone.cpp:55. Rebase the neighbour's mpZone, only if non-null.
    void Neighbour::FixUp(void* lpBaseAddress)
    {
        if (mpZone != 0)
        {
            mpZone = rw::RwPtrAddBasePtr(mpZone, lpBaseAddress);
        }
    }

    // DWARF Zone.cpp:67: the serialise-out twin of Neighbour::FixUp. ARTIST inlines it into
    // Zone::FixDown (0x828CBBB0..0x828CBBC4: load mpZone, test, subf, stwx).
    void Neighbour::FixDown(void* lpBaseAddress)
    {
        if (mpZone != 0)
        {
            mpZone = rw::RwPtrSubtractBasePtr(mpZone, lpBaseAddress);
        }
    }

    // X360 0x828CBA20. Rebase the zone's base-relative pointers to absolute (serialise-in).
    // Unlike FixDown there is no mpPoints assert, the neighbour-array pointers are rebased BEFORE
    // the walk, and each element goes through Neighbour::FixUp.
    void Zone::FixUp(void* lpBaseAddress)
    {
        mpPoints = rw::RwPtrAddBasePtr(mpPoints, lpBaseAddress);

        if (mpSafeNeighbours != 0)
        {
            mpSafeNeighbours = rw::RwPtrAddBasePtr(mpSafeNeighbours, lpBaseAddress);
            for (s16 liIndex = 0; liIndex < miNumSafeNeighbours; ++liIndex)
            {
                mpSafeNeighbours[liIndex].FixUp(lpBaseAddress);
            }
        }

        if (mpUnsafeNeighbours != 0)
        {
            mpUnsafeNeighbours = rw::RwPtrAddBasePtr(mpUnsafeNeighbours, lpBaseAddress);
            for (s16 liIndex = 0; liIndex < miNumUnsafeNeighbours; ++liIndex)
            {
                mpUnsafeNeighbours[liIndex].FixUp(lpBaseAddress);
            }
        }
    }

    // X360 0x828CBAE8 (DWARF Zone.cpp:162; locals liIndex :171 / :183, the assert's StrStream :164).
    // Rebase the zone's absolute pointers to base-relative offsets.
    void Zone::FixDown(void* lpBaseAddress)
    {
        CGS_ASSERT_STREAM_AT(mpPoints != 0,
            "Points have not yet been specified for zone so can't fix it down!\n", CGS_ARTIST_ZONE_FILE, 164);

        mpPoints = rw::RwPtrSubtractBasePtr(mpPoints, lpBaseAddress);

        if (mpSafeNeighbours != 0)
        {
            for (s16 liIndex = 0; liIndex < miNumSafeNeighbours; ++liIndex)
            {
                mpSafeNeighbours[liIndex].FixDown(lpBaseAddress);
            }
            mpSafeNeighbours = rw::RwPtrSubtractBasePtr(mpSafeNeighbours, lpBaseAddress);
        }

        if (mpUnsafeNeighbours != 0)
        {
            for (s16 liIndex = 0; liIndex < miNumUnsafeNeighbours; ++liIndex)
            {
                mpUnsafeNeighbours[liIndex].FixDown(lpBaseAddress);
            }
            mpUnsafeNeighbours = rw::RwPtrSubtractBasePtr(mpUnsafeNeighbours, lpBaseAddress);
        }
    }

    // ARTIST 822BACE8: full-register accumulation and two reciprocal refinements.
    rw::math::vpu::Vector2 Zone::CalculateCentre() const
    {
        if (miNumPoints == 4)
            return CalculateCentre4();
        __vector4 lvCentre = __vspltisw(0);
        for (s16 liIndex = 0; liIndex < miNumPoints; ++liIndex)
            lvCentre = __vaddfp(lvCentre, mpPoints[liIndex].mV);
        const f32 lfCount = static_cast<f32>(miNumPoints);
        CGS_ALIGN(16) const f32 lafCount[4] = { lfCount, lfCount, lfCount, lfCount };
        const __vector4 lvCount = __lvx(lafCount, 0);
        const __vector4 lvOne = __vcfsx(__vspltisw(1), 0);
        __vector4 lvReciprocal = __vrefp(lvCount);
        __vector4 lvError = __vnmsubfp(lvReciprocal, lvCount, lvOne);
        lvReciprocal = __vmaddfp(lvReciprocal, lvError, lvReciprocal);
        lvError = __vnmsubfp(lvReciprocal, lvCount, lvOne);
        lvReciprocal = __vmaddfp(lvReciprocal, lvError, lvReciprocal);
        rw::math::vpu::Vector2 lResult;
        lResult.mV = __vmulfp(lvCentre, lvReciprocal);
        return lResult;
    }

    // ARTIST 822A3CA0: retain initial +zero and the four ordered vector adds.
    rw::math::vpu::Vector2 Zone::CalculateCentre4() const
    {
        // Zone.h:434 (the member is declared in the header; ARTIST's streamed assert names it).
        CGS_ASSERT_STREAM_AT(miNumPoints == 4,
                   "This optimised calc centre function only works for 4 point units\n", "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\zones\\Zone.h", 434);
        // The four corner adds are straight-line code in ARTIST (0x822A3D5C..0x822A3D78: the loads at +0 / +0x10 /
        // +0x20 / +0x30 of mpPoints, each added to the running sum in order).
        __vector4 lvCentre = __vspltisw(0);
        lvCentre = __vaddfp(lvCentre, mpPoints[0].mV);
        lvCentre = __vaddfp(lvCentre, mpPoints[1].mV);
        lvCentre = __vaddfp(lvCentre, mpPoints[2].mV);
        lvCentre = __vaddfp(lvCentre, mpPoints[3].mV);
        const __vector4 lvHalfNegative = __vcfsx(__vspltisw(-1), 1);
        const __vector4 lvQuarter = __vmulfp(lvHalfNegative, lvHalfNegative);
        rw::math::vpu::Vector2 lResult;
        lResult.mV = __vmulfp(lvCentre, lvQuarter);
        return lResult;
    }

}
