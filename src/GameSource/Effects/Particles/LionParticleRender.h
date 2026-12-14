#pragma once

// ============================================================================
// GameSource/Effects/Particles/LionParticleRender.h
//
// BrnParticle::LionParticleRender -- Burnout's concrete iParticleRender implementation
// over the Lion (eauk_lion) particle runtime. It owns the camera matrices, the
// texture-name map, and a BrnGraphics::LionBlendRenderer that does the actual immediate-
// mode geometry emission, and it maintains the process-wide texture / material / depth-
// stencil tables used while a particle group is rendered.
//
// SOURCE-OF-TRUTH:
//  * Declaration shape (member set, method set, base class) is from the DecFIGS DWARF
//    (LionParticleRender.h:81), gated on the X360 ARTIST ledger: only the methods the
//    X360 build attests for THIS class are declared (the PS3-only DWARF surface --
//    the cVector Render overload, Begin/End/SetCameraData/SetRenderer/SetAllocator/
//    SetTextureNameMap/IsVisible/GetPackedFrustumLrtb/AcquireTexture(2-arg) -- is left
//    out, except where a body for it appears in the X360 asm dossier for this TU).
//  * Member OFFSETS are taken from the X360 ARTIST asm for the bodies in this TU:
//      mpHeapMalloc      @+0x08  (Setup: Malloc(mpHeapMalloc,...))
//      mTextureNameMap   @+0x0C  (FindTexture: walks mTextureNameMap entries)
//      mCameraTransform  @+0x20  (GetCameraMatrix copies the 64-byte matrix)
//      mBackMat          @+0x60  / mViewMat @+0xA0  (RenderGroupBeginLite -> SetCameraData)
//      mViewProjection   @+0xE0  (BeginRendering / SetCameraData)
//      mPackedFrustumLrtb@+0x120
//      mpRenderer        @+0x160 / mpCurrentRenderer @+0x164 (ctor zeroes both)
//    The DWARF member ORDER puts mTexturePathCount before mpHeapMalloc; the X360 build
//    places mpHeapMalloc at +0x08 and the texture-path bookkeeping fields are not touched
//    by any body in this TU, so they are modelled as named members in the X360-attested
//    slots with explicit alignment padding. X360 pointers are 32-bit; on the host they
//    widen, so absolute offsets are NOT a host layout fact -- members are accessed BY NAME.
// ============================================================================

#include "types.hpp"
#include "rw/math/vpu/types.h"   // rw::math::vpu::Matrix44 / Matrix44Affine
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleRender/ParticleRender.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleMaterial.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"   // CgsResource::SafeResourceHandle
#include "SharedClasses/Graphics/TextureNameMapResourceType.h"          // BrnParticle::TextureNameMap

// cMatrix is the Lion (eauk_common) 4x4 matrix -- supplied by ParticleRender.h (included
// above), which now includes its real home rather than typedef'ing it to Matrix44; same 64
// bytes, four 16-aligned rows. GetCameraMatrix returns it by value.

namespace CgsMemory { class HeapMalloc; }
namespace renderengine { class Texture; class TextureState; }

namespace BrnGraphics { class LionBlendRenderer; }

namespace BrnParticle
{
    class LionParticleRender : public iParticleRender
    {
    public:
        LionParticleRender();

        // --- iParticleRender's members, defined here (X360-attested bodies in this TU). Not virtual: ARTIST's
        //     LionParticleRender has no vtable (constructor 0x82280948 stores only +0x160 / +0x164). ---------
        void Render(EffectsVertexBufferIterator& arIterator,
                            RenderedParticle* apParticle,
                            const cMatrix* apMatrix,
                            U32 auCount,
                            U32 auFlags,
                            const cParticleEmitter* apEmitter,
                            const cLionFog* apFog,
                            const cTime& arTime);

        void TextureRegister(cParticleMaterial* apMaterial, char* apcTextureName);
        void TextureUnRegister(cParticleMaterial* apMaterial);

        void RenderGroupBeginLite(const cParticleMaterial& arMaterial);
        void RenderGroupEndLite();

        void BeginRendering(float32_t afNear, bool8_t abFogEnable,
                                    float32_t afFogNear, float32_t afFogFar,
                                    float32_t afD, float32_t afE, float32_t afF,
                                    renderengine::TextureState* apTextureState);
        void EndRendering();

        void RenderGroupBegin(const cParticleMaterial& arMaterial);
        void RenderGroupEnd();

        U32 GetVertexStride(const cParticleMaterial& arMaterial);

        // --- Non-virtual surface attested in the X360 asm dossier for this TU -----------
        cMatrix GetCameraMatrix();

        // Build the process-wide depth-stencil state table (called by ParticleModule::Prepare).
        void Setup();

        // ParticleModule::Prepare @0x8229BEF8/@0x8229C0F8 makes both of these stores INLINE,
        // immediately before Setup:
        //     stw r11, 0x5278(r31)   ; mLionRenderer + 0x08 == mpHeapMalloc
        //     stw r30, 0x53D0(r31)   ; mLionRenderer + 0x160 == mpRenderer (&the Im3dBlend)
        // De-inlined to one named operation so the module never forms those addresses itself.
        // ⚠ THE HEAP IS LOAD-BEARING: Setup's very first act is mpHeapMalloc->Malloc, so a
        // Setup() called before this binder faults inside GeneralAllocator (measured
        // 2026-09-02 -- an AV at MallocAlignedInternal on the first effects prepare).
        void BindPrepareState(CgsMemory::HeapMalloc* lpHeapMalloc,
                              BrnGraphics::LionBlendRenderer* lpRenderer)
        {
            mpHeapMalloc = lpHeapMalloc;
            mpRenderer   = lpRenderer;
        }

