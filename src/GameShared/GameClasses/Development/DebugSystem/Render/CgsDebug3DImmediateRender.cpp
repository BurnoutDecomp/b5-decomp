#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (0x82CD2C8C, between CgsDebugManager.cpp's and CgsAssertManager.cpp's mutex)

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "rw/core/debug/DebugCriticalSection.h"
#include "rw/math/fpu/scalar_operation.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/trig.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"
#include "rw/rwcore_structs.h"
#if defined(_XBOX)
#include <vectorintrinsics.h>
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

    Vector3 Make3(f32 x, f32 y, f32 z, f32 w)
    { const rw::math::vpu::VectorIntrinsic value = {x, y, z, w}; return Vector3(value); }
    rw::math::vpu::Vector2 Make2(f32 x, f32 y, f32 z, f32 w)
    {
        const rw::math::vpu::VectorIntrinsic raw = {x, y, z, w};
        rw::math::vpu::Vector2 value;
        value.mV = raw;
        return value;
    }

    const f32 KF_PI = 3.14159265358979323846f;
    const f32 KF_TWO_PI = KF_PI * 2.0f;

    Vector3 Add3(Vector3 lA, Vector3 lB)
    {
        const rw::math::vpu::VectorIntrinsic value = { lA.mV.x + lB.mV.x, lA.mV.y + lB.mV.y, lA.mV.z + lB.mV.z, 0.0f }; return Vector3(value);
    }

    Vector3 Subtract3(Vector3 lA, Vector3 lB)
    {
        const rw::math::vpu::VectorIntrinsic value = { lA.mV.x - lB.mV.x, lA.mV.y - lB.mV.y, lA.mV.z - lB.mV.z, 0.0f }; return Vector3(value);
    }

    Vector3 Scale3(Vector3 lValue, f32 lfScale)
    {
        const rw::math::vpu::VectorIntrinsic value = { lValue.mV.x * lfScale, lValue.mV.y * lfScale, lValue.mV.z * lfScale, 0.0f }; return Vector3(value);
    }

    f32 Dot3(Vector3 lA, Vector3 lB)
    {
        return lA.mV.x * lB.mV.x + lA.mV.y * lB.mV.y + lA.mV.z * lB.mV.z;
    }

    Vector3 Cross3(Vector3 lA, Vector3 lB)
    {
        const rw::math::vpu::VectorIntrinsic value = {
            lA.mV.y * lB.mV.z - lA.mV.z * lB.mV.y,
            lA.mV.z * lB.mV.x - lA.mV.x * lB.mV.z,
            lA.mV.x * lB.mV.y - lA.mV.y * lB.mV.x,
            0.0f,
        }; return Vector3(value);
    }

    f32 Length3(Vector3 lValue)
    {
        return std::sqrt(Dot3(lValue, lValue));
    }

    Vector3 Normalise(Vector3 lValue)
    {
        const f32 lfLength = Length3(lValue);
        return lfLength > 0.000001f ? Scale3(lValue, 1.0f / lfLength)
                                    : Make3( 0.0f, 1.0f, 0.0f, 0.0f );
    }

    Matrix44Affine IdentityAffine()
    {
        Matrix44Affine lResult;
        lResult.SetIdentity();
        return lResult;
    }

    void MakePerpendicularBasis(Vector3 lNormal, Vector3& lrRight, Vector3& lrUp)
    {
        lNormal = Normalise(lNormal);
        const Vector3 lReference = std::fabs(lNormal.mV.y) < 0.75f
            ? Make3( 0.0f, 1.0f, 0.0f, 0.0f )
            : Make3( 1.0f, 0.0f, 0.0f, 0.0f );
        lrRight = Normalise(Cross3(lReference, lNormal));
        lrUp = Normalise(Cross3(lNormal, lrRight));
    }

    struct ClipPoint
    {
        f32 x, y, z, w;
    };

    ClipPoint TransformToClip(const Matrix44& lrMatrix,
                              const CgsGraphics::BasicColouredTexturedVertex& lrVertex)
    {
        const f32 x = lrVertex.mv3Pos.mV.x;
        const f32 y = lrVertex.mv3Pos.mV.y;
        const f32 z = lrVertex.mv3Pos.mV.z;
        const ClipPoint value = {
            lrMatrix.xAxis.mV.x * x + lrMatrix.yAxis.mV.x * y + lrMatrix.zAxis.mV.x * z + lrMatrix.wAxis.mV.x,
            lrMatrix.xAxis.mV.y * x + lrMatrix.yAxis.mV.y * y + lrMatrix.zAxis.mV.y * z + lrMatrix.wAxis.mV.y,
            lrMatrix.xAxis.mV.z * x + lrMatrix.yAxis.mV.z * y + lrMatrix.zAxis.mV.z * z + lrMatrix.wAxis.mV.z,
            lrMatrix.xAxis.mV.w * x + lrMatrix.yAxis.mV.w * y + lrMatrix.zAxis.mV.w * z + lrMatrix.wAxis.mV.w,
        }; return value;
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

    inline void Debug3DImmediateRender::SetDrawingMode(DrawingMode leMode)
    {
        if (meDrawingMode != leMode)
        {
            DispatchVertices();
            meDrawingMode = leMode;
            // ARTIST inlines this mapping in the draw entry points. The quad
            // list consumes four vertices on Xenon (8281D478–8281D498).
            switch (leMode)
            {
            case E_DRAWING_LINES: mePrimitiveType = D3DPT_LINELIST; break;
            case E_DRAWING_QUADS: mePrimitiveType = D3DPT_QUADLIST; break;
            case E_DRAWING_TRISTRIP_SOLID: mePrimitiveType = D3DPT_TRIANGLESTRIP; break;
            case E_DRAWING_TRISTRIP_LINES: mePrimitiveType = D3DPT_LINESTRIP; break;
            default: mePrimitiveType = D3DPT_TRIANGLELIST; break;
            }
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
                                         const rw::math::vpu::Matrix44Affine lTransform, rw::RGBA lColourRGBA)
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

    void Debug3DImmediateRender::DrawSolidBox(rw::math::vpu::Vector3 lMin,
                                              rw::math::vpu::Vector3 lMax,
                                              rw::math::vpu::Matrix44Affine lTransform,
                                              rw::RGBA lColour)
    {
        Vector3 c[8];
        for (s32 i = 0; i < 8; ++i)
        {
            const rw::math::vpu::VectorIntrinsic lvLocal = { (i & 1) ? lMax.mV.x : lMin.mV.x,
                                     (i & 2) ? lMax.mV.y : lMin.mV.y,
                                     (i & 4) ? lMax.mV.z : lMin.mV.z, 0.0f };
            const Vector3 lLocal(lvLocal);
            c[i] = rw::math::vpu::TransformPoint(lTransform, lLocal);
        }
        DrawSolidQuad(c[0], c[1], c[3], c[2], lColour);
        DrawSolidQuad(c[4], c[6], c[7], c[5], lColour);
        DrawSolidQuad(c[0], c[4], c[5], c[1], lColour);
        DrawSolidQuad(c[2], c[3], c[7], c[6], lColour);
        DrawSolidQuad(c[0], c[2], c[6], c[4], lColour);
        DrawSolidQuad(c[1], c[5], c[7], c[3], lColour);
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
        DrawAngleRad(lPosition, lfAngle * (KF_PI / 180.0f), lColour);
    }

    void Debug3DImmediateRender::DrawAngleRad(rw::math::vpu::Vector3 lPosition,
                                              f32 lfAngle, rw::RGBA lColour)
    {
        // ARTIST 0x8281D620: its inlined SinCos is packed into X/Z as {sin, 0, cos}.
        const rw::math::vpu::VectorIntrinsic lvDirection = { std::sin(lfAngle), 0.0f, std::cos(lfAngle), 0.0f };
        const Vector3 lDirection(lvDirection);
        DrawLine(lPosition, Add3(lPosition, lDirection), lColour);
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

    void Debug3DImmediateRender::DrawCircle(rw::math::vpu::Vector3 lCentre,
                                            rw::math::vpu::Vector3 lNormal,
                                            f32 lfRadius, rw::RGBA lColour)
    {
        Vector3 lRight, lUp;
        MakePerpendicularBasis(lNormal, lRight, lUp);
        const s32 KI_SEGMENTS = 16;
        Vector3 lPrevious = Add3(lCentre, Scale3(lRight, lfRadius));
        for (s32 i = 1; i <= KI_SEGMENTS; ++i)
        {
            const f32 lfAngle = KF_TWO_PI * static_cast<f32>(i) / static_cast<f32>(KI_SEGMENTS);
            const Vector3 lCurrent = Add3(lCentre,
                Add3(Scale3(lRight, std::cos(lfAngle) * lfRadius),
                    Scale3(lUp, std::sin(lfAngle) * lfRadius)));
            DrawLine(lPrevious, lCurrent, lColour);
            lPrevious = lCurrent;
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
        liIndexOffset = 24;
        for (liVertexOffset = 2; liVertexOffset < 26; liVertexOffset += 8)
        {
            for (liIndex2 = 0; liIndex2 < 8; ++liIndex2)
            {
                const s32 liBaseIndex = liIndexOffset + liIndex2 * 6;
                maSphereIndices[liBaseIndex] = static_cast<u8>(liVertexOffset + liIndex2);
                maSphereIndices[liBaseIndex + 1] = static_cast<u8>(liVertexOffset + liIndex2 + 8);
                maSphereIndices[liBaseIndex + 2] = static_cast<u8>(liVertexOffset + liIndex2 + 1);
                maSphereIndices[liBaseIndex + 3] = static_cast<u8>(liVertexOffset + liIndex2 + 8);
                maSphereIndices[liBaseIndex + 4] = static_cast<u8>(liVertexOffset + liIndex2 + 9);
                maSphereIndices[liBaseIndex + 5] = static_cast<u8>(liVertexOffset + liIndex2 + 1);
                if (liIndex2 == 7)
                {
                    maSphereIndices[liBaseIndex + 4] = static_cast<u8>(liVertexOffset + liIndex2 + 1);
                    maSphereIndices[liBaseIndex + 2] = static_cast<u8>(liVertexOffset + liIndex2 + 1 - 8);
                    maSphereIndices[liBaseIndex + 5] = static_cast<u8>(liVertexOffset + liIndex2 + 1 - 8);
                }
            }
            liIndexOffset += 48;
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

    void Debug3DImmediateRender::DrawHollowSphere(rw::math::vpu::Vector3 lCentre,
                                                  f32 lfRadius, rw::RGBA lColour)
    {
        DrawSphere(lCentre, lfRadius, lColour);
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

    void Debug3DImmediateRender::DrawArrow(rw::math::vpu::Vector3 lFrom,
                                           rw::math::vpu::Vector3 lTo, rw::RGBA lColour)
    {
        DrawLine(lFrom, lTo, lColour);
        const Vector3 lDelta = Subtract3(lTo, lFrom);
        const f32 lfLength = Length3(lDelta);
        if (lfLength <= 0.000001f)
            return;

        const Vector3 lDirection = Scale3(lDelta, 1.0f / lfLength);
        const f32 lfHeadSize = (lfLength * 0.2f < 0.5f) ? lfLength * 0.2f : 0.5f;
        const Vector3 lHeadBase = Subtract3(lTo, Scale3(lDirection, lfHeadSize));
        Vector3 lRight, lUp;
        MakePerpendicularBasis(lDirection, lRight, lUp);
        lRight = Scale3(lRight, lfHeadSize * 0.5f);
        lUp = Scale3(lUp, lfHeadSize * 0.5f);
        const Vector3 a = Add3(lHeadBase, lRight);
        const Vector3 b = Subtract3(lHeadBase, lRight);
        const Vector3 c = Add3(lHeadBase, lUp);
        const Vector3 d = Subtract3(lHeadBase, lUp);
        DrawLine(a, lTo, lColour); DrawLine(b, lTo, lColour);
        DrawLine(c, lTo, lColour); DrawLine(d, lTo, lColour);
        DrawLine(a, c, lColour); DrawLine(c, b, lColour);
        DrawLine(b, d, lColour); DrawLine(d, a, lColour);
    }

    void Debug3DImmediateRender::DrawSolidArrow(rw::math::vpu::Vector3 lFrom,
                                                rw::math::vpu::Vector3 lTo,
                                                rw::RGBA lColour)
    {
        // ARTIST 0x8281E968: line shaft, then a capped head whose length is
        // min(totalLength*0.2, 0.5) and half-width is half that length. Each of the two
        // perpendicular fins is emitted in both windings so it remains visible with culling.
        DrawLine(lFrom, lTo, lColour);
        const Vector3 lDelta = Subtract3(lTo, lFrom);
        const f32 lfLength = Length3(lDelta);
        if (lfLength <= 0.000001f)
            return;

        const Vector3 lDirection = Scale3(lDelta, 1.0f / lfLength);
        const f32 lfHeadSize = (lfLength * 0.2f < 0.5f) ? lfLength * 0.2f : 0.5f;
        const Vector3 lHeadBase = Subtract3(lTo, Scale3(lDirection, lfHeadSize));
        Vector3 lRight, lUp;
        MakePerpendicularBasis(lDirection, lRight, lUp);
        lRight = Scale3(lRight, lfHeadSize * 0.5f);
        lUp = Scale3(lUp, lfHeadSize * 0.5f);

        const Vector3 lRightA = Add3(lHeadBase, lRight);
        const Vector3 lRightB = Subtract3(lHeadBase, lRight);
        DrawSolidTriangle(lRightA, lRightB, lTo, lColour);
        DrawSolidTriangle(lRightB, lRightA, lTo, lColour);

        const Vector3 lUpA = Add3(lHeadBase, lUp);
        const Vector3 lUpB = Subtract3(lHeadBase, lUp);
        DrawSolidTriangle(lUpA, lUpB, lTo, lColour);
        DrawSolidTriangle(lUpB, lUpA, lTo, lColour);
    }

    void Debug3DImmediateRender::DrawCylinder(rw::math::vpu::Vector3 lStart,
                                              rw::math::vpu::Vector3 lEnd,
                                              f32 lfRadius, rw::RGBA lColour)
    {
        const Vector3 lAxis = Normalise(Subtract3(lEnd, lStart));
        Vector3 lRight, lUp;
        MakePerpendicularBasis(lAxis, lRight, lUp);
        const s32 KI_SEGMENTS = 16;
        Vector3 lPreviousStart = Add3(lStart, Scale3(lRight, lfRadius));
        Vector3 lPreviousEnd = Add3(lEnd, Scale3(lRight, lfRadius));
        for (s32 i = 1; i <= KI_SEGMENTS; ++i)
        {
            const f32 lfAngle = KF_TWO_PI * static_cast<f32>(i) / KI_SEGMENTS;
            const Vector3 lOffset = Add3(Scale3(lRight, std::cos(lfAngle) * lfRadius),
                                         Scale3(lUp, std::sin(lfAngle) * lfRadius));
            const Vector3 lCurrentStart = Add3(lStart, lOffset);
            const Vector3 lCurrentEnd = Add3(lEnd, lOffset);
            DrawLine(lPreviousStart, lCurrentStart, lColour);
            DrawLine(lPreviousEnd, lCurrentEnd, lColour);
            DrawLine(lPreviousStart, lPreviousEnd, lColour);
            lPreviousStart = lCurrentStart;
            lPreviousEnd = lCurrentEnd;
        }
    }

    void Debug3DImmediateRender::DrawCapsule(rw::math::vpu::Vector3 lStart,
                                             rw::math::vpu::Vector3 lEnd,
                                             f32 lfRadius, rw::RGBA lColour)
    {
        DrawCylinder(lStart, lEnd, lfRadius, lColour);
        DrawSphere(lStart, lfRadius, lColour);
        DrawSphere(lEnd, lfRadius, lColour);
    }

    void Debug3DImmediateRender::DrawText(rw::math::vpu::Vector3 lWorldPosition,
                                          const char* lpcText, f32 lfScale,
                                          rw::RGBA lColour)
    {
        // ARTIST 8281FCB8..8281FE78: project to the vector font's normalised
        // coordinates and record its strokes in this renderer's existing block.
        SetProjectionMode(E_PROJECTION_2D);
#if defined(_XBOX)
        // ARTIST 8281FCDC..8281FDD8: three VMX fused projection steps and
        // vrefp followed by two Newton refinements for each projected lane.
        const __vector4 world = __lvx(&lWorldPosition, 0);
        const __vector4 x = __vspltw(world, 0);
        const __vector4 y = __vspltw(world, 1);
        const __vector4 z = __vspltw(world, 2);
        const __vector4 row0 = __lvx(&mViewProjectionMatrix.xAxis, 0);
        const __vector4 row1 = __lvx(&mViewProjectionMatrix.yAxis, 0);
        const __vector4 row2 = __lvx(&mViewProjectionMatrix.zAxis, 0);
        const __vector4 row3 = __lvx(&mViewProjectionMatrix.wAxis, 0);
        const __vector4 clip = __vmaddfp(row2, z, __vmaddfp(row1, y, __vmaddfp(row0, x, row3)));
        __declspec(align(16)) f32 values[4];
        __stvx(clip, values, 0);
        if (values[2] < 0.001f) return;
        const __vector4 depth = __vspltw(clip, 2);
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        __vector4 inv = __vrefp(depth);
        inv = __vmaddfp(inv, __vnmsubfp(inv, depth, one), inv);
        inv = __vmaddfp(inv, __vnmsubfp(inv, depth, one), inv);
        const __vector4 projected = __vmulfp(clip, inv);
        __stvx(projected, values, 0);
        const f32 lfProjectedX = values[0];
        __declspec(align(16)) f32 negative[4] = {-1.0f, -1.0f, -1.0f, -1.0f};
        __stvx(__vmulfp(projected, __lvx(negative, 0)), values, 0);
        const f32 lfProjectedY = values[1];
        const f32 lfTextSize = lfScale / (mfVirtualScreenHeight * 0.5f);
#else
        const auto Flush = [](f32 lfValue)
        {
            return std::fpclassify(lfValue) == FP_SUBNORMAL
                ? std::copysign(0.0f, lfValue) : lfValue;
        };
        const auto MultiplyAdd = [&](f32 lfA, f32 lfB, f32 lfC)
        {
            return Flush(std::fmaf(Flush(lfA), Flush(lfB), Flush(lfC)));
        };
        // 8281FCEC/FD14/FD20 fuse each row in x, y, z order, starting at row3.
        const auto ProjectLane = [&](f32 lfX, f32 lfY, f32 lfZ, f32 lfW)
        {
            return MultiplyAdd(lfZ, lWorldPosition.z,
                MultiplyAdd(lfY, lWorldPosition.y, MultiplyAdd(lfX, lWorldPosition.x, lfW)));
        };
        const Matrix44& lrMatrix = mViewProjectionMatrix;
        const ClipPoint lClip = {
            ProjectLane(lrMatrix.xAxis.x, lrMatrix.yAxis.x, lrMatrix.zAxis.x, lrMatrix.wAxis.x),
            ProjectLane(lrMatrix.xAxis.y, lrMatrix.yAxis.y, lrMatrix.zAxis.y, lrMatrix.wAxis.y),
            ProjectLane(lrMatrix.xAxis.z, lrMatrix.yAxis.z, lrMatrix.zAxis.z, lrMatrix.wAxis.z),
            ProjectLane(lrMatrix.xAxis.w, lrMatrix.yAxis.w, lrMatrix.zAxis.w, lrMatrix.wAxis.w),
        };
        if (lClip.z < 0.001f)
            return;
        // 8281FD48..FDA8 and FDC4..FDD4 independently refine vrefp twice.
        // Keep the unconditional refinements for zero, infinity and NaN too.
        const auto RefinedReciprocal = [&](f32 lfValue)
        {
            lfValue = Flush(lfValue);
            // FLAG (model): correctly rounded vrefp seed; hardware estimate ULPs
            // and NaN payloads remain unverified. VMX operands/results flush.
            f32 lfEstimate = Flush(static_cast<f32>(1.0 / static_cast<f64>(lfValue)));
            for (s32 liStep = 0; liStep < 2; ++liStep)
            {
                const f32 lfDifference = MultiplyAdd(lfEstimate, lfValue, -1.0f);
                const f32 lfError = lfDifference != lfDifference ? lfDifference : -lfDifference;
                lfEstimate = MultiplyAdd(lfEstimate, lfError, lfEstimate);
            }
            return lfEstimate;
        };
        const f32 lfInvZForX = RefinedReciprocal(lClip.z);
        const f32 lfInvZForY = RefinedReciprocal(lClip.z);
        const f32 lfTextSize = lfScale / (mfVirtualScreenHeight * 0.5f);
        const f32 lfProjectedX = Flush(lClip.x * lfInvZForX);
        const f32 lfProjectedY = -Flush(lClip.y * lfInvZForY);
#endif
        SetDrawingMode(E_DRAWING_LINES);
        mVectorFont.SetSize(Make2(lfTextSize, lfTextSize, 0.0f, 0.0f));
        mVectorFont.Print(lfProjectedX, lfProjectedY,
                          lpcText, lColour);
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
