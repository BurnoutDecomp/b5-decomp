#include "SDKs/EATech/include/rw/math/vpu/matrix44.h"
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"   // Select / CompLessThan / operator!=
#include "GameShared/GameClasses/Graphics/Dispatch/CgsOcclusionCullManager.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/indexbuffer.h"
#include "SDKs/EATech/include/cmn/renderengine/vertexiterator.h"   // StrideVertexIterator
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "rw/math/vpu/vector4_operation.h"            // Splat / lane-wise * and +
#include "rw/rwcore_structs.h"                        // IResourceAllocator / Resource

#include <cmath>                                     // std::fabs (the sign-mask clear)
#include <cstring>                                   // std::memcpy
#include <cstdlib>
#include <cstdio>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

// CgsOcclusionCullManager.cpp - the hardware-occlusion-query manager's query
// bracket, conditional-render path, and trivial-accept handling.
//
//   BeginQueries                      @ 0x827F25F0
//   EndQueries                        @ 0x827EDF50
//   BeginMeshConditionalRender         @ 0x827E8F18
//   EndMeshConditionalRender           @ 0x827E9020
//   TrivialAcceptOccludeeBoundingBox   @ 0x827E9130
//   RenderOccludeeBoundingBox
//
// Reconstructed from the BURNOUT_X360_ARTIST.XEX disassembly (authoritative for the
// member offsets / store widths). The OcclusionCullManager layout lives in the
// owning header CgsOcclusionCullManager.h. The predicated-draw device calls are the
// Xenon D3D extensions declared in CgsXboxConditionalRenderShims.h (platform
// externals; not reconstructed here).
//
// The query id is read as a u16 from maQueryIds (the asm uses lhzx). Begin compares
// the SIGN-EXTENDED value against -1 (extsh + cmpwi -1); End compares the raw u16
// against 0xFFFF (cmplwi 0xFFFF). Both pick out the same 0xFFFF "trivially
// accepted / no query" sentinel; the widths are reproduced exactly.

#define CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\dispatch\\./CgsOcclusionCullManager.h"

#define CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/CgsOcclusionCullManager.cpp"

namespace CgsGraphics
{
    CGS_STATIC_ASSERT((sizeof(Matrix44) == 0x40),
                  "ARTIST Construct allocates one 64-byte Matrix44 per query slot");

