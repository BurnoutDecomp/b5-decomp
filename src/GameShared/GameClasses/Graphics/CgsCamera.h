#pragma once

// CgsGraphics::Camera -- Burnout's graphics-side camera: it owns the view / projection /
// view-projection transforms plus the cached projection scalars (fov, aspect, near/far,
// per-axis tangent + reciprocal-tangent terms) the renderer needs, and builds a culling
// CgsGeometric::Frustum on demand.
//
// LAYOUT AUTHORITY = X360 ASM (copy-ctor @0x823C51D0 / operator= @0x82218ED0). The two copy
// bodies block-move a fixed extent: a leading 0xC0 (192) bytes via twelve 16-byte lvx128/stvx128
// pairs == three 64-byte Matrix44 rows-of-four, then sixteen 8-byte lfd/stfd doubles
// (0xC0..0x13F == 128 bytes), then nine 4-byte lfs/stfs floats (0x140..0x160). The copied tail
// is +0x160 (==352) + 4 == 356, which rounded up to the type's 16-byte alignment is 368 -- the
// honest sizeof attested by the CgsGui InputBuffer 368-byte embed (see CgsGuiModuleIO.h
// CgsGraphicsCameraStorage). There is NO vptr: the ctor block-copies offset 0 from the source
// rather than installing a vtable address, so this is a plain (non-polymorphic) value type.
//
// MATH HOME: the vector/matrix members are the repo-canonical rw::math::vpu Vector4 / Matrix44
// (via BrnCommonTypes.h) -- the same 16-byte-lane types every sibling (CgsFrustum, the physics/
// world TUs) embeds. GetFrustum's projection-type test reduces to the single-lane (lane0)
// float compare the X360 vcmpeqfp. emits.
//
// FLAG (member naming): the X360 bodies in this TU touch the leading matrices only positionally
// (GetFrustum reads the second matrix's wAxis lane0 as the projection-type discriminator;
// SetFovHorizontal writes the 0x140 float block). The semantic names mView / mProjection /
// mViewProjection and the projection-scalar field names are inferred from the camera role and
// the SetFovHorizontal store pattern; the byte offsets are the ground truth and are pinned by
// _AssertLayout below. The sixteen f64 at 0xC0 are modelled as an opaque maClipState[16] span --
// no X360 body in this key set reads them by field, so they are left un-named (honest layout,
// not fabricated semantics).

#include <cstddef>  // offsetof
#include "types.hpp"
#include "BrnCommonTypes.h"                                          // rw::math::vpu Vector4 / Matrix44
#include "GameShared/GameClasses/Geometric/Primitives/CgsFrustum.h"  // CgsGeometric::Frustum
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"  // rw::math::fpu::Matrix44_64 (DWARF matrix44.h:339)
#include "rw/math/fpu/constants.h"                                   // rw::math::fpu::HALF_PI

// The camera defaults: file-scope constants of this header (DWARF CgsCamera.h:26-36, internal
// linkage; the reference header :20-31 spells them `static const float32_t`). Initialised from an
// expression or another constant, so each including TU that reads one holds its own .data copy:
// CgsCamera's KF_DEFAULT_FOVHORIZONTAL / KF_DEFAULT_ASPECTRATIO at 0x82F30FD4 / 0x82F30FD8 (read by
// the reset thunk 0x827F94F8..0x827F9504), the widescreen aspect at 0x82F30FD0 and in
// MainMapComponent::SetZoom's TU at 0x82F25AD4; the literal near/far planes sit in .rdata 0x820D1704/08.
static const f32 KF_ASPECTRATIO_WIDESCREEN = ( 16.0f / 9.0f );
static const f32 KF_ASPECTRATIO_STANDARD = ( 4.0f / 3.0f );
static const f32 KF_ASPECTRATIO_SQUARE = ( 1.0f );

static const f32 KF_ASPECTRATIO_STAND_IN_PLEASE_REMOVE_ME = KF_ASPECTRATIO_WIDESCREEN;

static const f32 KF_DEFAULT_FOVHORIZONTAL = rw::math::fpu::HALF_PI;
static const f32 KF_DEFAULT_ASPECTRATIO = KF_ASPECTRATIO_WIDESCREEN;
static const f32 KF_DEFAULT_NEARCLIPPLANE = 0.1f;
static const f32 KF_DEFAULT_FARCLIPPLANE = 1000.0f;
static const f32 KF_DEFAULT_DEPTHOFFIELD = 1.0f;

