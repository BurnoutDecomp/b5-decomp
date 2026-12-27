#define CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnSkyDomeManager.cpp"
#include "GameSource/Graphics/BrnSkyDomeManager.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/indexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "BrnCommonTypes.h"                                          // Matrix44 / Vector3 / Vector3Plus / Vector4
#include "GameSource/Graphics/BrnShaderConstantsFrame.h"             // the per-frame sky/cloud constants
#include "GameSource/Graphics/ImmediateMode/BrnIm3d.h"               // BrnGraphics::Im3dSkyDome
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h" // shadow::Device
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"  // CgsResource::ResourceDescriptor
#include "rw/rwcore_structs.h"                                       // rw::IResourceAllocator, rw::Resource
#include "SDKs/EATech/include/rw/math/vpu/constants.h"               // GetVecFloat_Two
#include "rw/math/vpu/vector4_operation.h"                           // Vector4 * VecFloat
#include "rw/math/fpu/matrix33_operation.h"                          // Matrix33FromYRotationAngle, Mult
#include "rw/math/fpu/vector3_operation.h"                           // Dot / Magnitude (RaySphereDistance)

#include <cmath>   // sqrtf / fabsf / sinf / cosf

// =============================================================================================
// The draw path (added 2026-07-29).
//
//   BrnSkyDomeManager::Construct              -- PS3 DecFIGS @0x350588 (inlined on X360)
//   BrnSkyDomeManager::Release                -- PS3 DecFIGS @0x350D6C (inlined on X360)
//   BrnSkyDomeManager::Render                 -- X360 @0x82400238
//   BrnSkyDomeManager::RenderToEnvironmentMap -- X360 @0x82400580
//
// Render and RenderToEnvironmentMap are the same routine over different buffers: Render draws
// the dense main dome (22x45) with the frame's view-projection into the back buffer;
// RenderToEnvironmentMap draws the coarse cube dome (5x10) with the env-map face's
// view-projection. Every constant they push comes out of BrnShaderConstantsFrame; the two cloud
// textures are the caller's layer-0 density + lighting maps, and BOTH must be non-null or the
// whole draw is skipped (the X360's two leading null checks).
//
// Neither Construct nor Release survives as a standalone X360 symbol (the compiler inlined both
// into the renderer module), so their bodies come from the DecFIGS Internal PS3 build, where the
// same source line numbers are attested (BrnSkyDomeManager.cpp:35 / :93). Both are trivial and
// member-for-member identical across the two platforms.
// =============================================================================================

// The renderengine D3D device singleton the fast-path binders drive (X360 off_83271608), and the
// two Xenon D3DDevice_* thunks the sky draw binds through. Declared as the minimal extern surface,
// matching MeshHelper.cpp / ParticleRender.cpp / shadowingdevice.cpp.
struct IDirect3DDevice9;
extern IDirect3DDevice9* gpD3DDevice;

// BrnSkyDomeManager::Construct  (PS3 DecFIGS 0x350588; inlined on X360)
// Null the four buffer pointers and clear the two cached ray-sphere distances. The two
// DrawIndexedParameters blocks are deliberately left alone -- CreateGeometry fills them.
void BrnSkyDomeManager::Construct()
{
    mpMainVertexBuffer = 0;
    mpMainIndexBuffer  = 0;
    mpCubeVertexBuffer = 0;
    mpCubeIndexBuffer  = 0;
    mrHorizonDistance  = 0.0f;
    mrZenithDistance   = 0.0f;
}

