// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/source/ParticleRender/ParticleRender.cpp
//
// cParticleRender -- Lion particle render pipeline. Native rendering and the
// camera-relative cell path follow the X360 ARTIST instructions.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleRender/ParticleRender.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleMaterial.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitter.h"          // the emitter + the three simulation helpers
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitterManager.h"   // the live-emitter list Render walks
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleDescriptor.h"       // CELL_RENDER_FLAG / Material()
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleLocator.h"          // cParticleLocator::GetMat
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionBindings.h"             // the emitter binding block
#include "GameSource/Effects/Particles/EffectsVertexBuffer.h"   // the locked buffer + its Begin/EndBatch window
// ⚠ THE LION SDK REACHES INTO THE GAME HERE, AND THAT IS THE CONSOLE'S OWN SHAPE, not a shortcut:
// cParticleRender::Render and ::EmitterRender call
// BrnParticle::LionParticleRender::GetCameraMatrix / RenderGroupBeginLite / GetVertexStride /
// Render / RenderGroupEndLite as DIRECT calls, NOT through the iParticleRender vtable -- the Lion
// runtime in this build is compiled knowing its one concrete renderer. (The Vector arm calls a
// second, different helper directly, which is what proves these are not devirtualised
// vtable calls: one vtable slot cannot resolve to two different targets.)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"   // NULLResourcePtr, just before KV_LION_EMITTER_RADIUS (CRT slot 0x82CD311C)
#include "GameSource/Effects/Particles/LionParticleRender.h"    // BrnParticle::LionParticleRender
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionFog.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleBehaviour.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Maths/InlineMathsUtils.h"   // qfmodf / fmin2 (EmitterCubeRender)
#include "GameSource/Effects/Particles/LionPerfMon.h"                      // gLionPerfMon (EmitterCubeRender's monitors)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // CgsDev::PerfMonCpuHelper
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"   // shadow::Device
#include "GameShared/GameClasses/Core/CgsAssert.h"                      // CGS_ASSERT

#include <cstddef>   // offsetof (the layout pins at the foot of this file)

// Native XDK APIs carry the real D3D types and the 64-bit PendingMask3 argument.
#include <d3d9.h>
extern D3DDevice* gpD3DDevice;
#define CGS_ARTIST_PARTICLERENDER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\lion\\final\\eauk_lion\\dev\\lionruntime\\Source/ParticleRender/ParticleRender.cpp"
static const D3DPRIMITIVETYPE KU_PARTICLE_PRIMITIVE_TYPE = D3DPT_QUADLIST;

// ----------------------------------------------------------------------------
// iParticleRender's members (DWARF ParticleRender.cpp:63 Render(cMatrix), :83 Render(cVector), :93 TextureRegister, and the
// rest of ParticleRender.h:46 .. :131): forwarding stubs onto the one concrete renderer, as the PS3 build shows
// (._ZN15iParticleRender15GetVertexStrideERK17cParticleMaterial 0xCB077C is a tail `b` to
// BrnParticle::LionParticleRender::GetVertexStride, the Render pair 0xCB0A0C / 0xCB0B0C and TextureRegister 0xCB05AC likewise).
// ARTIST has no out-of-line copy: the unity compile expands each into its callers as a direct `bl` of the concrete function
// (EmitterCubeRender 0x82913D6C GetVertexStride, 0x829142F0 Render; EmitterRender 0x829139A4 / 0x82913A78; Dispatch).
// ----------------------------------------------------------------------------
void iParticleRender::Render(EffectsVertexBufferIterator& lVertexIterator, RenderedParticle* const apParticles,
                             const cMatrix* const pMatrices, const U32 aParticleCount, const U32 aFirstIndex,
                             const cParticleEmitter* const apEmitter, const cLionFog* const lpFog,
                             const cTime& lCurrentLocatorTime)
{
    static_cast<BrnParticle::LionParticleRender*>(this)->Render(lVertexIterator, apParticles, pMatrices, aParticleCount,
                                                                aFirstIndex, apEmitter, lpFog, lCurrentLocatorTime);
}

void iParticleRender::Render(EffectsVertexBufferIterator& lVertexIterator, RenderedParticle* const apParticles,
                             const cVector* const pVectors, const U32 aParticleCount, const U32 aFirstIndex,
                             const cParticleEmitter* const apEmitter, const cLionFog* const lpFog,
                             const cTime& lCurrentLocatorTime)
{
    static_cast<BrnParticle::LionParticleRender*>(this)->Render(lVertexIterator, apParticles, pVectors, aParticleCount,
                                                                aFirstIndex, apEmitter, lpFog, lCurrentLocatorTime);
}

void iParticleRender::TextureRegister(cParticleMaterial* apMaterial, char* apTextureName)
{
    static_cast<BrnParticle::LionParticleRender*>(this)->TextureRegister(apMaterial, apTextureName);
}

void iParticleRender::TextureUnRegister(cParticleMaterial* apMaterial)
{
    static_cast<BrnParticle::LionParticleRender*>(this)->TextureUnRegister(apMaterial);
}

void iParticleRender::RenderGroupBeginLite(const cParticleMaterial& arMaterial)
{
    static_cast<BrnParticle::LionParticleRender*>(this)->RenderGroupBeginLite(arMaterial);
}