namespace CgsGraphics
{
    // The RW-side frustum snapshot the Camera frustum writers produce and
    // CgsGeometric::Frustum::SetFromRwFrustum consumes. DECODED (camera-frustum
    // wave 2026-07-27) from the X360 GetFrustumParallel @0x827F11A8 /
    // GetFrustumPerspective @0x827F0AD8 store streams (the stack slot is 96
    // bytes: 6 stvx128 rows copied out through the ld/std pairs -- the old
    // 128-byte opaque placeholder is RETIRED): SIX world-space planes, each
    // stored [Nx, Ny, Nz, D] with D == dot3(N, PointOnPlane) (i.e. the plane
    // satisfies dot3(N, p) == D; N points INTO the view volume; the near/far
    // normals are the UN-normalised world view direction, the four side
    // normals are unit-normalised face-edge crosses).
    //
    // Plane order (attested by the write order of both writers):
    //   [0] near   [1] far   [2] left(-right face)   [3] right(+right face)
    //   [4] top(+up face)    [5] bottom(-up face)
    struct CameraRwFrustum
    {
        Vector4 maPlanes[6];
    };

    class Camera
    {
    public:
        // Default ctor -- not attested in this key set (no zero-init body in the ledger). DWARF CgsCamera.h declares
        // no copy constructor and no operator=: ARTIST's Camera::Camera 0x823C51D0 and Camera::operator= 0x82218ED0 are
        // the compiler-generated memberwise copies over the members below (the matrices by lvx128 / stvx128, the
        // Matrix44_64 by sixteen lfd / stfd through Vector4Template's lane-wise operator=, the nine floats by lfs / stfs).
        Camera() {}

        // ---- the DWARF frustum-writer family (CgsCamera.h:144-174), RECONSTRUCTED
        //      (camera-frustum wave 2026-07-27; every body verified lane-for-lane
        //      against a numeric emulation of the X360 instruction stream) --------
        //
        // RECONCILE NOTES vs the previously-committed shapes:
        //   * the real GetFrustum/GetFrustumParallel/GetFrustumPerspective take the
        //     RW-side 6-plane OUT-PARAM (DWARF `void GetFrustum(Frustum&) const` --
        //     the unqualified "Frustum" is the rw-side type, modelled here as
        //     CameraRwFrustum); the old committed no-arg `const CgsGeometric::
        //     Frustum&` accessors are PC-ADDITIVE bridges (kept below, now bodied).
        //   * GetFrustumPerspective carries the DWARF bool (negate-near/far: the
        //     X360 fnegs both clip planes on entry and fully negates all six
        //     result planes on exit) the committed decl had dropped.
        //   * GetCgsFrustumParallel is reconciled from `(CgsGeometric::Frustum*)`
        //     to the DWARF `(Frustum&) const`.
        //   * the projection-type discriminator is mProjection.wAxis lane THREE
        //     (the affine 1.0 the orthogonal projection carries in +0x7C), NOT
        //     lane0 as the earlier committed dispatch body read -- @0x82277298
        //     `lvsl v0,0,0xC / vspltw v7 / vperm` selects word lane 3.

        // CgsGraphics::Camera::GetFrustum @0x82277298 (DWARF CgsCamera.h:158) --
        // dispatch on the projection type: wAxis.w == 1.0 -> parallel, else
        // perspective (with the negate flag false).
        void GetFrustum(CameraRwFrustum& lrOut) const;

        // CgsGraphics::Camera::GetFrustumParallel @0x827F11A8 (DWARF :170) --
        // write the 6 world-space planes of the orthogonal view volume.
        void GetFrustumParallel(CameraRwFrustum& lrOut) const;

        // CgsGraphics::Camera::GetFrustumPerspective @0x827F0AD8 (DWARF :166) --
        // write the 6 world-space planes of the perspective view volume;
        // lbNegateNearFar negates the near/far clip distances for the corner
        // build and negates every result plane.
        void GetFrustumPerspective(CameraRwFrustum& lrOut, bool lbNegateNearFar) const;

