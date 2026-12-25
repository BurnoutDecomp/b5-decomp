#define CGS_ARTIST_UNITY_BRNDEBRISRENDERER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/Native/BrnDebrisRenderer.cpp"
#include "GameSource/Effects/Particles/Native/BrnDebrisRenderer.h"
#include "GameSource/Effects/Particles/Native/BrnDebrisArray.h"     // BrnDebrisArrayParams table

#include "GameSource/Effects/Particles/Native/BrnIm3dTexPlusLighting.h" // the borrowed renderer
#include "SharedClasses/Graphics/BrnVFXMeshCollectionResourceType.h"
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

    namespace
    {
#define kDebrisRendererSource CGS_ARTIST_UNITY_BRNDEBRISRENDERER_CPP_FILE
#define kBucketSource "..\\..\\..\\GameSource\\Effects/Particles/Native/FXBuckets.h"
        CGS_STATIC_ASSERT((sizeof(BrnDebris) == 0x50), "ARTIST debris particle stride");
        CGS_STATIC_ASSERT((offsetof(BrnDebrisArray::DebrisBucket, maParticleBirthTimes) == 0x10),
            "ARTIST debris birth times");
        CGS_STATIC_ASSERT((offsetof(BrnDebrisArray::DebrisBucket, maParticleData) == 0x190),
            "ARTIST debris particle array");
        CGS_STATIC_ASSERT((BrnDebrisArray::DebrisBucket::KuMaxNumParticles == 96),
            "ARTIST debris bucket capacity");

        void DebrisAssert(bool condition, const char* expression, const char* file, s32 line)
        {
            if (!condition)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert(expression, file, line);
                CgsDev::Assert::EndAssert();
            }
        }

        __vector4 SplatFloat(f32 value)
        {
            return __vspltw(__lvlx(&value, 0), 0);
        }

        // ARTIST 8228B5xx. Cos4_UnitCycles, shared by the cosine and
        // quarter-turn-shifted sine lanes of the same minimax polynomial.
        __vector4 DebrisCosine(__vector4 cycles)
        {
            const __vector4 fraction = __vsubfp(cycles, __vrfim(cycles));
            const __vector4 folded = __vaddfp(__vminfp(fraction, __vsubfp(SplatFloat(1.0f), fraction)),
                SplatFloat(-0.25f));
            const __vector4 squared = __vmulfp(folded, folded);
            const __vector4 inner =
                __vmaddfp(squared, SplatFloat(-71.17897033691406f), SplatFloat(40.897369384765625f));
            return __vmulfp(__vmaddfp(squared, inner, SplatFloat(-6.278042793273926f)), folded);
        }

        template<u32 Lane>
        void SetDebrisTransform(Matrix44& transform, const BrnDebris& particle, __vector4 axis,
            __vector4 sineLanes, __vector4 cosineLanes, __vector4 fadeInLanes, __vector4 fadeOutLanes,
            __vector4 visible)
        {
            const __vector4 sine = __vspltw(sineLanes, Lane);
            const __vector4 cosine = __vspltw(cosineLanes, Lane);
            const __vector4 fadeIn = __vspltw(fadeInLanes, Lane);
            const __vector4 fadeOut = __vspltw(fadeOutLanes, Lane);
            const __vector4 zero = __vspltisw(0);
            const __vector4 one = SplatFloat(1.0f);
            const __vector4 sign = __vslw(__vspltisw(-1), __vspltisw(-1));
            const __vector4 axisSine = __vmulfp(axis, sine);
            const __vector4 negativeSine = __vxor(axisSine, sign);
            const __vector4 axisComplement = __vmulfp(axis, __vsubfp(one, cosine));

            const Vector4 xTerm(cosine.x, axisSine.z, negativeSine.y, 0.0f);
            const Vector4 yTerm(negativeSine.z, cosine.x, axisSine.x, 0.0f);
            const Vector4 zTerm(axisSine.y, negativeSine.x, cosine.x, 0.0f);
            const __vector4 size = __vsel(zero, __vspltw(particle.mVelocityPlusScale.mV, 3), visible);
            const __vector4 scale = __vmulfp(fadeIn, size);
            const __vector4 color = particle.mDiffuseColour.mV;

            const __vector4 rowX = __vmaddfp(axis, __vspltw(axisComplement, 0), xTerm.mV);
            const __vector4 rowY = __vmaddfp(axis, __vspltw(axisComplement, 1), yTerm.mV);
            const __vector4 rowZ = __vmaddfp(axis, __vspltw(axisComplement, 2), zTerm.mV);
            transform.xAxis.mV = __vrlimi(__vmulfp(rowX, scale), __vspltw(color, 0), 1, 0);
            transform.yAxis.mV = __vrlimi(__vmulfp(rowY, scale), __vspltw(color, 1), 1, 0);
            transform.zAxis.mV = __vrlimi(__vmulfp(rowZ, scale), __vspltw(color, 2), 1, 0);
            const __vector4 alpha = __vmulfp(fadeOut, __vspltw(color, 3));
            transform.wAxis.mV = __vrlimi(particle.mPositionPlusRotVel.mV, alpha, 1, 0);
        }
    }

    // ARTIST 8228B078. The array ID is passed in r6 and unused.
    void BrnDebrisRenderer::RenderDebrisArray(f32 currentTime, const BrnDebrisArray* array,
        EDebrisArrayID, bool fullLifetime)
    {
        DebrisAssert(array != 0, "lpArray != NULL", CGS_ASSERT_LOCATION(kDebrisRendererSource, 524));
        if (!array->Buckets())
            return;

        const BrnDebrisArrayParams* const params = array->Params();
        DebrisAssert(params != 0, "lpParams != NULL", CGS_ASSERT_LOCATION(kDebrisRendererSource, 538));
        mpRenderer->SetShinyParams(0.0f, params->mfAmbientFactor, params->mfSpecularPower,
            params->mfSpecularIntensity);
        mpRenderer->SetTexture(const_cast<renderengine::Texture*>(array->Texture()), 0);

        const BrnVFXMeshCollection* const collection = array->MeshCollection();
        shadow::Device::SetState(collection->GetMeshHelper());
        shadow::Device::FlushVertexProgramState();
        const shadow::Device::DrawIndexedParameters draw = {
            D3DPT_TRIANGLELIST, 0, 0, collection->GetNumIndices()
        };

        const __vector4 time = SplatFloat(currentTime);
        const __vector4 inverseFadeIn = SplatFloat(1.0f / params->mfFadeInTime);
        const __vector4 fadeOutRate = SplatFloat(1.0f / krDebrisFadeOutDuration);
        const __vector4 radiansToCycles = SplatFloat(0.15915493667125702f);
        const __vector4 one = SplatFloat(1.0f);
        const __vector4 zero = __vspltisw(0);
        const Vector4 defaultAxis(0.0f, 1.0f, 0.0f, 0.0f);
        const Vector4 firstIndices = K_VECTOR4_INITIALINDICES;
        const __vector4 step = __vcfsx(__vspltisw(4), 0);
        const __vector4 lifetime = fullLifetime ? K_VECTOR4_DEBRIS_LIFETIMES.mV
            : __vmulfp(K_VECTOR4_DEBRIS_LIFETIMES.mV, K_VECTOR4_LIFETIME_60HZ_SCALE.mV);

        Matrix44 transforms[BrnGraphics::Im3dTexPlusLighting::KU_NUM_TRANSFORMS];
        for (const BrnDebrisArray::DebrisBucket* bucket = array->Buckets(); bucket;
             bucket = static_cast<const BrnDebrisArray::DebrisBucket*>(bucket->mpNextBucket))
        {
            DebrisAssert((reinterpret_cast<uintptr_t>(bucket) & 15u) == 0,
                "(((uint32_t)lpCurrentBucket) & 0xf) == 0", CGS_ASSERT_LOCATION(kDebrisRendererSource, 587));
            const u32 count = bucket->mu16NumberOfParticlesInBucket;
            const u32 capacity = BrnDebrisArray::DebrisBucket::KuMaxNumParticles;
            DebrisAssert(count <= capacity,
                "mu16NumberOfParticlesInBucket <= KuMaxNumParticles", CGS_ASSERT_LOCATION(kBucketSource, 152));
            DebrisAssert((reinterpret_cast<uintptr_t>(bucket->maParticleBirthTimes) & 15u) == 0,
                "( ( (uint32_t)maParticleBirthTimes ) & 15 ) == 0", CGS_ASSERT_LOCATION(kBucketSource, 123));
            DebrisAssert(count != 0, "luNumParticles != 0", CGS_ASSERT_LOCATION(kDebrisRendererSource, 598));

            const __vector4 countLimit = SplatFloat(static_cast<f32>(count));
            __vector4 indices = firstIndices.mV;
            u32 first = 0;
            do
            {
                __vector4 batchVisible = zero;
                for (u32 slot = 0; slot < BrnGraphics::Im3dTexPlusLighting::KU_NUM_TRANSFORMS; slot += 4)
                {
                    const __vector4 born = __lvx(bucket->maParticleBirthTimes + first, 0);
                    const __vector4 age = __vsubfp(time, born);
                    const __vector4 remaining = __vsubfp(lifetime, age);
                    const __vector4 bornMask = __vcmpgefp(age, zero);
                    const __vector4 expired = __vcmpgefp(age, lifetime);
                    const __vector4 beyondBucket = __vcmpgefp(indices, countLimit);
                    const __vector4 visible = __vandc(bornMask, __vor(expired, beyondBucket));
                    batchVisible = __vor(batchVisible, visible);
                    const __vector4 fadeIn = __vminfp(one, __vmulfp(age, inverseFadeIn));
                    const __vector4 fadeOut = __vminfp(one, __vmulfp(remaining, fadeOutRate));

                    for (u32 lane = 0; lane < 4; ++lane)
                        DebrisAssert(first + lane < capacity, "luParticle < KuMaxNumParticles", CGS_ASSERT_LOCATION(kBucketSource, 133));

                    const BrnDebris* const particle = bucket->maParticleData + first;
                    const __vector4 mask0 = __vspltw(visible, 0);
                    const __vector4 mask1 = __vspltw(visible, 1);
                    const __vector4 mask2 = __vspltw(visible, 2);
                    const __vector4 mask3 = __vspltw(visible, 3);
                    const __vector4 axis0 = __vsel(defaultAxis.mV, particle[0].mAxisPlusAngle.mV, mask0);
                    const __vector4 axis1 = __vsel(defaultAxis.mV, particle[1].mAxisPlusAngle.mV, mask1);
                    const __vector4 axis2 = __vsel(defaultAxis.mV, particle[2].mAxisPlusAngle.mV, mask2);
                    const __vector4 axis3 = __vsel(defaultAxis.mV, particle[3].mAxisPlusAngle.mV, mask3);

                    __vector4 firstAngles;
                    firstAngles.u[0] = firstAngles.u[1] = 0x00010203u;
                    firstAngles.u[2] = 0x0C0D0E0Fu;
                    firstAngles.u[3] = 0x1C1D1E1Fu;
                    __vector4 secondAngles;
                    secondAngles.u[0] = 0x0C0D0E0Fu;
                    secondAngles.u[1] = 0x1C1D1E1Fu;
                    secondAngles.u[2] = secondAngles.u[3] = 0x00010203u;
                    const __vector4 angles = __vsldoi(__vperm(axis0, axis1, firstAngles),
                        __vperm(axis2, axis3, secondAngles), 8);
                    const __vector4 sine = DebrisCosine(__vmaddfp(angles, radiansToCycles, SplatFloat(-0.25f)));
                    const __vector4 cosine = DebrisCosine(__vmulfp(angles, radiansToCycles));
                    SetDebrisTransform<0>(transforms[slot], particle[0], axis0,
                        sine, cosine, fadeIn, fadeOut, mask0);
                    SetDebrisTransform<1>(transforms[slot + 1], particle[1], axis1,
                        sine, cosine, fadeIn, fadeOut, mask1);
                    SetDebrisTransform<2>(transforms[slot + 2], particle[2], axis2,
                        sine, cosine, fadeIn, fadeOut, mask2);
                    SetDebrisTransform<3>(transforms[slot + 3], particle[3], axis3,
                        sine, cosine, fadeIn, fadeOut, mask3);

                    first += 4;
                    indices = __vaddfp(indices, step);
                }

                // ARTIST 8327F110 packs each lane's high mask byte into a word.
                __vector4 permute;
                permute.u[0] = permute.u[1] = permute.u[2] = permute.u[3] = 0x0004080Cu;
                const __vector4 packed = __vperm(batchVisible, batchVisible, permute);
                const __vector4 empty = __vcmpequw(packed, zero);
                unsigned int comparison;
                __vcmpeqfpR(__vnor(empty, empty), zero, &comparison);
                if (!XMComparisonAllTrue(comparison))
                {
                    mpRenderer->SetTransformArray(transforms);
                    shadow::Device::DrawIndexedMultipleStreams_Custom(draw);
                }
            } while (first < count);
        }
    }
}
}
