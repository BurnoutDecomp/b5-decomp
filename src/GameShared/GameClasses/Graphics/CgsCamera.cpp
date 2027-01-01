// CgsGraphics::Camera -- the graphics-side camera (view / projection / view-projection transforms
// plus cached projection scalars), reconstructed from the X360 ARTIST asm.
//
// Source-of-truth: X360 ASM is the spine; the vector/matrix members are the repo-canonical
// rw::math::vpu Vector4 / Matrix44 (BrnCommonTypes.h). See CgsCamera.h for the layout authority.

#include "GameShared/GameClasses/Graphics/CgsCamera.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (GetViewProjectionMatrixModified devs)
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "rw/math/fpu/vector3_operation.h"             // Normalize / Cross / Dot (LookAt)
#include "rw/math/vpu/matrix44_operation.h"            // native affine view-projection multiply
#include "rw/math/vpu/matrix44affine_operation.h"  // Inverse(Matrix44Affine) (GetFrustumPerspectiveVertices, DWARF CgsCamera.cpp:461)

#include <cmath>    // sqrt (LookAt / frustum normalizes)
#include <cstring>  // memcpy (Clone)
#define CGS_ARTIST_CGSCAMERA_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\CgsCamera.cpp"
// ----------------------------------------------------------------------------
// Camera defaults (DWARF ::-scope globals, CgsCamera.h:32-35).
//
// RECOVERED 2026-08-12 (shadow wave). The old note claimed the fov/aspect pair
// "lives in the un-dumped .data block (IDA exports carry no data)" and carried both
// as honest zeros. The EXPORTS carry no data; the DATABASE does -- dumped from
// BURNOUT_X360_ARTIST.XEX.i64 (this is the fifth "unrecoverable data" claim to fall
// this way, so treat any such note as untested):
//
//   flt_82F30FD4 = 3F C9 0F DB = 1.5707964f  (pi/2, i.e. 90 degrees horizontal)
//   flt_82F30FD8 = 3F E3 8E 39 = 1.7777778f  (16/9)
//
// Slot binding is PROVEN, not inferred, from the reset thunk @0x827F94E8, which
// tail-calls Camera::Construct with the PPC float-arg registers loaded explicitly:
//   lis r11,0x82F3 ; lfs f1,0xFD4(r11)   -> arg1 = fovHorizontal
//                    lfs f2,0xFD8(r11)   -> arg2 = aspectRatio
//   lis r11,0x820D ; addi r11,r11,0x1704 ; lfs f3,0(r11) ; lfs f4,4(r11)
//                                        -> arg3/arg4 = near 0.1 / far 1000.0
// (0x82F30FD0 holds a second 16/9 -- a display-aspect block, not a stray. The
// near/far are rodata lfs loads, not the "immediates" the old comment called them;
// their values happened to be right.)
//
// THE ZERO ASPECT WAS LOAD-BEARING, and it cost this campaign a full wave.
// BrnDirector::Camera::Camera::CopyToCgsCamera (Camera.cpp:509) opens with
// Construct() -> Construct(KF_DEFAULT_FOVHORIZONTAL, KF_DEFAULT_ASPECTRATIO, ...)
// -- it said Release() until 2026-08-17, see the Construct()/Release() banner below --
// and nothing else ever writes m_aspectRatio on that camera. SetFovHorizontal then
// computes 2*atanf((1.0f/0.0f) * tanHalfH) = 2*atanf(inf) = pi EXACTLY, so
// tanHalfV = tanf(float(pi)*0.5f) = -2.2877e7 and every frame camera became a
// 180-degree-tall fan. The shadow cascade fit was then perfectly correct code
// fitting a minimum-area box around a genuinely astronomical point cloud --
// fitHalfW came out 1e8..1e9 metres, every caster triangle was sub-pixel, and
// ~2200 shadow draws per frame rasterised ZERO fragments. Nothing was ever
// non-finite, which is precisely why it survived so long.
// Diagnostic signature, if this ever regresses: fitHalfW / slabFar is a CONSTANT
// across all cascades, and that constant is tanf(float(pi/2)) = 2.2877e7.
// ----------------------------------------------------------------------------
// KF_DEFAULT_FOVHORIZONTAL / ASPECTRATIO (flt_82F30FD4 / flt_82F30FD8) and KF_DEFAULT_NEAR/FARCLIPPLANE
// (flt_820D1704 / flt_820D1708) are CgsCamera.h's header constants (DWARF CgsCamera.h:32-35), with the
// rest of the DWARF set; HALF_PI and KF_ASPECTRATIO_WIDESCREEN = 16/9 give the two .data words their
// values (0x3FC90FDB, 0x3FE38E39).