        // ADDITIVE (L3 RACEINTRO, 2026-09-27) -- CgsGraphics::Camera::GetFrustumPerspectiveVertices @0x827E70E0
        // (DWARF :174, `void GetFrustumPerspectiveVertices(Vector3*) const`): the eight world-space corners of the
        // perspective view volume, [0..3] on the near plane and [4..7] on the far one. Its one caller is
        // TrafficEntityModule::RenderTrafficLightCoronas @0x8271EC80 (the frustum's Pvs cells).
        void GetFrustumPerspectiveVertices(Vector3* frustumVerts) const;

        // CgsGraphics::Camera::GetCgsFrustum @0x827F9778 (DWARF :144) -- the RW
        // frustum converted into the CGS swizzled-plane form.
        void GetCgsFrustum(CgsGeometric::Frustum& lrOut) const;

        // CgsGraphics::Camera::GetCgsFrustumParallel @0x827F97B8 (DWARF :153).
        void GetCgsFrustumParallel(CgsGeometric::Frustum& lrOut) const;

        // CgsGraphics::Camera::UpdateOrthogonalProjectionMatrix @0x827E72E0
        // (DWARF :184) -- rebuild mProjection as the orthogonal projection for
        // the half-extent scale lfOrthoScale (near/far from the cached scalars),
        // then rebuild mViewProjection.
        void UpdateOrthogonalProjectionMatrix(f32 lfOrthoScale);

        // CgsGraphics::Camera::SetFovHorizontal @0x821F13B0 -- recompute the cached projection
        // scalars from a horizontal field-of-view (RADIANS) and rebuild the perspective
        // projection matrix. BODIED in CgsCamera.cpp (destub wave 2026-07-26): the DWARF scalar
        // names (m_fovHorizontal / m_(oneOver)TanHalfFov* / m_fovVertical / m_aspectRatio) pin
        // every store; the XMVectorTan/XMVectorATan polynomial pair is lowered to tanf/atanf
        // per the ICEMath.cpp precedent (FLAG there: poly table un-recovered, libm equivalent).
        //
        // ---- Construct family (X360): the DWARF (CgsCamera.h:59/:66/:78) declares BOTH the
        //      no-arg Construct() and Construct(f32,f32,f32,f32), plus Release(). The 4-arg
        //      body is @0x827F0A08 (aspect/near/far stores + identity view + SetFovHorizontal
        //      tail call); the no-arg Construct() is @0x827F94E8, the body that forwards the
        //      KF_DEFAULT_* camera defaults. Both bodied in CgsCamera.cpp.
        //
        //      ⚠ CORRECTED 2026-08-17 (reflections step 2, envproducer finding F1). The old
        //      note here claimed Construct() and Release() ICF-FOLD to that one reset body.
        //      They do not: Release() is the EMPTY body, folded onto @0x8284CB38 (a single
        //      `blr` + `.long 0` -- the sink every empty body in the image collapsed into, and
        //      which therefore carries an unrelated name, CgsSceneManager::CgsCollision::
        //      BaseCollisionGenerator::Destruct, with 193 xrefs). The two are told apart by
        //      BrnGraphics::EnvironmentMap, which calls BOTH over the SAME six Camera objects
        //      at the same 0x170 stride:
        //          EnvironmentMap::Construct @0x827B40D0 : `bl sub_827F94E8`   (the reset)
        //          EnvironmentMap::Release   @0x827B4218 : `bl BaseCollisionGenerator__Destruct`
        //          EnvironmentMap::Prepare   @0x827B4188 : `bl BaseCollisionGenerator__Destruct`
        //      so the loop that RELEASES a camera calls the empty one and the loop that
        //      CONSTRUCTS it calls the reset. Every PC call site that meant the reset now says
        //      Construct(); see the CgsCamera.cpp banner for the list. ----
        void Construct();
        // ADDITIVE overload (DWARF CgsCamera.h:66, X360 @0x827F0A08).
        void Construct(f32 lfFovHorizontal, f32 lfAspectRatio, f32 lfNearClipPlane, f32 lfFarClipPlane);
        // ADDITIVE, declaration-only (no body is defined). FLAG: the original header
        // has no Clear() member and no console body was identified. WorldModule::Prepare's
        // clear of the cached camera input resolves to BrnDirector::Camera::Camera::Clear
        // (Director/Camera/Camera.cpp), not to this.
        void Clear();
        // DWARF CgsCamera.h:69 (CgsCamera.cpp:67): the empty lifecycle member the console calls right
        // after Construct() (the PS3 GenerateFrustumQueries / GenerateDispatchLists call
        // Camera::Construct then Camera::Prepare on their function-static camera); ARTIST folds
        // every empty body onto 0x8284CB38.
        void Prepare();
        void Release();
        void LookAt(rw::math::vpu::Vector3 lEyePosition,
                    rw::math::vpu::Vector3 lUpVector,
                    rw::math::vpu::Vector3 lTargetPosition);
        void SetPerspectiveProjectionMatrixRightHanded();