// BrnSkyDomeManager::RaySphereDistance  X360 0x823FD468
// Given a unit ray direction from the origin and a sphere (centre, radius), return the signed
// distance along the ray at which it meets the sphere. The X360 build inlines the whole thing
// as scalar float math; the three lanes of each Vector3Template<float> are read directly at
// byte offsets +0/+4/+8 (mX/mY/mZ), matching the lfs 0/4/8 loads in the asm.
float BrnSkyDomeManager::RaySphereDistance(
    const rw::math::fpu::Vector3Template<float>& lDirection,
    const rw::math::fpu::Vector3Template<float>& lSphereCenter,
    float lSphereRadius) const
{
    CGS_ASSERT_AT(rw::math::fpu::IsSimilar(rw::math::fpu::Magnitude(lDirection), 1.0f, 0.001f),
               "RwMathFPU::IsSimilar( RwMathFPU::Magnitude( lDirection ), 1.0f, 0.001f )", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 52);

    const float lCenterDotDirection = rw::math::fpu::Dot(lSphereCenter, lDirection);
    const float lCenterDistanceSqr = rw::math::fpu::Dot(lSphereCenter, lSphereCenter);
    const float lRadiusSqr = lSphereRadius * lSphereRadius;
    const float MSqr = lCenterDistanceSqr - (lCenterDotDirection * lCenterDotDirection);
    const float Q = rw::math::fpu::Sqrt(lRadiusSqr - MSqr);

    if (lCenterDistanceSqr > lRadiusSqr)
    {
        return lCenterDotDirection - Q;
    }
    return Q + lCenterDotDirection;
}

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnSkyDomeManager::Prepare            @ 0x82408DF0
//   BrnSkyDomeManager::RaySphereDistance  @ 0x823FD468
//   BrnSkyDomeManager::CreateGeometry     @ 0x824076D8
//
// RaySphereDistance is fully inlined in the X360 image -- despite the assert string naming
// RwMathFPU::{Magnitude,IsSimilar}, the compiler emitted straight scalar float arithmetic
// (lfs/fmuls/fmadds/fsqrts/fabs), with no call to any rw::math::fpu helper. It is therefore
// reconstructed here store-for-store as plain scalar math; the two rodata constants are
// flt_82001C98 = 1.0f (target magnitude) and flt_82013F90 = 0.001f (similarity epsilon).

// BrnSkyDomeManager::Prepare  X360 0x82408DF0
// Allocate both sky-dome meshes: a high-density main dome (45 slices x 22 sectors) and a
// coarse cube-map dome (10 x 5). Always succeeds.
bool BrnSkyDomeManager::Prepare(
    BrnGraphics::Im3dSkyDome* lpRenderer,
    rw::IResourceAllocator* lpAlloc)
{
    CGS_ASSERT_AT(lpAlloc != NULL,
        "lpAlloc != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../Graphics/BrnSkyDomeManager.cpp", 68 /* ARTIST 0x82408E18 */);


    // X360 Prepare @0x82408E30/E54: li r9(liSliceCount)=22/5, r10(liSectorCount)=45/10 -- the
    // committed literals were slice<->sector swapped (yielded indexCount 2158 vs 2066 + wrong
    // sectorAngle 2pi/22 vs 2pi/45). Corrected to (sliceCount, sectorCount) = (22,45) and (5,10).
    CreateGeometry(lpRenderer, lpAlloc,
                   &mpMainVertexBuffer, &mpMainIndexBuffer, &mMainDrawParameters,
                   22, 45);
    CreateGeometry(lpRenderer, lpAlloc,
                   &mpCubeVertexBuffer, &mpCubeIndexBuffer, &mCubeDrawParameters,
                   5, 10);
    return true;
}

// BrnSkyDomeManager::Release  (PS3 DecFIGS 0x350D6C; inlined on X360)
// Asserts the allocator and reports success. The dome's vertex/index buffers are NOT released
// here -- the whole allocator block goes away with the renderer's resource arena.
bool BrnSkyDomeManager::Release(rw::IResourceAllocator* lpAlloc)
{
    CGS_ASSERT(lpAlloc != NULL, "lpAlloc != NULL");
    (void)lpAlloc;
    return true;
}

