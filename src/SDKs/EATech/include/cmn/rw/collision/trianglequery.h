#pragma once

// =============================================================================
// cmn/rw/collision/trianglequery.h -- EATech RenderWare collision, the triangle / line-segment queries.
//
// DWARF SDKs/EATech/include/cmn/rw/collision/trianglequery.h shows this header's namespace-scope data as two
// constants, in order (each includer holds its own copy: `const` at namespace scope is internal linkage, and a
// VecFloat has a dynamic initializer, so every unit that includes it registers the pair in its CRT table):
//     :80  rw::collision::RTINTSECEPSILON_VecFloat
//     :81  rw::collision::RTINTSECEDGEEPS_VecFloat
// The query functions the same dump lists (TriangleLineSegIntersect, CrossSoA, DotSoA, :85..:893) are
// header-inline in the original; only the bodies ARTIST expands at a call site are reconstructed, in that
// call site's own source (BrnCrashTriangleCache.cpp), so none is declared here.
//
// ARTIST: the pair is two 40-byte CRT initializers (`lfs ; stfs ; lvlx ; vspltw ; stvx128`), a splat of
//   flt_8200D5F0 = 0x322BCC77 = 1.0e-8f   (BrnEffectsUnity: 0x82CD033C, thunk 0x82C4AF10, unk_82FACC00;
//                                           BrnPhysicsUnity2 0x82CD15FC; CgsSceneManagerUnity 0x82CD2F90;
//                                           BrnDirectorUnity 0x82CD015C -- first include not named by any DWARF)
//   flt_82004884 = 0x3727C5AC = 1.0e-5f   (0x82CD0340, thunk 0x82C4AF38, unk_82FACBE0; ...)
// =============================================================================

#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"   // rw::math::vpu::VecFloat

namespace rw
{
namespace collision
{
    // trianglequery.h:80 -- the determinant's lower acceptance bound: a lane hits only above it (back faces never hit).
    const rw::math::vpu::VecFloat RTINTSECEPSILON_VecFloat(1.0e-8f);
    // trianglequery.h:81 -- the barycentric / segment slack, scaled by the determinant.
    const rw::math::vpu::VecFloat RTINTSECEDGEEPS_VecFloat(1.0e-5f);
}
}