    // CgsGraphics::OcclusionCullManager::Construct @ 0x827F1E00.
    // The vertex/index resources and query-list allocations all use lpAllocator. ARTIST's
    // 0x2000-entry caller requests 0x80000 bytes (512 KiB) for the matrix array; the PC renderer's
    // deferred caller reserves that exact table in sWorldDispatchAllocator before Construct.
    void OcclusionCullManager::Construct(Im3dUntex* lpOccludeeIm3d,
                                         Im3dZOnly* lpOccludeeIm3dZOnly,
                                         rw::IResourceAllocator* lpAllocator,
                                         u32 luQueryListSize)
    {
        // DecFIGS CgsOcclusionCullManager.cpp:62 (PS3 lines :64..:267).
        mpOccludeeIm3d = lpOccludeeIm3d;
        mpOccludeeIm3dZOnly = static_cast<ImRenderer<PositionOnlyVertex>*>(lpOccludeeIm3dZOnly);
        mNearClipOffset.SetZero();
        miOccludeeIndex = 0;
        meOcclusionMode = OCCLUSIONMODE_NONE;

        mbShowOccludeeBBs = false;
        mbDisplayStats = false;
        mbRenderingMesh = false;
        mbOcclusionEnabled = false;
        mbOcclusionCheapShader = true;
        mbDetectNearClipIntersections = true;
        mbOccludeesDoubleSided = false;
        mbImmediateMode = false;
        mbConditionalRendering = true;

        s32 liCount;
        for (liCount = 0; 8 > liCount; ++liCount)
        {
            maCubeVertices[liCount].mv4Colour = renderengine::RGBA8(rw::RGBA(255, static_cast<u8>(liCount * 8), 0, 255));
        }

        // The corners reach a little past the unit box: 1.001 is 0x820D183C, -1.001 is 0x820D6E80.
        maCubeVertices[0].mv3Pos = Vector3(-1.001f, 1.001f, -1.001f);
        maCubeVertices[1].mv3Pos = Vector3(1.001f, 1.001f, -1.001f);
        maCubeVertices[2].mv3Pos = Vector3(1.001f, -1.001f, -1.001f);
        maCubeVertices[3].mv3Pos = Vector3(-1.001f, -1.001f, -1.001f);
        maCubeVertices[4].mv3Pos = Vector3(-1.001f, -1.001f, 1.001f);
        maCubeVertices[5].mv3Pos = Vector3(1.001f, -1.001f, 1.001f);
        maCubeVertices[6].mv3Pos = Vector3(1.001f, 1.001f, 1.001f);
        maCubeVertices[7].mv3Pos = Vector3(-1.001f, 1.001f, 1.001f);

        mau16CubeIndices[0] = 0;
        mau16CubeIndices[1] = 1;
        mau16CubeIndices[2] = 2;
        mau16CubeIndices[3] = 3;

        mau16CubeIndices[4] = 4;
        mau16CubeIndices[5] = 5;
        mau16CubeIndices[6] = 6;
        mau16CubeIndices[7] = 7;

        mau16CubeIndices[8] = 3;
        mau16CubeIndices[9] = 4;
        mau16CubeIndices[10] = 7;
        mau16CubeIndices[11] = 0;

        mau16CubeIndices[12] = 1;
        mau16CubeIndices[13] = 6;
        mau16CubeIndices[14] = 5;
        mau16CubeIndices[15] = 2;

        mau16CubeIndices[16] = 2;
        mau16CubeIndices[17] = 5;
        mau16CubeIndices[18] = 4;
        mau16CubeIndices[19] = 3;

        mau16CubeIndices[20] = 0;
        mau16CubeIndices[21] = 7;
        mau16CubeIndices[22] = 6;
        mau16CubeIndices[23] = 1;

        for (liCount = 0; 8 > liCount; ++liCount)
        {
            maCubeVerticesZOnly[liCount].mv3Pos = maCubeVertices[liCount].mv3Pos;
        }

        mAlwaysPassMatrix.xAxis = Vector4(0.02f, 0.0f, 0.0f, 0.0f);
        mAlwaysPassMatrix.yAxis = Vector4(0.0f, 0.02f, 0.0f, 0.0f);
        mAlwaysPassMatrix.zAxis = Vector4(0.0f, 0.0f, 0.02f, 0.0f);
        mAlwaysPassMatrix.wAxis = Vector4(0.0f, 0.0f, 0.0f, 1.0f);
        mAlwaysFailMatrix.xAxis = Vector4(-10.0f, 0.0f, 0.0f, 0.0f);
        mAlwaysFailMatrix.yAxis = Vector4(0.0f, 0.05f, 0.0f, 0.0f);
        mAlwaysFailMatrix.zAxis = Vector4(0.0f, 0.0f, 0.05f, 0.0f);
        mAlwaysFailMatrix.wAxis = Vector4(0.0f, 0.0f, 0.0f, 1.0f);

        mpVertexDescriptor = lpOccludeeIm3dZOnly->mpVertexDescriptor;

        {
            renderengine::VertexBuffer::Parameters lVertexBufferParams;
            lVertexBufferParams.SetType(0);
            lVertexBufferParams.SetBufferSize(sizeof(maCubeVerticesZOnly));
            rw::ResourceDescriptor vbResDesc = renderengine::VertexBuffer::GetResourceDescriptor(lVertexBufferParams);
            rw::Resource vbResource = lpAllocator->Allocate(vbResDesc, 0);
            CGS_ASSERT_AT(vbResource.m_baseResources[0],
                       "couldn't allocate memory for vertex descriptor", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 173);

            mpVertexBuffer = renderengine::VertexBuffer::Initialize(vbResource, lVertexBufferParams);
            CGS_ASSERT_AT(mpVertexBuffer, "couldn't create a mpVertexBuffer", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 180);

            renderengine::VertexBuffer::BatchIterator batchIterator;
            if (!mpVertexBuffer->Lock(renderengine::VertexBuffer::LOCK_WRITE, batchIterator))
            {
                // The Xenon Lock is inline and always succeeds, so ARTIST holds neither the test nor the message (DecFIGS).
                CGS_FAIL_AT("couldn't lock a batch iterator", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 186);
            }

            u32 batchSize = 8;
            (void)batchSize;
            renderengine::StrideVertexIterator lStrideVertexIterator(*mpVertexDescriptor);
            lStrideVertexIterator.RestartAtElementOffset(batchIterator, 0);
            for (liCount = 0; 8 > liCount; ++liCount)
            {
                void* lpWritePos = lStrideVertexIterator.GetBuffer();
                std::memcpy(lpWritePos, &maCubeVerticesZOnly[liCount], sizeof(PositionOnlyVertex));
                lStrideVertexIterator.Increment();
            }
            mpVertexBuffer->Unlock(batchIterator);
        }

        {
            renderengine::IndexBuffer::Parameters lIndexBufferParams;
            lIndexBufferParams.type = 0;
            lIndexBufferParams.numIndices = 24;
            lIndexBufferParams.depth = 16;
            rw::ResourceDescriptor ibResDesc = renderengine::IndexBuffer::GetResourceDescriptor(lIndexBufferParams);
            rw::Resource ibResource = lpAllocator->Allocate(ibResDesc, 0);
            CGS_ASSERT_AT(ibResource.m_baseResources[0],
                       "couldn't allocate memory for index buffer", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 216);

            mpIndexBuffer = renderengine::IndexBuffer::Initialize(ibResource, lIndexBufferParams);
            CGS_ASSERT_AT(mpIndexBuffer, "couldn't create mpIndexBuffer", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 223);

            renderengine::IndexBuffer::Locked lLockedBuffer;
            CGS_ASSERT_AT(mpIndexBuffer->Lock(renderengine::IndexBuffer::LOCK_WRITE, lLockedBuffer), "couldn't lock mpIndexBuffer",
                       CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 229);

            u16* lpu16DestIndices = static_cast<u16*>(lLockedBuffer.indices);
            for (liCount = 0; liCount < 24; ++liCount)
            {
                *lpu16DestIndices++ = mau16CubeIndices[liCount];
            }
            mpIndexBuffer->Unlock(lLockedBuffer);
        }

        mDrawParameters.SetPrimitiveType(static_cast<renderengine::PrimitiveType>(13));
        mDrawParameters.SetBaseVertexIndex(0u);
        mDrawParameters.SetStartIndex(0u);
        mDrawParameters.SetIndexCount(24u);

        mpQueryList = static_cast<OcclusionQueryList*>(
            lpAllocator->AllocateMemoryResource(sizeof(OcclusionQueryList), 128, 0));
        mpQueryList->muSize = luQueryListSize;
        mpQueryList->mpBoxToClipMatrices = 0;
        mpQueryList->mpuTrivialAcceptBits = 0;
        mpQueryList->muNumQueries = 0;
        if (luQueryListSize != 0)
        {
            mpQueryList->mpBoxToClipMatrices = static_cast<Matrix44*>(
                lpAllocator->AllocateMemoryResource(luQueryListSize * sizeof(Matrix44), 128, 0));
            mpQueryList->mpuTrivialAcceptBits = static_cast<u32*>(
                lpAllocator->AllocateMemoryResource((luQueryListSize / 32 + 1) * sizeof(u32), 128, 0));
        }

        CGS_ASSERT_AT((reinterpret_cast<usize>(mpQueryList) & 0x7Fu) == 0u,
                   "((uint32_t)mpQueryList) % 128 == 0", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 264);
        CGS_ASSERT_AT((reinterpret_cast<usize>(mpQueryList->mpBoxToClipMatrices) & 0x7Fu) == 0u,
                   "((uint32_t)mpQueryList->mpBoxToClipMatrices) % 128 == 0", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 265);
        CGS_ASSERT_AT((reinterpret_cast<usize>(mpQueryList->mpuTrivialAcceptBits) & 0x7Fu) == 0u,
                   "((uint32_t)mpQueryList->mpuTrivialAcceptBits ) % 128 == 0", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 266);
    }

