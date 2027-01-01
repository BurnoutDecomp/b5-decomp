// ============================================================================
// GameSource/Effects/Particles/Native/BrnLionBlendRenderer.cpp
//
// BrnGraphics::LionBlendRenderer -- the concrete immediate-mode blend renderer that
// LionParticleRender drives. It OWNS a BrnGraphics::Im3dBlend by value at offset 0 (the DWARF
// says composition, not inheritance -- see BrnLionBlendRenderer.h for the whole byte table and
// the ParticleModule container bound that fixes sizeof at 0x1E0).
//
// ============================================================================

#include "GameSource/Effects/Particles/Native/BrnLionBlendRenderer.h"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"  // CgsGraphics::ImRendererBase (mgpActiveRenderer)
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitter.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleLocator.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionBindings.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleDescriptor.h"  // cParticleDescriptor::Material / Flags
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBehaviour.h"   // cParticleBehaviour::mPivotPoint
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleMaterial.h"    // cParticleMaterial (SetupFromMaterial)
#include "GameSource/Effects/BrnEffectsUtils.h"
#include "GameShared/GameClasses/Numeric/CgsTrig.h"
#include "SDKs/EATech/include/rw/math/vpu/matrix33_operation.h"
#include "rw/math/vpu/vector2_operation.h"                 // BuildUVData / BuildUVs / FastMatrix33FromEulerXYZ / K_VECTOR4_*
#include "GameSource/Effects/Particles/Native/BrnLionBlendVertex.h"  // LionBlendVertex::VertexIterator (the vertex writer)
#include "SDKs/EATech/include/cmn/renderengine/types.h"    // renderengine::RGBA8
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"
#include "rw/math/vpu/matrix44affine_operation.h"               // rw::math::vpu::TransformPoint
#include "rw/math/vpu/vector3_operation.h"                      // Normalize / Magnitude / Dot / Cross / Lerp
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"  // shadow::Device::SetState -- the console's own applier
#include <cmath>   // sqrtf -- the two normalisations
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <cstdlib>  // [lionquad] opt-in glass witness filter
#include <cstring>  // [lionquad] texture names
#include <cstdio>   // [lionsprite] witness   // the one-shot CreateInternalMaterial announcement
#include "GameSource/Effects/Particles/LionParticleRender.h"   // LionParticleRender::CreateInternalMaterial / cParticleMaterial (the Lion trap stubs below)

namespace BrnGraphics
{

// ---------------------------------------------------------------------------
// BrnGraphics::LionBlendRenderer::EndRendering  @ 0x8227E610
//
// End the immediate-mode blend batch: bind the shared standard blend state through this
// renderer's own SetState (X360 word 10 `bl CgsGraphics::ImRendererBase::SetState` with
// r3 = this+4, r4 = dword_83010F20), then run the inlined
// CgsGraphics::ImRenderer<V>::EndRendering: assert this renderer is the active one and clear
// the active-renderer module static.
// Called by BrnParticle::LionParticleRender::EndRendering.
//
// ⭐ `this + 4` IS NOW A NAMED PATH. X360 word 7 (0x8227E62C `addi r30, r31, 4`) followed by
// the `if (this == 0) r30 = 0` guard at words 12-14 is MSVC's derived->base pointer adjustment
// for a NON-PRIMARY base: mRenderer sits at offset 0 and its own ImRendererBase subobject sits
// 4 bytes in, past the ImRenderer<V> vptr the DWARF spells `_vptr.ImRenderer`. With mRenderer
// modelled it is `&mRenderer` upcast, not a reinterpret_cast of `this`.
// ---------------------------------------------------------------------------
void LionBlendRenderer::EndRendering()
{
    // The X360's dword_83010F20 is the shared standard state built by ConstructOnceOnly.
    // Use its typed library slot so Lion and GUI rendering share the same initialized object.
    SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);

    // ImRenderer<LionBlendVertex>::EndRendering (DWARF CgsImRenderer.h:644, header-inline: its assert
    // bakes the header's path and line 645); the XDK inlines it here as ARTIST does.
    mRenderer.EndRendering();
}