void iParticleRender::RenderGroupEndLite()
{
    static_cast<BrnParticle::LionParticleRender*>(this)->RenderGroupEndLite();
}

void iParticleRender::BeginRendering(float32_t afA, bool8_t abB, float32_t afC, float32_t afD, float32_t afE,
                                     float32_t afF, float32_t afG, renderengine::TextureState* apTextureState)
{
    static_cast<BrnParticle::LionParticleRender*>(this)->BeginRendering(afA, abB, afC, afD, afE, afF, afG, apTextureState);
}

void iParticleRender::EndRendering()
{
    static_cast<BrnParticle::LionParticleRender*>(this)->EndRendering();
}

void iParticleRender::RenderGroupBegin(const cParticleMaterial& arMaterial)
{
    static_cast<BrnParticle::LionParticleRender*>(this)->RenderGroupBegin(arMaterial);
}

void iParticleRender::RenderGroupEnd()
{
    static_cast<BrnParticle::LionParticleRender*>(this)->RenderGroupEnd();
}

U32 iParticleRender::GetVertexStride(const cParticleMaterial& arMaterial)
{
    return static_cast<BrnParticle::LionParticleRender*>(this)->GetVertexStride(arMaterial);
}

cMatrix iParticleRender::GetCameraMatrix()
{
    return static_cast<BrnParticle::LionParticleRender*>(this)->GetCameraMatrix();
}

const rw::math::vpu::Matrix44& iParticleRender::GetPackedFrustumLrtb() const
{
    return static_cast<const BrnParticle::LionParticleRender*>(this)->GetPackedFrustumLrtb();
}

// ----------------------------------------------------------------------------
// cParticleRender::Dispatch
//
// Replay the frame's accumulated batch list to the device. Called by cLionFX::Dispatch.
// ----------------------------------------------------------------------------
void cParticleRender::Dispatch(renderengine::VertexBuffer* lpVertexBuffer,
                               const LionBatchArray& lBatchArray,
                               float32_t lfWhiteLevel,
                               bool8_t lbEnableZFade,
                               float32_t lfNearPlane,
                               float32_t lfFarPlane,
                               float32_t lfDepthFadeDistance,
                               float32_t lfDepthSamplerOffsetU,
                               float32_t lfDepthSamplerOffsetV,
                               renderengine::TextureState* lpDepthTextureState)
{
    // GetLength() fires the "Array used before Construct/Clear was called" assert on the -1 sentinel.
    if (lBatchArray.GetLength() != 0)
    {
        shadow::Device::ResetShadowing();
        D3DDevice_SetStreamSource(gpD3DDevice, 0, reinterpret_cast<D3DVertexBuffer*>(lpVertexBuffer), 0, 0, 1);
        shadow::Device::SetState(const_cast<CgsGraphics::SamplerState*>(
            CgsGraphics::ImRendererBase::mgStateLibrary.mpSamplerState_Linear_MipNearest_ClampUV), 0);

        renderengine::DrawParameters lDrawParams;                                       // DWARF :390
        lDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(KU_PARTICLE_PRIMITIVE_TYPE));

        mpRenderer->BeginRendering(lfWhiteLevel, lbEnableZFade, lfNearPlane, lfFarPlane,
                                   lfDepthFadeDistance, lfDepthSamplerOffsetU, lfDepthSamplerOffsetV,
                                   lpDepthTextureState);

        const cParticleMaterial* lpMaterial = 0;                                        // :396

        // The length is read again for every batch, with its assert.
        for (u32 luCount = 0; luCount < lBatchArray.GetLength(); ++luCount)             // :407
        {
            const LionBatch& lBatch = lBatchArray[luCount];                             // :409
            CGS_ASSERT_AT(lBatch.GetVertexCount() > 0, "lBatch.GetVertexCount() > 0", CGS_ARTIST_PARTICLERENDER_FILE, 410);

            // One render group per run of batches with the same material.
            if (lBatch.GetMaterial() != lpMaterial)
            {
                if (lpMaterial != 0)
                {
                    mpRenderer->RenderGroupEnd();
                }
                lpMaterial = lBatch.GetMaterial();
                mpRenderer->RenderGroupBegin(*lpMaterial);
            }

            D3DDevice_SetStreamSource(gpD3DDevice, 0, reinterpret_cast<D3DVertexBuffer*>(lpVertexBuffer), 0,
                                      mpRenderer->GetVertexStride(*lpMaterial), 1);

            lDrawParams.SetStartVertex(lBatch.GetStartVertex());
            lDrawParams.SetVertexCount(lBatch.GetVertexCount());
            shadow::Device::Draw(lDrawParams);
        }

        mpRenderer->RenderGroupEnd();
        mpRenderer->EndRendering();
    }
}

// ================================================================================================
// cParticleRender::Instance / ::AppInit / ::Update
//
// ⭐ NONE OF THE THREE HAS A BODY OF ITS OWN IN THE CONSOLE IMAGE. All three are inlined into
// cLionFX::Init and cLionFX::Update -- and cLionFX::Init had no dossier of its own, being named
// only from cParticleSystem::AppInit's cross-references. Its behaviour was recovered directly
// from the shipped image and cross-checked against the original headers, which declare all
// three.
// ================================================================================================