    // CgsGraphics::OcclusionCullManager::BeginQueries @ 0x827F25F0.
    void OcclusionCullManager::BeginQueries()
    {
        CGS_ASSERT_AT(meOcclusionMode == OCCLUSIONMODE_NONE,
                   "meOcclusionMode == OCCLUSIONMODE_NONE", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 282);
        CGS_ASSERT_AT(mbOcclusionEnabled, "mbOcclusionEnabled", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 283);

        miNextQueryIndex = 0;
        miOccludeeIndex = 0;
        meOcclusionMode = OCCLUSIONMODE_QUERY;

        if (mbImmediateMode)
        {
            if (mbOcclusionCheapShader)
                mpOccludeeIm3dZOnly->BeginRendering();
            else
                mpOccludeeIm3d->BeginRendering();
            return;
        }

        mpOccludeeIm3dZOnly->BeginRendering();
        shadow::Device::SetVertexDescriptor(
            reinterpret_cast<const renderengine::VertexDescriptorData*>(mpVertexDescriptor));
        shadow::Device::FlushVertexProgramState();
        gpD3DDevice->SetStreamSource(0u, mpVertexBuffer, 0u, 0u);
        D3DDevice_SetIndices(gpD3DDevice, mpIndexBuffer);
    }

    // CgsGraphics::OcclusionCullManager::EndQueries @ 0x827EDF50.
    void OcclusionCullManager::EndQueries()
    {
        CGS_ASSERT_AT(meOcclusionMode == OCCLUSIONMODE_QUERY,
            "meOcclusionMode == OCCLUSIONMODE_QUERY",
                CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 371 /* ARTIST 0x827EDF84 */);

        CGS_ASSERT_AT(mbOcclusionEnabled,
            "mbOcclusionEnabled", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 372 /* ARTIST 0x827EDFAC */);

        meOcclusionMode = OCCLUSIONMODE_NONE;
        if (mbImmediateMode && !mbOcclusionCheapShader)
            mpOccludeeIm3d->EndRendering();
        else
            mpOccludeeIm3dZOnly->EndRendering();
        shadow::Device::ResetShadowing();
    }