// BrnSkyDomeManager::CreateGeometry  X360 0x824076D8 (DWARF BrnSkyDomeManager.cpp:111)
// Allocate and fill one sky-dome mesh: a ring of liSectorCount vertices per elevation slice plus the apex, and one
// stitched triangle strip over them. rotY turns the slice's direction by one sector a vertex; every other slice starts
// half a sector further. Statements in the order of the PS3 line table.
void BrnSkyDomeManager::CreateGeometry(
    BrnGraphics::Im3dSkyDome* lpRenderer,
    rw::IResourceAllocator* lpAlloc,
    renderengine::VertexBuffer** lppVertexBuffer,
    renderengine::IndexBuffer** lppIndexBuffer,
    DrawIndexedParameters* lpDrawIndexedParams,
    int32_t liSliceCount,
    int32_t liSectorCount)
{
    rw::math::fpu::Matrix33Template<float> rotY;     // :114
    rw::math::fpu::Matrix33Template<float> rotYD;    // :115
    rw::math::fpu::Matrix33Template<float> rotYDH;   // :116

    rw::math::fpu::Vector3Template<float> lSkyCenter(0.0f, -99000.0f, 0.0f);   // :118, 0x82047BB4
    rw::math::fpu::Vector2Template<float> lSkyRadii;                          // :119, no code in either build

    rotY.SetIdentity();

    f32 lfDAng = 6.2831855f / static_cast<f32>(liSectorCount);     // :123, 0x82001C94
    rotYD = rw::math::fpu::Matrix33FromYRotationAngle<float>(lfDAng);          // :125
    rotYDH = rw::math::fpu::Matrix33FromYRotationAngle<float>(lfDAng * 0.5f);  // :126

    f32 lfF = 0.0f;                                                     // :128
    f32 lfFD = 1.0f / static_cast<f32>(liSliceCount);              // :129

    int32_t liVertex = 0;   // :131
    int32_t liPoly = 0;     // :132
    int32_t liInd = 0;      // :133
    int32_t liSector;       // :134
    int32_t liSlice;        // :135

    CGS_ASSERT_AT(lpAlloc, "lpAlloc", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 137);
    CGS_ASSERT_AT(lppVertexBuffer, "lppVertexBuffer", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 138);
    CGS_ASSERT_AT(lppIndexBuffer, "lppIndexBuffer", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 139);
    CGS_ASSERT_AT(lpDrawIndexedParams, "lpDrawIndexedParams", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 140);

    int32_t liVertexCount = liSliceCount * liSectorCount + 1;                                                          // :143
    int32_t liIndexCount = (liSliceCount - 1) * (2 * liSectorCount + 3) + 2 * liSectorCount + liSliceCount + 1;         // :144

    {
        renderengine::VertexBuffer::Parameters lVertexBufferParams;   // :148
        lVertexBufferParams.SetType(0);
        lVertexBufferParams.SetBufferSize(liVertexCount * sizeof(BrnGraphics::Im3dSkyDomeVertex));

        rw::ResourceDescriptor vbResDesc = renderengine::VertexBuffer::GetResourceDescriptor(lVertexBufferParams);   // :152
        rw::Resource vbResource = lpAlloc->Allocate(vbResDesc, 0);                                                    // :153
        CGS_ASSERT_AT(vbResource.GetMemoryResource(), "vbResource.GetMemoryResource()", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 154);

        *lppVertexBuffer = renderengine::VertexBuffer::Initialize(vbResource, lVertexBufferParams);   // :157
        CGS_ASSERT_AT(NULL != (*lppVertexBuffer), "NULL != (*lppVertexBuffer)", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 158);
    }

    lpDrawIndexedParams->SetBaseVertexIndex(0);

    renderengine::VertexBuffer::BatchIterator batchIterator;   // :167
    CGS_ASSERT_AT((*lppVertexBuffer)->Lock(renderengine::VertexBuffer::LOCK_WRITE, batchIterator),
                  "(*lppVertexBuffer)->Lock(renderengine::VertexBuffer::LOCK_WRITE, batchIterator)", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 168);
    BrnGraphics::Im3dSkyDomeVertex* lpaWriteVertex = static_cast<BrnGraphics::Im3dSkyDomeVertex*>(batchIterator.GetLockedBuffer());   // :169

    for (liSlice = 0; liSlice < liSliceCount; liSlice++)   // :171
    {
        f32 lfAng = lfF * lfF * 1.5707964f;          // :173, 0x82047B38
        f32 lfS = rw::math::fpu::Sin(lfAng), lfC = rw::math::fpu::Cos(lfAng);   // :174
        rw::math::fpu::Vector3Template<float> lNrm_(lfC, lfS, 0.0f);                  // :176

        for (liSector = 0; liSector < liSectorCount; liSector++)   // :180
        {
            rw::math::fpu::Vector3Template<float> lNrm = lNrm_ * rotY;                 // :182
            f32 lrDistance;                                                     // :183
            lrDistance = RaySphereDistance(lNrm, lSkyCenter, 100000.0f);               // :185, 0x820080E8

            lpaWriteVertex[liVertex].mDirection = lNrm;
            lpaWriteVertex[liVertex].mDistances.SetX(lrDistance);                      // :189
            lpaWriteVertex[liVertex].mDistances.SetY(sqrtf(lNrm.X() * lNrm.X() + lNrm.Z() * lNrm.Z()));   // :191

            liVertex++;                                                               // :194
            rotY = rotYD * rotY;                                                      // :196
        }

        lfF += lfFD;               // :199
        if ((liSlice % 2) == 0)    // :201
        {
            rotY = rotYDH;
        }
        else
        {
            rotY.SetIdentity();
        }
    }

    {
        rw::math::fpu::Vector3Template<float> lNrm;    // :208
        f32 lrDistance;                          // :209
        lNrm.Set(0.0f, 1.0f, 0.0f);
        lrDistance = RaySphereDistance(lNrm, lSkyCenter, 100000.0f);   // :213

        lpaWriteVertex[liVertex].mDirection = lNrm;                    // :216
        lpaWriteVertex[liVertex].mDistances.SetX(lrDistance);          // :217
        lpaWriteVertex[liVertex].mDistances.SetY(sqrtf(lNrm.X() * lNrm.X() + lNrm.Z() * lNrm.Z()));   // :219
        liVertex++;
    }

    CGS_ASSERT_AT(liVertex == liVertexCount, "liVertex == liVertexCount", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 224);

    (*lppVertexBuffer)->Unlock(batchIterator);   // :227

    mrHorizonDistance = RaySphereDistance(rw::math::fpu::Vector3Template<float>(1.0f, 0.0f, 0.0f), lSkyCenter, 100000.0f);   // :229
    mrZenithDistance = RaySphereDistance(rw::math::fpu::Vector3Template<float>(0.0f, 1.0f, 0.0f), lSkyCenter, 100000.0f);    // :230

    {
        renderengine::IndexBuffer::Parameters lIndexBufferParams;   // :234
        lIndexBufferParams.SetType(0);
        lIndexBufferParams.SetDepth(16);
        lIndexBufferParams.SetNumIndices(liIndexCount);

        rw::ResourceDescriptor ibResDesc = renderengine::IndexBuffer::GetResourceDescriptor(lIndexBufferParams);   // :240
        rw::Resource ibResource = lpAlloc->Allocate(ibResDesc, 0);                                                  // :241
        CGS_ASSERT_AT(ibResource.GetMemoryResource(), "ibResource.GetMemoryResource()", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 242);

        *lppIndexBuffer = renderengine::IndexBuffer::Initialize(ibResource, lIndexBufferParams);   // :244
        CGS_ASSERT_AT((*lppIndexBuffer), "(*lppIndexBuffer)", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 245);
    }

    lpDrawIndexedParams->SetStartIndex(0);
    lpDrawIndexedParams->SetIndexCount(liIndexCount);
    lpDrawIndexedParams->SetPrimitiveType(static_cast<renderengine::PrimitiveType>(6));

    int32_t itp = liVertex - 1;   // :253, the apex
    int32_t i00, i10;     // :254

    renderengine::IndexBuffer::Locked lLockedBuffer;   // :256
    CGS_ASSERT_AT((*lppIndexBuffer)->Lock(renderengine::IndexBuffer::LOCK_WRITE, lLockedBuffer),
                  "(*lppIndexBuffer)->Lock(renderengine::IndexBuffer::LOCK_WRITE, lLockedBuffer)", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 257);
    uint16_t* lpu16DestIndices = static_cast<uint16_t*>(lLockedBuffer.indices);   // :258

    for (liSlice = 0; liSlice < liSliceCount - 1; liSlice++)   // :260
    {
        i00 = liSlice * liSectorCount;           // :262
        i10 = (liSlice + 1) * liSectorCount;     // :263

        if (liSlice != 0)                        // :265
        {
            if ((liSlice % 2) == 0)              // :268
            {
                lpu16DestIndices[liInd++] = static_cast<uint16_t>(liSlice * liSectorCount);
            }
            else
            {
                lpu16DestIndices[liInd++] = static_cast<uint16_t>((liSlice + 1) * liSectorCount);
            }
        }

        for (liSector = 0; liSector < liSectorCount; liSector++)   // :279
        {
            if ((liSlice % 2) == 0)              // :281
            {
                lpu16DestIndices[liInd++] = static_cast<uint16_t>(i00);
                lpu16DestIndices[liInd++] = static_cast<uint16_t>(i10);
            }
            else
            {
                lpu16DestIndices[liInd++] = static_cast<uint16_t>(i10);
                lpu16DestIndices[liInd++] = static_cast<uint16_t>(i00);
            }

            i00++;   // :296
            i10++;   // :297
        }

        if ((liSlice % 2) == 0)                  // :304
        {
            lpu16DestIndices[liInd++] = static_cast<uint16_t>(liSlice * liSectorCount);   // :306
            lpu16DestIndices[liInd++] = static_cast<uint16_t>((liSlice + 1) * liSectorCount);   // :307
            lpu16DestIndices[liInd++] = static_cast<uint16_t>((liSlice + 1) * liSectorCount);   // :310
        }
        else
        {
            lpu16DestIndices[liInd++] = static_cast<uint16_t>((liSlice + 1) * liSectorCount);   // :314
            lpu16DestIndices[liInd++] = static_cast<uint16_t>(liSlice * liSectorCount);   // :315
            lpu16DestIndices[liInd++] = static_cast<uint16_t>(liSlice * liSectorCount);   // :318
        }
    }

    i00 = liSlice * liSectorCount;
    CGS_ASSERT_AT(liSlice != 0, "liSlice != 0", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 326);

    lpu16DestIndices[liInd++] = static_cast<uint16_t>(i00);   // :329
    lpu16DestIndices[liInd++] = static_cast<uint16_t>(i00);   // :330

    for (liSector = 1; liSector < liSectorCount; liSector++)   // :334
    {
        i00++;
        lpu16DestIndices[liInd++] = static_cast<uint16_t>(itp);            // :338
        lpu16DestIndices[liInd++] = static_cast<uint16_t>(i00);            // :339
    }

    i00 = liSlice * liSectorCount;
    lpu16DestIndices[liInd++] = static_cast<uint16_t>(itp);                       // :347
    lpu16DestIndices[liInd++] = static_cast<uint16_t>(i00);
    lpu16DestIndices[liInd++] = static_cast<uint16_t>(i00);

    CGS_ASSERT_AT(liInd == liIndexCount, "liInd == liIndexCount", CGS_ARTIST_UNITY_BRNSKYDOMEMANAGER_CPP_FILE, 353);
    (*lppIndexBuffer)->Unlock(lLockedBuffer);   // :354
}

