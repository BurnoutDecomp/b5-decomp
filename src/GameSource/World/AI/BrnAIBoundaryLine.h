#pragma once

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector2, Vector4 (rw::math::vpu)
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"   // VecPermuteSingleImm (GetEndPos)

// BrnAI::BoundaryLine -- a 2D boundary line attached to an AI Portal (the gap between two
// AI-section edges the racing-line code interpolates across). Returned by Portal::GetBoundaryLine
// and consumed by ResetOnTrackManager::ConvertNodesToPositionAndDirection.
//
// LAYOUT (pinned from the X360 asm of GetInterp @ 0x82676C78 and GetLength @ 0x82676BE8): the
// line is a single 16-byte, 16-aligned SIMD register (loaded whole with `lvx128 v0, r0, r4`).
// DecFIGS AISectionsData.h:211 declares it as ONE private member, `Vector4 mVerts`, holding the
// two 2D endpoints packed in its four lanes: start (X, Y) and end (Z, W). The endpoints are read
// and written through the members DWARF lists (GetX / GetY / GetVert / SetVerts,
// AISectionsData.h:155-178).
namespace BrnAI
{
    // 16 bytes total: one Vector4 (start at lanes 0,1; end at lanes 2,3).
    struct CGS_ALIGN(16) BoundaryLine
    {
    private:
        Vector4 mVerts;     // +0  DWARF AISectionsData.h:211

    public:
        // DWARF AISectionsData.h:151 / :148, cpp:43 / :59: empty endian shims (the line is one
        // register, no pointer); Portal::FixUp / FixDown walk them.
        void FixUp();
        void FixDown();

        // DWARF AISectionsData.h:120 / :123 (inline :717): the start point is the register as it stands (lanes x, y), the end
        // point its lanes z, w moved to x, y (VecPermuteSingleImm<9011>). ARTIST LineTestSectionHNG 0x8277A734 / 0x8277A73C.
        Vector2 GetStartPos() const { return Vector2(mVerts.mV); }
        Vector2 GetEndPos() const { return Vector2(rw::math::vpl::VecPermuteSingleImm<9011>(mVerts.mV)); }

        // DWARF AISectionsData.h:155 / :159: lane 2 * lu8VertIndex (X) and 2 * lu8VertIndex + 1 (Y)
        // of mVerts; lu8VertIndex 0 is the start point, 1 the end point.
        f32 GetX(u8 lu8VertIndex) const { return mVerts.GetComponent(2 * lu8VertIndex); }
        f32 GetY(u8 lu8VertIndex) const { return mVerts.GetComponent(2 * lu8VertIndex + 1); }

        // DWARF AISectionsData.h:164: the endpoint lu8VertIndex into lVert.
        void GetVert(u8 lu8VertIndex, Vector2& lVert) const
        {
            lVert.Set(GetX(lu8VertIndex), GetY(lu8VertIndex));
        }

        // DWARF AISectionsData.h:178: start in lanes 0,1; end in lanes 2,3, one lane setter each
        // (DWARF BrnAIDriver.cpp AddNearby*ToAvoidance: SetX<VectorAxisX>, SetY<VectorAxisY>,
        // SetZ<VectorAxisX>, SetW<VectorAxisY> inlined from SetVerts).
        void SetVerts(Vector2 lVert1, Vector2 lVert2)
        {
            mVerts.SetX(lVert1.X());
            mVerts.SetY(lVert1.Y());
            mVerts.SetZ(lVert2.X());
            mVerts.SetW(lVert2.Y());
        }

        // 0x82676BE8 -- planar length of the boundary line == the distance between its two 2D
        // endpoints: the SDK two-lane Magnitude of (end - start) (ARTIST 0x82676C20-0x82676C70,
        // vrsqrtefp + Newton). (X360 ABI: this in r3, f32 result in f1.) Consumed by
        // ResetOnTrackManager::GetRoadSideForStartingLine.
        f32 GetLength() const;

        // DecFIGS AISectionsData.h:184; ARTIST 82676C78 returns by hidden
        // destination in r3, with this in r4 and lfT in f1.
        Vector2 GetInterp(f32 lfT) const;
    };
}