// ---------------------------------------------------------------------------------------------
// BrnGraphics::LionBlendRenderer::SetCameraData  @ 0x822824F8   (DWARF BrnLionBlendRenderer.h:74)
//
// Store the frame's three camera matrices and derive the Lion-side camera transform from the
// back matrix. Called once per material group by LionParticleRender::RenderGroupBeginLite
// @0x822894C8, which passes `&mBackMat` / `&mViewMat` / `&mViewProjection` straight out of its
// own object (words 29-31: `addi r4,r30,0x60`, `addi r5,r30,0xA0`, `addi r6,r30,0xE0`).
//
// TWO HALVES, and the asm keeps them apart:
//
//   1. mCameraTransform (this+0xE0) is built SCALAR, three floats per row, with the fourth lane
//      FORCED: 0.0 on the three basis rows (flt_82001CC0, read out of the image as 00000000)
//      and 1.0 on the translation row (flt_82001C98 == 3F800000). Words 4-40 -- twelve `lfs`
//      from arBackMat at +0/4/8, +0x10/14/18, +0x20/24/28, +0x30/34/38 and sixteen `stfs` into
//      +0xE0..+0x11C. ⚠ The w lanes are NOT copied from arBackMat: the console overwrites them,
//      which is the whole point of the scalar path existing beside the vector path below.
//
//   2. mBackMat / mViewMat / mViewProjection are copied WHOLE, four `lvx128`/`stvx128` pairs
//      each at +0x00/+0x10/+0x20/+0x30 (words 43-58) -- w lanes included, verbatim.
//
// The two halves read arBackMat twice on purpose; the first is a lossy convert to the Lion
// cMatrix convention (w = 0,0,0,1), the second is the faithful copy the draw halves billboard
// against. Reproduced exactly -- collapsing them into one copy would silently change the w
// lanes mCameraTransform hands to BuildCameraOrientatedLocator.
// ---------------------------------------------------------------------------------------------
void LionBlendRenderer::SetCameraData(const rw::math::vpu::Matrix44Affine& arBackMat,
                                      const rw::math::vpu::Matrix44Affine& arViewMat,
                                      const rw::math::vpu::Matrix44& arViewProjection)
{
    // --- half 1: the scalar convert into the Lion cMatrix (0x82282504..0x822825A0) ------------------
    mCameraTransform.SetAxisX(arBackMat.xAxis.GetX(), arBackMat.xAxis.GetY(), arBackMat.xAxis.GetZ(), 0.0f);
    mCameraTransform.SetAxisY(arBackMat.yAxis.GetX(), arBackMat.yAxis.GetY(), arBackMat.yAxis.GetZ(), 0.0f);
    mCameraTransform.SetAxisZ(arBackMat.zAxis.GetX(), arBackMat.zAxis.GetY(), arBackMat.zAxis.GetZ(), 0.0f);
    mCameraTransform.SetAxisW(arBackMat.wAxis.GetX(), arBackMat.wAxis.GetY(), arBackMat.wAxis.GetZ(), 1.0f);

    // --- half 2: the three verbatim 64-byte copies (asm words 43-58) -------------------------
    mBackMat         = arBackMat;
    mViewMat         = arViewMat;
    mViewProjection  = arViewProjection;
}

    typedef CgsNumeric::TrigFunctions<CgsNumeric::TrigBaseFunctions5> TrigFunctions;

    // ARTIST 0x8227A478 (DWARF BrnLionBlendRenderer.cpp:130). A look-at with a constant world up: only the up vector's w
    // store survives (0x8227A4F0), its x, y and z are folded into the first cross product.
    void LionBlendRenderer::BuildCameraOrientatedLocator(cMatrix& aLocator, const cParticleEmitter* const apEmitter,
                                                         const cMatrix& lCamera, const cTime& lCurrentLocatorTime)
    {
        aLocator = apEmitter->GetBindings().GetpLocator()->GetMat(lCurrentLocatorTime);

        cVector lZAxis;
        cVector lXAxis, lYAxis;

        lYAxis.Set(0.0f, 1.0f, 0.0f, 0.0f);
        lZAxis = lCamera.GetAxisW() - aLocator.GetAxisW();
        lZAxis.Normalise();
        lXAxis.Cross(lYAxis, lZAxis);
        lXAxis.Normalise();
        lYAxis.Cross(lZAxis, lXAxis);

        aLocator.SetAxisX(lXAxis);
        aLocator.SetAxisY(lYAxis);
        aLocator.SetAxisZ(lZAxis);
    }
}