        void SetFovHorizontal(f32 fovHorizontal);

        // ---- the other three DWARF projection setters (CgsCamera.h:97 / :100 / :103) -----
        // ADDED 2026-08-17 (reflections step 2, envproducer finding F2). All three are
        // `inline` in the original header and have no standalone X360 body; the DecFIGS DWARF
        // names them as INLINED SUBROUTINES of BrnGraphics::EnvironmentMap::Prepare
        // (references/DecFIGS/dwarfdump/GameSource/World/EnvironmentMap/BrnEnvironmentMap.cpp
        // lists exactly CgsGraphics::Camera::SetFovHorizontal / SetAspectRatio /
        // SetFarClipPlane / SetNearClipPlane and nothing else of this class), and Prepare
        // @0x827B4188 gives each one store-for-store and call-for-call:
        //     SetAspectRatio(A)   0x827B41C0  stfs f0, 0x158(r31)   m_aspectRatio = A
        //                         0x827B41C4  bl   SetFovHorizontal (f1 = 0x140 = m_fovHorizontal)
        //                         0x827B41CC  bl   UpdatePerspectiveProjectionMatrix
        //     SetFarClipPlane(F)  0x827B41D8  stfs f0, 0x160(r31)   m_farClipPlane = F
        //                         0x827B41DC  bl   UpdatePerspectiveProjectionMatrix
        //     SetNearClipPlane(N) 0x827B41E8  stfs f0, 0x15C(r31)   m_nearClipPlane = N
        //                         0x827B41EC  bl   UpdatePerspectiveProjectionMatrix
        // 0x158 / 0x15C / 0x160 == m_aspectRatio / m_nearClipPlane / m_farClipPlane. The store ORDER is the
        // asm's, not a guess: each stfs sits AFTER the preceding `bl`, and a store cannot be
        // scheduled across a call that may read it. The LegacySrc CgsCamera.h bodies
        // (rung 3, style only) are these three verbatim, which is the independent check.
        // SetAspectRatio re-runs SetFovHorizontal because the VERTICAL fov is derived from the
        // aspect (SetFovHorizontal: fovV = 2*atan(tanHalfH / m_aspectRatio)); the trailing
        // UpdatePerspectiveProjectionMatrix is redundant with SetFovHorizontal's own tail call
        // and is kept because the console emits it.
        void SetAspectRatio(f32 lfAspectRatio)
        {
            m_aspectRatio = lfAspectRatio;
            SetFovHorizontal(m_fovHorizontal);
            UpdatePerspectiveProjectionMatrix();
        }
        void SetNearClipPlane(f32 lfNearClipPlane)
        {
            m_nearClipPlane = lfNearClipPlane;
            UpdatePerspectiveProjectionMatrix();
        }
        void SetFarClipPlane(f32 lfFarClipPlane)
        {
            m_farClipPlane = lfFarClipPlane;
            UpdatePerspectiveProjectionMatrix();
        }

        // CgsGraphics::Camera::UpdateViewProjectionMatrix @0x827E7030 (wave 2) --
        // rebuild mViewProjection = mView (affine) * mProjection. Body in
        // CgsCamera.cpp. Attested callers: BrnWorld::ShadowMap::
        // CalculateShadowMapCameras, Camera::UpdateOrthogonalProjectionMatrix,
        // Camera::SetPerspectiveProjectionMatrixRightHanded,
        // Camera::UpdatePerspectiveProjectionMatrix, Camera::LookAt.
        void UpdateViewProjectionMatrix();
        // DWARF CgsCamera.h:188 (body :362), header-inline: ARTIST stores the four rows at +0x40 and calls
        // UpdateViewProjectionMatrix in ShadowMap::CalculateShadowMapCameras (0x827DAAC0..0x827DAAF8, 0x827DAD80..0x827DAD90).
        void SetProjectionMatrix(Matrix44::InParam lProj)
        {
            mProjection = lProj;
            UpdateViewProjectionMatrix();
        }

