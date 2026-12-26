#define CGS_ARTIST_UNITY_BRNDEBRISRENDERER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/Native/BrnDebrisRenderer.cpp"
#include "GameSource/Effects/Particles/Native/BrnDebrisRenderer.h"
#include "GameSource/Effects/Particles/Native/BrnDebrisArray.h"     // BrnDebrisArrayParams table

#include "GameSource/Effects/Particles/Native/BrnIm3dTexPlusLighting.h" // the borrowed renderer
#include "SharedClasses/Graphics/BrnVFXMeshCollectionResourceType.h"
#include "GameSource/Effects/BrnEffectsUtils.h"
#include "GameShared/GameClasses/Numeric/CgsTrig.h"
#include "SDKs/EATech/include/rw/math/vpu/mask4_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/matrix33_operation.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "rw/math/fpu/scalar_operation.h"                        // Floor
#include "GameShared/GameClasses/Core/CgsAssert.h"                  // CGS_ASSERT
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h" // shadow::Device
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h" // renderengine::BlendState*

// BrnParticle::Native::BrnDebrisRenderer::Construct @ 0x82281DA8
//
// Reconstructed store-for-store from the X360 ARTIST asm. The original built a
// renderengine::BlendState::Parameters via the setter API; the compiler inlined every
// setter into the raw parameter-word stores reproduced below. The parameter block is then
// turned into a resource descriptor, the backing resource is allocated through the passed
// rw::IResourceAllocator (virtual Create at vtable +0x10, matching
// CgsGraphics::ImRendererBase::ConstructBlendState @ 0x827ED118), and the blend state is
// Initialize()d in place. mpRenderer caches the borrowed Im3d renderer.
//
// Blend-state parameters (from the inlined v8[]/byte stores):
//   maBlendFactor = { 0x07060701, 0x07060706, 0x07060706, 0x07060706 }
//   muState15=4  muState4..7=15  muState8=0x87  muState17=1  muState9=0xFFFFFFFF
//   mbHasCustomBlendFactors=1  mbState10..14=0  mbState16=1

namespace BrnParticle
{
namespace Native
{
    // =====================================================================================
    // _gaDebrisArrayParams -- the five debris parameter presets, indexed by EDebrisArrayID.
    // This file is the table's home (both BrnDebrisArray::Construct asserts cite it), and
    // BrnDebrisArray::Construct binds mpParams to one of these entries.
    //
    // RECOVERED FROM THE CONSOLE IMAGE, not authored. The scalar half is plain initialised
    // data read straight out of the image; the two vector members (mColour, mvBounciness)
    // are SILENT ZEROES there -- Vector4/Vector3 are non-trivial, so the compiler emitted a
    // CRT dynamic initialiser that writes them at startup. That initialiser was located and
    // disassembled, and it is where the colours and the bounce vectors below come from:
    //
    //   * the shared bounce base is one namespace-scope const Vector3 (0.7, 0.6, 0.7). The
    //     initialiser stores it UNSCALED into entry 0 and stores base * s into entries 1..4,
    //     with s = 0.9 / 0.8 / 0.5 / 0.8 -- four broadcast-then-multiply pairs against a
    //     scalar. Written below as that multiply, not as its product, because the multiply
    //     is what the original source said.
    //   * every colour is white except the Dark preset, which is (0.5, 0.5, 0.5, 1.0).
    //
    // Corroboration that the offsets are right, independent of the initialiser: the entry
    // stride is 80 bytes (the value the array index is scaled by), the two vector stores land
    // at entry +0x20 and entry +0x30, and the particle counts below are exactly what
    // GetNewDebris compares its 96-per-bucket budget against.
    // =====================================================================================
    // DWARF BrnDebrisRenderer.cpp:42..:69, in DWARF's order: the file's CRT-initialised constants, _cinit slots
    // 0x82CD0314..0x82CD0324 (the table :86 below is slot 0x82CD0328). DWARF declares them in BrnParticle::Native itself.
    // :42..:50, in the image in this order at 0x8200DD38..0x8200DD50.
    const f32 krDebrisLifetimeMin = 7.0f;
    const f32 krDebrisLifetimeMax = 10.0f;
    const f32 krRunningAt60LifetimeScale = 0.2f;
    const f32 krDebrisFadeOutDuration = 0.8f;
    const f32 kfMinNumberBounces = 2.0f;
    const f32 kfMaxNumberBounces = 5.0f;
    const f32 KF_DEBRIS_DEFAULT_DRAG_RESISTANCE = 0.8f;