    // X360 0x827E91A8. When conditional rendering is enabled, the render mode
    // brackets the subsequent mesh walk; both indices restart for each bracket.
    void OcclusionCullManager::BeginConditionalRender()
    {
        CGS_ASSERT_AT(meOcclusionMode == OCCLUSIONMODE_NONE,
            "meOcclusionMode == OCCLUSIONMODE_NONE",
                CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 440 /* ARTIST 0x827E91DC */);

        CGS_ASSERT_AT(mbOcclusionEnabled,
            "mbOcclusionEnabled", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 441 /* ARTIST 0x827E9204 */);

        if (mbConditionalRendering)
            meOcclusionMode = OCCLUSIONMODE_RENDER;
        miNextQueryIndex = 0;
        miOccludeeIndex = 0;
    }

    // X360 0x827E9250. The console always resets the shadow cache after ending
    // the bracket, including when conditional rendering was disabled.
    void OcclusionCullManager::EndConditionalRender()
    {
        CGS_ASSERT_AT(meOcclusionMode == OCCLUSIONMODE_RENDER || !mbConditionalRendering,
            "meOcclusionMode == OCCLUSIONMODE_RENDER || !mbConditionalRendering",
                CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 463 /* ARTIST 0x827E9290 */);

        CGS_ASSERT_AT(mbOcclusionEnabled,
            "mbOcclusionEnabled", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 464 /* ARTIST 0x827E92B8 */);

        meOcclusionMode = OCCLUSIONMODE_NONE;
        shadow::Device::ResetShadowing();
    }

    void OcclusionCullManager::BeginMeshConditionalRender()
    {
        CGS_ASSERT_AT(meOcclusionMode == OCCLUSIONMODE_RENDER,
            "meOcclusionMode == OCCLUSIONMODE_RENDER", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE, 282 /* ARTIST 0x827E8F4C */);

        CGS_ASSERT_AT(mbOcclusionEnabled,
            "mbOcclusionEnabled", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE, 283 /* ARTIST 0x827E8F74 */);
        CGS_ASSERT_AT(!mbRenderingMesh,
            "!mbRenderingMesh", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE, 286 /* ARTIST 0x827E8F9C */);

        mbRenderingMesh = 1;
        CGS_ASSERT_AT(miOccludeeIndex < KI_MAX_NUM_QUERIES,
            "miOccludeeIndex < KI_MAX_NUM_QUERIES", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE, 291 /* ARTIST 0x827E8FCC */);


        const s16 li16QueryId = static_cast<s16>(maQueryIds[miOccludeeIndex]);
        if (li16QueryId != -1)
        {
            ::D3DDevice_BeginConditionalRendering(gpD3DDevice, static_cast<u32>(li16QueryId));
        }
    }

    void OcclusionCullManager::EndMeshConditionalRender()
    {
        CGS_ASSERT_AT(meOcclusionMode == OCCLUSIONMODE_RENDER,
            "meOcclusionMode == OCCLUSIONMODE_RENDER", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE, 328 /* ARTIST 0x827E9054 */);

        CGS_ASSERT_AT(mbOcclusionEnabled,
            "mbOcclusionEnabled", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE, 329 /* ARTIST 0x827E907C */);
        CGS_ASSERT_AT(mbRenderingMesh,
            "mbRenderingMesh", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE, 332 /* ARTIST 0x827E90A4 */);

        mbRenderingMesh = 0;
        CGS_ASSERT_AT(miOccludeeIndex < KI_MAX_NUM_QUERIES,
            "miOccludeeIndex < KI_MAX_NUM_QUERIES", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE, 337 /* ARTIST 0x827E90D4 */);


        if (maQueryIds[miOccludeeIndex] != 0xFFFF)
        {
            ::D3DDevice_EndConditionalRendering(gpD3DDevice);
        }
        ++miOccludeeIndex;
    }