extern BrnParticle::LionParticleRender* gpLionParticleRender;   // 0x83121D60, defined in LionFX.cpp

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
// cParticleRender::AppInit  (declared in the original header)
//
// Recovered from the inlined copy inside cLionFX::Init, store for store. The eight lod distances
// come from eight separate read-only float constants in the shipped image:
//     +0x40 <- 100.0     +0x50 <-  60.0
//     +0x44 <-  90.0     +0x54 <-  50.0
//     +0x48 <-  80.0     +0x58 <-  40.0
//     +0x4C <-  70.0     +0x5C <-  30.0
// Eight distinct constant slots rather than one table is what makes these eight separate literal
// statements in the source rather than an initialised array -- so they are written as eight
// SetLodDistance calls, which is also the accessor the original header gives them.
//
// ⛔ NOT TUNING. These are the console's own numbers, read out of the console's own image. If a
// particle LOD later looks wrong, the fix is a transcription defect somewhere else, not a nudge
// to one of these.
//
// ⚠ WHAT IS *NOT* HERE. The console body leaves mParticlesRenderedCount, mFogEnabledFlag,
// mFogNear, mFogFar, mCamPos, mCamDir and mFogAlphas[256] UNWRITTEN by AppInit -- there is no
// store to +0x08..+0x1C, +0x20..+0x3F or +0x60..+0x45F anywhere in this body. They are zero
// because m_instance is a static, and the fog/camera lanes are written by the per-frame path.
// Zeroing them here would be an invented arm.
// ------------------------------------------------------------------------------------------------
void cParticleRender::AppInit(EA::Allocator::ITaggedAllocator* apAllocator,
                              iParticleRender* apRenderer)
{
    mpAllocator = apAllocator;   // the store at record +0x00
    mpRenderer  = apRenderer;    // the store at record +0x04
    gpLionParticleRender = static_cast<BrnParticle::LionParticleRender*>(apRenderer);   // 0x82914BCC

    SetLodDistance(0, 100.0f);
    SetLodDistance(1,  90.0f);
    SetLodDistance(2,  80.0f);
    SetLodDistance(3,  70.0f);
    SetLodDistance(4,  60.0f);
    SetLodDistance(5,  50.0f);
    SetLodDistance(6,  40.0f);
    SetLodDistance(7,  30.0f);
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
// cParticleRender::_AssertLayout -- layout pins. Never executed (offsetof folds at compile time in
// an uncalled function); it is a private static member so it can see the private members it pins.
//
// ⭐⭐ THESE ARE ABSOLUTE CONSOLE OFFSETS, AND THAT IS NOT AN OVERSIGHT. Almost every other layout
// pin in this tree asserts DELTAS, because a record with pointers in it is wider on the host. This
// record is the exception and the assertions prove it: the console's two 4-byte pointers plus four
// 4-byte scalars come to 0x18, which the 16-byte-aligned mCamPos pads to 0x20; on the host the same
// two pointers are 8 bytes each, giving 0x20 with NO padding. The widening is absorbed by padding
// the console already had, so every member from mCamPos onward -- including mLodDistances at +0x40,
// which is where cLionFX::Init's eight stores land -- sits at the SAME byte offset on both ABIs,
// and sizeof is 0x460 on both.
//
// ⭐ SEEN TO FAIL, and it taught me the paragraph above. The first version of the size pin asserted
// `0x460 + 2 * (sizeof(void*) - 4)` -- the usual "console size plus the widened pointers" formula --
// and MSVC rejected it (C2338) on the very first gate run. That formula is wrong twice over here:
// the widening is absorbed by padding, AND 0x468 is not a multiple of the record's own 16-byte
// alignment, so it could not have been a size at all. The member-offset pins below were what
// localised it. The alignment pin was then deliberately broken (cVector's alignas dropped to 4) to
// confirm it fires on its own message, and restored.
// ------------------------------------------------------------------------------------------------
void cParticleRender::_AssertLayout()
{
    // The two cVectors must be 16-byte aligned: that alignment is what puts mLodDistances on 0x40.
    CGS_STATIC_ASSERT((__alignof(cVector) == 16), "cVector must be 16-byte aligned (vector stride/align)");
    CGS_STATIC_ASSERT((sizeof(cVector) == 16),  "cVector must be 16 bytes");

    CGS_STATIC_ASSERT((offsetof(cParticleRender, mpAllocator) == 0x00),
                  "mpAllocator at +0x00 -- cLionFX::Init's first store");
    CGS_STATIC_ASSERT((offsetof(cParticleRender, mpRenderer) == sizeof(void*)),
                  "mpRenderer follows mpAllocator -- cLionFX::Init's second store");
    CGS_STATIC_ASSERT((offsetof(cParticleRender, mCamPos) == 0x20),
                  "mCamPos at +0x20 (declared in the original header) -- 16-byte aligned after the "
                  "two pointers + four scalars");
    CGS_STATIC_ASSERT((offsetof(cParticleRender, mCamDir) == 0x30),
                  "mCamDir at +0x30 (declared in the original header)");
    CGS_STATIC_ASSERT((offsetof(cParticleRender, mLodDistances) == 0x40),
                  "mLodDistances at +0x40 -- the eight float stores in cLionFX::Init");
    CGS_STATIC_ASSERT((offsetof(cParticleRender, mFogAlphas) == 0x60),
                  "mFogAlphas at +0x60, right after the 8-entry lod table");
    CGS_STATIC_ASSERT((sizeof(cParticleRender) == 0x460),
                  "sizeof(cParticleRender) == 0x460 -- the object ends exactly at "
                  "its magic-static guard word");
}

// =================================================================================================
// THE PER-FRAME RENDER DRIVER (landed 2026-09-05, the boost-exhaust wave).
//
// cParticleRender::Render walks the manager's live-emitter list once per frame, culls each emitter
// against the camera, and hands the survivors to EmitterRender (or, for a CELL_RENDER descriptor,
// EmitterCubeRender). EmitterRender walks that emitter's bucket list, drives the three
// SimulateParticlesInBucketGeneral<> kernels, and streams the surviving particles into the frame's
// vertex buffer as one LionBatch per material run. Everything below this is already landed:
// LionParticleRender::Render -> LionBlendRenderer::RenderSprites / RenderQuads / RenderTilts ->
// QuadDraw -> the LionBlendVertex writer.
//
// The perfmon brackets are in the bytes: cParticleRender::Render starts / stops gLionPerfMon.miLionRender around its
// loop (DWARF :302, direct StartMonitor / StopMonitor calls), and EmitterRender / EmitterCubeRender carry their own.
// =================================================================================================

// DWARF ParticleRender.cpp:46 / :47 (file scope, internal linkage: no `extern` in the dump):
//   KF_LION_EMITTER_RADIUS -- 8.0, the cull radius. ARTIST reads -8.0 from .rdata (0x820C26C0, `lfs f30` at 0x82914884) for
//                             the near test, i.e. `-KF_LION_EMITTER_RADIUS`.
//   KV_LION_EMITTER_RADIUS -- the same value splatted across four lanes by a startup initialiser, ARTIST .data 0x83123740
//                             (`lvx128 v13, r0, r26` at 0x8291490C).
// The range test's 10000.0 (0x82005D9C, 100 m squared) is a literal at its use.
static const f32 KF_LION_EMITTER_RADIUS = 8.0f;
static const rw::math::vpu::VecFloat KV_LION_EMITTER_RADIUS(KF_LION_EMITTER_RADIUS);

// The simulation run EmitterRender streams through: 32 RenderedParticle and 32 side-array
// elements (the original locals are `RenderedParticle[32] lParticle` and
// `cMatrix[32] lParticleMatrices`), which is also what the console stack frame measures: 0x800
// bytes of cMatrix and 0xE00 bytes of RenderedParticle.
static const u32 KU_SIMULATION_RUN = 32;

// The fade EmitterCubeRender applies to a particle's alpha by its squared distance from the camera. ARTIST reads it from
// .data (0x82F357F4 = 0.85f, `lfs f0, 0x57f4(r14)` at 0x829140C4), the file-scope const form D18 describes, not as an
// inline literal.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82F357F4
static const f32 KF_CUBE_EDGE_FADE = 0.85f;

// ------------------------------------------------------------------------------------------------
// cParticleRender::Render   (the original locals are lMat / lpEmitter)
//
// ⭐⭐ THE TWO CONSTANT TABLES THE OLD TRAP CALLED "UN-RECOVERED" ARE BOTH READ, and neither is
// exotic -- they are dynamically initialised at startup, so they read as zero in the image:
//     a lane-permute table holding the word 0x0004080C four times
//                     => permuting a vector through it gathers the TOP BYTE of each of its four
//                        words into every byte of every output word: the classic "reduce four
//                        lane masks to one".
//     a constant vector holding 8.0 splatted across all four lanes
//                     => an 8-metre cull radius, and the same 8 the near test's -8.0 uses.
//
// WHAT IT DOES, in the console's order:
//   1. Take the camera basis from the RENDERER, not from this object:
//      LionParticleRender::GetCameraMatrix returns mCameraTransform by value, and this function
//      keeps its TRANSLATION row as mCamPos (stored at +0x20) and its Z row as mCamDir
//      (stored at +0x30). ⚠ Row 3 is the position and row 2 is the
//      direction -- taking row 3 for both (or transposing them) silently culls the whole world.
//   2. mParticlesRenderedCount = 0 (the word at +0x08), the per-frame vertex tally EmitterRender
//      accumulates into.
//   3. For every emitter on the manager's USED list (mpUsed @+0x18, walked by mpNext @+0x204):
//        * descriptor CELL_RENDER_FLAG (0x8) -> EmitterCubeRender, unconditionally. No cull: a
//          cell emitter is anchored to the camera, so it is always on screen.
//        * else, only if the emitter is ACTIVE (mFlags bit 0):
//            - RANGE: |locatorPos - camPos|^2 < 10000, i.e. 100 m.
//            - FRUSTUM: the renderer's packed LRTB planes at +0x120..+0x150, four planes at a time.
//              row0*p.x + row1*p.y + row2*p.z + 8 must be > the plane distances on ALL FOUR lanes.
//              ⭐ THE PLANE CONVENTION IS THE CAMERA'S OWN and the two halves agree exactly:
//              CgsGraphics::Camera stores each plane as (N, D) with dot3(N,p) == D and N pointing
//              INTO the volume (see CgsCamera.h), so `dot + 8 > D` is "inside, with an 8 m slack" --
//              the same 8 the splatted constant above carries. The four-lane AND is the
//              permute-and-compare reduction: gather the four masks' top bytes, test the word
//              against 0xFFFFFFFF (== all four inside), then read the all-true condition bit.
//              ⚠ THE PACKED ROWS ARE SoA, NOT FOUR PLANES. ParticleModule::BuildLionVertexBuffers
//              builds them by transposing GetFrustum's planes 2..5 (left/right/top/bottom) with
//              a permute/shift sequence, so row 0 is (Lx,Rx,Tx,Bx) and row 3 is (Ld,Rd,Td,Bd).
//              Reading a row as one plane is the mistake that would make this cull nonsense.
//            - NEAR: dot(mCamDir, locatorPos - camPos) > -8.0. The same 8 metres
//              again, this time behind the eye, which is why an emitter just behind the camera
//              plane still draws its trailing particles.
//          Survivors go to EmitterRender.
//
// ⚠ THE RANGE AND NEAR TESTS MEASURE FROM THE LOCATOR and there is no per-emitter bounds volume
// anywhere in this function. The 8 m slack IS the emitter's assumed radius; an effect wider than
// that pops at the screen edge on the console too.
// ------------------------------------------------------------------------------------------------
void cParticleRender::Render(EffectsVertexBufferLocked& arVertexBuffer,
                             LionBatchArray& arBatchArray,
                             cParticleEmitterManager& arEmitterManager,
                             const cTime& arTime)
{
    // DWARF ParticleRender.cpp:302: StartMonitor / StopMonitor are direct calls (no PerfMonCpuHelper local in the dump);
    // ARTIST 0x82914820 / 0x829149D0 load gLionPerfMon's first handle (0x82FAB638, "Render").
    CgsDev::PerfMonCpu::StartMonitor(gLionPerfMon.miLionRender);

    // --- the camera basis, out of the renderer (DWARF :304 `const cMatrix& lMat`) ----------------
    const cMatrix& lMat = mpRenderer->GetCameraMatrix();

    mParticlesRenderedCount = 0;
    mCamPos = lMat.wa;   // stored at +0x20
    mCamDir = lMat.za;   // stored at +0x30

    for (cParticleEmitter* lpEmitter = arEmitterManager.GetpUsed();
         lpEmitter != 0;
         lpEmitter = lpEmitter->GetNextEmitter())
    {
        // PS3 line table: the CELL_RENDER arm's EmitterCubeRender call (:352) follows the active arm's EmitterRender (:344), and
        // ARTIST lays the cube block out after the work (0x829149AC).
        if (!lpEmitter->GetDescriptor()->IsFlagSet(cParticleDescriptor::eDO_CELLRENDER))
        {
            if (lpEmitter->IsActive())
            {
                // DWARF :320 / :323: the locator row less the camera row of lMat (ARTIST reads the camera row from the
                // GetCameraMatrix result on the stack, 0x829148C8 / 0x829148D0, not from mCamPos).
                const cMatrix& lEmitterMatrix = lpEmitter->GetBindings().GetpLocator()->GetMat(arTime);
                cVector lEmitterDistFromCamera = lEmitterMatrix.GetAxisW() - lMat.GetAxisW();

                // ---- range: |locator - camera|^2 < 100 m squared (10000.0f, ARTIST 0x82005D9C, `lfs f31` at 0x8291488C) ----
                if (lEmitterDistFromCamera.SquaredLength() < 10000.0f)
                {
                    // ---- frustum: the four packed LRTB planes, all four lanes (DWARF :330 .. :337) -------
                    const rw::math::vpu::Matrix44& lPackedFrustumLrtb = mpRenderer->GetPackedFrustumLrtb();
                    const rw::math::vpu::Vector3 lEmitterPos(__lvx(&lEmitterMatrix.GetAxisW(), 0));
                    const rw::math::vpu::Vector4 lResult = lPackedFrustumLrtb.xAxis * lEmitterPos.X() +
                                                           lPackedFrustumLrtb.yAxis * lEmitterPos.Y() +
                                                           lPackedFrustumLrtb.zAxis * lEmitterPos.Z();
                    const rw::math::vpu::Mask4 lResultMask =
                        rw::math::vpu::CompGreaterThan(lResult + KV_LION_EMITTER_RADIUS, lPackedFrustumLrtb.wAxis);
                    const rw::math::vpu::MaskScalar lCombinedMask = rw::math::vpu::CompAllTrue(lResultMask);

                    if (lCombinedMask.GetBool())
                    {
                        // ---- near: the same 8 m behind the eye (DWARF :341) ------------------------------
                        const float32_t lfDistanceInFrontOfCamera = mCamDir.Dot(lEmitterDistFromCamera);
                        if (lfDistanceInFrontOfCamera > -KF_LION_EMITTER_RADIUS)
                        {
                            EmitterRender(arVertexBuffer, arBatchArray, lpEmitter, arTime);
                        }
                    }
                }
            }
        }
        else
        {
            EmitterCubeRender(arVertexBuffer, arBatchArray, lpEmitter, arTime);
        }
    }

    CgsDev::PerfMonCpu::StopMonitor(gLionPerfMon.miLionRender);
}

// ------------------------------------------------------------------------------------------------
// cParticleRender::EmitterRender
//
// ONE emitter, one material, one batch. The local names below are the original source's own:
// lMaterial / lCurrentLocatorTime / lBindingsLocatorMat / lpFog /
// lpBucket / luVertexStride / lVertexIterator / lBatch / lParticle[32] / lParticleMatrices[32] /
// lParticleVectors[32] / lTotalNumParticlesSimulated.
//
// THE SHAPE:
//   RenderGroupBeginLite(material)                       -- bind the material for the whole run
//   lBindingsLocatorMat = locator->GetMat(aTime)
//   if the emitter has any buckets:
//       luVertexStride = GetVertexStride(material)
//       BeginBatch(lVertexIterator, lBatch, luVertexStride)
//       for each bucket in the emitter's list:
//           simulate it into lParticle[] + the side array, appending to whatever is already there
//           if the run is nearly full (n + 16 >= 32) OR this was the last bucket:
//               draw the run and reset the count
//       EndBatch(lVertexIterator, lBatch, luVertexStride)
//       if the batch emitted anything: tag it with the material and Append it
//   RenderGroupEndLite()
//
// ⭐ THE `n + 16 >= 32` FLUSH IS A HEADROOM TEST, NOT A FULLNESS TEST: the console adds 16 to the
// running count and branches when the sum reaches 32. 16 is cParticleBucket::KU_MAX_PARTICLES -- the most the NEXT
// bucket could add -- and 32 is the arrays' capacity. So it flushes when one more bucket could
// overflow, which is why the arrays are 32 and not 16: two buckets' worth minus one.
//
// ⭐ THE THREE ARMS PICK THEIR KERNEL FROM THE **FIRST** BUCKET AND NEVER RE-TEST IT
// (it reads the kind word at emitter +0xE60 while still on the list head). All of an emitter's buckets come
// from the same descriptor and therefore the same pool, so the kind cannot change mid-list; but
// the loop really is three separate loops in the binary, each with its own arrays, which is why
// this reads as duplication rather than one loop with a switch inside.
//
// ⚠ THE DRAW IS GATED ON THE BINDING'S WORLD INDEX (the binding pointer at emitter +0x1FC, then
// its own +0x04 -- i.e. cLionBindings::GetWorldIndex() == 0). The simulation still runs for a non-zero world -- the
// particles advance and the count is still added to mParticlesRenderedCount -- only the draw call
// is skipped. That is how the player's own effects leave the outside view while the bumper camera
// is up without their state drifting.
//
// ⚠ AND THE VECTOR ARM CALLS A DIFFERENT RENDER OVERLOAD (the `const cVector*` Render the
// original header declares alongside the cMatrix one), not the cMatrix one. It is the same draw
// with an adapter in front of it; see LionParticleRender.cpp.
// ------------------------------------------------------------------------------------------------
void cParticleRender::EmitterRender(EffectsVertexBufferLocked& lVertexBuffer,
                                    LionBatchArray& lBatchArray,
                                    cParticleEmitter* apEmitter,
                                    const cTime& aTime)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miEmitterRender);   // :463, ARTIST 0x8291395C `lwz r19, 0x20(r25)`
    const cParticleMaterial& lMaterial = *apEmitter->GetDescriptor()->Material();   // :466

    mpRenderer->RenderGroupBeginLite(lMaterial);

    // The console passes aTime for BOTH time parameters of the kernels (r7 and r8 are both r30).
    const cTime& lCurrentLocatorTime = aTime;
    const cMatrix& lBindingsLocatorMat =
        apEmitter->GetBindings().GetpLocator()->GetMat(aTime);

    const cLionFog* const lpFog = cLionFog::GetMe();

    cParticleBucket* lpBucket = apEmitter->GetBucket();
    if (lpBucket != 0)
    {
        const u32 luVertexStride = mpRenderer->GetVertexStride(lMaterial);

        EffectsVertexBufferIterator lVertexIterator;
        LionBatch lBatch;
        lVertexBuffer.BeginBatch(lVertexIterator, lBatch, luVertexStride);

        if (lpBucket->HasMatrices())
        {
            RenderedParticle lParticle[KU_SIMULATION_RUN];
            cMatrix          lParticleMatrices[KU_SIMULATION_RUN];
            u32              lTotalNumParticlesSimulated = 0;

            do
            {
                lTotalNumParticlesSimulated += apEmitter->SimulateMatrixParticlesInBucket(
                    &lParticle[lTotalNumParticlesSimulated],
                    &lParticleMatrices[lTotalNumParticlesSimulated],
                    lpBucket, aTime, lCurrentLocatorTime, lBindingsLocatorMat);

                if ((lTotalNumParticlesSimulated + cParticleBucket::KU_MAX_PARTICLES
                        >= KU_SIMULATION_RUN
                     || lpBucket->GetEmitterNext() == 0)
                    && lTotalNumParticlesSimulated != 0)
                {
                    if (apEmitter->GetBindings().GetWorldIndex() == 0)
                    {
                        mpRenderer->Render(lVertexIterator, lParticle, lParticleMatrices,
                                           lTotalNumParticlesSimulated, 0, apEmitter, lpFog,
                                           aTime);
                    }
                    mParticlesRenderedCount += lTotalNumParticlesSimulated;
                    lTotalNumParticlesSimulated = 0;
                }

                lpBucket = lpBucket->GetEmitterNext();
            }
            while (lpBucket != 0);
        }
        else if (lpBucket->HasVectors())
        {
            RenderedParticle lParticle[KU_SIMULATION_RUN];
            cVector          lParticleVectors[KU_SIMULATION_RUN];
            u32              lTotalNumParticlesSimulated = 0;

            do
            {
                lTotalNumParticlesSimulated += apEmitter->SimulateVectorParticlesInBucket(
                    &lParticle[lTotalNumParticlesSimulated],
                    &lParticleVectors[lTotalNumParticlesSimulated],
                    lpBucket, aTime, lCurrentLocatorTime, lBindingsLocatorMat);

                if ((lTotalNumParticlesSimulated + cParticleBucket::KU_MAX_PARTICLES
                        >= KU_SIMULATION_RUN
                     || lpBucket->GetEmitterNext() == 0)
                    && lTotalNumParticlesSimulated != 0)
                {
                    if (apEmitter->GetBindings().GetWorldIndex() == 0)
                    {
                        mpRenderer->Render(lVertexIterator, lParticle, lParticleVectors,
                                           lTotalNumParticlesSimulated, 0, apEmitter, lpFog,
                                           aTime);
                    }
                    mParticlesRenderedCount += lTotalNumParticlesSimulated;
                    lTotalNumParticlesSimulated = 0;
                }

                lpBucket = lpBucket->GetEmitterNext();
            }
            while (lpBucket != 0);
        }
        else
        {
            RenderedParticle lParticle[KU_SIMULATION_RUN];
            cMatrix          lParticleMatrices[KU_SIMULATION_RUN];
            u32              lTotalNumParticlesSimulated = 0;

            do
            {
                lTotalNumParticlesSimulated += apEmitter->SimulateLocalParticlesInBucket(
                    &lParticle[lTotalNumParticlesSimulated],
                    &lParticleMatrices[lTotalNumParticlesSimulated],
                    lpBucket, aTime, lCurrentLocatorTime, lBindingsLocatorMat);

                if ((lTotalNumParticlesSimulated + cParticleBucket::KU_MAX_PARTICLES
                        >= KU_SIMULATION_RUN
                     || lpBucket->GetEmitterNext() == 0)
                    && lTotalNumParticlesSimulated != 0)
                {
                    if (apEmitter->GetBindings().GetWorldIndex() == 0)
                    {
                        mpRenderer->Render(lVertexIterator, lParticle, lParticleMatrices,
                                           lTotalNumParticlesSimulated, 0, apEmitter, lpFog,
                                           aTime);
                    }
                    mParticlesRenderedCount += lTotalNumParticlesSimulated;
                    lTotalNumParticlesSimulated = 0;
                }

                lpBucket = lpBucket->GetEmitterNext();
            }
            while (lpBucket != 0);
        }

        lVertexBuffer.EndBatch(lVertexIterator, lBatch, luVertexStride);

        if (lBatch.GetVertexCount() != 0)
        {
            lBatch.mpMaterial = &lMaterial;
            lBatchArray.Append(lBatch);
        }
    }

    mpRenderer->RenderGroupEndLite();
}

