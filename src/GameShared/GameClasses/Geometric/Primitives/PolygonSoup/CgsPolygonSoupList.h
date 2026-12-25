#pragma once

// Serialized list of polygon soups and their parallel four-box bounds.
// FixUp rebases the pointer table, the bounds array and every soup.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox4.h"
#ifndef CGS_ARTIST_FILE_CGSPOLYGONSOUPLIST_H   // the path differs by unit: CgsGeometricUnity.cpp sets its own
#define CGS_ARTIST_FILE_CGSPOLYGONSOUPLIST_H "..\\..\\..\\GameShared\\GameClasses\\Geometric/Primitives/PolygonSoup/CgsPolygonSoupList.h"
#endif

namespace CgsGeometric
{
    struct PolygonSoup;   // CgsPolygonSoup.h -- referenced through the pointer table

    struct PolygonSoupList
    {
        AxisAlignedBox   mOverallAabb;     // +0x00
        PolygonSoup**   mpapPolySoups;    // +0x20
        AxisAlignedBox4* mpaPolySoupBoxes; // +0x24
        s32              miNumPolySoups;   // +0x28
        s32              miDataSize;       // +0x2C  total serialised byte size

        // Inlined in DrawPolySoups, ARTIST 828C0B28..828C0BCC; declaration
        // names from DecFIGS CgsPolygonSoupList.h:101..119.
        const AxisAlignedBox GetBoundingBox() const { return mOverallAabb; }   // DWARF :97 (body :160)
        s32 GetNumPolygonSoups() const { return miNumPolySoups; }
        const PolygonSoup* GetPolygonSoup(s32 liPolySoupIndex) const
        {
            CGS_ASSERT_AT(liPolySoupIndex >= 0 && liPolySoupIndex < GetNumPolygonSoups(),
                       "liPolySoupIndex >= 0 && liPolySoupIndex < GetNumPolygonSoups()", CGS_ARTIST_FILE_CGSPOLYGONSOUPLIST_H, 167);
            return mpapPolySoups[liPolySoupIndex];
        }
        // The binary's bound is the soup count rounded up to four, without
        // dividing by four (828C0B90..98). Keep that original accessor behavior.
        s32 GetNum4Boxes() const { return (miNumPolySoups + 3) & ~3; }
        const AxisAlignedBox4* Get4Boxes(s32 li4BoxIndex) const
        {
            CGS_ASSERT_AT(li4BoxIndex >= 0 && li4BoxIndex < GetNum4Boxes(),
                       "li4BoxIndex >= 0 && li4BoxIndex < GetNum4Boxes()", CGS_ARTIST_FILE_CGSPOLYGONSOUPLIST_H, 196);
            return mpaPolySoupBoxes + li4BoxIndex;
        }
        // DWARF :130 (body :219): one box of a batch of four. ARTIST DrawPolySoups 0x828C0B84..0x828C0BCC.
        AxisAlignedBox GetAxisAlignedBox(s32 liBatchIndex, s32 liIndexWithinBatch) const
        {
            const AxisAlignedBox4* lp4Box = Get4Boxes(liBatchIndex);
            return lp4Box->GetAxisAlignedBox(liIndexWithinBatch);
        }
        // DWARF :124 (body :206 / :207): the box of one soup. ARTIST DrawPolySoups 0x828C0B68..0x828C0B80.
        AxisAlignedBox GetAxisAlignedBox(s32 liPolySoupIndex) const
        {
            s32 liIndexWithinBatch = liPolySoupIndex % 4;
            s32 liBatchIndex = (liPolySoupIndex - liIndexWithinBatch) / 4;
            return GetAxisAlignedBox(liBatchIndex, liIndexWithinBatch);
        }

        // FixUp -- load-time relocation; rebases the table, every soup pointer, and
        // the two pointer fields inside every soup. Bodied in CgsPolygonSoupList.cpp.
        void FixUp(const void* lpLoadBase);
    };
}

#undef CGS_ARTIST_FILE_CGSPOLYGONSOUPLIST_H