// ARTIST 0x82282330, called by the three shapes at 0x82282B00, 0x82282F9C, 0x82283590 and 0x8228399C. DWARF
// BrnLionBlendRenderer.cpp:59, a plain global function. The four corners go out as 0, 1, 3, 2.
void QuadDraw(BrnGraphics::LionBlendVertex::VertexIterator& lVertexIterator,
              const BrnEffects::Utils::BuildUVData& lUVData,
              const RenderedParticle& aPart,
              const rw::math::vpu::Vector3* const apPos,
              const cParticleEmitter& aEmitter)
{
    const rw::RGBA lColour = BrnEffects::Utils::ConvertVector4ToRwRgbaOverbright(aPart.mvColour);

    rw::math::vpu::Vector4 laUvUv[4];
    BrnEffects::Utils::BuildUVs(lUVData, VecFloat(aPart.mvRotPlusFrame.GetPlus()),
                                VecFloat(aPart.mvSizePlusNextFrame.GetPlus()), laUvUv);

    // How far the frame number stands between two frames, for the materials that blend them.
    VecFloat lvfWeight = rw::math::vpu::GetVecFloat_Zero();
    if ((lUVData.muMaterialFlags & BrnEffects::Utils::BuildUVData::KU_MATERIAL_FLAG_INTERFRAMEBLEND) != 0)
    {
        lvfWeight = aPart.mvRotPlusFrame.GetPlus() - rw::math::vpu::Floor(VecFloat(aPart.mvRotPlusFrame.GetPlus()));
    }

    const rw::math::vpu::Vector4 lPosPlusWeight0(apPos[0], lvfWeight);
    const rw::math::vpu::Vector4 lPosPlusWeight1(apPos[1], lvfWeight);
    const rw::math::vpu::Vector4 lPosPlusWeight2(apPos[2], lvfWeight);
    const rw::math::vpu::Vector4 lPosPlusWeight3(apPos[3], lvfWeight);

    lVertexIterator.Write(lPosPlusWeight0, lColour, laUvUv[0]);
    lVertexIterator.Write(lPosPlusWeight1, lColour, laUvUv[1]);
    lVertexIterator.Write(lPosPlusWeight3, lColour, laUvUv[3]);
    lVertexIterator.Write(lPosPlusWeight2, lColour, laUvUv[2]);
}

namespace BrnGraphics
{
    // DWARF BrnLionBlendRenderer.cpp:96: the Lion rows as the renderware matrix, whole registers
    // (0x822829E4..0x82282A00, 0x822832F4..0x82283338).
    inline void LionBlendRenderer::MatrixConvert(const cMatrix& lMatIn, rw::math::vpu::Matrix44Affine& lmatOut)
    {
        lmatOut = reinterpret_cast<const rw::math::vpu::Matrix44Affine&>(lMatIn);
    }