// ARTIST 0x82913C80 (DWARF ParticleRender.cpp:656): the cell emitter. Keeps its particles inside a cube centred a radius
// ahead of the camera: each simulated particle is wrapped into [lX0, lX1] x [lY0, lY1] x [lZ0, lZ1] (a modulo by the cube's
// diameter, `qfmodf`), then its alpha fades with the squared distance from the camera, then the bucket is drawn.
// Locals and statement order are DWARF's (:660 .. :709) and the PS3 line table's (:681 mat, :683 radius, :684 diameter,
// :685 / :686 distance divisor, :691 .. :698 the six bounds, :706 material, :707 stride, :710 BeginBatch, :712 bucket walk,
// :717 simulate, :731 wrap, :796 fade).
void cParticleRender::EmitterCubeRender(EffectsVertexBufferLocked& lVertexBuffer,
                                        LionBatchArray& lBatchArray,
                                        cParticleEmitter* apEmitter,
                                        const cTime& aTime)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miEmitterCubeRender);   // :660, ARTIST 0x82913CA4..0x82913CC0
    cParticleBucket* lpBucket;                                              // :663
    RenderedParticle lParticle[KU_SIMULATION_RUN];                          // :664
    cMatrix lParticleMatrices[KU_SIMULATION_RUN];                           // :665
    cVector lParticleVectors[KU_SIMULATION_RUN];                            // :666
    u32 lQuadCount;                                                         // :668
    u32 lTintRGBA;                                                          // :669, no build keeps a use of it
    f32 lX0, lX1;                                                           // :670
    f32 lY0, lY1;                                                           // :671
    f32 lZ0, lZ1;                                                           // :672
    f32 lDistDiv;                                                           // :673
    f32 lDiam;                                                              // :674
    f32 lRadius;                                                            // :675
    cVector lMid;                                                           // :676

    const cTime& lCurrentLocatorTime = aTime;                               // :678
    const cMatrix& lBindingsLocatorMat =
        apEmitter->GetBindings().GetpLocator()->GetMat(lCurrentLocatorTime);   // :681

    lRadius = apEmitter->GetCurrentBehaviour()->mCellSize;                  // :683, ARTIST 0x82913D04 `lfs f0, 0x280(r10)`
    lDiam = lRadius * 2.0f;                                                 // :684, 0x82913D2C (2.0f = .rdata 0x82001D9C)
    lDistDiv = 1.0f / (lDiam * lDiam);                                      // :685 / :686, 0x82913D4C / 0x82913D64
    lMid = mCamPos;                                                         // 0x82913D00 / 0x82913D08, the quad copy
    lMid += mCamDir * lRadius;                                              // 0x82913D10 .. 0x82913D48
    lX0 = lMid.GetX() - lRadius;                                            // :691
    lX1 = lMid.GetX() + lRadius;                                            // :692
    lY0 = lMid.GetY() - lRadius;                                            // :694
    lY1 = lMid.GetY() + lRadius;                                            // :695
    lZ0 = lMid.GetZ() - lRadius;                                            // :697
    lZ1 = lMid.GetZ() + lRadius;                                            // :698
    lpBucket = apEmitter->GetBucket();

    const cParticleMaterial& lMaterial = *apEmitter->GetDescriptor()->Material();   // :706
    const u32 luVertexStride =
        mpRenderer->GetVertexStride(lMaterial);   // :707
    EffectsVertexBufferIterator lVertexIterator;                            // :708
    LionBatch lBatch;                                                       // :709
    lVertexBuffer.BeginBatch(lVertexIterator, lBatch, luVertexStride);               // :710

    for (; lpBucket != 0; lpBucket = lpBucket->GetEmitterNext())   // :712
    {
        if (lpBucket->HasMatrices())
            lQuadCount = apEmitter->SimulateMatrixParticlesInBucket(lParticle, lParticleMatrices, lpBucket, aTime,
                                                                    lCurrentLocatorTime, lBindingsLocatorMat);   // :717
        else if (lpBucket->HasVectors())
            lQuadCount = apEmitter->SimulateVectorParticlesInBucket(lParticle, lParticleVectors, lpBucket, aTime,
                                                                    lCurrentLocatorTime, lBindingsLocatorMat);
        else
            lQuadCount = apEmitter->SimulateLocalParticlesInBucket(lParticle, lParticleMatrices, lpBucket, aTime,
                                                                   lCurrentLocatorTime, lBindingsLocatorMat);

        {
            u32 luQuad;                                                     // :731
            for (luQuad = 0; luQuad < lQuadCount; ++luQuad)
            {
                {
                    f32 lTX = lParticle[luQuad].mPos.GetX();                // :733
                    if (lTX < lX0)
                    {
                        lTX = lX0 - lTX;
                        lTX = qfmodf(lTX, lDiam);
                        lParticle[luQuad].mPos.SetX(lX1 - lTX);
                    }
                    else if (lTX > lX1)
                    {
                        lTX = lTX - lX1;
                        lTX = qfmodf(lTX, lDiam);
                        lParticle[luQuad].mPos.SetX(lTX + lX0);
                    }
                }
                {
                    f32 lTY = lParticle[luQuad].mPos.GetY();                // :753
                    if (lTY < lY0)
                    {
                        lTY = lY0 - lTY;
                        lTY = qfmodf(lTY, lDiam);
                        lParticle[luQuad].mPos.SetY(lY1 - lTY);
                    }
                    else if (lTY > lY1)
                    {
                        lTY = lTY - lY1;
                        lTY = qfmodf(lTY, lDiam);
                        lParticle[luQuad].mPos.SetY(lTY + lY0);
                    }
                }
                {
                    f32 lTZ = lParticle[luQuad].mPos.GetZ();                // :773
                    if (lTZ < lZ0)
                    {
                        lTZ = lZ0 - lTZ;
                        lTZ = qfmodf(lTZ, lDiam);
                        lParticle[luQuad].mPos.SetZ(lZ1 - lTZ);
                    }
                    else if (lTZ > lZ1)
                    {
                        lTZ = lTZ - lZ1;
                        lTZ = qfmodf(lTZ, lDiam);
                        lParticle[luQuad].mPos.SetZ(lTZ + lZ0);
                    }
                }
            }
        }
        {
            u32 n;                                                          // :796
            for (n = 0; n < lQuadCount; ++n)
            {
                f32 lDist = MagnitudeSquared(lParticle[n].mPos.GetVector3() -
                                             rw::math::vpu::Vector3(__lvx(&mCamPos, 0)));   // :798
                lDist = fmin2(1.0f, lDist * lDistDiv);
                f32 lAlpha = lParticle[n].mvColour.GetPlus();               // :802
                lParticle[n].mvColour.SetPlus(lAlpha - lDist * lAlpha * KF_CUBE_EDGE_FADE);   // :803
            }
        }
        if (lQuadCount != 0)
        {
            if (lpBucket->HasMatrices())
                mpRenderer->Render(
                    lVertexIterator, lParticle, lParticleMatrices, lQuadCount, 0, apEmitter, cLionFog::GetMe(), aTime);
            else if (lpBucket->HasVectors())
                mpRenderer->Render(
                    lVertexIterator, lParticle, lParticleVectors, lQuadCount, 0, apEmitter, cLionFog::GetMe(), aTime);
            else
                mpRenderer->Render(
                    lVertexIterator, lParticle, lParticleMatrices, lQuadCount, 0, apEmitter, cLionFog::GetMe(), aTime);
        }
        mParticlesRenderedCount += lQuadCount;
    }
    lVertexBuffer.EndBatch(lVertexIterator, lBatch, luVertexStride);
    if (lBatch.GetVertexCount() != 0)
    {
        lBatch.mpMaterial = &lMaterial;
        lBatchArray.Append(lBatch);
    }
}