        // Acquire / register the textures into the process-wide texture table. AcquireTexture
        // takes the texture-map hash plus the resolved texture handle (X360 0x82280B60).
        void AcquireTexture(U32 auTextureMapHandle,
                            CgsResource::SafeResourceHandle<renderengine::Texture> aTexture);

        // ParticleModule::LoadFXBundle stage 4 stores the acquired TextureNameMap handle
        // into this renderer inline (`*(module + 21116) = *(module + 16988)`, i.e.
        // mLionRenderer + 0x0C). Named so the loader never forms that address itself.
        void SetTextureNameMap(const CgsResource::SafeResourceHandle<BrnParticle::TextureNameMap>& lrMap)
        {
            mTextureNameMap = lrMap;
        }

        // ------------------------------------------------------------------------------------
        // LionParticleRender::SetCameraData  (X360 0x82281068) -- the FIVE-argument sibling of
        // BrnGraphics::LionBlendRenderer::SetCameraData @0x822824F8, and the one
        // ParticleModule::BuildLionVertexBuffers @0x8228AC20 calls once per frame. It stores the
        // frame's three camera matrices AND the packed LRTB frustum this renderer's culler reads.
        // ------------------------------------------------------------------------------------
        void SetCameraData(const rw::math::vpu::Matrix44Affine& arBackMat,
                           const rw::math::vpu::Matrix44Affine& arViewMat,
                           const rw::math::vpu::Matrix44& arViewProjection,
                           const rw::math::vpu::Matrix44& arPackedFrustumLrtb);

        // The frame's four side planes, packed SoA (row 0 == the four Nx, row 1 the four Ny,
        // row 2 the four Nz, row 3 the four plane distances). cParticleRender::Render
        // @0x82914930 loads exactly these four rows off `mpRenderer + 0x120` and tests all four
        // planes in one pass. Inline by construction (the console forms the address directly).
        const rw::math::vpu::Matrix44& GetPackedFrustumLrtb() const { return mPackedFrustumLrtb; }

        // The Lion-convention camera transform (this+0x20), returned BY VALUE -- the same
        // 64-byte copy GetCameraMatrix() makes. cParticleRender::Render calls it non-virtually
        // (`bl BrnParticle__LionParticleRender__GetCameraMatrix` @0x82914834), which is why the
        // Lion driver knows the concrete renderer type at all.

        // ------------------------------------------------------------------------------------
        // The `const cVector*` Render overload (DWARF ParticleRender.h:8 / :170; X360
        // sub_82289158, unnamed in the idb). cParticleRender::EmitterRender's VECTOR arm calls
        // THIS one where its Matrix arm calls the cMatrix overload above.
        // ------------------------------------------------------------------------------------
        void Render(EffectsVertexBufferIterator& arIterator,
                    RenderedParticle* apParticle,
                    const cVector* apVectors,
                    U32 auCount,
                    U32 auFirstIndex,
                    const cParticleEmitter* apEmitter,
                    const cLionFog* apFog,
                    const cTime& arTime);

    private:
        // Find the acquired texture for a texture-map hash via the name map (X360 0x822895D8).
        renderengine::Texture* FindTexture(U32 auTextureMapHandle) const;

        // Bind the per-material render state (texture + depth-stencil + blend) on the
        // current renderer (X360 0x822896B8).
        void SetMaterial(const cParticleMaterial* apMaterial);

        // FNV-1a hash of a material's render-state bytes (X360 0x82279CC0).
        U32 HashMaterial(const cParticleMaterial* apMaterial);

        // Look the material hash up in the process-wide internal-material table; 0 if absent
        // (X360 0x82279D50).
        U32 GetMaterialHandle(U32 auMaterialHash);

        // Create a new internal material entry for a material (callee; own TU / trap stub).
        U32 CreateInternalMaterial(const cParticleMaterial* apMaterial);

        // ------------------------------------------------------------------------------
        // Layout (offsets are X360-attested where a body in this TU dereferences them;
        // unreferenced texture-path bookkeeping is named but its slot is inferred).
        // ------------------------------------------------------------------------------
        // DWARF LionParticleRender.h:212 .. :215 order; no vptr, so the attested +0x08 (mpHeapMalloc) and +0x0C (mTextureNameMap)
        // follow mppTexturePaths and mTexturePathCount from +0x00.
        char**   mppTexturePaths;     // +0x00  (registered texture-path strings; unused here)  :212
        U32      mTexturePathCount;   // +0x04  (count of mppTexturePaths; unused here)         :213
        CgsMemory::HeapMalloc* mpHeapMalloc;                                  // +0x08  :214
        CgsResource::SafeResourceHandle<BrnParticle::TextureNameMap> mTextureNameMap; // +0x0C (8B)  :215
        u8       mPad14[0x20 - 0x14]; // align mCameraTransform to +0x20 (16-aligned matrix)

        cMatrix                          mCameraTransform;   // +0x20
        rw::math::vpu::Matrix44Affine    mBackMat;           // +0x60
        rw::math::vpu::Matrix44Affine    mViewMat;           // +0xA0
        rw::math::vpu::Matrix44          mViewProjection;    // +0xE0
        rw::math::vpu::Matrix44          mPackedFrustumLrtb; // +0x120

        BrnGraphics::LionBlendRenderer*  mpRenderer;         // +0x160
        BrnGraphics::LionBlendRenderer*  mpCurrentRenderer;  // +0x164
    };
}