    // ARTIST 0x82282608 (DWARF BrnLionBlendRenderer.cpp:223). The camera-facing quad: the particle's position goes through its
    // locator into the back matrix's translation, and the back matrix orients the corners.
    void LionBlendRenderer::RenderSprites(EffectsVertexBufferIterator& lVertexIterator, RenderedParticle* const apParticles,
                                          const cMatrix* const pMatrices, const U32 aParticleCount,
                                          const cParticleEmitter* apEmitter, const cTime& lCurrentLocatorTime)
    {
        U32 i;
        Vector3 lPoints[4];
        cParticleMaterial* lpMaterial;

        LionBlendVertex::VertexIterator& lLionBlendVertexIterator =
            static_cast<LionBlendVertex::VertexIterator&>(lVertexIterator);

        const u32 luVerticesFree = lVertexIterator.GetVerticesFree();
        if (luVerticesFree < aParticleCount * 4)
        {
            return;
        }

        const cParticleDescriptor& descriptor = *apEmitter->GetDescriptor();
        lpMaterial = descriptor.Material();

        BrnEffects::Utils::BuildUVData lUVData;
        lUVData.SetupFromMaterial(*lpMaterial);

        const cParticleBehaviour& behaviour = *apEmitter->GetCurrentBehaviour();

        Vector3 lvPivot(reinterpret_cast<const rw::math::vpu::VectorIntrinsic&>(behaviour.mPivotPoint));   // PS3 0xEDF5C: the register constructor (vector3_type_inline.h:263)

        for (i = 0; i < aParticleCount; ++i)
        {
            const RenderedParticle& lPart = apParticles[i];

            const VecFloat lvfX1 = lPart.mvSizePlusNextFrame.GetX() - lPart.mvSizePlusNextFrame.GetX() * lvPivot.GetX();
            const VecFloat lvfY1 = lPart.mvSizePlusNextFrame.GetY() - lPart.mvSizePlusNextFrame.GetY() * lvPivot.GetY();

            const VecFloat lvfX0 = lvfX1 - lPart.mvSizePlusNextFrame.GetX();
            const VecFloat lvfY0 = lvfY1 - lPart.mvSizePlusNextFrame.GetY();

            if (!IsZero(lPart.mvRotPlusFrame.GetX()) || !IsZero(lPart.mvRotPlusFrame.GetY()))
            {
                lPoints[0].Set(lvfX0, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[1].Set(lvfX0, lvfY1, rw::math::vpu::GetVecFloat_Zero());
                lPoints[2].Set(lvfX1, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[3].Set(lvfX1, lvfY1, rw::math::vpu::GetVecFloat_Zero());

                const Matrix33 lRotMat = BrnEffects::Utils::FastMatrix33FromEulerXYZ(lPart.mvRotPlusFrame.GetVector3());

                lPoints[0] = lPoints[0] * lRotMat;
                lPoints[1] = lPoints[1] * lRotMat;
                lPoints[2] = lPoints[2] * lRotMat;
                lPoints[3] = lPoints[3] * lRotMat;
            }
            else if (!IsZero(lPart.mvRotPlusFrame.GetZ()))
            {
                VecFloat lvfCX, lvfCY0, lvfCY1, lvfSX, lvfSY0, lvfSY1;

                const Vector4 lvSinCos = TrigFunctions::SinCos(lPart.mvRotPlusFrame.GetZ());

                lvfCY0 = lvfY0 * lvSinCos.GetY();
                lvfSY0 = lvfY0 * lvSinCos.GetX();
                lvfCY1 = lvfY1 * lvSinCos.GetY();
                lvfSY1 = lvfY1 * lvSinCos.GetX();

                lvfCX = lvfX0 * lvSinCos.GetY();
                lvfSX = lvfX0 * lvSinCos.GetX();
                lPoints[0].Set(lvfCX - lvfSY0, lvfSX + lvfCY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[1].Set(lvfCX - lvfSY1, lvfSX + lvfCY1, rw::math::vpu::GetVecFloat_Zero());

                lvfCX = lvfX1 * lvSinCos.GetY();
                lvfSX = lvfX1 * lvSinCos.GetX();
                lPoints[2].Set(lvfCX - lvfSY0, lvfSX + lvfCY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[3].Set(lvfCX - lvfSY1, lvfSX + lvfCY1, rw::math::vpu::GetVecFloat_Zero());
            }
            else
            {
                lPoints[0].Set(lvfX0, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[1].Set(lvfX0, lvfY1, rw::math::vpu::GetVecFloat_Zero());
                lPoints[2].Set(lvfX1, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[3].Set(lvfX1, lvfY1, rw::math::vpu::GetVecFloat_Zero());
            }

            Matrix44Affine lConvertedXform;
            MatrixConvert(pMatrices[i], lConvertedXform);
            mBackMat.wAxis = TransformPoint(lPart.mPos.GetVector3(), lConvertedXform);

            lPoints[0] = TransformPoint(lPoints[0], mBackMat);
            lPoints[1] = TransformPoint(lPoints[1], mBackMat);
            lPoints[2] = TransformPoint(lPoints[2], mBackMat);
            lPoints[3] = TransformPoint(lPoints[3], mBackMat);

            QuadDraw(lLionBlendVertexIterator, lUVData, lPart, lPoints, *apEmitter);
        }
    }

    // ARTIST 0x82282B28 (DWARF BrnLionBlendRenderer.cpp:327). The free quad: the corners stand around the particle in its
    // locator's own frame.
    void LionBlendRenderer::RenderQuads(EffectsVertexBufferIterator& lVertexIterator, RenderedParticle* const apParticles,
                                        const cMatrix* const pMatrices, const U32 aParticleCount,
                                        const cParticleEmitter* apEmitter, const cTime& lCurrentLocatorTime)
    {
        U32 i;
        Vector3 lPoints[4];
        cParticleMaterial* lpMaterial;

        const cParticleDescriptor& descriptor = *apEmitter->GetDescriptor();
        lpMaterial = descriptor.Material();

        BrnEffects::Utils::BuildUVData lUVData;
        lUVData.SetupFromMaterial(*lpMaterial);

        const cParticleBehaviour& behaviour = *apEmitter->GetCurrentBehaviour();

        Vector3 lvPivot(reinterpret_cast<const rw::math::vpu::VectorIntrinsic&>(behaviour.mPivotPoint));   // PS3 0xED56C: the register constructor (vector3_type_inline.h:263)

        for (i = 0; i < aParticleCount; ++i)
        {
            const RenderedParticle& lPart = apParticles[i];

            const VecFloat lvfX1 = lPart.mvSizePlusNextFrame.GetX() - lPart.mvSizePlusNextFrame.GetX() * lvPivot.GetX();
            const VecFloat lvfY1 = lPart.mvSizePlusNextFrame.GetY() - lPart.mvSizePlusNextFrame.GetY() * lvPivot.GetY();

            const VecFloat lvfX0 = lvfX1 - lPart.mvSizePlusNextFrame.GetX();
            const VecFloat lvfY0 = lvfY1 - lPart.mvSizePlusNextFrame.GetY();

            if (!IsZero(lPart.mvRotPlusFrame.GetX()) || !IsZero(lPart.mvRotPlusFrame.GetY()))
            {
                lPoints[0].Set(lvfX0, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[1].Set(lvfX0, lvfY1, rw::math::vpu::GetVecFloat_Zero());
                lPoints[2].Set(lvfX1, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[3].Set(lvfX1, lvfY1, rw::math::vpu::GetVecFloat_Zero());

                const Matrix33 lRotMat = BrnEffects::Utils::FastMatrix33FromEulerXYZ(lPart.mvRotPlusFrame.GetVector3());

                lPoints[0] = lPoints[0] * lRotMat;
                lPoints[1] = lPoints[1] * lRotMat;
                lPoints[2] = lPoints[2] * lRotMat;
                lPoints[3] = lPoints[3] * lRotMat;
            }
            else if (!IsZero(lPart.mvRotPlusFrame.GetZ()))
            {
                Vector2 lvfSinCosY0, lvfSinCosY1;
                Vector2 lvfSinCosX0, lvfSinCosX1;

                const Vector2 lvSinCos(TrigFunctions::SinCos(lPart.mvRotPlusFrame.GetZ()).mV);

                lvfSinCosY0 = lvSinCos * lvfY0;
                lvfSinCosY1 = lvSinCos * lvfY1;
                lvfSinCosX0 = lvSinCos * lvfX0;
                lvfSinCosX1 = lvSinCos * lvfX1;

                lPoints[0].Set(lvfSinCosX0.GetY() - lvfSinCosY0.GetX(), lvfSinCosX0.GetX() + lvfSinCosY0.GetY(), rw::math::vpu::GetVecFloat_Zero());
                lPoints[1].Set(lvfSinCosX0.GetY() - lvfSinCosY1.GetX(), lvfSinCosX0.GetX() + lvfSinCosY1.GetY(), rw::math::vpu::GetVecFloat_Zero());
                lPoints[2].Set(lvfSinCosX1.GetY() - lvfSinCosY0.GetX(), lvfSinCosX1.GetX() + lvfSinCosY0.GetY(), rw::math::vpu::GetVecFloat_Zero());
                lPoints[3].Set(lvfSinCosX1.GetY() - lvfSinCosY1.GetX(), lvfSinCosX1.GetX() + lvfSinCosY1.GetY(), rw::math::vpu::GetVecFloat_Zero());
            }
            else
            {
                lPoints[0].Set(lvfX0, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[1].Set(lvfX0, lvfY1, rw::math::vpu::GetVecFloat_Zero());
                lPoints[2].Set(lvfX1, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                lPoints[3].Set(lvfX1, lvfY1, rw::math::vpu::GetVecFloat_Zero());
            }

            const Vector3 lConvertedPos = lPart.mPos.GetVector3();
            lPoints[0] += lConvertedPos;
            lPoints[1] += lConvertedPos;
            lPoints[2] += lConvertedPos;
            lPoints[3] += lConvertedPos;

            Matrix44Affine lConvertedXform;
            MatrixConvert(pMatrices[i], lConvertedXform);
            lPoints[0] = TransformPoint(lPoints[0], lConvertedXform);
            lPoints[1] = TransformPoint(lPoints[1], lConvertedXform);
            lPoints[2] = TransformPoint(lPoints[2], lConvertedXform);
            lPoints[3] = TransformPoint(lPoints[3], lConvertedXform);

            LionBlendVertex::VertexIterator& lLionBlendVertexIterator =
                static_cast<LionBlendVertex::VertexIterator&>(lVertexIterator);
            QuadDraw(lLionBlendVertexIterator, lUVData, lPart, lPoints, *apEmitter);
        }
    }

    // ARTIST 0x82282FC8 (DWARF BrnLionBlendRenderer.cpp:430). The ribbon between the particle's two positions, or, for a
    // behaviour with an end-on sprite, the sprite that takes over when the ribbon is seen from its end.
    void LionBlendRenderer::RenderTilts(EffectsVertexBufferIterator& lVertexIterator, RenderedParticle* const apParticles,
                                        const cMatrix* const pMatrices, const U32 aParticleCount,
                                        const cParticleEmitter* apEmitter, const cTime& lCurrentLocatorTime)
    {
        Vector3 lPoints[4];
        cParticleMaterial* lpMaterial;

        const cParticleDescriptor& descriptor = *apEmitter->GetDescriptor();
        const u32 lDescriptorFlag = descriptor.Flags();
        lpMaterial = descriptor.Material();

        BrnEffects::Utils::BuildUVData lUVData;
        lUVData.SetupFromMaterial(*lpMaterial);

        const cParticleBehaviour& behaviour = *apEmitter->GetCurrentBehaviour();

        Vector3 lvPivot(reinterpret_cast<const rw::math::vpu::VectorIntrinsic&>(behaviour.mPivotPoint));   // PS3 0xEC860: the register constructor (vector3_type_inline.h:263)

        const cVector lViewMatW = mCameraTransform.GetAxisW();
        const Vector3 lvCameraPosition = reinterpret_cast<const Vector3&>(lViewMatW);

        const VecFloat lvfEndOnStartAngle(behaviour.mEndOnStartAngle);
        const VecFloat lvfEndOnEndAngle(behaviour.mEndOnEndAngle);
        const VecFloat lvfEndOnAlphaFade(behaviour.mEndOnAlphaFade);
        const VecFloat lvfEndOnScale(behaviour.mEndOnScale);

        if ((behaviour.mFlags & cParticleBehaviour::E_DO_ENDON_SPRITE) && (behaviour.mFlags & cParticleBehaviour::E_DO_ENDON_ACTIVE))
        {
            for (U32 i = 0; i < aParticleCount; ++i)
            {
                RenderedParticle& lPart = apParticles[i];

                const VecFloat lvfX0 = lPart.mvSizePlusNextFrame.GetX() * -lvPivot.GetX();
                const VecFloat lvfY0 = lPart.mvSizePlusNextFrame.GetY() * -lvPivot.GetY();

                const VecFloat lvfX1 = lPart.mvSizePlusNextFrame.GetX() + lvfX0;
                const VecFloat lvfY1 = lPart.mvSizePlusNextFrame.GetY() + lvfY0;

                if (!IsZero(lPart.mvRotPlusFrame.GetZ()))
                {
                    const Vector2 lvSinCos(TrigFunctions::SinCos(lPart.mvRotPlusFrame.GetZ()).mV);

                    const Vector2 lvfSinCosY0 = lvSinCos * lvfY0;
                    const Vector2 lvfSinCosY1 = lvSinCos * lvfY1;

                    const Vector2 lvfSinCosX0 = lvSinCos * lvfX0;
                    const Vector2 lvfSinCosX1 = lvSinCos * lvfX1;

                    lPoints[0].Set(lvfSinCosX0.GetY() + lvfSinCosY0.GetX(), lvfSinCosY0.GetY() - lvfSinCosX0.GetX(), rw::math::vpu::GetVecFloat_Zero());
                    lPoints[1].Set(lvfSinCosX0.GetY() + lvfSinCosY1.GetX(), lvfSinCosY1.GetY() - lvfSinCosX0.GetX(), rw::math::vpu::GetVecFloat_Zero());
                    lPoints[2].Set(lvfSinCosX1.GetY() + lvfSinCosY0.GetX(), lvfSinCosY0.GetY() - lvfSinCosX1.GetX(), rw::math::vpu::GetVecFloat_Zero());
                    lPoints[3].Set(lvfSinCosX1.GetY() + lvfSinCosY1.GetX(), lvfSinCosY1.GetY() - lvfSinCosX1.GetX(), rw::math::vpu::GetVecFloat_Zero());
                }
                else
                {
                    lPoints[0].Set(lvfX0, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                    lPoints[1].Set(lvfX0, lvfY1, rw::math::vpu::GetVecFloat_Zero());
                    lPoints[2].Set(lvfX1, lvfY0, rw::math::vpu::GetVecFloat_Zero());
                    lPoints[3].Set(lvfX1, lvfY1, rw::math::vpu::GetVecFloat_Zero());
                }

                Vector3 lvPos0, lvPos1;
                Matrix44Affine lConvertedXform;

                if (lDescriptorFlag & cParticleDescriptor::E_FLAG_ORIENT_TO_CAMERA)
                {
                    cMatrix lCurrLoc;
                    BuildCameraOrientatedLocator(lCurrLoc, apEmitter, mCameraTransform, lCurrentLocatorTime);
                    MatrixConvert(lCurrLoc, lConvertedXform);
                }
                else
                {
                    MatrixConvert(pMatrices[i], lConvertedXform);
                }

                // The registers themselves: DWARF lists GetX, GetZ and SetPlus of Vector3Plus here and no GetVector3; ARTIST 0x82283328..0x82283370
                // ends the first point before it loads the second.
                lvPos0 = TransformPoint(lPart.mPos.mV, lConvertedXform);
                lvPos1 = TransformPoint(lPart.mPos1.mV, lConvertedXform);

                Vector3 lvDirVec = Normalize(lvPos1 - lvPos0);
                if (IsZero(MagnitudeSquared(lvDirVec)))
                {
                    lvDirVec.Set(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_Zero());
                }

                const Vector3 lvNormDirVec = lvDirVec;
                lvDirVec *= lPart.mvSizePlusNextFrame.GetY();
                lvPos0 -= lvDirVec * lvPivot.GetY();
                lvPos1 = lvPos0 + lvDirVec;

                Vector3 lvMidVec = Lerp(lvPos0, lvPos1, rw::math::vpu::GetVecFloat_Half());
                const Vector3 lvPartMidPoint = lvMidVec;
                lvMidVec = Normalize(lvCameraPosition - lvMidVec);

                VecFloat lvfDotProd = Dot(lvNormDirVec, lvMidVec);
                lvfDotProd *= lvfDotProd;

                VecFloat lvfAlpha = rw::math::vpu::GetVecFloat_Zero();
                if (lvfDotProd > lvfEndOnStartAngle)
                {
                    if (lvfDotProd < lvfEndOnEndAngle)
                    {
                        lvfAlpha = (lvfDotProd - lvfEndOnStartAngle) / (lvfEndOnEndAngle - lvfEndOnStartAngle);
                    }
                    else
                    {
                        lvfAlpha = rw::math::vpu::GetVecFloat_One();
                    }
                }
                lPart.mvColour.SetPlus(lvfAlpha);

                MatrixConvert(mCameraTransform, lConvertedXform);
                lConvertedXform.wAxis = lvPartMidPoint;

                lPoints[0] = TransformPoint(lPoints[0], lConvertedXform);
                lPoints[1] = TransformPoint(lPoints[1], lConvertedXform);
                lPoints[2] = TransformPoint(lPoints[2], lConvertedXform);
                lPoints[3] = TransformPoint(lPoints[3], lConvertedXform);

                LionBlendVertex::VertexIterator& lLionBlendVertexIterator =
                    static_cast<LionBlendVertex::VertexIterator&>(lVertexIterator);
                QuadDraw(lLionBlendVertexIterator, lUVData, lPart, lPoints, *apEmitter);
            }
        }
        else
        {
            for (U32 i = 0; i < aParticleCount; ++i)
            {
                RenderedParticle& lPart = apParticles[i];

                Vector3 lvPos0, lvPos1;
                Matrix44Affine lConvertedXform;

                if (lDescriptorFlag & cParticleDescriptor::E_FLAG_ORIENT_TO_CAMERA)
                {
                    cMatrix lCurrLoc;
                    BuildCameraOrientatedLocator(lCurrLoc, apEmitter, mCameraTransform, lCurrentLocatorTime);
                    MatrixConvert(lCurrLoc, lConvertedXform);
                }
                else
                {
                    MatrixConvert(pMatrices[i], lConvertedXform);
                }

                lvPos0 = TransformPoint(lPart.mPos.mV, lConvertedXform);
                lvPos1 = TransformPoint(lPart.mPos1.mV, lConvertedXform);

                Vector3 lvDirVec = Normalize(lvPos1 - lvPos0);
                if (IsZero(MagnitudeSquared(lvDirVec)))
                {
                    lvDirVec = rw::math::vpu::GetVector3_YAxis();
                }

                const Vector3 lvNormDirVec = lvDirVec;
                Vector3 lvMidVec = Lerp(lvPos0, lvPos1, VecFloat(lvPivot.GetY()));

                Vector3 lvCamVec = Cross(lvDirVec, Normalize(lvCameraPosition - lvMidVec));

                if (behaviour.mFlags & cParticleBehaviour::E_DO_ENDON_ACTIVE)
                {
                    VecFloat lvCamVecLength = Magnitude(lvCamVec);
                    lvCamVec = Normalize(lvCamVec);
                    lvCamVecLength = rw::math::vpu::Max(lvfEndOnScale, lvCamVecLength);
                    lvCamVec *= lvCamVecLength;
                }

                lvDirVec *= lPart.mvSizePlusNextFrame.GetY();
                lvCamVec *= lPart.mvSizePlusNextFrame.GetX();
                lvPos0 -= lvDirVec * lvPivot.GetY();
                lvPos1 = lvPos0 + lvDirVec;

                if (behaviour.mFlags & cParticleBehaviour::E_DO_ENDON_ACTIVE)
                {
                    lvMidVec = Normalize(lvCameraPosition - Lerp(lvPos0, lvPos1, rw::math::vpu::GetVecFloat_Half()));

                    VecFloat lvfDotProd = Dot(lvNormDirVec, lvMidVec);
                    lvfDotProd *= lvfDotProd;
                    const VecFloat lvfInAlpha = lPart.mvColour.GetPlus();
                    VecFloat lvfOutAlpha = rw::math::vpu::GetVecFloat_One();
                    if (lvfDotProd > lvfEndOnStartAngle)
                    {
                        if (lvfDotProd < lvfEndOnEndAngle)
                        {
                            lvfOutAlpha = rw::math::vpu::GetVecFloat_One() - (lvfDotProd - lvfEndOnStartAngle) / (lvfEndOnEndAngle - lvfEndOnStartAngle);
                        }
                        else
                        {
                            lvfOutAlpha = rw::math::vpu::GetVecFloat_Zero();
                        }
                    }
                    lvfOutAlpha = rw::math::vpu::Max(lvfEndOnAlphaFade, lvfOutAlpha);
                    lvfOutAlpha *= lvfInAlpha;
                    lPart.mvColour.SetPlus(lvfOutAlpha);
                }

                lPoints[0] = lvPos0 - lvCamVec * lvPivot.GetX();
                lPoints[1] = lvPos1 - lvCamVec * lvPivot.GetX();
                lPoints[2] = lPoints[0] + lvCamVec;
                lPoints[3] = lPoints[1] + lvCamVec;

                LionBlendVertex::VertexIterator& lLionBlendVertexIterator =
                    static_cast<LionBlendVertex::VertexIterator&>(lVertexIterator);
                QuadDraw(lLionBlendVertexIterator, lUVData, lPart, lPoints, *apEmitter);
            }
        }
    }

    // LionBlendRenderer::SetState(const DepthStencilState*) and SetState(const BlendState*) (DWARF BrnLionBlendRenderer.h:81,
    // :86) are the header's inline forwards onto mRenderer: ARTIST keeps no copy of its own.
}
