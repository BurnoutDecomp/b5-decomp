#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (0x82CD2C8C, between CgsDebugManager.cpp's and CgsAssertManager.cpp's mutex)

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "rw/core/debug/DebugCriticalSection.h"
#include "rw/math/fpu/scalar_operation.h"
#include "rw/math/vpu/matrix44_operation.h"          // TransformPoint(Vector3, Matrix44) (DrawText)
#include "rw/math/vpu/matrix44affine_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"
#include "rw/rwcore_structs.h"
#if defined(_XBOX)
#include <xtl.h>
#include <xboxmath.h>   // XMVectorSinCos, inlined in DrawAngleRad / DrawCircle / DrawCylinder / DrawCapsule
#include <d3d9.h>
#endif

#include <cmath>
#include <cstring>

#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Render/CgsDebug3DImmediateRender.cpp"

// CgsDev::Debug3DImmediateRender records world-space debug primitives into the
// original Im3d command bank. BrnRendererModule dispatches that bank after world
// immediate mode, before scene resolve; the producer never calls the GPU directly.

namespace
{
    rw::math::vpu::Vector2 Make2(f32 x, f32 y, f32 z, f32 w)
    {
        const rw::math::vpu::VectorIntrinsic raw = {x, y, z, w};
        rw::math::vpu::Vector2 value;
        value.mV = raw;
        return value;
    }
}

namespace CgsDev
{
    // DecFIGS CgsDebug3DImmediateRender.cpp:88-94 and the ARTIST block at 0x83018EF8.
    namespace DebugRenderStates
    {
        static bool gbCreated;
        renderengine::BlendState* gpBlendState;
        renderengine::DepthStencilState* gpDepthStencilState3D;
        renderengine::DepthStencilState* gpDepthStencilState2D;
        renderengine::RasterizerState* gpRasteriserState;
    }

    // DWARF CgsDebug3DImmediateRender.h:194 / :195, read by DrawArrow and DrawSolidArrow (0x820DC2D0, 0x82001DA0).
    const f32 Debug3DImmediateRender::KF_ARROWHEAD_SIZE_RATIO = 0.2f;
    const f32 Debug3DImmediateRender::KF_ARROWHEAD_MAX_SIZE = 0.5f;

    void Debug3DImmediateRender::Construct(rw::IResourceAllocator* lpAllocator,
                                           f32 lfVirtualScreenWidth, f32 lfVirtualScreenHeight)
    {
        // ARTIST 0x8281A488 stores neither the modes, the matrix, the camera nor the primitive type (Begin
        // sets them); the font handle is copied from the null handle (0x830356F4), the vector font is constructed
        // inline, CreateDebugRenderStates runs out of line, and KF_POINTBOXRADIUS is 0.01f (0x820DC2CC, DWARF call list
        // Vector3::Set, SetRenderer, SafeResourceHandle<Font>::operator=).
        mpRenderBuffer = 0;
        mpFont = CgsResource::NULLResourceHandle;
        mVectorFont.Construct();
        mVectorFont.SetRenderer(this);
        CreateDebugRenderStates(lpAllocator);
        mfVirtualScreenWidth = lfVirtualScreenWidth;
        mfVirtualScreenHeight = lfVirtualScreenHeight;
        miIm3dVertsHead = 0;
        mPointBoxRadius.Set(0.01f, 0.01f, 0.01f);   // ARTIST 0x820DC2CC (lfs at 0x8281A558)
        mTextRenderer.Construct();
        BuildSphereIndices();
    }