namespace CgsGraphics
{

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::Construct(f32,f32,f32,f32) @0x827F0A08
    //
    // The parameterised constructor (DWARF CgsCamera.h:66): store aspect/near/far
    // into the scalar block (a1[21].f32[2..3] / a1[22].f32[0] == scalars [6]/[7]/[8]),
    // reset mView to the identity basis with a ZERO w row (the four stvx128 of
    // {1,0,0,0}/{0,1,0,0}/{0,0,1,0}/{0,0,0,0}), then tail-call SetFovHorizontal
    // (which rebuilds mProjection + mViewProjection).
    // ------------------------------------------------------------------------
    void Camera::Construct(f32 lfFovHorizontal, f32 lfAspectRatio, f32 lfNearClipPlane, f32 lfFarClipPlane)
    {
        m_aspectRatio = lfAspectRatio;
        m_nearClipPlane = lfNearClipPlane;
        m_farClipPlane = lfFarClipPlane;

        mView.SetIdentity();

        SetFovHorizontal(lfFovHorizontal);
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::Construct() @0x827F94E8 (DWARF CgsCamera.h:59)
    //
    // The no-arg reset: forward the camera defaults into the 4-arg Construct.
    // The X360 body is a pure tail-forward with the PPC float-arg registers loaded
    // explicitly (lfs f1 = flt_82F30FD4, f2 = flt_82F30FD8, f3/f4 = flt_820D1704/08
    // -> `b CgsGraphics__Camera__Construct`).
    // ------------------------------------------------------------------------
    void Camera::Construct()
    {
        Construct(KF_DEFAULT_FOVHORIZONTAL, KF_DEFAULT_ASPECTRATIO,
                  KF_DEFAULT_NEARCLIPPLANE, KF_DEFAULT_FARCLIPPLANE);
    }

    // CgsGraphics::Camera::Prepare() (DWARF CgsCamera.cpp:67) -- EMPTY, folded by ARTIST onto
    // 0x8284CB38 with the other empty bodies (see Release above). WorldModule::GenerateFrustumQueries
    // 0x827DAF68 and GenerateDispatchLists 0x827D1FD4 call it right after Construct().
    void Camera::Prepare()
    {
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::Release() @0x8284CB38 (DWARF CgsCamera.h:78) -- EMPTY.
    //
    // ⚠ CORRECTED 2026-08-17 (reflections step 2, envproducer finding F1). This body
    // used to be a second copy of Construct()'s defaults reset, on the claim that the
    // no-arg Construct()/Release() pair ICF-folded to the one body @0x827F94E8. The
    // image says otherwise, and BrnGraphics::EnvironmentMap settles it because it
    // calls BOTH over the SAME six CgsGraphics::Camera objects at the same 0x170
    // stride:
    //     EnvironmentMap::Construct @0x827B40D0  loop body: `bl sub_827F94E8`
    //         (0x827F94E8 = the KF_DEFAULT_* forward above)
    //     EnvironmentMap::Release   @0x827B4218  loop body: `bl BaseCollision-
    //         Generator__Destruct` == 0x8284CB38
    //     EnvironmentMap::Prepare   @0x827B4188  first call of each iteration: the
    //         same 0x8284CB38
    // and 0x8284CB38.json is, in full:
    //     0x8284CB38  blr
    //     0x8284CB3C  .long 0
    // i.e. the identical-code-folding sink every empty body in the image collapsed
    // into (193 xrefs), which is why the export labels it with an unrelated class's
    // name. So Release() is the empty teardown and Construct() is the reset.
    //
    // WHAT THIS CHANGES AT RUNTIME. Only through call sites, and all of them were
    // moved in the same change:
    //   * BrnGraphics::EnvironmentMap::Release / ::Destruct (BrnEnvironmentMap.cpp)
    //     no longer reset the six face cameras to KF_DEFAULT_*; they now do nothing,
    //     which is the console. Inert either way -- WorldModule::Prepare re-runs
    //     EnvironmentMap::Prepare, which re-stamps all four scalars.
    //   * EnvironmentMap::Prepare's leading per-face Release() likewise becomes the
    //     no-op it is on the console. Net-neutral: SetAspectRatio re-reads
    //     m_fovHorizontal, and the trailing SetFovHorizontal(KF_ENVMAP_FOV_HORIZONTAL)
    //     overwrites it anyway.
    //   * the three WorldModule cameras (gFrustumQueryCamera, gDispatchCamera,
    //     sBringUpCamera) and BrnDirector::Camera::Camera::CopyToCgsCamera now call
    //     Construct(). Those four sites are the ones the X360 shows calling
    //     sub_827F94E8 -- 0x827F94E8's xrefs_to list is exactly {CopyToCgsCamera
    //     @0x8220AC48, MainDirector::Construct @0x8225B448, EnvironmentMap::Construct
    //     @0x827B40D0, WorldModule::GenerateDispatchLists @0x827D1CE8,
    //     WorldModule::GenerateFrustumQueries @0x827DADF8, three CgsGui Constructs}.
    //     ⚠ CopyToCgsCamera's is LOAD-BEARING: it is the ONLY writer of m_aspectRatio
    //     on the frame camera and on every shadow cascade camera, and BrnShadowMap's
    //     lFrameCamera is a fresh stack object (the default ctor is `Camera() {}`).
    //     Leaving that one as an empty Release() would hand SetFovHorizontal an
    //     uninitialised aspect -- the exact 180-degree-tall-camera failure the
    //     2026-08-12 shadow wave spent a day on. It is fixed in Camera.cpp in the
    //     same commit; this file must not land without it.
    // ------------------------------------------------------------------------
    void Camera::Release()
    {
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::Clone @0x827E7018
    //
    // memcpy(lpDest, this, 368) -- the whole 0x170 camera blob.
    // ------------------------------------------------------------------------
    void Camera::Clone(Camera* lpDest)
    {
        std::memcpy(lpDest, this, sizeof(Camera));
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::SetFarClip -- RETIRED 2026-08-17 (reflections step 2,
    // envproducer finding F2). It was the m_farClipPlane store WITHOUT the projection
    // rebuild, and all three of its call sites (BrnEnvironmentMap.cpp:196 and
    // BrnWorldModule.cpp:4128/:6652) wrote the store and then called
    // UpdatePerspectiveProjectionMatrix on the next line -- i.e. every one of them was
    // spelling out the console's inlined Camera::SetFarClipPlane, which is now a real
    // member (CgsCamera.h, DWARF CgsCamera.h:103). Those three sites call it by name.
    // ------------------------------------------------------------------------

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::GetPosition / GetDirection -- PC-additive accessors
    // (FLAG: the DWARF Camera has neither member; the X360 WorldModule call
    // sites read the DIRECTOR camera transform rows +0x30/+0x20 instead). The
    // values are recovered from the orthonormal view matrix this camera was
    // built from (LookAt/CopyToCgsCamera): the basis columns are the view rows'
    // lanes, dir = column 2, and eye = -(w.x*b0 + w.y*b1 + w.z*b2).
    // ------------------------------------------------------------------------
    Vector3 Camera::GetPosition() const
    {
        const Vector3 lvW(mView.wAxis.GetVector());
        const Vector3 lvRow0(mView.xAxis.GetVector());
        const Vector3 lvRow1(mView.yAxis.GetVector());
        const Vector3 lvRow2(mView.zAxis.GetVector());
        Vector3 lvPosition = rw::math::vpu::Mult(lvRow0, static_cast<f32>(lvW.GetX()));
        lvPosition = rw::math::vpu::MultAdd(
            lvRow1, Vector3(static_cast<f32>(lvW.GetY()), static_cast<f32>(lvW.GetY()),
                            static_cast<f32>(lvW.GetY())), lvPosition);
        lvPosition = rw::math::vpu::MultAdd(
            lvRow2, Vector3(static_cast<f32>(lvW.GetZ()), static_cast<f32>(lvW.GetZ()),
                            static_cast<f32>(lvW.GetZ())), lvPosition);
        return rw::math::vpu::Negate(lvPosition);
    }

    Vector3 Camera::GetDirection() const
    {
        Vector3 lvDirection(0.0f, 0.0f, 0.0f);
        lvDirection.SetX(mView.xAxis.GetZ());   // view column 2 == the LookAt dir
        lvDirection.SetY(mView.yAxis.GetZ());
        lvDirection.SetZ(mView.zAxis.GetZ());
        return lvDirection;
    }

    // CgsGraphics::Camera::UpdateViewProjectionMatrix @0x827E7030 (wave 2)
    //
    // The X360 body (41 instructions, straight-line, no branches) is EXACTLY one inlined
    // rw::math::vpu::Mult(Matrix44Affine, Matrix44) -- the unity ledger attributes the outlined
    // instance to the vpu inline header. Loads the four mView rows (+0x00..0x3F) and the four
    // mProjection rows (+0x40..0x7F), combines them with the AFFINE row recipe and stores the
    // four result rows to mViewProjection (+0x80..0xBF):
    //
    //   out_i = vspltw(view_i,X)*proj0 + vspltw(view_i,Y)*proj1 + vspltw(view_i,Z)*proj2
    //   out_3 += proj3                       (w row seeds its accumulator with proj.wAxis)
    //
    // i.e. mViewProjection = Mult((Matrix44Affine)mView, mProjection): the view matrix's fourth
    // column is treated as the implicit (0,0,0,1), so view row w-lanes never contribute.
    // Instruction accounting (vmaddfp vD,vA,vB,vC == vD = vA*vC + vB, validated against the
    // affine-Mult reference): vmulfp128 seeds rows 0..2 @0x827E7070/7C/88; vmaddfp seeds row 3
    // with proj3 @0x827E7090; the y*proj1 madds @0x827E70AC..70B8; the z*proj2 madds
    // @0x827E70CC..70D8 store to +0x80..+0xB0. blr with r3 untouched -> void. The native
    // implementation below calls that same affine multiply directly.
    void Camera::UpdateViewProjectionMatrix()
    {
        mViewProjection = rw::math::vpu::Mult(mView, mProjection);
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::SetPerspectiveProjectionMatrixRightHanded @0x827EC698
    //
    // The right-handed variant: identical scalar reads, mirrored z terms
    // ((n+f)/(n-f) with w = -1; 2nf/(n-f)), then the view-projection rebuild.
    // ------------------------------------------------------------------------
    void Camera::SetPerspectiveProjectionMatrixRightHanded()
    {
        // DWARF CgsCamera.cpp:120 / :121 list zProjScale and wProjScale only; near / far are the members.
        const f32 zProjScale = (m_nearClipPlane + m_farClipPlane) / (m_nearClipPlane - m_farClipPlane);
        const f32 wProjScale = ((m_nearClipPlane * m_farClipPlane) * 2.0f) / (m_nearClipPlane - m_farClipPlane);

        mProjection = Matrix44(
            Vector4(m_oneOverTanHalfFovHorizontal, 0.0f, 0.0f, 0.0f),
            Vector4(0.0f, m_oneOverTanHalfFovVertical, 0.0f, 0.0f),
            Vector4(0.0f, 0.0f, zProjScale, -1.0f),
            Vector4(0.0f, 0.0f, wProjScale, 0.0f));

        UpdateViewProjectionMatrix();
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::UpdatePerspectiveProjectionMatrix @0x827EC778
    //
    // Rebuild mProjection from the cached scalars (n = m_nearClipPlane [87],
    // f = m_farClipPlane [88], the two one-over-tan terms [81]/[84]):
    //   xAxis = { 1/tanHalfH, 0, 0, 0 }
    //   yAxis = { 0, 1/tanHalfV, 0, 0 }
    //   zAxis = { 0, 0, (n+f)/(f-n),  1 }
    //   wAxis = { 0, 0, (n*f*-2)/(f-n), 0 }
    // then rebuild mViewProjection (tail-call UpdateViewProjectionMatrix).
    // Expression shapes transcribed operand-for-operand from the asm.
    //
    void Camera::UpdatePerspectiveProjectionMatrix()
    {
        // DWARF CgsCamera.cpp:141 / :142 list zProjScale and wProjScale only; near / far are the members.
        const f32 zProjScale = (m_nearClipPlane + m_farClipPlane) / (m_farClipPlane - m_nearClipPlane);
        const f32 wProjScale = (-2.0f * (m_nearClipPlane * m_farClipPlane)) / (m_farClipPlane - m_nearClipPlane);

        mProjection = Matrix44(
            Vector4(m_oneOverTanHalfFovHorizontal, 0.0f, 0.0f, 0.0f),
            Vector4(0.0f, m_oneOverTanHalfFovVertical, 0.0f, 0.0f),
            Vector4(0.0f, 0.0f, zProjScale, 1.0f),
            Vector4(0.0f, 0.0f, wProjScale, 0.0f));

        UpdateViewProjectionMatrix();
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::GetViewProjectionMatrixModified @0x827EC858
    // (DWARF CgsCamera.h:136; camera-frustum wave 2026-07-27 -- verified
    // lane-for-lane against the numeric emulation, see the family banner)
    //
    // The shader-constant form of the view-projection (SetShaderConstantData
    // slot 34 in the WorldModule feeds): a TRANSPOSED clip x/y with a
    // LINEARISED depth pair --
    //   row0 = mViewProjection column 0     (clip.x = dot(row0, pos))
    //   row1 = mViewProjection column 1     (clip.y = dot(row1, pos))
    //   row2 = mView column 2               (LINEAR view-space z)
    //   row3 = { proj[2][2], proj[3][2], proj[2][3], proj[3][3] }
    //          (the projection z/w coefficient quartet: the consumer rebuilds
    //           clip.z = viewZ*row3.x + row3.y, clip.w = viewZ*row3.z + row3.w)
    //
    // The four leading dev asserts check the projection has no off-axis z/w
    // terms in its x/y rows: RwMath::IsSimilar(GetElem, 0) on [0][2], [1][2],
    // [0][3] and (the fourth block re-checks [1][2] with the same assert
    // string aRwmathIssimila_5 -- a duplicated source line, kept faithfully).
    // ⭐ EPSILON RECOVERED 2026-08-12 (conductor, targeted IDA export on a DB copy).
    // The old FLAG here said unk_820D16CC was un-dumped rodata, so the four asserts were
    // carried as EXACT `== 0.0f` compares -- "the conservative form". That was the wrong
    // direction of conservative: exact-zero is STRICTER than the console, so any projection
    // carrying a legitimate sub-epsilon residue trips an assert the real game would pass.
    // MEASURED: it fired 204 times in one ~4-minute run (four per call, every frame, from
    // the shadow-cascade leg) and was the ONLY remaining assert kind in the build.
    //
    // Dumped: 0x820D16CC = 0x37800000 = 1.52587891e-05f, i.e. exactly 2^-16. Its neighbours
    // in that pool confirm it is the rwmath scalar-constant block, not a one-off:
    //   +0x04 0x3C8EFA35 = 0.0174532924 (deg->rad)   +0x08 0x42652EE1 = 57.2957802 (rad->deg)
    //   +0x0C 0x40490FDB = pi           +0x10 = 2pi  +0x14 = pi/2     +0x18 = sqrt(2)
    // And agent B9 independently recovered the COMPARE SHAPE from the asm @0x827EC858:
    // `vandc` (clear the sign bit == fabs) then `vcmpgtfp` against that epsilon, i.e.
    //     IsSimilar(a, b)  ==  fabs(a - b) <= 1.52587891e-05f
    // So both halves are now attested and the real predicate is reproduced below.
    // ------------------------------------------------------------------------
    Matrix44 Camera::GetViewProjectionMatrixModified() const
    {
        // The X360 has four native assertion tripwires here. The fourth deliberately
        // repeats [1][2] with the same source message as the second assertion.
        CGS_ASSERT_AT(rw::math::vpu::IsSimilar(mProjection.GetElem(0, 2), 0.0f),
                   "RwMath::IsSimilar( m_projectionMatrix.GetElem(0, 2), 0.0f )", CGS_ARTIST_CGSCAMERA_FILE, 182);
        CGS_ASSERT_AT(rw::math::vpu::IsSimilar(mProjection.GetElem(1, 2), 0.0f),
                   "RwMath::IsSimilar( m_projectionMatrix.GetElem(1, 2), 0.0f )", CGS_ARTIST_CGSCAMERA_FILE, 183);
        CGS_ASSERT_AT(rw::math::vpu::IsSimilar(mProjection.GetElem(0, 3), 0.0f),
                   "RwMath::IsSimilar( m_projectionMatrix.GetElem(0, 3), 0.0f )", CGS_ARTIST_CGSCAMERA_FILE, 184);
        CGS_ASSERT_AT(rw::math::vpu::IsSimilar(mProjection.GetElem(1, 2), 0.0f),
                   "RwMath::IsSimilar( m_projectionMatrix.GetElem(1, 2), 0.0f )", CGS_ARTIST_CGSCAMERA_FILE, 185);

        Matrix44 lViewProjectionMatrixModified = mViewProjection;
        lViewProjectionMatrixModified.SetX(mViewProjection.GetXColumn());
        lViewProjectionMatrixModified.SetY(mViewProjection.GetYColumn());
        lViewProjectionMatrixModified.SetZ(mView.GetZColumn());
        lViewProjectionMatrixModified.SetW(Vector4(mProjection.GetElem(2, 2), mProjection.GetElem(3, 2),
                                                   mProjection.GetElem(2, 3), mProjection.GetElem(3, 3)));
        return lViewProjectionMatrixModified;
    }

    // DecFIGS CgsCamera.cpp:208 (PS3 lines :210..:237), ARTIST 0x827F9510: the basis is built in double precision into the
    // columns of m_viewMatrix_64bit, with -Dot(axis, eye) as each fourth lane, then the rows are narrowed into mView. DWARF's call list has
    // the converting constructor (vector3.h, from Vector3Template<float>) and Cross into its third parameter; it lists no locals, so all names
    // here are ours.
    void Camera::LookAt(rw::math::vpu::Vector3 lEyePosition,
                        rw::math::vpu::Vector3 lUpVector,
                        rw::math::vpu::Vector3 lTargetPosition)
    {
        typedef rw::math::fpu::Vector3Template<double> Vector3_64;
        typedef rw::math::fpu::Vector4Template<double> Vector4_64;

        const Vector3_64 lTarget(static_cast<rw::math::fpu::Vector3Template<f32>>(lTargetPosition));
        const Vector3_64 lEye(static_cast<rw::math::fpu::Vector3Template<f32>>(lEyePosition));
        const Vector3_64 lZAxis(Normalize(lTarget - lEye));
        Vector3_64 lRight;
        Cross(lZAxis, Vector3_64(static_cast<rw::math::fpu::Vector3Template<f32>>(lUpVector)), lRight);
        const Vector3_64 lXAxis(Normalize(lRight));
        Vector3_64 lUpward;
        Cross(lXAxis, lZAxis, lUpward);
        const Vector3_64 lYAxis(Normalize(lUpward));
        m_viewMatrix_64bit.SetXColumn(Vector4_64(lXAxis, -Dot(lXAxis, lEye)));
        m_viewMatrix_64bit.SetYColumn(Vector4_64(lYAxis, -Dot(lYAxis, lEye)));
        m_viewMatrix_64bit.SetZColumn(Vector4_64(lZAxis, -Dot(lZAxis, lEye)));
        m_viewMatrix_64bit.SetWColumn(rw::math::fpu::GetVector4_64_WAxis());

        mView.SetX(Vector3(static_cast<f32>(m_viewMatrix_64bit.GetX().X()), static_cast<f32>(m_viewMatrix_64bit.GetX().Y()),
                           static_cast<f32>(m_viewMatrix_64bit.GetX().Z())));
        mView.SetY(Vector3(static_cast<f32>(m_viewMatrix_64bit.GetY().X()), static_cast<f32>(m_viewMatrix_64bit.GetY().Y()),
                           static_cast<f32>(m_viewMatrix_64bit.GetY().Z())));
        mView.SetZ(Vector3(static_cast<f32>(m_viewMatrix_64bit.GetZ().X()), static_cast<f32>(m_viewMatrix_64bit.GetZ().Y()),
                           static_cast<f32>(m_viewMatrix_64bit.GetZ().Z())));
        mView.SetW(Vector3(static_cast<f32>(m_viewMatrix_64bit.GetW().X()), static_cast<f32>(m_viewMatrix_64bit.GetW().Y()),
                           static_cast<f32>(m_viewMatrix_64bit.GetW().Z())));

        UpdateViewProjectionMatrix();
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::GetCgsFrustum @0x827F9778 / GetCgsFrustumParallel
    // @0x827F97B8 -- thin wrappers: write the RW frustum into a stack snapshot,
    // convert with CgsGeometric::Frustum::SetFromRwFrustum.
    // ------------------------------------------------------------------------
    void Camera::GetCgsFrustum(CgsGeometric::Frustum& lrOut) const
    {
        rw::collision::Frustum lRwFrustum;
        GetFrustum(lRwFrustum);
        lrOut.SetFromRwFrustum(lRwFrustum);
    }

    void Camera::GetCgsFrustumParallel(CgsGeometric::Frustum& lrOut) const
    {
        rw::collision::Frustum lRwFrustum;
        GetFrustumParallel(lRwFrustum);
        lrOut.SetFromRwFrustum(lRwFrustum);
    }

    // ARTIST 0x821F13F4, 0x821F1470 and 0x821F14B0 use the VecFloat Tan
    // path. The vertical conversion passes the second result to ATan at 0x821F1484.
    void Camera::SetFovHorizontal(f32 lFovHorizontal)
    {
        m_fovHorizontal = lFovHorizontal;

        // ARTIST 0x82001DA0 is the half-angle scale; 0x82001C98 is the reciprocal numerator.
        m_tanHalfFovHorizontal = rw::math::vpu::Tan(VecFloat(lFovHorizontal * 0.5f));
        m_oneOverTanHalfFovHorizontal = 1.0f / m_tanHalfFovHorizontal;

        // ARTIST 0x82001D9C is the full-angle scale.
        m_fovVertical = 2.0f * rw::math::vpu::ATan(
            rw::math::vpu::Tan(VecFloat(lFovHorizontal * 0.5f)) / m_aspectRatio);
        // ARTIST 0x82001DA0 and 0x82001C98.
        m_tanHalfFovVertical = rw::math::vpu::Tan(VecFloat(m_fovVertical * 0.5f));
        m_oneOverTanHalfFovVertical = 1.0f / m_tanHalfFovVertical;

        UpdatePerspectiveProjectionMatrix();
    }

    // CgsGraphics::Camera::GetFrustumPerspective @0x827F0AD8 (DWARF CgsCamera.h:166, .cpp:279). lbFlipped negates the two clip
    // distances (0x827F0C0C / 0x827F0C14) and, at the end, both halves of all six planes (the loop 0x827F1104..0x827F1194).
    void Camera::GetFrustumPerspective(rw::collision::Frustum& frustum, bool lbFlipped) const
    {
        Matrix44Affine transform = mView;
        transform = rw::math::vpu::Inverse(transform);
        Vector3 frustumVerts[8];
        f32 lrNear = GetNearClipPlane();
        f32 lrFar = GetFarClipPlane();
        if (lbFlipped)
        {
            lrNear = -lrNear;
            lrFar = -lrFar;
        }
        f32 lrTanHalfFovX = GetTanHalfFovHorizontal();
        f32 lrTanHalfFovY = GetTanHalfFovVertical();
        Vector3 lRightVec = transform.xAxis * lrTanHalfFovX;
        Vector3 lUpVec = transform.yAxis * lrTanHalfFovY;
        frustumVerts[0] = lRightVec + lUpVec + transform.zAxis;
        lRightVec *= 2.0f;
        lUpVec *= 2.0f;
        frustumVerts[1] = frustumVerts[0] - lRightVec;
        frustumVerts[2] = frustumVerts[1] - lUpVec;
        frustumVerts[3] = frustumVerts[2] + lRightVec;
        Vector3 tmpVec3;
        u32 index;
        for (index = 0; 4 > index; ++index)
        {
            tmpVec3 = frustumVerts[index];
            frustumVerts[index] = transform.wAxis;
            frustumVerts[index + 4] = transform.wAxis;
            frustumVerts[index] += tmpVec3 * VecFloat(lrNear);
            frustumVerts[index + 4] += tmpVec3 * VecFloat(lrFar);
        }

        frustum.SetPlane(1, rw::collision::Plane(-transform.zAxis, -rw::math::vpu::Dot(transform.zAxis, frustumVerts[4])));
        frustum.SetPlane(0, rw::collision::Plane(transform.zAxis, rw::math::vpu::Dot(transform.zAxis, frustumVerts[0])));
        Vector3 line1 = frustumVerts[1] - frustumVerts[5];
        Vector3 line2 = frustumVerts[6] - frustumVerts[5];
        Vector3 cross = rw::math::vpu::Cross(line1, line2);
        cross = rw::math::vpu::Normalize(cross);
        frustum.SetPlane(2, rw::collision::Plane(cross, rw::math::vpu::Dot(cross, frustumVerts[1])));
        line2 = frustumVerts[5] - frustumVerts[4];
        cross = rw::math::vpu::Cross(line1, line2);
        cross = rw::math::vpu::Normalize(cross);
        frustum.SetPlane(4, rw::collision::Plane(cross, rw::math::vpu::Dot(cross, frustumVerts[1])));
        line1 = frustumVerts[3] - frustumVerts[7];
        line2 = frustumVerts[4] - frustumVerts[7];
        cross = rw::math::vpu::Cross(line1, line2);
        cross = rw::math::vpu::Normalize(cross);
        frustum.SetPlane(3, rw::collision::Plane(cross, rw::math::vpu::Dot(cross, frustumVerts[3])));
        line2 = frustumVerts[7] - frustumVerts[6];
        cross = rw::math::vpu::Cross(line1, line2);
        cross = rw::math::vpu::Normalize(cross);
        frustum.SetPlane(5, rw::collision::Plane(cross, rw::math::vpu::Dot(cross, frustumVerts[3])));

        if (lbFlipped)
        {
            for (u32 luI = 0; 6 > luI; ++luI)
            {
                rw::collision::Plane lPlane = frustum.GetPlane(luI);
                lPlane.SetDistance(-lPlane.GetDistance());
                lPlane.SetNormal(-lPlane.GetNormal());
                frustum.SetPlane(luI, lPlane);
            }
        }
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::GetFrustum @0x82277298 (DWARF CgsCamera.h:158)
    //
    // Dispatch on the projection type: the X360 selects word lane THREE of
    // mProjection.wAxis (lvsl 0xC + vperm) and vcmpeqfp.-compares it against
    // 1.0 (flt_82001C98) -- the affine 1.0 the orthogonal projection stores at
    // [3][3]; equal -> parallel, else perspective with the negate flag FALSE
    // (li r5, 0 @0x82277314).
    // ------------------------------------------------------------------------
    void Camera::GetFrustum(rw::collision::Frustum& frustum) const
    {
        if (mProjection.wAxis.GetComponent(rw::math::vpu::VectorAxisW) == 1.0f)
        {
            GetFrustumParallel(frustum);
        }
        else
        {
            GetFrustumPerspective(frustum, false);
        }
    }

    // ========================================================================
    // CgsGraphics::Camera::GetFrustumPerspectiveVertices @0x827E70E0 (DWARF CgsCamera.h:174, .cpp:456)
    // A leaf, 0x827E70E0..0x827E72DC. Its one caller is TrafficEntityModule::RenderTrafficLightCoronas
    // @0x8271EC80, which bounds these eight corners to walk the Pvs cells whose traffic lights it draws.
    //
    // DWARF CgsCamera.cpp:461..:483 lists transform (Matrix44Affine, the inlined rw::math::vpu::Inverse of the
    // view matrix), lrNear / lrFar, lrTanHalfFovX / lrTanHalfFovY, lRightVec, lUpVec, tmpVec3 and index.
    // frustumVerts[0..3] are the near-plane corners and [4..7] the far-plane ones, each set walked (+x +y),
    // (-x +y), (-x -y), (+x -y) in the camera's own axes: the corner directions are
    //   d0 = (lRightVec + lUpVec) + transform.zAxis (vaddfp 0x827E721C / 0x827E724C);
    //   d1 = d0 - lRightVec * 2 (vmulfp128 0x827E7270 by 2.0f = 0x82001D9C, vsubfp 0x827E7274);
    //   d2 = d1 - lUpVec * 2 (0x827E7258 / 0x827E7278); d3 = d2 + lRightVec * 2 (vaddfp 0x827E7280)
    // stored to frustumVerts[0..3] (stvx128 0x827E7260 / 0x827E727C / 0x827E7284 / 0x827E7288), then the loop
    // (0x827E728C..0x827E72D8) reads each direction, stores the translation into [index] and [index + 4]
    // (stvx128 0x827E72A0 / 0x827E72BC) and adds direction * lrNear / direction * lrFar (vmaddfp 0x827E72C0 /
    // 0x827E72D0).
    //
    // RECORDED DIFFERENCE (core r64, conductor ruling): the loop stays on DWARF's form, `tmpVec3 * VecFloat(lrNear)` (two
    // VecFloat::VecFloat in the call list). The XDK fully unrolls the four-trip loop for it (708 B, 8.5) where ARTIST keeps the
    // loop (0x827E728C..0x827E72D8); the float overload `tmpVec3 * lrNear` keeps the loop (560 B, 15.7) but is an operator DWARF
    // does not list here, so it is not used.
    // ========================================================================
    void Camera::GetFrustumPerspectiveVertices(Vector3* frustumVerts) const
    {
        Matrix44Affine transform = mView;
        transform = rw::math::vpu::Inverse(transform);
        f32 lrNear = m_nearClipPlane;
        f32 lrFar = m_farClipPlane;
        f32 lrTanHalfFovX = GetTanHalfFovHorizontal();
        f32 lrTanHalfFovY = GetTanHalfFovVertical();
        Vector3 lRightVec = transform.xAxis * lrTanHalfFovX;
        Vector3 lUpVec = transform.yAxis * lrTanHalfFovY;
        frustumVerts[0] = (lRightVec + lUpVec) + transform.zAxis;
        lRightVec *= 2.0f;
        lUpVec *= 2.0f;
        frustumVerts[1] = frustumVerts[0] - lRightVec;
        frustumVerts[2] = frustumVerts[1] - lUpVec;
        frustumVerts[3] = frustumVerts[2] + lRightVec;
        Vector3 tmpVec3;
        u32 index;
        for (index = 0; 4 > index; ++index)
        {
            tmpVec3 = frustumVerts[index];
            frustumVerts[index] = transform.wAxis;
            frustumVerts[index + 4] = transform.wAxis;
            frustumVerts[index] += tmpVec3 * VecFloat(lrNear);
            frustumVerts[index + 4] += tmpVec3 * VecFloat(lrFar);
        }
    }

    // ========================================================================
    // The frustum-writer family (camera-frustum wave 2026-07-27).
    //
    // Every body below was decoded from the raw X360 instruction stream and
    // VERIFIED numerically: a per-instruction VMX emulator (session scratchpad
    // ppcnum.py) executed the dumps @0x827F11A8 / @0x827F0AD8 / @0x82277298 /
    // @0x827F9778 / @0x827F97B8 / @0x827EC858 / @0x827E72E0 over randomised
    // cameras (orthonormal AND general-invertible view matrices, both bool
    // values), and the C++ formulations below (mirrored in mirror.py) match
    // every output lane to within float32 rounding of the emulated stream.
    //
    // Shared head (inlined in both writers): the camera's WORLD basis + eye
    // are recovered from the mView 3x3 by the adjugate/determinant inverse --
    //   cross-pair build:      vpermwi128 0x63 == the (y,z,x,w) word rotate,
    //                          crossAB = perm(a*perm(b) - perm(a)*b)
    //   det  = dot3(row0, cross(row1,row2))          (vmsum3fp128)
    //   1/det = vrefp + 2x Newton-Raphson            (de-optimised exact)
    //   basis rows (right/up/dir) = the transposed crosses * 1/det
    //     (the vmrghw/vmrglw interleave block is exactly that transpose)
    //   eye  = -(w-row * inverse)                    (vmaddfp chain + vxor)
    // For the orthonormal cameras the game builds (LookAt / CopyToCgsCamera)
    // this equals the transpose, but the CODE computes the true inverse and is
    // reproduced as such.
    // ========================================================================

    // CgsGraphics::Camera::GetFrustumParallel @0x827F11A8 (DWARF CgsCamera.h:170, .cpp:382). The planes, in this order: near, far,
    // left (2), top (4), right (3), bottom (5); normals point into the volume and the distance is dot(normal, point on plane).
    void Camera::GetFrustumParallel(rw::collision::Frustum& frustum) const
    {
        Matrix44Affine transform = mView;
        f32 lrNear = GetNearClipPlane();
        f32 lrFar = GetFarClipPlane();
        transform = rw::math::vpu::Inverse(transform);
        Vector3 frustumVerts[8];
        f32 lfViewWindowX = 1.0f / mProjection.GetElem(0, 0);
        f32 lfViewWindowY = 1.0f / mProjection.GetElem(1, 1);
        Vector3 lRightVec = transform.xAxis * lfViewWindowX;
        Vector3 lUpVec = transform.yAxis * lfViewWindowY;
        Vector3 lAtVec = transform.zAxis;
        frustumVerts[0] = transform.wAxis + lRightVec + lUpVec + lAtVec * lrNear;
        lRightVec *= 2.0f;
        lUpVec *= 2.0f;
        frustumVerts[1] = frustumVerts[0] - lRightVec;
        frustumVerts[2] = frustumVerts[1] - lUpVec;
        frustumVerts[3] = frustumVerts[2] + lRightVec;
        f32 lfNearToFar = lrFar - lrNear;
        u32 index;
        for (index = 0; index < 4; ++index)
        {
            frustumVerts[index + 4] = frustumVerts[index] + lAtVec * lfNearToFar;
        }

        frustum.SetPlane(1, rw::collision::Plane(-transform.zAxis, -rw::math::vpu::Dot(transform.zAxis, frustumVerts[4])));
        frustum.SetPlane(0, rw::collision::Plane(transform.zAxis, rw::math::vpu::Dot(transform.zAxis, frustumVerts[0])));
        Vector3 line1 = frustumVerts[1] - frustumVerts[5];
        Vector3 line2 = frustumVerts[6] - frustumVerts[5];
        Vector3 cross = rw::math::vpu::Cross(line1, line2);
        cross = rw::math::vpu::Normalize(cross);
        frustum.SetPlane(2, rw::collision::Plane(cross, rw::math::vpu::Dot(cross, frustumVerts[1])));
        line2 = frustumVerts[5] - frustumVerts[4];
        cross = rw::math::vpu::Cross(line1, line2);
        cross = rw::math::vpu::Normalize(cross);
        frustum.SetPlane(4, rw::collision::Plane(cross, rw::math::vpu::Dot(cross, frustumVerts[1])));
        line1 = frustumVerts[3] - frustumVerts[7];
        line2 = frustumVerts[4] - frustumVerts[7];
        cross = rw::math::vpu::Cross(line1, line2);
        cross = rw::math::vpu::Normalize(cross);
        frustum.SetPlane(3, rw::collision::Plane(cross, rw::math::vpu::Dot(cross, frustumVerts[3])));
        line2 = frustumVerts[7] - frustumVerts[6];
        cross = rw::math::vpu::Cross(line1, line2);
        cross = rw::math::vpu::Normalize(cross);
        frustum.SetPlane(5, rw::collision::Plane(cross, rw::math::vpu::Dot(cross, frustumVerts[3])));
    }

    // ------------------------------------------------------------------------
    // CgsGraphics::Camera::UpdateOrthogonalProjectionMatrix @0x827E72E0
    // (DWARF CgsCamera.h:184; camera-frustum wave 2026-07-27)
    //
    // Rebuild mProjection as the orthogonal projection for half-extent scale
    // lfOrthoScale (n/f = scalars [7]/[8], lfs 0x15C/0x160):
    //   xAxis = { 1/s, 0, 0, 0 }            (fdivs flt_82001C98 / f1)
    //   yAxis = { 0, 1/s, 0, 0 }
    //   zAxis = { 0, 0, 1/(f-n), 0 }        (fdivs of the fsubs pair)
    //   wAxis = { 0, 0, n/(n-f), 1 }        (the [3][3] affine 1.0 is what
    //                                        GetFrustum dispatches on)
    // then rebuild mViewProjection (bl UpdateViewProjectionMatrix). Store
    // stream transcribed operand-for-operand from the asm.
    // ------------------------------------------------------------------------
    void Camera::UpdateOrthogonalProjectionMatrix(f32 lfOrthoScale)
    {
        // DWARF CgsCamera.cpp:622..:626 lists lZProjScale, lWProjScale, lScaleX and lScaleY.
        const f32 lScaleX = 1.0f / lfOrthoScale;
        const f32 lScaleY = 1.0f / lfOrthoScale;

        const f32 lZProjScale = 1.0f / (m_farClipPlane - m_nearClipPlane);
        const f32 lWProjScale = m_nearClipPlane / (m_nearClipPlane - m_farClipPlane);

        mProjection = Matrix44(
            Vector4(lScaleX, 0.0f, 0.0f, 0.0f),
            Vector4(0.0f, lScaleY, 0.0f, 0.0f),
            Vector4(0.0f, 0.0f, lZProjScale, 0.0f),
            Vector4(0.0f, 0.0f, lWProjScale, 1.0f));

        UpdateViewProjectionMatrix();
    }
}