// BrnSkyDomeManager::Render  X360 0x82400238
// Draw the main sky dome for one frame. The view height is replaced before the shader constant is packed: ARTIST stores
// -13.0 (0x820473B4) into the y lane at 0x8240034C, 0.0 in the environment-map twin (0x82400698); DWARF lists
// Vector3::SetY in both.
void BrnSkyDomeManager::Render(
    BrnGraphics::Im3dSkyDome* lpRenderer,
    const renderengine::Texture* lpLayer0Density,
    const renderengine::Texture* lpLayer0Lighting,
    const BrnShaderConstantsFrame* lpShaderConstants)
{
    if (lpLayer0Density && lpLayer0Lighting)
    {
        Matrix44 lViewProjectionMatrix = lpShaderConstants->GetViewProjectionMatrix();                              // DWARF :370
        Vector3 lViewPosition = lpShaderConstants->GetViewPosition();
        Vector3 lKeyLightDirection = lpShaderConstants->GetKeyLightDirection();
        Vector4 lSky_TopColourDrk = lpShaderConstants->GetTopColourDrk();
        Vector4 lSky_HorColourPow = lpShaderConstants->GetHorColourPow();
        Vector4 lSky_SunColourPow = lpShaderConstants->GetSunColourPow();
        Vector3 lSky_HorBleedSclPow = lpShaderConstants->GetHorBleedSclPow();
        Vector4 lCloudDarkColour0 = lpShaderConstants->GetCloudDarkColour0();
        Vector4 lCloudLiteColour0 = lpShaderConstants->GetCloudLiteColour0();
        Vector4 lCloudTextureScaleAndOffsets0 = lpShaderConstants->GetCloudTextureScaleAndOffsets0();
        Vector4 lCloudLayerDensity = lpShaderConstants->GetCloudLayerDensity();
        Vector4 lCloudLayerInvFeather = lpShaderConstants->GetCloudLayerInvFeather();
        Vector4 lCloudLayerOpacity = lpShaderConstants->GetCloudLayerOpacity();
        Vector4 lFogScattering = lpShaderConstants->GetFogScattering();
        f32 lfCloudDistanceCurve = lpShaderConstants->GetCloudDistanceCurve();
        Vector4 lCloudDomeRanges(mrZenithDistance, 1.0f / (mrHorizonDistance - mrZenithDistance),
            lfCloudDistanceCurve, 0.0f);
        Matrix44 lWorldTransform;
        lWorldTransform.SetIdentity();
        lViewPosition.SetY(-13.0f);
        VecFloat lSkyScale(9500.0f);   // 0x820473B0
        Vector3Plus lViewPositionAndSkyScale(lViewPosition.GetX(), lViewPosition.GetY(), lViewPosition.GetZ(), lSkyScale);

        lpRenderer->BeginRendering();
        D3DDevice_SetStreamSource(gpD3DDevice, 0, mpMainVertexBuffer, 0, 0, 1);
        D3DDevice_SetStreamSource(gpD3DDevice, 0, mpMainVertexBuffer, 0,
            static_cast<const renderengine::VertexDescriptorData*>(lpRenderer->GetVertexDescriptorData())->GetElementStrides()[0], 1);
        D3DDevice_SetIndices(gpD3DDevice, mpMainIndexBuffer);
        shadow::Device::SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_NoBlendNoAlphaTest);
        shadow::Device::SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
        shadow::Device::SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOnWriteOff);
        lpRenderer->SetTransform(lWorldTransform, lViewProjectionMatrix);
        lpRenderer->SetConstants(lViewPositionAndSkyScale, lKeyLightDirection,
            lSky_TopColourDrk, lSky_HorColourPow, lSky_SunColourPow, lSky_HorBleedSclPow,
            lpLayer0Density, lpLayer0Lighting, lFogScattering,
            lCloudDarkColour0 * rw::math::vpu::GetVecFloat_Two(), lCloudLiteColour0 * rw::math::vpu::GetVecFloat_Two(),
            lCloudDomeRanges, lCloudTextureScaleAndOffsets0,
            lCloudLayerDensity, lCloudLayerInvFeather, lCloudLayerOpacity);
        shadow::Device::FlushVertexProgramState();
        D3DDevice_DrawIndexedVertices(gpD3DDevice, static_cast<D3DPRIMITIVETYPE>(mMainDrawParameters.GetPrimitiveType()),
            mMainDrawParameters.GetBaseVertexIndex(), mMainDrawParameters.GetStartIndex(), mMainDrawParameters.GetIndexCount());
        lpRenderer->EndRendering();
        shadow::Device::ResetShadowing();
    }
}