    // :47 kvGravity -- thunk 0x82C4AB70: (0, -9.8, 0, 0), -9.8 = 0x82013FC8 (0xC11CCCCD). unk_82FABA70, no reader.
    const rw::math::vpu::Vector3 kvGravity(0.0f, -9.8f, 0.0f);

    // :48 kvDebrisBounciness (the name and the anonymous namespace below are the ledger's, kept until both are renamed
    // together) -- thunk 0x82C4ABB0, unk_82FAB900. The bounce-damping base every preset scales. Per-axis: the debris
    // keeps 70% of its horizontal speed and 60% of its vertical speed across a bounce.
    namespace
    {
        const rw::math::vpu::Vector3 KV_DEBRIS_BOUNCINESS(0.7f, 0.6f, 0.7f);
    }

    // :59 thunk 0x82C4ABF0 (unk_82FAB8F0): four stores of krRunningAt60LifetimeScale (:42, 0.2 = 0x8200DD40).
    // RenderDebrisArray reads it.
    const rw::math::vpu::Vector4 K_VECTOR4_LIFETIME_60HZ_SCALE(krRunningAt60LifetimeScale, krRunningAt60LifetimeScale,
                                                               krRunningAt60LifetimeScale, krRunningAt60LifetimeScale);

    // :64 thunk 0x82C4AC20 (unk_82FAB910): the four full lifetimes, KAF_DEBRIS_LIFETIMES (:51), loaded as
    // 0x820054D0 / 0x82013FD0 / 0x82013FCC / 0x82004A20 (7, 9.000000954, 7.999999046, 10). RenderDebrisArray reads it.
    const rw::math::vpu::Vector4 K_VECTOR4_DEBRIS_LIFETIMES(krDebrisLifetimeMin, 9.000000953674316f, 7.999999046325684f, krDebrisLifetimeMax);

    // :69 thunk 0x82C4AC68 (unk_82FAB8E0): 0.5 / 0x82004D04 / 0x82005548 / 0x82009BA0 = (0.5, 1.5, 2.5, 3.5).
    const rw::math::vpu::Vector4 K_VECTOR4_INITIALINDICES(0.5f, 1.5f, 2.5f, 3.5f);

    extern const BrnDebrisArrayParams _gaDebrisArrayParams[eDebrisArray_Max] =
    {
        // eDebrisArray_Coloured
        { "lowres_debris.rf3",     400, 10.0f,  0.2f,  1.0f, 0.2f,
          rw::math::vpu::Vector4(1.0f, 1.0f, 1.0f, 1.0f), KV_DEBRIS_BOUNCINESS,        0.1f,   KF_DEBRIS_DEFAULT_DRAG_RESISTANCE },
        // eDebrisArray_Shiny
        { "lowres_debris.rf3",     300, 10.0f,  0.2f,  0.7f, 0.3f,
          rw::math::vpu::Vector4(1.0f, 1.0f, 1.0f, 1.0f), KV_DEBRIS_BOUNCINESS * 0.9f,    0.1f,   KF_DEBRIS_DEFAULT_DRAG_RESISTANCE },
        // eDebrisArray_Dark
        { "lowres_debris.rf3",     400,  1.0f,  0.01f, 0.5f, 0.2f,
          rw::math::vpu::Vector4(0.5f, 0.5f, 0.5f, 1.0f), KV_DEBRIS_BOUNCINESS * 0.8f,    0.1f,   KF_DEBRIS_DEFAULT_DRAG_RESISTANCE },
        // eDebrisArray_HighDetail
        { "highres_debris_02.rf3", 100, 10.0f,  0.2f,  1.0f, 0.2f,
          rw::math::vpu::Vector4(1.0f, 1.0f, 1.0f, 1.0f), KV_DEBRIS_BOUNCINESS * 0.5f,    0.1f,   KF_DEBRIS_DEFAULT_DRAG_RESISTANCE },
        // eDebrisArray_Glass
        { "Glass_debris.rf3",      400, 50.0f, 50.0f,  1.0f, 0.6f,
          rw::math::vpu::Vector4(1.0f, 1.0f, 1.0f, 1.0f), KV_DEBRIS_BOUNCINESS * 0.8f,    0.001f, KF_DEBRIS_DEFAULT_DRAG_RESISTANCE },
    };