    void OcclusionCullManager::TrivialAcceptOccludeeBoundingBox()
    {
        CGS_ASSERT_AT(miOccludeeIndex < KI_MAX_NUM_QUERIES,
            "miOccludeeIndex < KI_MAX_NUM_QUERIES", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE, 377 /* ARTIST 0x827E9158 */);


        maQueryIds[miOccludeeIndex] = static_cast<u16>(0xFFFF);
        ++miOccludeeIndex;
    }

    // Called by DrawRenderableMesh::InterpretOcclusionQuery with the mesh's world-view-
    // projection and its decoded box matrix (rows: the three scaled half-axes, then the
    // centre). The box goes to clip space as lOccludeeBoxMatrix * WVP. If the clip-space
    // centre, pulled back by mNearClipOffset, still lies in front of the near plane by more
    // than the box's projected half-extent (z + w measured per row), the box is drawn
    // inside a GPU survey and the survey id is recorded for the occludee; otherwise the box
    // crosses the near plane and the occludee is recorded as always-visible (0xFFFF).
    void OcclusionCullManager::RenderOccludeeBoundingBox(const rw::math::vpu::Matrix44* lpWorldViewProjection,
                                                         const Matrix44& lBoxMatrix)
    {
        CGS_ASSERT_AT(lpWorldViewProjection, "lpWorldViewProjection", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 488);
        CGS_ASSERT_AT(meOcclusionMode == OCCLUSIONMODE_QUERY, "meOcclusionMode == OCCLUSIONMODE_QUERY", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 489);
        CGS_ASSERT_AT(mbOcclusionEnabled, "mbOcclusionEnabled", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 490);
        CGS_ASSERT_AT(miOccludeeIndex < KI_MAX_NUM_QUERIES, "miOccludeeIndex < KI_MAX_NUM_QUERIES", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 491);
        CGS_ASSERT_AT(miNextQueryIndex <= KI_MAX_QUERY_INDEX && miNextQueryIndex >= KI_BASE_QUERY_INDEX,
                   "miNextQueryIndex <= KI_MAX_QUERY_INDEX && miNextQueryIndex >= KI_BASE_QUERY_INDEX", CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE, 492);

        // DecFIGS CgsOcclusionCullManager.cpp:500..:538.
        rw::math::vpu::Matrix44 lBoxToClip = lBoxMatrix * *lpWorldViewProjection;
        {
            const rw::math::vpu::Vector4 I = lBoxToClip.GetRow(0);
            const rw::math::vpu::Vector4 J = lBoxToClip.GetRow(1);
            const rw::math::vpu::Vector4 K = lBoxToClip.GetRow(2);
            const rw::math::vpu::Vector4 T = lBoxToClip.GetRow(3) - mNearClipOffset;

            const rw::math::vpu::VecFloat lOffsetForMaximum =
                rw::math::vpu::Abs(I.GetZ() + I.GetW()) + rw::math::vpu::Abs(J.GetZ() + J.GetW()) + rw::math::vpu::Abs(K.GetZ() + K.GetW());
            const rw::math::vpu::MaskScalar lvIsOutsideNegative =
                rw::math::vpu::CompLessThan(T.GetZ() + T.GetW(), lOffsetForMaximum);
            const rw::math::vpu::Vector4 lvNewResult =
                rw::math::vpu::Select(lvIsOutsideNegative, rw::math::vpu::GetVector4_One(), rw::math::vpu::GetVector4_Zero());
            if (lvNewResult != rw::math::vpu::GetVector4_Zero())
            {
                maQueryIds[miOccludeeIndex] = static_cast<u16>(0xFFFF);
                ++miOccludeeIndex;
                return;
            }
        }

        static_cast<Im3dZOnly*>(mpOccludeeIm3dZOnly)->SetTransform(lBoxToClip);

        const s32 liQueryIndex = miNextQueryIndex;
        maQueryIds[miOccludeeIndex] = static_cast<u16>(liQueryIndex);
        ::D3DDevice_BeginConditionalSurvey(gpD3DDevice, static_cast<u32>(liQueryIndex), 1u);
        D3DDevice_DrawIndexedVertices(gpD3DDevice,
                                      static_cast<D3DPRIMITIVETYPE>(mDrawParameters.GetPrimitiveType()),
                                      mDrawParameters.GetBaseVertexIndex(),
                                      mDrawParameters.GetStartIndex(),
                                      mDrawParameters.GetIndexCount());
        ::D3DDevice_EndConditionalSurvey(gpD3DDevice, 0u);

        ++miNextQueryIndex;
        ++miOccludeeIndex;
    }
}

#undef CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_FILE
#undef CGS_ARTIST_CGSOCCLUSIONCULLMANAGER_SOURCE