        // --- PENDING DECLARATIONS (cross-TU; bodies live in their own not-yet-
        //     landed TUs; call shapes attested at the BrnWorld::ShadowMap::
        //     ComputeTSMMatrix @ 0x827BFF58 call sites) ------------------------

        // @call 0x827BFFD4: r3 = source camera (this), r4 = destination.
        void Clone(Camera* lpDest);
        // @calls 0x827BFFF0 / 0x827C000C: rebuild mProjection/mViewProjection
        // from the cached projection scalars.
        void UpdatePerspectiveProjectionMatrix();

    public:
        // PROMOTED 2026-07-24: WorldModule::GenerateFrustumQueries @0x827DADF8 reads the
        // cached perspective frustum from CONST cameras (the six env-map face cameras and
        // the shadow cascades), so this accessor is public + const, matching its real use.
        // FLAG (PC-additive bridge, re-bodied 2026-07-27): the DWARF camera has NO no-arg
        // frustum accessors and NO cached CgsGeometric::Frustum member -- the real X360
        // shape is the out-param family above. These bridges run the REAL writer into a
        // function-local static CgsGeometric::Frustum (via Frustum::SetFromRwFrustum) so
        // the committed BrnWorldModule call shape keeps X360 semantics; reconcile those
        // call sites to the out-param family when that TU is next reworked.
        const CgsGeometric::Frustum& GetFrustumParallel() const;
        const CgsGeometric::Frustum& GetFrustumPerspective() const;
        const CgsGeometric::Frustum& GetFrustum();

        // The cached view-projection the frustum-test events carry.
        const Matrix44& GetViewProjectionMatrix() const { return mViewProjection; }

        // DWARF CgsCamera.h:107..:125 and :129 / :131 -- the header-inline accessors of the cached projection scalars and the
        // matrices (the _compile/CgsGraphicsUnity.cpp:753 / :920..:932 entries list them as functions, and the call lists of
        // BrnRendererModule::Update, GetFrustumPerspective and GetFrustumParallel name them).
        f32 GetFovHorizontal() const { return m_fovHorizontal; }                                          // :107
        f32 GetOneOverTanHalfFovHorizontal() const { return m_oneOverTanHalfFovHorizontal; }              // :109
        f32 GetTanHalfFovHorizontal() const { return m_tanHalfFovHorizontal; }                            // :111
        f32 GetFovVertical() const { return m_fovVertical; }                                              // :114
        f32 GetOneOverTanHalfFovVertical() const { return m_oneOverTanHalfFovVertical; }                  // :116
        f32 GetTanHalfFovVertical() const { return m_tanHalfFovVertical; }                                // :118
        f32 GetAspectRatio() const { return m_aspectRatio; }                                              // :121
        f32 GetNearClipPlane() const { return m_nearClipPlane; }                                          // :123
        f32 GetFarClipPlane() const { return m_farClipPlane; }                                            // :125
        const Matrix44Affine& GetViewMatrix() const { return mView; }                                     // :129
        const Matrix44& GetProjectionMatrix() const { return mProjection; }                               // :131

        // ---- ADDITIVE (WorldModule::GenerateDispatchLists @0x827D1CE8) ----
        // Bodied in CgsCamera.cpp. FLAG: the DWARF Camera has NO GetPosition/
        // GetDirection members -- the X360 call sites read the DIRECTOR camera's
        // transform rows (+0x30/+0x20) directly; these PC-additive accessors return
        // the same values derived from the orthonormal view matrix this camera was
        // built from (LookAt/CopyToCgsCamera), so the committed WorldModule call
        // shape keeps X360 semantics.
        Vector3 GetPosition() const;
        Vector3 GetDirection() const;
        // The shader-constant view-projection form @0x827EC858 (DWARF :136,
        // returned by value): rows = VP col0 / VP col1 / mView col2 (linear
        // view z) / the projection z-w coefficient quartet. RECONSTRUCTED in
        // CgsCamera.cpp (camera-frustum wave 2026-07-27) -- the earlier
        // "half-texel adjusted" role note was a guess and is superseded.
        Matrix44 GetViewProjectionMatrixModified() const;
        // (the PC-additive `void SetFarClip(f32)` -- a bare m_farClipPlane store with no
        //  projection rebuild -- is RETIRED 2026-08-17: all three of its call sites were the
        //  console's inlined Camera::SetFarClipPlane, i.e. the store IMMEDIATELY followed by
        //  UpdatePerspectiveProjectionMatrix, and now say so. See SetFarClipPlane above.)