    // ------------------------------------------------------------------------
    // BrnDebrisArray::FreeExpiredBuckets @ 0x82281CE0
    //
    // maxLifetime is 10.0s when running at 30Hz, 2.0s otherwise; a bucket expires once its
    // final particle birth time is no later than (lfCurrentTime - maxLifetime). Each expired
    // bucket is unlinked from the used list and pushed onto the front of the pool free list.
    // ------------------------------------------------------------------------
    void BrnDebrisArray::FreeExpiredBuckets(f32 lfCurrentTime, bool lbIsRunningAt30Hz)
    {
        f32 lfDebrisMaxLifetime = krDebrisLifetimeMax;
        if ( !lbIsRunningAt30Hz )
            lfDebrisMaxLifetime = krDebrisLifetimeMax * krRunningAt60LifetimeScale;

        const f32 lfCutOffTime = lfCurrentTime - lfDebrisMaxLifetime;

        FXBucketBase* lpBucket = mpBuckets;
        if ( lpBucket )
        {
            do
            {
                FXBucketBase* lpNextBucket = lpBucket->mpNextBucket;

                if ( lpBucket->mfFinalParticleBirthTime <= lfCutOffTime )
                {
                    if ( lpBucket == mpBuckets )
                        mpBuckets = static_cast<DebrisBucket*>( lpNextBucket );

                    FXBucketManager* lpManager = mpBucketManager;

                    // Unlink from the used list.
                    if ( lpBucket->mpPreviousBucket )
                        lpBucket->mpPreviousBucket->mpNextBucket = lpBucket->mpNextBucket;
                    if ( lpBucket->mpNextBucket )
                        lpBucket->mpNextBucket->mpPreviousBucket = lpBucket->mpPreviousBucket;

                    // Push onto the front of the pool free list.
                    lpBucket->mpNextBucket = lpManager->mpFreeList;
                    if ( lpManager->mpFreeList )
                        lpManager->mpFreeList->mpPreviousBucket = lpBucket;
                    lpManager->mpFreeList     = lpBucket;
                    lpBucket->mpPreviousBucket = 0;
                    ++lpManager->muNumFreeBuckets;

                    --muNumBuckets;
                }

                lpBucket = lpNextBucket;
            }
            while ( lpBucket );
        }
    }

