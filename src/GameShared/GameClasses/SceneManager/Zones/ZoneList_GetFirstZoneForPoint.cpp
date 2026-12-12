#include "GameShared/GameClasses/SceneManager/Zones/ZoneList.h"

// CgsSceneManager::ZoneList::GetFirstZoneForPoint, reconstructed from
// BURNOUT_X360_ARTIST.XEX (X360 0x822BADA8). This TU homes the point-in-zone query that
// finds the first Zone containing a 2D point, given a hint start-zone index.
//
// Search order (store-for-store faithful to the asm):
//   * liStartZone < 0            -> skip straight to the full linear scan of every zone.
//   * otherwise                  -> (1) test the hint zone itself; on a hit return it.
//                                   (2) walk its SAFE neighbours; return the first whose
//                                       zone contains the point.
//                                   (3) walk its UNSAFE neighbours; likewise.
//                                   (4) fall through to the full linear scan.
//   * full scan                  -> test each zone in order (with a dcbt-style prefetch of
//                                    the next Zone on the console); return the first hit, or
//                                    nullptr if none contain the point.
//
// X360 notes:
//   - The test point arrives in a vector register (v1) and is re-broadcast (vmr128 v1,v127)
//     before every IsPointInZone call; modelled here by passing lPoint by value.
//   - Zone stride is 0x30 (== sizeof(Zone)); the asm indexes mpZones with 48*liStartZone.
//   - On a neighbour hit the asm re-fetches Get*Neighbour(zone, idx) then Neighbour::GetZone
//     rather than reusing the earlier temporary; reproduced verbatim below.
//   - Neighbour-loop counters are sign-extended to 16 bits each iteration; kept as s16.
//   - Safe/unsafe neighbour counts live at Zone +0x1C / +0x1E (attested by the committed
//     Zone::FixDown TU); the accessors read those members.

namespace CgsSceneManager
{
    // X360 0x822BADA8. DWARF's locals for this member are luIndex (ZoneList.h:119), liNeighbourIndex (:132) and
    // luAddress (:156); the body holds no zone or neighbour pointer between the calls (ARTIST reloads mpZones at
    // 0x822BADD0 / 0x822BAE2C / 0x822BAE50 and returns the neighbour through a second GetSafeNeighbour / GetZone call,
    // 0x822BAF0C..0x822BAF1C), and the full scan prefetches each zone with the XDK's __dcbt(offset, base) intrinsic
    // (`dcbt r30,r11` at 0x822BAEC8: r30 the byte offset of zone luIndex, r11 mpZones; the same intrinsic form as
    // BrnTrafficEntityModule.cpp's __dcbt calls). DWARF's luAddress (:156) is that prefetch's address: the call below
    // needs no named local to reach ARTIST's bytes.
    const Zone* ZoneList::GetFirstZoneForPoint(rw::math::vpu::Vector2 lPoint, s32 liStartIndex) const
    {
        u32 luIndex;

        if (liStartIndex >= 0)
        {
            if (mpZones[liStartIndex].IsPointInZone(lPoint))
            {
                return &mpZones[liStartIndex];
            }

            for (s16 liNeighbourIndex = 0; liNeighbourIndex < mpZones[liStartIndex].GetNumSafeNeighbours(); ++liNeighbourIndex)
            {
                if (mpZones[liStartIndex].GetSafeNeighbour(liNeighbourIndex)->GetZone()->IsPointInZone(lPoint))
                {
                    return mpZones[liStartIndex].GetSafeNeighbour(liNeighbourIndex)->GetZone();
                }
            }

            for (s16 liNeighbourIndex = 0; liNeighbourIndex < mpZones[liStartIndex].GetNumUnsafeNeighbours(); ++liNeighbourIndex)
            {
                if (mpZones[liStartIndex].GetUnsafeNeighbour(liNeighbourIndex)->GetZone()->IsPointInZone(lPoint))
                {
                    return mpZones[liStartIndex].GetUnsafeNeighbour(liNeighbourIndex)->GetZone();
                }
            }
        }

        for (luIndex = 0; luIndex < muTotalZones; ++luIndex)
        {
            __dcbt(luIndex * sizeof(Zone), mpZones);
            if (mpZones[luIndex].IsPointInZone(lPoint))
            {
                return &mpZones[luIndex];
            }
        }

        return 0;
    }
}