    public:
        // +0x00..0x3F -- view transform: DWARF CgsCamera.h:202 `Matrix44Affine m_viewMatrix` (four
        // Vector3 rows, 16 bytes each; ARTIST 0x827F0A08 builds it with Matrix44Affine::SetIdentity).
        Matrix44Affine mView;
        // +0x40..0x7F -- projection transform. GetFrustum reads mProjection.wAxis lane0 (+0x70) as
        // the parallel-vs-perspective discriminator (== 1.0 -> parallel).
        Matrix44 mProjection;
        // +0x80..0xBF -- combined view*projection transform.
        Matrix44 mViewProjection;
        // +0xC0..0x13F -- DWARF (CgsCamera.h:206): `Matrix44_64 m_viewMatrix_64bit`, the
        // DOUBLE-precision view matrix (four rows of Vector4Template<double>). LookAt @0x827F9510 builds the
        // view in double precision here, then narrows it into mView. Matrix44_64 is DWARF's own typedef
        // (matrix44.h:339, a nested name of Camera in the dump).
        typedef rw::math::fpu::Matrix44_64 Matrix44_64;
        Matrix44_64 m_viewMatrix_64bit;
        // +0x140..0x163 -- cached projection scalars, DWARF's nine members in its order
        // (CgsCamera.h:209, :210, :211, :213, :214, :215, :217, :218, :219).
        f32      m_fovHorizontal;
        f32      m_oneOverTanHalfFovHorizontal;
        f32      m_tanHalfFovHorizontal;
        f32      m_fovVertical;
        f32      m_oneOverTanHalfFovVertical;
        f32      m_tanHalfFovVertical;
        f32      m_aspectRatio;
        f32      m_nearClipPlane;
        f32      m_farClipPlane;

        // No member follows maProjectionScalars (DWARF lists none): the 368-byte (0x170) attested sizeof is the 16-byte
        // alignment padding after +0x164, which the compiler-generated copies (ARTIST 0x823C51D0 / 0x82218ED0) do not copy.
    };

#ifndef NDEBUG
    // Pin the byte offsets the X360 bodies depend on (pointer-invariant on LLP64 -- no pointer
    // members in the copied extent). Never called.
    inline void Camera_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(Camera) == 0x170), "CgsGraphics::Camera sizeof must be 368 (X360 embed)");
        CGS_STATIC_ASSERT((__alignof(Camera) == 16), "CgsGraphics::Camera must be 16-aligned");
        CGS_STATIC_ASSERT((offsetof(Camera, mView)              == 0x00),  "mView @0x00");
        CGS_STATIC_ASSERT((offsetof(Camera, mProjection)        == 0x40),  "mProjection @0x40");
        CGS_STATIC_ASSERT((offsetof(Camera, mViewProjection)    == 0x80),  "mViewProjection @0x80");
        CGS_STATIC_ASSERT((offsetof(Camera, m_viewMatrix_64bit) == 0xC0),  "m_viewMatrix_64bit @0xC0");
        CGS_STATIC_ASSERT((offsetof(Camera, m_fovHorizontal)    == 0x140), "m_fovHorizontal @0x140");
        CGS_STATIC_ASSERT((offsetof(Camera, m_aspectRatio)      == 0x158), "m_aspectRatio @0x158");
        CGS_STATIC_ASSERT((offsetof(Camera, m_nearClipPlane)    == 0x15C), "m_nearClipPlane @0x15C");
        CGS_STATIC_ASSERT((offsetof(Camera, m_farClipPlane)     == 0x160), "m_farClipPlane @0x160");
    }
#endif
}