    // ------------------------------------------------------------------------
    // BrnDebrisArray::SpawnDebris @ 0x82294DC8
    //
    // The X360 body passes the four vector arguments in v1..v4 and the three scalars in f1..f3,
    // forwards the spawn time to GetNewDebris, and (when a slot is available) writes the packed
    // Vector3Plus lanes through the SIMD scratch-swap idiom the compiler emitted for
    // SetVector3()/SetPlus(). Reproduced here as the equivalent per-lane assignments:
    //   mPositionPlusRotVel = (lPos,             w = lrRotationalVelocity)
    //   mAxisPlusAngle      = (lRotationAxis,    w = mPositionPlusRotVel.w)   [SetPlus<VectorAxisW>]
    //   mVelocityPlusScale  = (lLinearVelocity,  w = lrSizeScale)
    //   mDiffuseColour      = lDiffuseColour * (df, df, df, 1)   df = mpParams->mfDiffuseFactor
    // The bounce count hashes the two scalar spawn params into a seed, takes the fractional part
    // of its square, maps that onto the bounce range and floors it to an integer.
    // ------------------------------------------------------------------------
    void BrnDebrisArray::SpawnDebris(rw::math::vpu::Vector3 lPos,
                                     rw::math::vpu::Vector3 lLinearVelocity,
                                     rw::math::vpu::Vector3 lRotationAxis,
                                     rw::math::vpu::Vector4 lDiffuseColour,
                                     f32 lrRotationalVelocity,
                                     f32 lrSizeScale,
                                     f32 lrSpawnTime)
    {
        BrnDebris* lpNewDebris = GetNewDebris( lrSpawnTime );
        if ( lpNewDebris != 0 )
        {
            lpNewDebris->mPositionPlusRotVel.SetVector3( lPos );
            lpNewDebris->mPositionPlusRotVel.SetPlus( lrRotationalVelocity );
            lpNewDebris->mAxisPlusAngle.SetVector3( lRotationAxis );
            lpNewDebris->mAxisPlusAngle.SetPlus( lpNewDebris->mPositionPlusRotVel.GetPlus() );
            lpNewDebris->mVelocityPlusScale.SetVector3( lLinearVelocity );
            lpNewDebris->mVelocityPlusScale.SetPlus( lrSizeScale );
            lpNewDebris->mDiffuseColour = lDiffuseColour;
            lpNewDebris->mDiffuseColour *= rw::math::vpu::Vector4( mpParams->mfDiffuseFactor, mpParams->mfDiffuseFactor, mpParams->mfDiffuseFactor, 1.0f );

            // The bounce count is drawn from the piece's own numbers: 0x820132D0, 0x820132CC.
            f32 lfPseudoRandom = ( lrRotationalVelocity + 2.468f ) * ( lrSizeScale + 1.357f );
            lfPseudoRandom = lfPseudoRandom * lfPseudoRandom;
            const f32 lfBounceCount = ( lfPseudoRandom - rw::math::fpu::Floor( lfPseudoRandom ) ) * ( kfMaxNumberBounces - kfMinNumberBounces ) + ( kfMinNumberBounces + 0.5f );
            lpNewDebris->muBounceCount = static_cast<u8>( rw::math::fpu::IntFloor( lfBounceCount ) );
        }
    }

    void BrnDebrisRenderer::Construct(rw::IResourceAllocator* lpAllocator,
                                      BrnGraphics::Im3dTexPlusLighting* lpRenderer)
    {
        // DWARF BrnDebrisRenderer.cpp:437 lBlendStateParams, :446 lBlendStateResDesc, :447
        // lBlendStateResource; the setters are the DWARF call list (ARTIST 0x82281DBC..0x82281E4C
        // holds their inlined stores). Colour target 0 blends ONE / INVSRCALPHA (word 0 = 0x0701 in its
        // low halfword) with an alpha test of GREATER 1. The last four setters run in ARTIST's store
        // order (the flag bytes +0xD0 / +0xD6, the reference +0xC8, the function +0xB0): the PS3
        // list orders them function, reference, enable, which ARTIST's stores contradict.
        renderengine::BlendState::Parameters lBlendStateParams;
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVSRCALPHA);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetAlphaTestEnable(true);
        lBlendStateParams.SetAlphaTestReference(1);
        lBlendStateParams.SetAlphaTestFunction(D3DCMP_GREATER);

        // Cache the borrowed Im3d renderer (this[0]).
        mpRenderer = lpRenderer;

        const rw::ResourceDescriptor lBlendStateResDesc =
            renderengine::BlendState::GetResourceDescriptor(lBlendStateParams);
        const rw::Resource lBlendStateResource = lpAllocator->Allocate(lBlendStateResDesc, 0);
        mpBlendState = renderengine::BlendState::Initialize(lBlendStateResource, lBlendStateParams);

