#include "GameSource/World/AI/BrnAIBoundaryLine.h"

#include "rw/math/vpu/vector2_operation.h"   // Vector2 operator-, Magnitude

// BrnAI::BoundaryLine member bodies.
//
// BrnAI::BoundaryLine::GetInterp @ 0x82676C78.
//
// Interpolate a point along the boundary line by parameter lfT, writing the full 16-byte
// returned Vector2 (X360 ABI: out in r3, this in r4, lfT in f1). The console body
// is a hand-vectorised VMX128 pipeline, decoded lane-by-lane in the wave-2 VMX pass:
//   - lvx128 loads the whole 16-byte line (start in lanes 0,1; end in lanes 2,3);
//   - lfT is spilled/reloaded and broadcast to all lanes (stfs + lvlx + vspltw);
//   - two vrlimi128 pairs re-pack the four line lanes into zero-padded endpoint registers:
//     start = [startX, startY, 0, 0] (masks 8/4, rotate 0) and end = [endX, endY, 0, 0]
//     (masks 8/4, rotate 2 words);
//   - vsubfp forms delta = end - start;
//   - vmaddfp v0, v13, v0, v12 fuses v0 = v13*v12 + v0 == delta*t + start (the multiplier
//     is the LAST listed operand, the addend the THIRD -- the documented IDA field order);
//   - stvx128 writes all 16 bytes to the out pointer, unconditionally (no null guard).
// Lanes 2,3 retain the same full-vector fused computation, including its behavior for
// non-finite t. No rodata constant is consumed (only vspltisw-zero immediates).
//
// BrnAI::BoundaryLine::GetLength @ 0x82676BE8.
//
// The planar length of the boundary line == the distance between its two 2D endpoints. The
// X360 loads the whole 16-byte line (lvx128: start at lanes 0,1; end at lanes 2,3), the
// vrlimi128 cascade re-packs start=(x,y) and end=(x,y), vsubfp forms the (end-start) delta,
// the two squared lanes are summed (vspltw lane0 + lane1, vaddfp), and the same vrsqrtefp +
// 2-step Newton-Raphson + vcmpeqfp/vsel zero-guard magnitude pipeline yields the result
// (lfs f1 returns it): the SDK two-lane Magnitude, as DWARF lists it (AISectionsData.cpp:108-112:
// locals lVert1 / lVert2, SetZero, SetX<VectorAxisX/Z>, SetY<VectorAxisY/W>, operator-, Magnitude).
// DWARF types the line as one `Vector4 mVerts` (AISectionsData.h:211); BrnAIBoundaryLine.h still
// spells four floats, so both bodies view the line through a Vector4 cast until the header is
// retyped. No rodata constant is consumed.

namespace BrnAI
{
    Vector2 BoundaryLine::GetInterp(f32 lfT) const
    {
        // ARTIST 0x82676C7C loads the whole line as one vector; 0x82676C88-0x82676CA4 insert the start
        // lanes (X, Y) and the end lanes (Z, W) into two zeroed registers, then vsubfp / vmaddfp
        // form start + (end - start) * t.
        Vector2 lVert1;
        lVert1.SetZero();
        lVert1.SetX(reinterpret_cast<const Vector4*>(this)->X());   // DWARF mVerts, ARTIST 0x82676C7C lvx128
        lVert1.SetY(reinterpret_cast<const Vector4*>(this)->Y());   // DWARF mVerts, ARTIST 0x82676C7C lvx128
        Vector2 lVert2;
        lVert2.SetZero();
        lVert2.SetX(reinterpret_cast<const Vector4*>(this)->Z());   // DWARF mVerts, ARTIST 0x82676C7C lvx128
        lVert2.SetY(reinterpret_cast<const Vector4*>(this)->W());   // DWARF mVerts, ARTIST 0x82676C7C lvx128
        return lVert1 + (lVert2 - lVert1) * VecFloat(lfT);
    }

    f32 BoundaryLine::GetLength() const
    {
        // ARTIST 0x82676BEC loads the line as one vector; 0x82676BF8-0x82676C1C zero two registers and
        // insert the start lanes (X, Y) and the end lanes (Z, W) into them, then the SDK's two-lane
        // Magnitude (0x82676C20-0x82676C70, vmulfp / vrsqrtefp ladder).
        Vector2 lVert1;
        lVert1.SetZero();
        lVert1.SetX(reinterpret_cast<const Vector4*>(this)->X());   // DWARF mVerts, ARTIST 0x82676BEC lvx128
        lVert1.SetY(reinterpret_cast<const Vector4*>(this)->Y());   // DWARF mVerts, ARTIST 0x82676BEC lvx128
        Vector2 lVert2;
        lVert2.SetZero();
        lVert2.SetX(reinterpret_cast<const Vector4*>(this)->Z());   // DWARF mVerts, ARTIST 0x82676BEC lvx128
        lVert2.SetY(reinterpret_cast<const Vector4*>(this)->W());   // DWARF mVerts, ARTIST 0x82676BEC lvx128
        return rw::math::vpu::Magnitude(lVert2 - lVert1);
    }
}
