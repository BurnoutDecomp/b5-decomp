#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector2 (rw::math::vpu::Vector2)

// BrnAI::BoundaryLine -- a 2D boundary line attached to an AI Portal (the gap between two
// AI-section edges the racing-line code interpolates across). Returned by Portal::GetBoundaryLine
// and consumed by ResetOnTrackManager::ConvertNodesToPositionAndDirection.
//
// LAYOUT (pinned from the X360 asm of GetInterp @ 0x82676C78 and GetLength @ 0x82676BE8): the
// line is a single 16-byte, 16-aligned SIMD register (loaded whole with `lvx128 v0, r0, r4`)
// holding the two 2D endpoints packed as four floats -- start (lane0,lane1) and end (lane2,lane3).
// Modelled as the two named Vector2 endpoints so the 16-byte footprint matches and members are
// reached by name.
namespace BrnAI
{
    // 16 bytes total: the two 2D endpoints packed into the four lanes of one SIMD register
    // (start at lanes 0,1; end at lanes 2,3). NOT two 16-byte Vector2 members -- the X360
    // loads the whole line as a single `lvx128`, so it is four contiguous floats.
    struct CGS_ALIGN(16) BoundaryLine
    {
        f32 mfStartX;   // +0  (lane 0)
        f32 mfStartY;   // +4  (lane 1)
        f32 mfEndX;     // +8  (lane 2)
        f32 mfEndY;     // +12 (lane 3)

        // DecFIGS AISectionsData.h:184; ARTIST 82676C78 returns by hidden
        // destination in r3, with this in r4 and lfT in f1.
        Vector2 GetInterp(f32 lfT) const;

        // 0x82676BE8 -- planar length of the boundary line == distance between its two 2D
        // endpoints, sqrt((mfEndX-mfStartX)^2 + (mfEndY-mfStartY)^2). (X360 ABI: this in r3,
        // f32 result in f1.) Consumed by ResetOnTrackManager::GetRoadSideForStartingLine.
        f32 GetLength() const;

        // DWARF AISectionsData.h:108 / :105, cpp:43 / :59: empty endian shims (the line is four packed
        // floats, no pointer); Portal::FixUp / FixDown walk them.
        void FixUp();
        void FixDown();
    };
}