    // ARTIST 82818B68: construct the same blend, depth-on/write-off,
    // depth-off and rasterizer states once, allocated through the resource allocator.
    void Debug3DImmediateRender::CreateDebugRenderStates(rw::IResourceAllocator* lpAllocator)
    {
        if (DebugRenderStates::gbCreated) return;
        renderengine::BlendState::Parameters lBlendStateParams;
        // DWARF :1489-1496 names these setters. ARTIST 0x82818BCC writes 0x0706
        // into the target-0 source, destination and operation fields.
        lBlendStateParams.SetBlendEnable(true);
        lBlendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCALPHA);
        lBlendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVSRCALPHA);
        lBlendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        rw::ResourceDescriptor lBlendStateResDesc = renderengine::BlendState::GetResourceDescriptor(lBlendStateParams);
        rw::Resource lBlendStateResource = lpAllocator->Allocate(lBlendStateResDesc, 0);
        DebugRenderStates::gpBlendState = renderengine::BlendState::Initialize(lBlendStateResource, lBlendStateParams);

        renderengine::DepthStencilState::Parameters lDepthStencilStateParams2D;
        lDepthStencilStateParams2D.SetDepthWriteEnable(false);
        lDepthStencilStateParams2D.SetDepthEnable(false);
        rw::ResourceDescriptor lDepthStencilStateResDesc2D = renderengine::DepthStencilState::GetResourceDescriptor(lDepthStencilStateParams2D);
        rw::Resource lDepthStencilStateResource2D = lpAllocator->Allocate(lDepthStencilStateResDesc2D, 0);
        DebugRenderStates::gpDepthStencilState2D = renderengine::DepthStencilState::Initialize(lDepthStencilStateResource2D, lDepthStencilStateParams2D);

        renderengine::DepthStencilState::Parameters lDepthStencilStateParams3D;
        lDepthStencilStateParams3D.SetDepthWriteEnable(false);
        lDepthStencilStateParams3D.SetDepthEnable(true);
        rw::ResourceDescriptor lDepthStencilStateResDesc3D = renderengine::DepthStencilState::GetResourceDescriptor(lDepthStencilStateParams3D);
        rw::Resource lDepthStencilStateResource3D = lpAllocator->Allocate(lDepthStencilStateResDesc3D, 0);
        DebugRenderStates::gpDepthStencilState3D = renderengine::DepthStencilState::Initialize(lDepthStencilStateResource3D, lDepthStencilStateParams3D);

        renderengine::RasterizerState::Parameters lRasteriserStateParams;
        lRasteriserStateParams.SetCullMode(renderengine::RasterizerState::E_CULL_BACK);
        rw::ResourceDescriptor lRasteriserStateResDesc = renderengine::RasterizerState::GetResourceDescriptor(lRasteriserStateParams);
        rw::Resource lRasteriserStateResource = lpAllocator->Allocate(lRasteriserStateResDesc, 0);
        DebugRenderStates::gpRasteriserState = renderengine::RasterizerState::Initialize(lRasteriserStateResource, lRasteriserStateParams);
        DebugRenderStates::gbCreated = true;
    }

    void Debug3DImmediateRender::Begin(const rw::math::vpu::Matrix44& lrViewProjection,
                                       rw::math::vpu::Vector3 lCameraPosition)
    {
        mViewProjectionMatrix = lrViewProjection;
        mCameraPosition = lCameraPosition;
        miIm3dVertsHead = 0;
        CGS_ASSERT_AT(mpRenderBuffer != 0, "mpRenderBuffer", CGS_ARTIST_FILE, 185);
        CGS_ASSERT_AT(!mpRenderBuffer->IsInARenderingBlock(), "!mpRenderBuffer->IsInARenderingBlock()", CGS_ARTIST_FILE, 186);
        if (mpRenderBuffer)
            mpRenderBuffer->BeginRendering();
        if (mpRenderBuffer)
        {
            mpRenderBuffer->SetState(DebugRenderStates::gpBlendState);
            mpRenderBuffer->SetState(DebugRenderStates::gpRasteriserState);
        }
        meZTestEnable = E_ZTEST_ON;
        meProjectionMode = E_PROJECTION_COUNT;
        meDrawingMode = E_DRAWING_COUNT;
    }

    void Debug3DImmediateRender::End()
    {
        if (miIm3dVertsHead > 0) DispatchVertices();
        miIm3dVertsHead = 0;
        CGS_ASSERT_AT(mpRenderBuffer != 0, "mpRenderBuffer", CGS_ARTIST_FILE, 221);
        CGS_ASSERT_AT(mpRenderBuffer->IsInARenderingBlock(), "mpRenderBuffer->IsInARenderingBlock()", CGS_ARTIST_FILE, 222);
        if (mpRenderBuffer && mpRenderBuffer->IsInARenderingBlock())
            mpRenderBuffer->EndRendering();
    }

    rw::math::vpu::Vector2 Debug3DImmediateRender::GetVirtualScreenSize() const
    {
        return Make2(mfVirtualScreenWidth, mfVirtualScreenHeight, 0.0f, 0.0f);
    }

    const rw::math::vpu::Matrix44 Debug3DImmediateRender::GetViewProjectionMatrix() const
    {
        return mViewProjectionMatrix;
    }

    void Debug3DImmediateRender::SetProjectionMode(ProjectionMode leMode)
    {
        // ARTIST 0x8281B9B0 compares the argument with the member; 0x8281B9CC reads the member
        // again after DispatchVertices for the 3D/2D choice.
        if (leMode != meProjectionMode)
        {
            meProjectionMode = leMode;
            DispatchVertices();
            if (mpRenderBuffer)
            {
                if (meProjectionMode == E_PROJECTION_3D)
                {
                    mpRenderBuffer->SetState(DebugRenderStates::gpDepthStencilState3D);
                    mpRenderBuffer->SetTransform(mViewProjectionMatrix);
                }
                else
                {
                    Matrix44 lMatrix;
                    lMatrix.SetIdentity();
                    lMatrix.yAxis *= -1.0f;
                    mpRenderBuffer->SetState(DebugRenderStates::gpDepthStencilState2D);
                    mpRenderBuffer->SetTransform(lMatrix);
                }
            }
        }
    }

    void Debug3DImmediateRender::SetZTestEnable(ZTestEnable leEnable)
    {
        if (leEnable != meZTestEnable)
        {
            DispatchVertices();
            const CgsGraphics::ImRendererBase::StateLibrary& lrStates = CgsGraphics::ImRendererBase::GetStateLibrary();
            if (leEnable == E_ZTEST_OFF)
            {
                mpRenderBuffer->SetState(lrStates.mpDepthStencilState_ZBufferOff);
            }
            else
            {
                // ARTIST 82824504: BeginAssert/EndAssert inlined (CgsDevelopmentUnity defines them).
                CGS_ASSERT_AT(leEnable == E_ZTEST_ON, "leZTestEnable == E_ZTEST_ON", CGS_ARTIST_FILE, 1703);
                mpRenderBuffer->SetState(lrStates.mpDepthStencilState_ZBufferOn);
            }
            meZTestEnable = leEnable;
        }
    }

    void Debug3DImmediateRender::AddVertex(rw::math::vpu::Vector3 lPosition, rw::RGBA lColour)
    {
        if (miIm3dVertsHead >= KI_VERTEX_BUFFER_SIZE - 1)
            DispatchVertices();

        // DecFIGS :246 lists the UV Set call and no vertex local. ARTIST
        // 0x8281CCB4–0x8281CD30 rereads the index before each field group.
        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lPosition;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        maIm3dVertsArray[miIm3dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm3dVertsHead;
    }

    void Debug3DImmediateRender::AddLine(rw::math::vpu::Vector3 lA,
                                         rw::math::vpu::Vector3 lB, rw::RGBA lColour)
    {
        if (miIm3dVertsHead >= KI_VERTEX_BUFFER_SIZE - 2)
            DispatchVertices();
        // ARTIST 0x8281CDAC–0x8281CE4C and DecFIGS :276 write UV only on the second endpoint.
        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lA;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        ++miIm3dVertsHead;

        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lB;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        maIm3dVertsArray[miIm3dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm3dVertsHead;
    }

    void Debug3DImmediateRender::AddTriangle(rw::math::vpu::Vector3 lA,
                                             rw::math::vpu::Vector3 lB,
                                             rw::math::vpu::Vector3 lC,
                                             rw::RGBA lColour)
    {
        if (miIm3dVertsHead >= KI_VERTEX_BUFFER_SIZE - 3)
            DispatchVertices();
        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lA;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        maIm3dVertsArray[miIm3dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm3dVertsHead;

        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lB;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        maIm3dVertsArray[miIm3dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm3dVertsHead;

        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lC;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        maIm3dVertsArray[miIm3dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm3dVertsHead;
    }

    void Debug3DImmediateRender::AddQuad(rw::math::vpu::Vector3 lA,
                                         rw::math::vpu::Vector3 lB,
                                         rw::math::vpu::Vector3 lC,
                                         rw::math::vpu::Vector3 lD,
                                         rw::RGBA lColour)
    {
        if (miIm3dVertsHead >= KI_VERTEX_BUFFER_SIZE - 4)
            DispatchVertices();
        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lA;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        maIm3dVertsArray[miIm3dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm3dVertsHead;

        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lB;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        maIm3dVertsArray[miIm3dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm3dVertsHead;

        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lC;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        maIm3dVertsArray[miIm3dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm3dVertsHead;

        maIm3dVertsArray[miIm3dVertsHead].mv3Pos = lD;
        maIm3dVertsArray[miIm3dVertsHead].mv4Colour = renderengine::RGBA8(lColour);
        maIm3dVertsArray[miIm3dVertsHead].mv2Tex0UV.Set(0.5f, 0.5f);
        ++miIm3dVertsHead;
    }

    void Debug3DImmediateRender::DispatchVertices()
    {
        if (miIm3dVertsHead == 0) return;
        if (mpRenderBuffer)
        {
            // ARTIST 8281B92C–8281B950 applies the shared untextured state
            // and both depth states before appending the vertex-copy command.
            const CgsGraphics::ImRendererBase::StateLibrary& lrStates = CgsGraphics::ImRendererBase::GetStateLibrary();
            mpRenderBuffer->SetState(lrStates.mpTextureState_Untextured);
            mpRenderBuffer->SetState(lrStates.mpDepthStencilState_ZBufferOff);
            mpRenderBuffer->SetState(lrStates.mpDepthStencilState_ZBufferOn);
            mpRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(mePrimitiveType),
                maIm3dVertsArray, static_cast<u32>(miIm3dVertsHead));
        }
        miIm3dVertsHead = 0;
    }

    void Debug3DImmediateRender::DrawLine(rw::math::vpu::Vector3 lFrom,
                                          rw::math::vpu::Vector3 lTo, rw::RGBA lColour)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);
        AddLine(lFrom, lTo, lColour);
    }

    void Debug3DImmediateRender::DrawHollowTriangle(rw::math::vpu::Vector3 lA,
                                                    rw::math::vpu::Vector3 lB,
                                                    rw::math::vpu::Vector3 lC,
                                                    rw::RGBA lColour)
    {
        DrawLine(lA, lB, lColour);
        DrawLine(lB, lC, lColour);
        DrawLine(lA, lC, lColour);
    }

    void Debug3DImmediateRender::DrawQuad(rw::math::vpu::Vector3 lA,
                                          rw::math::vpu::Vector3 lB,
                                          rw::math::vpu::Vector3 lC,
                                          rw::math::vpu::Vector3 lD,
                                          rw::RGBA lColour)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);
        AddLine(lA, lB, lColour);
        AddLine(lB, lC, lColour);
        AddLine(lC, lD, lColour);
        AddLine(lD, lA, lColour);
    }

    void Debug3DImmediateRender::DrawSolidTriangle(rw::math::vpu::Vector3 lA,
                                                   rw::math::vpu::Vector3 lB,
                                                   rw::math::vpu::Vector3 lC,
                                                   rw::RGBA lColour)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_TRIANGLES);
        AddTriangle(lA, lB, lC, lColour);
    }

    void Debug3DImmediateRender::DrawSolidQuad(rw::math::vpu::Vector3 lA,
                                               rw::math::vpu::Vector3 lB,
                                               rw::math::vpu::Vector3 lC,
                                               rw::math::vpu::Vector3 lD,
                                               rw::RGBA lColour)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_QUADS);
        AddQuad(lA, lB, lC, lD, lColour);
    }

    void Debug3DImmediateRender::DrawTriangle(rw::math::vpu::Vector3 lA,
                                              rw::math::vpu::Vector3 lB,
                                              rw::math::vpu::Vector3 lC,
                                              rw::RGBA lColour)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_TRIANGLES);
        AddTriangle(lA, lB, lC, lColour);
    }

    // DWARF CgsDebug3DImmediateRender.h:191. ARTIST 0x8281E108 / 0x8281E250 use the 24
    // bytes at 0x820DC294.
    const s8 Debug3DImmediateRender::KAI_WIREFRAMECUBEINDICES[24] =
    {
        0, 1, 1, 2, 2, 3, 3, 0,
        0, 4, 1, 5, 2, 6, 3, 7,
        4, 5, 5, 6, 6, 7, 7, 4
    };

    // @ 0x8281DEE0 (DWARF cpp:948; locals liIndex :954, laVertices :957).
    void Debug3DImmediateRender::DrawBox(const Vector3 lInf, const Vector3 lSup,
                                         rw::math::vpu::Matrix44Affine::InParam lTransform, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);

        s32 liIndex;
        Vector3 laVertices[8];
        laVertices[0].Set(lInf.X(), lInf.Y(), lInf.Z());
        laVertices[1].Set(lSup.X(), lInf.Y(), lInf.Z());
        laVertices[2].Set(lSup.X(), lInf.Y(), lSup.Z());
        laVertices[3].Set(lInf.X(), lInf.Y(), lSup.Z());
        laVertices[4].Set(lInf.X(), lSup.Y(), lInf.Z());
        laVertices[5].Set(lSup.X(), lSup.Y(), lInf.Z());
        laVertices[6].Set(lSup.X(), lSup.Y(), lSup.Z());
        laVertices[7].Set(lInf.X(), lSup.Y(), lSup.Z());

        for (liIndex = 0; liIndex < 8; ++liIndex)
            laVertices[liIndex] = rw::math::vpu::TransformPoint(laVertices[liIndex], lTransform);

        for (liIndex = 0; liIndex < 24; liIndex += 2)
        {
            AddLine(laVertices[KAI_WIREFRAMECUBEINDICES[liIndex]],
                    laVertices[KAI_WIREFRAMECUBEINDICES[liIndex + 1]], lColourRGBA);
        }
    }

    // @ 0x8281E158 (DWARF cpp:993; locals liIndex :999, laVertices :1002).
    void Debug3DImmediateRender::DrawBox(const Vector3 lInf, const Vector3 lSup, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);

        s32 liIndex;
        Vector3 laVertices[8];
        laVertices[0].Set(lInf.X(), lInf.Y(), lInf.Z());
        laVertices[1].Set(lSup.X(), lInf.Y(), lInf.Z());
        laVertices[2].Set(lSup.X(), lInf.Y(), lSup.Z());
        laVertices[3].Set(lInf.X(), lInf.Y(), lSup.Z());
        laVertices[4].Set(lInf.X(), lSup.Y(), lInf.Z());
        laVertices[5].Set(lSup.X(), lSup.Y(), lInf.Z());
        laVertices[6].Set(lSup.X(), lSup.Y(), lSup.Z());
        laVertices[7].Set(lInf.X(), lSup.Y(), lSup.Z());

        for (liIndex = 0; liIndex < 24; liIndex += 2)
        {
            AddLine(laVertices[KAI_WIREFRAMECUBEINDICES[liIndex]],
                    laVertices[KAI_WIREFRAMECUBEINDICES[liIndex + 1]], lColourRGBA);
        }
    }

    // @ 0x8281E2A0 (DWARF cpp:1037; locals liIndex :1043, laVertices :1046).
    void Debug3DImmediateRender::DrawSolidBox(const Vector3 lInf, const Vector3 lSup,
                                              rw::math::vpu::Matrix44Affine::InParam lTransform, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_QUADS);

        s32 liIndex;
        Vector3 laVertices[8];
        laVertices[0].Set(lInf.X(), lInf.Y(), lInf.Z());
        laVertices[1].Set(lSup.X(), lInf.Y(), lInf.Z());
        laVertices[2].Set(lSup.X(), lInf.Y(), lSup.Z());
        laVertices[3].Set(lInf.X(), lInf.Y(), lSup.Z());
        laVertices[4].Set(lInf.X(), lSup.Y(), lInf.Z());
        laVertices[5].Set(lSup.X(), lSup.Y(), lInf.Z());
        laVertices[6].Set(lSup.X(), lSup.Y(), lSup.Z());
        laVertices[7].Set(lInf.X(), lSup.Y(), lSup.Z());

        for (liIndex = 0; liIndex < 8; ++liIndex)
            laVertices[liIndex] = rw::math::vpu::TransformPoint(laVertices[liIndex], lTransform);

        for (liIndex = 0; liIndex < 32; liIndex += 4)
        {
            AddQuad(laVertices[KAI_SOLIDCUBEINDICES[liIndex]],
                    laVertices[KAI_SOLIDCUBEINDICES[liIndex + 1]],
                    laVertices[KAI_SOLIDCUBEINDICES[liIndex + 2]],
                    laVertices[KAI_SOLIDCUBEINDICES[liIndex + 3]], lColourRGBA);
        }
    }

    // DWARF CgsDebug3DImmediateRender.h:191. ARTIST 0x8281E640 uses the 32 bytes at 0x820DC2AC.
    const s8 Debug3DImmediateRender::KAI_SOLIDCUBEINDICES[32] =
    {
        0, 1, 5, 4,
        1, 2, 6, 5,
        2, 3, 7, 6,
        3, 0, 4, 7,
        4, 5, 6, 7,
        0, 3, 2, 1,
        0, 0, 0, 0,
        0, 0, 0, 0
    };

    void Debug3DImmediateRender::DrawSolidBox(const Vector3 lInf, const Vector3 lSup, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_QUADS);

        // DecFIGS CgsDebug3DImmediateRender.cpp:1095 uses Vector3::Set for the eight corners.
        // ARTIST 0x8281E5EC-0x8281E63C lays them out in this order.
        Vector3 laVertices[8];
        laVertices[0].Set(lInf.X(), lInf.Y(), lInf.Z());
        laVertices[1].Set(lSup.X(), lInf.Y(), lInf.Z());
        laVertices[2].Set(lSup.X(), lInf.Y(), lSup.Z());
        laVertices[3].Set(lInf.X(), lInf.Y(), lSup.Z());
        laVertices[4].Set(lInf.X(), lSup.Y(), lInf.Z());
        laVertices[5].Set(lSup.X(), lSup.Y(), lInf.Z());
        laVertices[6].Set(lSup.X(), lSup.Y(), lSup.Z());
        laVertices[7].Set(lInf.X(), lSup.Y(), lSup.Z());

        // DecFIGS cpp:1092 and ARTIST 0x8281E6B0 use a signed index and bound.
        for (s32 liIndex = 0; liIndex < 32; liIndex += 4)
        {
            AddQuad(laVertices[KAI_SOLIDCUBEINDICES[liIndex]],
                    laVertices[KAI_SOLIDCUBEINDICES[liIndex + 1]],
                    laVertices[KAI_SOLIDCUBEINDICES[liIndex + 2]],
                    laVertices[KAI_SOLIDCUBEINDICES[liIndex + 3]], lColourRGBA);
        }
    }

    void Debug3DImmediateRender::DrawPoint(const Vector3 lPoint, rw::RGBA lColourRGBA)
    {
        // DecFIGS CgsDebug3DImmediateRender.cpp:551 and ARTIST 0x8281F328-0x8281F330.
        DrawSolidBox(lPoint - mPointBoxRadius, lPoint + mPointBoxRadius, lColourRGBA);
    }

    void Debug3DImmediateRender::DrawAngleDeg(rw::math::vpu::Vector3 lPosition,
                                              f32 lfAngle, rw::RGBA lColour)
    {
        DrawAngleRad(lPosition, lfAngle * rw::math::fpu::DEGREES_TO_RADIANS, lColour);
    }

    // @ 0x8281D620 (DWARF cpp:700; locals lDir4 :707, lDir :710): sine and cosine become X and Z.
    void Debug3DImmediateRender::DrawAngleRad(const Vector3 lPosition, f32 lfAngle, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);

        Vector4 lDir4 = rw::math::vpu::SinCosFast(lfAngle);
        Vector3 lDir(lDir4.X(), 0.0f, lDir4.Y());

        AddLine(lPosition, lPosition + lDir, lColourRGBA);
    }

    void Debug3DImmediateRender::DrawAxis(rw::math::vpu::Matrix44Affine::InParam lMatrix)
    {
        // ARTIST 0x8281D898-0x8281D8C4 sets the modes once before the three AddLine calls.
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);
        AddLine(lMatrix.Pos(), lMatrix.Pos() + lMatrix.Right(), rw::RGBA(255, 0, 0, 255));
        AddLine(lMatrix.Pos(), lMatrix.Pos() + lMatrix.Up(), rw::RGBA(0, 255, 0, 255));
        AddLine(lMatrix.Pos(), lMatrix.Pos() + lMatrix.At(), rw::RGBA(0, 0, 255, 255));
    }

    void Debug3DImmediateRender::DrawAxis(rw::math::vpu::Matrix44Affine::InParam lTransform,
                                          rw::RGBA /*lColour*/)
    {
        DrawAxis(lTransform);
    }

    // @ 0x8281DAB0 (DWARF cpp:895; locals KR_ANGLEDELTA :902, lRotMatrix :905, lOtherVec :908, lPosition1 :919,
    // lPosition2 :920, lfAngle :923). The angle runs in degrees: 360.0f 0x82004928, step 45.0f 0x82009B80.
    void Debug3DImmediateRender::DrawCircle(const Vector3 lPosition, const Vector3 lDirection,
                                            f32 lfRadius, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);

        const f32 KR_ANGLEDELTA = 360.0f / KI_NUMCIRCLESEGMENTS;
        const Matrix44Affine lRotMatrix = rw::math::vpu::Matrix44AffineFromAxisRotationAngle(
            lDirection, KR_ANGLEDELTA * rw::math::fpu::DEGREES_TO_RADIANS);

        Vector3 lOtherVec;
        if (rw::math::vpu::Abs(lDirection.Y()) > 0.5f)
            lOtherVec = rw::math::vpu::Normalize(rw::math::vpu::Cross(lDirection, Vector3(1.0f, 0.0f, 0.0f)));
        else
            lOtherVec = rw::math::vpu::Normalize(rw::math::vpu::Cross(lDirection, Vector3(0.0f, 1.0f, 0.0f)));

        Vector3 lPosition1 = lOtherVec * lfRadius;
        Vector3 lPosition2 = rw::math::vpu::TransformPoint(lPosition1, lRotMatrix);

        for (f32 lfAngle = 0.0f; lfAngle < 360.0f; lfAngle += KR_ANGLEDELTA)
        {
            AddLine(lPosition + lPosition1, lPosition + lPosition2, lColourRGBA);
            lPosition1 = lPosition2;
            lPosition2 = rw::math::vpu::TransformPoint(lPosition2, lRotMatrix);
        }
    }

    void Debug3DImmediateRender::DrawCircle(rw::math::vpu::Matrix44Affine lTransform,
                                            f32 lfRadius, rw::RGBA lColour)
    {
        DrawCircle(lTransform.Pos(), lTransform.At(), lfRadius, lColour);
    }

    void Debug3DImmediateRender::DrawSphere(rw::math::vpu::Vector3 lCentre,
                                            f32 lfRadius, rw::RGBA lColour)
    {
        // ARTIST 8281D930: one 192-vertex line strip through the original mesh.
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_TRISTRIP_LINES);
        Vector3 laVertices[34];
        GetSphereVertices(laVertices, lCentre, lfRadius);
        for (s32 liIndex = 0; liIndex < 192; ++liIndex)
            AddVertex(laVertices[maSphereIndices[liIndex]], lColour);
        DispatchVertices();
    }

    // DWARF CgsDebug3DImmediateRender.cpp:1613; the PS3 line table has five cases in this order (:1633, :1642, :1649, :1655,
    // :1661) and no code for any other mode. ARTIST inlines it in the draw entry points (0x8281D478-0x8281D498). The switch reads the
    // member: with it the corner loops of DrawBox and DrawSolidBox (PS3 :968) unroll as in ARTIST (0x8281DFA8-0x8281E100).
    inline void Debug3DImmediateRender::SetDrawingMode(DrawingMode leDrawingMode)
    {
        if (meDrawingMode != leDrawingMode)
        {
            DispatchVertices();

            meDrawingMode = leDrawingMode;

            switch (meDrawingMode)
            {
                case E_DRAWING_LINES:
                    mePrimitiveType = D3DPT_LINELIST;
                    break;

                case E_DRAWING_QUADS:
                    mePrimitiveType = D3DPT_QUADLIST;
                    break;

                case E_DRAWING_TRIANGLES:
                    mePrimitiveType = D3DPT_TRIANGLELIST;
                    break;

                case E_DRAWING_TRISTRIP_SOLID:
                    mePrimitiveType = D3DPT_TRIANGLESTRIP;
                    break;

                case E_DRAWING_TRISTRIP_LINES:
                    mePrimitiveType = D3DPT_LINESTRIP;
                    break;
            }
        }
    }

    // ARTIST 82816EC0: two pole fans and three bands, with each seam wrapped
    // to its first vertex. DecFIGS declares 34 vertices and 192 byte indices (DWARF cpp:1724-1790:
    // locals liIndex :1727, liIndex2 :1728, liVertexOffset :1729, liIndexOffset :1730 and one
    // liBaseIndex per loop :1738 / :1758 / :1779). ARTIST keeps the three loops rolled (0x82816EEC,
    // 0x82816F50, 0x82816FDC) and fixes the seam of each row up after the generic stores.
    void Debug3DImmediateRender::BuildSphereIndices()
    {
        s32 liIndex;
        s32 liIndex2;
        s32 liVertexOffset;
        s32 liIndexOffset;

        for (liIndex = 0; liIndex < 8; ++liIndex)
        {
            const s32 liBaseIndex = liIndex * 3;
            maSphereIndices[liBaseIndex] = 0;
            maSphereIndices[liBaseIndex + 1] = static_cast<u8>(liIndex + 2);
            maSphereIndices[liBaseIndex + 2] = static_cast<u8>(liIndex + 3);
            if (liIndex == 7)
            {
                maSphereIndices[liBaseIndex + 2] = 2;
            }
        }
        liVertexOffset = 2;
        for (liIndexOffset = 24; liIndexOffset < 168; liIndexOffset += 48)
        {
            for (liIndex2 = 0; liIndex2 < 8; ++liIndex2)
            {
                const s32 liBaseIndex = liIndexOffset + liIndex2 * 6;
                // Written in this order by both builds (0x82816F7C-0x82816F90, PS3 lines :1759-:1764).
                maSphereIndices[liBaseIndex] = static_cast<u8>(liVertexOffset + liIndex2);
                maSphereIndices[liBaseIndex + 2] = static_cast<u8>(liVertexOffset + liIndex2 + 1);
                maSphereIndices[liBaseIndex + 1] = static_cast<u8>(liVertexOffset + liIndex2 + 8);
                maSphereIndices[liBaseIndex + 3] = static_cast<u8>(liVertexOffset + liIndex2 + 8);
                maSphereIndices[liBaseIndex + 5] = static_cast<u8>(liVertexOffset + liIndex2 + 1);
                maSphereIndices[liBaseIndex + 4] = static_cast<u8>(liVertexOffset + liIndex2 + 9);
                if (liIndex2 == 7)
                {
                    maSphereIndices[liBaseIndex + 2] = static_cast<u8>(liVertexOffset + liIndex2 + 1) - 8;
                    maSphereIndices[liBaseIndex + 5] = static_cast<u8>(liVertexOffset + liIndex2 + 1) - 8;
                    maSphereIndices[liBaseIndex + 4] = static_cast<u8>(liVertexOffset + liIndex2 + 9) - 8;
                }
            }
            liVertexOffset += 8;
        }
        for (liIndex = 0; liIndex < 8; ++liIndex)
        {
            const s32 liBaseIndex = liIndex * 3 + 168;
            maSphereIndices[liBaseIndex] = 1;
            maSphereIndices[liBaseIndex + 1] = static_cast<u8>(liIndex + 27);
            maSphereIndices[liBaseIndex + 2] = static_cast<u8>(liIndex + 26);
            if (liIndex == 7)
            {
                maSphereIndices[liBaseIndex + 1] = 26;
            }
        }
    }

    // ARTIST 0x82817018 emits four eight-vertex rings after the poles.
    void Debug3DImmediateRender::GetSphereVertices(Vector3* lpVertexArray,
                                                   Vector3 lPosition, f32 lfRadius)
    {
        const f32 lfDj = 0.78539819f; // ARTIST 0x82008064
        const f32 lfDi = 0.62831855f; // ARTIST 0x820DC334
        // ARTIST 0x82817054 loads the zero used in both pole vectors.
        lpVertexArray[0] = Vector3(0.0f, lfRadius, 0.0f) + lPosition;
        lpVertexArray[1] = Vector3(0.0f, -lfRadius, 0.0f) + lPosition;
        lpVertexArray += 2;
        s32 liIndex;
        s32 liIndex2;
        for (liIndex = 0; liIndex < 4; ++liIndex)
        {
            for (liIndex2 = 0; liIndex2 < 8; ++liIndex2)
            {
                // DecFIGS :1825-1826 and ARTIST 0x828170D0-0x82817170:
                // vector sine for latitude, scalar trig for the three coordinates.
                const f32 lfSin2 = rw::math::vpu::Sin(rw::math::vpu::VecFloat((liIndex + 1) * lfDi));
                const Vector3 lVertex(
                    (rw::math::fpu::Sin(liIndex2 * lfDj) * lfSin2) * lfRadius,
                    rw::math::fpu::Cos((liIndex + 1) * lfDi) * lfRadius,
                    (lfSin2 * rw::math::fpu::Cos(liIndex2 * lfDj)) * lfRadius);
                *lpVertexArray++ = lVertex + lPosition;
            }
        }
    }

    // @ 0x8281F338 (DWARF cpp:825; local lDirection :832): the outline seen from the camera.
    void Debug3DImmediateRender::DrawHollowSphere(const Vector3 lPosition, f32 lfRadius, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);

        Vector3 lDirection = rw::math::vpu::Normalize(mCameraPosition - lPosition);

        DrawCircle(lPosition, lDirection, lfRadius, lColourRGBA);
    }

    void Debug3DImmediateRender::DrawSolidSphere(rw::math::vpu::Vector3 lCentre,
                                                 f32 lfRadius, rw::RGBA lColour)
    {
        // ARTIST 8281D9F0 submits the same 192 indexed vertices as DrawSphere
        // with a triangle-strip topology.
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_TRISTRIP_SOLID);
        Vector3 laVertices[34];
        GetSphereVertices(laVertices, lCentre, lfRadius);
        for (s32 liIndex = 0; liIndex < 192; ++liIndex)
            AddVertex(laVertices[maSphereIndices[liIndex]], lColour);
        DispatchVertices();
    }

    // @ 0x8281E6C0 (DWARF cpp:1129; locals lDiff :1139, lfLength :1140, lArrowRoot :1146, lCross :1149, lRight :1160,
    // lUp :1161). The head is two crossed fins and a circle at its root.
    void Debug3DImmediateRender::DrawArrow(const Vector3 lPoint1, const Vector3 lPoint2, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);

        AddLine(lPoint1, lPoint2, lColourRGBA);

        Vector3 lDiff = lPoint2 - lPoint1;
        f32 lfLength = rw::math::vpu::NormalizeReturnMagnitude(lDiff, lDiff);

        lfLength = rw::math::vpu::Min(lfLength * KF_ARROWHEAD_SIZE_RATIO, KF_ARROWHEAD_MAX_SIZE);

        Vector3 lArrowRoot = lPoint2 - lDiff * lfLength;

        Vector3 lCross;
        if (rw::math::vpu::Abs(lDiff.Y()) > 0.75f)
            lCross = rw::math::vpu::GetVector3_XAxis();
        else
            lCross = rw::math::vpu::GetVector3_YAxis();

        Vector3 lRight = rw::math::vpu::Cross(lCross, lDiff);
        Vector3 lUp = rw::math::vpu::Cross(lDiff, lRight);
        lRight *= lfLength * 0.5f;
        lUp *= lfLength * 0.5f;

        AddLine(lArrowRoot + lRight, lPoint2, lColourRGBA);
        AddLine(lArrowRoot - lRight, lPoint2, lColourRGBA);
        AddLine(lArrowRoot + lUp, lPoint2, lColourRGBA);
        AddLine(lArrowRoot - lUp, lPoint2, lColourRGBA);

        AddLine(lArrowRoot + lRight, lArrowRoot - lRight, lColourRGBA);
        AddLine(lArrowRoot + lUp, lArrowRoot - lUp, lColourRGBA);
        DrawCircle(lArrowRoot, lDiff, lfLength * 0.5f, lColourRGBA);
    }

    // @ 0x8281E968 (DWARF cpp:1193, the same locals at :1203-:1225): each fin is drawn in both windings.
    void Debug3DImmediateRender::DrawSolidArrow(const Vector3 lPoint1, const Vector3 lPoint2, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);

        AddLine(lPoint1, lPoint2, lColourRGBA);

        Vector3 lDiff = lPoint2 - lPoint1;
        f32 lfLength = rw::math::vpu::NormalizeReturnMagnitude(lDiff, lDiff);

        lfLength = rw::math::vpu::Min(lfLength * KF_ARROWHEAD_SIZE_RATIO, KF_ARROWHEAD_MAX_SIZE);

        Vector3 lArrowRoot = lPoint2 - lDiff * lfLength;

        Vector3 lCross;
        if (rw::math::vpu::Abs(lDiff.Y()) > 0.75f)
            lCross = rw::math::vpu::GetVector3_XAxis();
        else
            lCross = rw::math::vpu::GetVector3_YAxis();

        Vector3 lRight = rw::math::vpu::Cross(lCross, lDiff);
        Vector3 lUp = rw::math::vpu::Cross(lDiff, lRight);
        lRight *= lfLength * 0.5f;
        lUp *= lfLength * 0.5f;

        SetDrawingMode(E_DRAWING_TRIANGLES);
        AddTriangle(lArrowRoot + lRight, lArrowRoot - lRight, lPoint2, lColourRGBA);
        AddTriangle(lArrowRoot - lRight, lArrowRoot + lRight, lPoint2, lColourRGBA);
        AddTriangle(lArrowRoot + lUp, lArrowRoot - lUp, lPoint2, lColourRGBA);
        AddTriangle(lArrowRoot - lUp, lArrowRoot + lUp, lPoint2, lColourRGBA);
    }

    // @ 0x8281EBF8 (DWARF cpp:1315; locals lDirection :1322, KR_ANGLEDELTA :1325, lRotMatrix :1328, lOtherVec :1331,
    // lPosition1 :1342, lPosition2 :1343, lfAngle :1346). Step 18.0f 0x82009B9C.
    void Debug3DImmediateRender::DrawCylinder(const Vector3 lPoint1, const Vector3 lPoint2,
                                              f32 lfRadius, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);

        Vector3 lDirection = rw::math::vpu::Normalize(lPoint2 - lPoint1);

        const f32 KR_ANGLEDELTA = 360.0f / KI_NUMCYLINDERSEGMENTS;
        const Matrix44Affine lRotMatrix = rw::math::vpu::Matrix44AffineFromAxisRotationAngle(
            lDirection, KR_ANGLEDELTA * rw::math::fpu::DEGREES_TO_RADIANS);

        Vector3 lOtherVec;
        if (rw::math::vpu::Abs(lDirection.Y()) > 0.5f)
            lOtherVec = rw::math::vpu::Normalize(rw::math::vpu::Cross(lDirection, Vector3(1.0f, 0.0f, 0.0f)));
        else
            lOtherVec = rw::math::vpu::Normalize(rw::math::vpu::Cross(lDirection, Vector3(0.0f, 1.0f, 0.0f)));

        Vector3 lPosition1 = lOtherVec * lfRadius;
        Vector3 lPosition2 = rw::math::vpu::TransformPoint(lPosition1, lRotMatrix);

        for (f32 lfAngle = 0.0f; lfAngle < 360.0f; lfAngle += KR_ANGLEDELTA)
        {
            AddLine(lPoint1 + lPosition1, lPoint1 + lPosition2, lColourRGBA);
            AddLine(lPoint2 + lPosition1, lPoint2 + lPosition2, lColourRGBA);
            AddLine(lPoint1 + lPosition1, lPoint2 + lPosition1, lColourRGBA);
            lPosition1 = lPosition2;
            lPosition2 = rw::math::vpu::TransformPoint(lPosition2, lRotMatrix);
        }
    }

    // @ 0x8281F420 (DWARF cpp:1254; locals lDirection :1261, KR_ANGLEDELTA :1264, lRotMatrix :1267, lOtherVec :1270,
    // lPosition1 :1281, lPosition2 :1282, lfAngle :1285): the side lines, then an outline sphere at each end.
    void Debug3DImmediateRender::DrawCapsule(const Vector3 lPoint1, const Vector3 lPoint2,
                                             f32 lfRadius, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_3D);
        SetDrawingMode(E_DRAWING_LINES);

        Vector3 lDirection = rw::math::vpu::Normalize(lPoint2 - lPoint1);

        const f32 KR_ANGLEDELTA = 360.0f / KI_NUMCAPSULESEGMENTS;
        const Matrix44Affine lRotMatrix = rw::math::vpu::Matrix44AffineFromAxisRotationAngle(
            lDirection, KR_ANGLEDELTA * rw::math::fpu::DEGREES_TO_RADIANS);

        Vector3 lOtherVec;
        if (rw::math::vpu::Abs(lDirection.Y()) > 0.5f)
            lOtherVec = rw::math::vpu::Normalize(rw::math::vpu::Cross(lDirection, Vector3(1.0f, 0.0f, 0.0f)));
        else
            lOtherVec = rw::math::vpu::Normalize(rw::math::vpu::Cross(lDirection, Vector3(0.0f, 1.0f, 0.0f)));

        Vector3 lPosition1 = lOtherVec * lfRadius;
        Vector3 lPosition2 = rw::math::vpu::TransformPoint(lPosition1, lRotMatrix);

        for (f32 lfAngle = 0.0f; lfAngle < 360.0f; lfAngle += KR_ANGLEDELTA)
        {
            AddLine(lPoint1 + lPosition1, lPoint2 + lPosition1, lColourRGBA);
            lPosition1 = lPosition2;
            lPosition2 = rw::math::vpu::TransformPoint(lPosition2, lRotMatrix);
        }

        DrawHollowSphere(lPoint1, lfRadius, lColourRGBA);
        DrawHollowSphere(lPoint2, lfRadius, lColourRGBA);
    }

    // @ 0x8281FC88 (DWARF cpp:441; local lScreenPoint :451): project the point, drop it in front of the near plane, and
    // print with the vector font. lTextObject :445 and lBottomRight :446 belong to the bitmap font path, which has no
    // code in ARTIST.
    void Debug3DImmediateRender::DrawText(const Vector3 lPoint, const char* lpcText, f32 lfSize, rw::RGBA lColourRGBA)
    {
        SetProjectionMode(E_PROJECTION_2D);

        Vector3 lScreenPoint = rw::math::vpu::TransformPoint(lPoint, mViewProjectionMatrix);
        if (lScreenPoint.Z() < 0.001f)
            return;
        lScreenPoint.X() /= lScreenPoint.Z();
        lScreenPoint.Y() /= lScreenPoint.Z();
        lScreenPoint.Y() *= -1.0f;

        lfSize /= mfVirtualScreenHeight * 0.5f;

        SetDrawingMode(E_DRAWING_LINES);
        mVectorFont.SetSize(Vector2(lfSize, lfSize));
        mVectorFont.Print(lScreenPoint.X(), lScreenPoint.Y(), lpcText, lColourRGBA);
    }

    void Debug3DImmediateRender::Draw2DLineForVectorFont(rw::math::vpu::Vector3 lFrom,
                                                       rw::math::vpu::Vector3 lTo,
                                                       rw::RGBA lColour)
    {
        SetProjectionMode(E_PROJECTION_2D);
        SetDrawingMode(E_DRAWING_LINES);
        AddLine(lFrom, lTo, lColour);
    }
}

#undef CGS_ARTIST_FILE