// BrnSkyDomeManager::RenderToEnvironmentMap  X360 0x82400580
// Draw the coarse sky dome into one face of the environment map. Identical to Render except for
// the face's view-projection / view position, the CUBE buffers + draw parameters, and the env-map
// depth/stencil state.
void BrnSkyDomeManager::RenderToEnvironmentMap(
    BrnGraphics::EEnvironmentMapFace leFace,
    BrnGraphics::Im3dSkyDome* lpRenderer,
    const renderengine::Texture* lpLayer0Density,
    const renderengine::Texture* lpLayer0Lighting,
    const BrnShaderConstantsFrame* lpShaderConstants)
{
    if (lpLayer0Density && lpLayer0Lighting)
    {
        Matrix44 lViewProjectionMatrix = lpShaderConstants->GetEnvMapViewProjectionMatrix(leFace);                              // DWARF :462
        Vector3 lViewPosition = lpShaderConstants->GetEnvMapViewPosition();
        Vector3 lKeyLightDirection = lpShaderConstants->GetKeyLightDirection();
        Vector4 lSky_TopColourDrk = lpShaderConstants->GetTopColourDrk();
        Vector4 lSky_HorColourPow = lpShaderConstants->GetHorColourPow();
        Vector4 lSky_SunColourPow = lpShaderConstants->GetSunColourPow();
        Vector3 lSky_HorBleedSclPow = lpShaderConstants->GetHorBleedSclPow();
        Vector4 lCloudDarkColour0 = lpShaderConstants->GetCloudDarkColour0();
        Vector4 lCloudLiteColour0 = lpShaderConstants->GetCloudLiteColour0();
        Vector4 lCloudTextureScaleAndOffsets0 = lpShaderConstants->GetCloudTextureScaleAndOffsets0();
        Vector4 lCloudLayerDensity = lpShaderConstants->GetCloudLayerDensity();
        Vector4 lCloudLayerInvFeather = lpShaderConstants->GetCloudLayerInvFeather();
        Vector4 lCloudLayerOpacity = lpShaderConstants->GetCloudLayerOpacity();
        Vector4 lFogScattering = lpShaderConstants->GetFogScattering();
        f32 lfCloudDistanceCurve = lpShaderConstants->GetCloudDistanceCurve();
        Vector4 lCloudDomeRanges(mrZenithDistance, 1.0f / (mrHorizonDistance - mrZenithDistance),
            lfCloudDistanceCurve, 0.0f);
        Matrix44 lWorldTransform;
        lWorldTransform.SetIdentity();
        lViewPosition.SetY(0.0f);
        VecFloat lSkyScale(9500.0f);   // 0x820473B0
        Vector3Plus lViewPositionAndSkyScale(lViewPosition.GetX(), lViewPosition.GetY(), lViewPosition.GetZ(), lSkyScale);

        lpRenderer->BeginRendering();
        D3DDevice_SetStreamSource(gpD3DDevice, 0, mpCubeVertexBuffer, 0, 0, 1);
        D3DDevice_SetStreamSource(gpD3DDevice, 0, mpCubeVertexBuffer, 0,
            static_cast<const renderengine::VertexDescriptorData*>(lpRenderer->GetVertexDescriptorData())->GetElementStrides()[0], 1);
        D3DDevice_SetIndices(gpD3DDevice, mpCubeIndexBuffer);
        shadow::Device::SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_NoBlendNoAlphaTest);
        shadow::Device::SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
        shadow::Device::SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferGreaterEqWriteOff);
        lpRenderer->SetTransform(lWorldTransform, lViewProjectionMatrix);
        lpRenderer->SetConstants(lViewPositionAndSkyScale, lKeyLightDirection,
            lSky_TopColourDrk, lSky_HorColourPow, lSky_SunColourPow, lSky_HorBleedSclPow,
            lpLayer0Density, lpLayer0Lighting, lFogScattering,
            lCloudDarkColour0 * rw::math::vpu::GetVecFloat_Two(), lCloudLiteColour0 * rw::math::vpu::GetVecFloat_Two(),
            lCloudDomeRanges, lCloudTextureScaleAndOffsets0,
            lCloudLayerDensity, lCloudLayerInvFeather, lCloudLayerOpacity);
        shadow::Device::FlushVertexProgramState();
        D3DDevice_DrawIndexedVertices(gpD3DDevice, static_cast<D3DPRIMITIVETYPE>(mCubeDrawParameters.GetPrimitiveType()),
            mCubeDrawParameters.GetBaseVertexIndex(), mCubeDrawParameters.GetStartIndex(), mCubeDrawParameters.GetIndexCount());
        lpRenderer->EndRendering();
        shadow::Device::ResetShadowing();
    }
}