        CGS_ASSERT_AT( mpBlendState, "mpBlendState" , CGS_ARTIST_UNITY_BRNDEBRISRENDERER_CPP_FILE, 449);
    }

    // BrnDebrisRenderer::BeginRender (DWARF BrnDebrisRenderer.cpp:484, local lvNegSunDir :499): start the borrowed
    // Im3d renderer, bind the blend / rasteriser / depth-stencil states and the library sampler, then push the four
    // per-frame constants through Im3dTexPlusLighting's header-inline setters (SetViewProjection, SetEye,
    // SetLightDirection with the negated sun direction, SetLightColour). The ambient colour is passed and not read
    // (ARTIST never touches v3 in 0x82281EC8..0x82282058).
    void BrnDebrisRenderer::BeginRender(Matrix44::InParam lViewProjectionMatrix,
                                        Vector3           lvSunDirection,
                                        Vector3           lvSunColour,
                                        Vector3           lvAmbientColour,
                                        Vector3           lvCameraPosition)
    {
        mpRenderer->BeginRendering();
        mpRenderer->SetState(reinterpret_cast<const CgsGraphics::BlendState*>(mpBlendState));
        mpRenderer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullCW);       // dword_83010F44
        mpRenderer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOn);   // dword_83010F48
        // ImRendererBase::SetState(const SamplerState*, u32) is header-inline (CgsImRenderer.h:839); ARTIST 0x82281F34..
        // 0x82281FA4 expands it here, taking the library sampler before the active-renderer compare.
        mpRenderer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpSamplerState_Linear_MipNearest_ClampUV, 0);

        mpRenderer->SetViewProjection(lViewProjectionMatrix);
        mpRenderer->SetEye(lvCameraPosition);

        Vector3 lvNegSunDir = -lvSunDirection;
        mpRenderer->SetLightDirection(lvNegSunDir);

        mpRenderer->SetLightColour(lvSunColour);
    }

    CGS_STATIC_ASSERT((sizeof(BrnDebris) == 0x50), "ARTIST debris particle stride");
    CGS_STATIC_ASSERT((offsetof(BrnDebrisArray::DebrisBucket, maParticleBirthTimes) == 0x10), "ARTIST debris birth times");
    CGS_STATIC_ASSERT((offsetof(BrnDebrisArray::DebrisBucket, maParticleData) == 0x190), "ARTIST debris particle array");
    CGS_STATIC_ASSERT((BrnDebrisArray::DebrisBucket::KuMaxNumParticles == 96), "ARTIST debris bucket capacity");
    typedef CgsNumeric::TrigFunctions<CgsNumeric::TrigBaseFunctions5> TrigFunctions;

    // ARTIST 0x8228B078 (DWARF BrnDebrisRenderer.cpp:520). Each batch of 32 matrices is built four debris at a time; a debris that
    // is not born yet, has outlived its lifetime or lies past the bucket's count gets a zero scale.
    void BrnDebrisRenderer::RenderDebrisArray(const f32 lfTime, const BrnDebrisArray* const lpArray,
                                              const EDebrisArrayID leArrayId, const bool lbIsRunningAt30Hz)
    {
        Matrix44 laTransforms[BrnGraphics::Im3dTexPlusLighting::KU_NUM_TRANSFORMS];

        CGS_ASSERT_AT(lpArray != NULL, "lpArray != NULL", CGS_ARTIST_UNITY_BRNDEBRISRENDERER_CPP_FILE, 524);

        if (lpArray->mpBuckets == NULL)
        {
            return;
        }

        const BrnDebrisArrayParams* const lpParams = lpArray->Params();
        CGS_ASSERT_AT(lpParams != NULL, "lpParams != NULL", CGS_ARTIST_UNITY_BRNDEBRISRENDERER_CPP_FILE, 538);

        mpRenderer->SetShinyParams(0.0f, lpParams->mfAmbientFactor, lpParams->mfSpecularPower, lpParams->mfSpecularIntensity);

        const renderengine::Texture* const lpTexture = lpArray->Texture();
        mpRenderer->SetTexture(const_cast<renderengine::Texture*>(lpTexture), 0);

        const BrnVFXMeshCollection* const lpMeshCollection = lpArray->MeshCollection();
        const renderengine::MeshHelper* const lpMeshHelper = lpMeshCollection->GetMeshHelper();
        shadow::Device::SetState(lpMeshHelper);
        shadow::Device::FlushVertexProgramState();

        renderengine::DrawIndexedParameters lDrawParams;
        lDrawParams.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLELIST));
        lDrawParams.SetStartIndex(0);
        lDrawParams.SetIndexCount(lpMeshCollection->GetNumIndices());

        const VecFloat lCurrentTime(lfTime);
        const VecFloat lRecipFadeInTime(1.0f / lpParams->mfFadeInTime);
        const VecFloat lRecipFadeOutTime(1.0f / krDebrisFadeOutDuration);
        const Vector4 lDefaultAxisPlusAngle(rw::math::vpu::GetVector3_YAxis(), rw::math::vpu::GetVecFloat_Zero());
        const VecFloat lFour = rw::math::vpu::GetVecFloat_Two() + rw::math::vpu::GetVecFloat_Two();

        Vector4 lDebrisLifetimesMaxCorrected = K_VECTOR4_DEBRIS_LIFETIMES;
        if (!lbIsRunningAt30Hz)
        {
            lDebrisLifetimesMaxCorrected = lDebrisLifetimesMaxCorrected * K_VECTOR4_LIFETIME_60HZ_SCALE;
        }

        const BrnDebrisArray::DebrisBucket* lpCurrentBucket = lpArray->mpBuckets;
        while (lpCurrentBucket != NULL)
        {
            CGS_ASSERT_AT((((uint32_t)lpCurrentBucket) & 0xf) == 0, "(((uint32_t)lpCurrentBucket) & 0xf) == 0",
                          CGS_ARTIST_UNITY_BRNDEBRISRENDERER_CPP_FILE, 587);

            const uint32_t luNumParticles = lpCurrentBucket->NumParticlesInBucket();
            const Vector4* const lpaParticleSpawnTimes = lpCurrentBucket->GetParticleBirthTimesAsArrayOfVector4();
            const Vector4* lpSpawnTimes = lpaParticleSpawnTimes;

            uint32_t luParticleIndex = 0;

            const Vector4 lMaxIndex(VecFloat(static_cast<f32>(luNumParticles)));
            Vector4 lParticleIndices = K_VECTOR4_INITIALINDICES;

            CGS_ASSERT_AT(luNumParticles != 0, "luNumParticles != 0", CGS_ARTIST_UNITY_BRNDEBRISRENDERER_CPP_FILE, 598);

            do
            {
                rw::math::vpu::Mask4 lRenderBatchMask;
                lRenderBatchMask.SetFalse();

                for (uint32_t luCount = 0; luCount < BrnGraphics::Im3dTexPlusLighting::KU_NUM_TRANSFORMS; luCount += 4)
                {
                    const Vector4 lBirthTimes4 = *lpSpawnTimes;

                    const Vector4 lDebrisAge4 = lCurrentTime - lBirthTimes4;
                    const rw::math::vpu::Mask4 lAgesGeZero4 = CompGreaterEqual(lDebrisAge4, rw::math::vpu::GetVector4_Zero());
                    const rw::math::vpu::Mask4 lAgesLtLife4 = CompLessThan(lDebrisAge4, lDebrisLifetimesMaxCorrected);
                    const rw::math::vpu::Mask4 lValidAge4 = And(lAgesGeZero4, lAgesLtLife4);

                    const rw::math::vpu::Mask4 lValidIndex4 = CompLessThan(lParticleIndices, lMaxIndex);
                    const rw::math::vpu::Mask4 lRenderMask4 = And(lValidAge4, lValidIndex4);
                    lRenderBatchMask = Or(lRenderBatchMask, lRenderMask4);

                    const Vector4 lFadeIn4 = Min(rw::math::vpu::GetVector4_One(), lDebrisAge4 * lRecipFadeInTime);
                    const Vector4 lFadeOut4 = Min(rw::math::vpu::GetVector4_One(), (lDebrisLifetimesMaxCorrected - lDebrisAge4) * lRecipFadeOutTime);

                    const BrnDebris& lDebris0 = lpCurrentBucket->GetParticleData(static_cast<u8>(luParticleIndex + 0));
                    const BrnDebris& lDebris1 = lpCurrentBucket->GetParticleData(static_cast<u8>(luParticleIndex + 1));
                    const BrnDebris& lDebris2 = lpCurrentBucket->GetParticleData(static_cast<u8>(luParticleIndex + 2));
                    const BrnDebris& lDebris3 = lpCurrentBucket->GetParticleData(static_cast<u8>(luParticleIndex + 3));
                    const Vector3Plus lAxisPlusAngle0(Select(lRenderMask4.GetX(), Vector4(lDebris0.mAxisPlusAngle.mV), lDefaultAxisPlusAngle).mV);
                    const Vector3Plus lAxisPlusAngle1(Select(lRenderMask4.GetY(), Vector4(lDebris1.mAxisPlusAngle.mV), lDefaultAxisPlusAngle).mV);
                    const Vector3Plus lAxisPlusAngle2(Select(lRenderMask4.GetZ(), Vector4(lDebris2.mAxisPlusAngle.mV), lDefaultAxisPlusAngle).mV);
                    const Vector3Plus lAxisPlusAngle3(Select(lRenderMask4.GetW(), Vector4(lDebris3.mAxisPlusAngle.mV), lDefaultAxisPlusAngle).mV);
                    const VecFloat lScale0 = Select(lRenderMask4.GetX(), VecFloat(lDebris0.mVelocityPlusScale.GetPlus()), rw::math::vpu::GetVecFloat_Zero());
                    const VecFloat lScale1 = Select(lRenderMask4.GetY(), VecFloat(lDebris1.mVelocityPlusScale.GetPlus()), rw::math::vpu::GetVecFloat_Zero());
                    const VecFloat lScale2 = Select(lRenderMask4.GetZ(), VecFloat(lDebris2.mVelocityPlusScale.GetPlus()), rw::math::vpu::GetVecFloat_Zero());
                    const VecFloat lScale3 = Select(lRenderMask4.GetW(), VecFloat(lDebris3.mVelocityPlusScale.GetPlus()), rw::math::vpu::GetVecFloat_Zero());
                    const Vector4 lRotationAngles(lAxisPlusAngle0.GetPlus(), lAxisPlusAngle1.GetPlus(), lAxisPlusAngle2.GetPlus(), lAxisPlusAngle3.GetPlus());
                    const Vector4 lFourSines = TrigFunctions::Sin(lRotationAngles);
                    const Vector4 lFourCosines = TrigFunctions::Cos(lRotationAngles);
                    const Matrix33 lDebrisTransform0 = BrnEffects::Utils::FastMatrix33FromAxisAngle(lAxisPlusAngle0.GetVector3(), lFourSines.GetX(), lFourCosines.GetX());
                    const Matrix33 lDebrisTransform1 = BrnEffects::Utils::FastMatrix33FromAxisAngle(lAxisPlusAngle1.GetVector3(), lFourSines.GetY(), lFourCosines.GetY());
                    const Matrix33 lDebrisTransform2 = BrnEffects::Utils::FastMatrix33FromAxisAngle(lAxisPlusAngle2.GetVector3(), lFourSines.GetZ(), lFourCosines.GetZ());
                    const Matrix33 lDebrisTransform3 = BrnEffects::Utils::FastMatrix33FromAxisAngle(lAxisPlusAngle3.GetVector3(), lFourSines.GetW(), lFourCosines.GetW());
                    const Matrix33 lScaledTransform0 = lDebrisTransform0 * (lScale0 * lFadeIn4.GetX());
                    const Matrix33 lScaledTransform1 = lDebrisTransform1 * (lScale1 * lFadeIn4.GetY());
                    const Matrix33 lScaledTransform2 = lDebrisTransform2 * (lScale2 * lFadeIn4.GetZ());
                    const Matrix33 lScaledTransform3 = lDebrisTransform3 * (lScale3 * lFadeIn4.GetW());
                    const Vector4 lXAxis0(lScaledTransform0.xAxis, VecFloat(lDebris0.mDiffuseColour.GetX()));
                    const Vector4 lYAxis0(lScaledTransform0.yAxis, VecFloat(lDebris0.mDiffuseColour.GetY()));
                    const Vector4 lZAxis0(lScaledTransform0.zAxis, VecFloat(lDebris0.mDiffuseColour.GetZ()));
                    const Vector4 lWAxis0(lDebris0.mPositionPlusRotVel.GetVector3(), lFadeOut4.GetX() * lDebris0.mDiffuseColour.GetW());
                    const Vector4 lXAxis1(lScaledTransform1.xAxis, VecFloat(lDebris1.mDiffuseColour.GetX()));
                    const Vector4 lYAxis1(lScaledTransform1.yAxis, VecFloat(lDebris1.mDiffuseColour.GetY()));
                    const Vector4 lZAxis1(lScaledTransform1.zAxis, VecFloat(lDebris1.mDiffuseColour.GetZ()));
                    const Vector4 lWAxis1(lDebris1.mPositionPlusRotVel.GetVector3(), lFadeOut4.GetY() * lDebris1.mDiffuseColour.GetW());
                    const Vector4 lXAxis2(lScaledTransform2.xAxis, VecFloat(lDebris2.mDiffuseColour.GetX()));
                    const Vector4 lYAxis2(lScaledTransform2.yAxis, VecFloat(lDebris2.mDiffuseColour.GetY()));
                    const Vector4 lZAxis2(lScaledTransform2.zAxis, VecFloat(lDebris2.mDiffuseColour.GetZ()));
                    const Vector4 lWAxis2(lDebris2.mPositionPlusRotVel.GetVector3(), lFadeOut4.GetZ() * lDebris2.mDiffuseColour.GetW());
                    const Vector4 lXAxis3(lScaledTransform3.xAxis, VecFloat(lDebris3.mDiffuseColour.GetX()));
                    const Vector4 lYAxis3(lScaledTransform3.yAxis, VecFloat(lDebris3.mDiffuseColour.GetY()));
                    const Vector4 lZAxis3(lScaledTransform3.zAxis, VecFloat(lDebris3.mDiffuseColour.GetZ()));
                    const Vector4 lWAxis3(lDebris3.mPositionPlusRotVel.GetVector3(), lFadeOut4.GetW() * lDebris3.mDiffuseColour.GetW());
                    laTransforms[luCount + 0] = Matrix44(lXAxis0, lYAxis0, lZAxis0, lWAxis0);
                    laTransforms[luCount + 1] = Matrix44(lXAxis1, lYAxis1, lZAxis1, lWAxis1);
                    laTransforms[luCount + 2] = Matrix44(lXAxis2, lYAxis2, lZAxis2, lWAxis2);
                    laTransforms[luCount + 3] = Matrix44(lXAxis3, lYAxis3, lZAxis3, lWAxis3);
                    lParticleIndices += lFour;
                    luParticleIndex += 4;
                    ++lpSpawnTimes;
                }

                if (CompAnyTrue(lRenderBatchMask).GetBool())
                {
                    mpRenderer->SetTransformArray(laTransforms);
                    shadow::Device::DrawIndexedMultipleStreams_Custom(lDrawParams);
                }
            } while (luParticleIndex < luNumParticles);

            lpCurrentBucket = lpCurrentBucket->GetNextBucket();
        }
    }
}
}
