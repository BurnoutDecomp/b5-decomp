// =============================================================================
// CgsGraphics::Im2dRenderBuffer command writers (ledger key
// class:CgsGraphics::Im2dRenderBuffer) -- the four clip-mask / boost-bar /
// static-batch command writers the X360 Im2dRenderBuffer (the
// <Basic2dColouredTexturedVertex> instantiation of ImRenderBuffer<V>) appends to
// its open command stream. Faithfully decompiled from BURNOUT_X360_ARTIST.XEX:
//
//   Im2dRenderBuffer::PushMask                             @0x82450030
//   Im2dRenderBuffer::PopMask                              @0x824501C8
//   Im2dRenderBuffer::PushBoostBarColours                  @0x824502A8
//   Im2dRenderBuffer::BatchTransformTextureBlendRenderStatic @0x8246F7D0
//
// Dispatch @0x827F9BA0 consumes the complete native stream, including the
// 32-byte clear record and its by-value colour at +16. Derived writers retain
// their native block assertions, overflow rewind and cache prewarm.
// =============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBuffer.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm2dRenderBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2d.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelbuffer.h"
#include <ppcintrinsics.h>
#include <cstring>

namespace CgsGraphics
{

    // DecFIGS CgsIm2dRenderBuffer.cpp:38 (one lpCommand per case, :59..:187), ARTIST 0x827F9BA0.
    void Im2dRenderBuffer::Dispatch(Im2d* lpImRenderer) const
    {
        const ImCommand* lpCurrentCommand = GetFirstCommand();
        while (lpCurrentCommand != 0)
        {
            switch (lpCurrentCommand->muType)
            {
            case 0:
                lpImRenderer->BeginRendering();
                break;
            case 1:
                lpImRenderer->EndRendering();
                break;
            case 2:
            {
                const ImCommandRenderPrimitives<Basic2dColouredTexturedVertex>* lpCommand = static_cast<const ImCommandRenderPrimitives<Basic2dColouredTexturedVertex>*>(lpCurrentCommand);
                lpImRenderer->Render(lpCommand->mePrimitiveType, lpCommand->mpVertices, lpCommand->muNumVertices);
                break;
            }
            case 3:
            {
                const ImCommandSetStateBlend* lpCommand = static_cast<const ImCommandSetStateBlend*>(lpCurrentCommand);
                lpImRenderer->SetState(lpCommand->mpBlendState);
                break;
            }
            case 4:
            {
                const ImCommandSetStateDepthStencil* lpCommand = static_cast<const ImCommandSetStateDepthStencil*>(lpCurrentCommand);
                lpImRenderer->SetState(lpCommand->mpDepthStencilState);
                break;
            }
            case 5:
            {
                const ImCommandSetStateDepthStencilStencilRef* lpCommand = static_cast<const ImCommandSetStateDepthStencilStencilRef*>(lpCurrentCommand);
                lpImRenderer->SetState(lpCommand->mpDepthStencilState, lpCommand->muStencilRef);
                break;
            }
            case 6:
            {
                const ImCommandSetStateRasterizer* lpCommand = static_cast<const ImCommandSetStateRasterizer*>(lpCurrentCommand);
                lpImRenderer->SetState(lpCommand->mpRasterizerState);
                break;
            }
            case 7:
            {
                const ImCommandSetStateRenderTarget* lpCommand = static_cast<const ImCommandSetStateRenderTarget*>(lpCurrentCommand);
                lpImRenderer->SetState(lpCommand->mpRenderTargetState);
                break;
            }
            case 8:
            {
                const ImCommandSetStateSampler* lpCommand = static_cast<const ImCommandSetStateSampler*>(lpCurrentCommand);
                lpImRenderer->SetState(lpCommand->mpSamplerState);
                break;
            }
            case 9:
            {
                const ImCommandSetStateTexture* lpCommand = static_cast<const ImCommandSetStateTexture*>(lpCurrentCommand);
                lpImRenderer->SetState(lpCommand->mpTextureState);
                break;
            }
            case 10:
            {
                const ImCommandSetTexture* lpCommand = static_cast<const ImCommandSetTexture*>(lpCurrentCommand);
                lpImRenderer->SetTexture(lpCommand->mpTexture);
                break;
            }
            case 16:
            {
                const ImCommandSetTransform* lpCommand = static_cast<const ImCommandSetTransform*>(lpCurrentCommand);
                lpImRenderer->SetTransform(lpCommand->mTransform);
                break;
            }
            case 17:
            {
                const ImCommandPushMaskTextureState<Basic2dColouredTexturedVertex>* lpCommand = static_cast<const ImCommandPushMaskTextureState<Basic2dColouredTexturedVertex>*>(lpCurrentCommand);
                lpImRenderer->PushMask(const_cast<renderengine::TextureState*>(lpCommand->mpTextureState), 0, lpCommand->mpVertices);
                break;
            }
            case 18:
            {
                const ImCommandPushMaskTexture<Basic2dColouredTexturedVertex>* lpCommand = static_cast<const ImCommandPushMaskTexture<Basic2dColouredTexturedVertex>*>(lpCurrentCommand);
                lpImRenderer->PushMask(0, lpCommand->mpTexture, lpCommand->mpVertices);
                break;
            }
            case 19:
                lpImRenderer->PopMask();
                break;
            case 20:
            {
                const ImCommandSetTransformBasic* lpCommand = static_cast<const ImCommandSetTransformBasic*>(lpCurrentCommand);
                lpImRenderer->SetTransform(lpCommand->mOrigin, lpCommand->mRight, lpCommand->mUp, lpCommand->mfZ);
                break;
            }
            case 21:
            {
                const ImCommandPushBoostBarColours* lpCommand = static_cast<const ImCommandPushBoostBarColours*>(lpCurrentCommand);
                lpImRenderer->PushBoostBarColours(lpCommand->mv3OuterColour, lpCommand->mv3InnerColour);
                break;
            }
            case 11:
            {
                const ImCommandSetViewport* lpCommand = static_cast<const ImCommandSetViewport*>(lpCurrentCommand);
                renderengine::ViewportParameters lViewportParams;
                lViewportParams.SetRectangle(lpCommand->mu32StartPosX, lpCommand->mu32StartPosY, lpCommand->mu32Width, lpCommand->mu32Height);
                D3DDevice_SetViewportF(gpD3DDevice, &lViewportParams);
                break;
            }
            case 12:
            {
                const ImCommandSetScissor* lpCommand = static_cast<const ImCommandSetScissor*>(lpCurrentCommand);
                renderengine::ScissorRectParameters lScissorParams;
                lScissorParams.SetRectangle(lpCommand->mu32StartPosX, lpCommand->mu32StartPosY, lpCommand->mu32Width, lpCommand->mu32Height);
                D3DDevice_SetScissorRect(gpD3DDevice, &lScissorParams);
                break;
            }
            case 13:
            {
                const ImCommandSetClear* lpCommand = static_cast<const ImCommandSetClear*>(lpCurrentCommand);
                renderengine::Device::Clear(lpCommand->mClearParams, renderengine::RenderTargetState::TARGETID_COLOR_ALL);
                break;
            }
            case 15:
            {
                const ImCommandSetShaderProgram* lpCommand = static_cast<const ImCommandSetShaderProgram*>(lpCurrentCommand);
                lpImRenderer->SetProgram(lpCommand->mi8ShaderProgram);
                break;
            }
            case 22:
            {
                const ImCommandBatchTransformTextureBlendRender<Basic2dColouredTexturedVertex>* lpCommand = static_cast<const ImCommandBatchTransformTextureBlendRender<Basic2dColouredTexturedVertex>*>(lpCurrentCommand);
                lpImRenderer->SetTransform(lpCommand->mTransform);
                if (lpCommand->mu8Flags & 1)
                    lpImRenderer->SetTexture(lpCommand->mpTexture);
                if (lpCommand->mu8Flags & 2)
                    lpImRenderer->SetState(lpCommand->mpBlendState);
                lpImRenderer->Render(lpCommand->mePrimitiveType, lpCommand->mpVertices, lpCommand->muNumVertices);
                break;
            }
            case 14:
            {
                const ImCommandResolve* lpCommand = static_cast<const ImCommandResolve*>(lpCurrentCommand);
                if (lpCommand->mbResolve)
                    lpCommand->mpPixelBuffer->Xbox2ResolveTo(lpCommand->mpTexture, 0, 0, 0, 0, 0, 0, 1.0f, 0);
                break;
            }
            default:
                break;
            }
            lpCurrentCommand = GetNextCommand(lpCurrentCommand);
        }
    }

    // ARTIST 0x8244FF30 (DecFIGS CgsIm2dRenderBuffer.h:161, local lpCommand): the opcode-16 /
    // 80-byte record is allocated inline on the base subobject at this+4.
    void Im2dRenderBuffer::SetTransform(const Im2dTransform& lTransform)
    {
        ImCommandSetTransform* lpCommand =
            static_cast<ImCommandSetTransform*>(AllocateCommand(IM_CMD_SET_TRANSFORM, sizeof(ImCommandSetTransform)));
        if (lpCommand)
            lpCommand->mTransform = lTransform;
    }

    // ARTIST824501C8: the command buffer is the base subobject at this+4.
    void Im2dRenderBuffer::PopMask()
    {
        AllocateCommand(IM_CMD_END_MASK, ImCommandRecord<ImCommandPopMask>::KU_BYTES);
    }

    void Im2dRenderBuffer::BatchTransformTextureBlendRenderStatic(
        const Im2dTransform& lTransform, renderengine::Texture* lpTexture,
        const renderengine::BlendState* lpBlendState, renderengine::PrimitiveType lePrimitiveType,
        const Basic2dColouredTexturedVertex* lpVertices, u32 luNumVertices, u8 luFlags)
    {
        ImCommandBatchTransformTextureBlendRender<Basic2dColouredTexturedVertex>* lpCommand =
            static_cast<ImCommandBatchTransformTextureBlendRender<Basic2dColouredTexturedVertex>*>(
                AllocateCommand(IM_CMD_BATCH_TRANSFORM_TEXTURE_BLEND_RENDER,
                    sizeof(ImCommandBatchTransformTextureBlendRender<Basic2dColouredTexturedVertex>)));
        if (lpCommand)
        {
            lpCommand->mTransform = lTransform;
            lpCommand->mpTexture = lpTexture;
            lpCommand->mpBlendState = lpBlendState;
            lpCommand->mePrimitiveType = lePrimitiveType;
            lpCommand->mpVertices = lpVertices;
            lpCommand->muNumVertices = luNumVertices;
            lpCommand->mu8Flags = luFlags;
        }
    }

    // ARTIST 0x8246F638 (DecFIGS CgsIm2dRenderBuffer.h:195-200): the command is appended first, then
    // two vertices are carved from the vertex stream; both must exist before anything is stored.
    void Im2dRenderBuffer::PushMask(renderengine::Texture* lpTexture,
        const Basic2dColouredTexturedVertex* lpVertices)
    {
        ImCommandPushMaskTexture<Basic2dColouredTexturedVertex>* lpCommand =
            static_cast<ImCommandPushMaskTexture<Basic2dColouredTexturedVertex>*>(
                AllocateCommand(IM_CMD_PUSH_MASK_GEOMETRY,
                    ImCommandRecord<ImCommandPushMaskTexture<Basic2dColouredTexturedVertex> >::KU_BYTES));
        Basic2dColouredTexturedVertex* lpDestVertices = AllocVertices(2);
        if (!lpDestVertices)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Im2dRenderBuffer: Push Mask, we have run out of vertex buffer space...",
                CGS_ASSERT_LOCATION("..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/ImRenderBuffer/CgsIm2dRenderBuffer.h", 200));
            CgsDev::Assert::EndAssert();
        }
        if (lpCommand && lpDestVertices)
        {
            lpCommand->mpTexture = lpTexture;
            lpCommand->mpVertices = lpDestVertices;
            // ARTIST 0x8246F79C-0x8246F7C4 copies the two 20-byte vertices as one ten-word counted loop.
            std::memcpy(lpDestVertices, lpVertices, 2 * sizeof(Basic2dColouredTexturedVertex));
        }
    }

    // -------------------------------------------------------------------------
    // PushMask @0x82450030 - push a clip mask built from a 2-vertex screen-space
    // corner run bound to lpTextureState. The X360 body appends the 16-byte
    // {muType=17} command FIRST (or rewinds on command-buffer overflow, leaving the
    // command slot null), then carves the 2-vertex (40-byte) corner run from the
    // vertex stream (the inline equivalent of AllocVertices(2); a vertex overflow
    // leaves the run null), and only when BOTH the command slot and the run are
    // valid stamps the state @ +8, the run pointer @ +12, and copies the two
    // corners into the run. The +8 slot is the DWARF :191 TextureState binding --
    // the one X360 caller, BrnGui::SetMaskRect @0x82450BE0, passes a resolved
    // renderengine::TextureState* (see the header note).
    // -------------------------------------------------------------------------
    template <typename V>
    void ImRenderBuffer<V>::PushMask(const renderengine::TextureState* lpTextureState,
                                     const V* lpaMaskVertices)
    {
        // RECORD SIZE: console literal 16 (two 4-byte payload words); both payload members
        // are POINTERS, so the x64 record is 24 and the reserved stride 32. Same widening
        // trap as PushMaskGeometry - see ImCommandRecord in CgsImRenderBufferTemplate.h.
        const u32 luRecord = ImCommandRecord<ImCommandPushMaskTextureState<V> >::KU_BYTES;

        const u32 luPos = mpWriteBuffer->muCommandBufferWritePos;
        ImCommandPushMaskTextureState<V>* lpCommand = 0;
        if (muCommandBufferSize >= luPos + luRecord)
        {
            lpCommand = reinterpret_cast<ImCommandPushMaskTextureState<V>*>(
                mpWriteBuffer->mpu8CommandBuffer + luPos);
            lpCommand->muSize = luRecord;
            lpCommand->muType = IM_CMD_PUSH_MASK;                             // 17
            mpWriteBuffer->muCommandBufferWritePos = luPos + luRecord;
        }
        else
        {
            SetBufferFullRewindToLastEndRender();
        }

        // The 2-vertex corner run (X360: an inline carve of 40 == 2*sizeof(V) bytes from the
        // vertex stream; AllocVertices(2) is the identical size-checked bump-allocate).
        V* lpRun = AllocVertices(2u);

        // Only stamp the payload + copy the corners when both the command slot and the run
        // carved successfully (the guest's `if (v9 && v10)` guard).
        if (lpCommand != 0 && lpRun != 0)
        {
            lpCommand->mpTextureState = lpTextureState;
            lpCommand->mpVertices     = lpRun;
            lpRun[0] = lpaMaskVertices[0];   // min corner {pos, colour, uv}
            lpRun[1] = lpaMaskVertices[1];   // max corner {pos, colour, uv}
        }
    }

    // -------------------------------------------------------------------------
    // PopMask @0x824501C8 - pop/clear the current clip mask: a 16-byte header-only
    // {muType=19, muSize=16} record (overflow rewinds like the other writers). Same
    // opcode + record as EndMask (a different X360 call site emitting the same op).
    // -------------------------------------------------------------------------
    template <typename V>
    void ImRenderBuffer<V>::PopMask()
    {
        const u32 luRecord = ImCommandRecord<ImCommandPopMask>::KU_BYTES;   // 16, as on console

        const u32 luPos = mpWriteBuffer->muCommandBufferWritePos;
        if (muCommandBufferSize >= luPos + luRecord)
        {
            ImCommand* lpCommand = reinterpret_cast<ImCommand*>(
                mpWriteBuffer->mpu8CommandBuffer + luPos);
            lpCommand->muSize = luRecord;
            lpCommand->muType = IM_CMD_END_MASK;                             // 19 (== pop/clear mask)
            mpWriteBuffer->muCommandBufferWritePos = luPos + luRecord;
        }
        else
        {
            SetBufferFullRewindToLastEndRender();
        }
    }

    // -------------------------------------------------------------------------
    // Shared command writer for the boost-bar colour pair: append a 48-byte
    // {muType=21, muSize=48} record carrying two 16-byte vectors at +16/+32.
    // The derived ARTIST API at 0x824502A8 takes Vector3 values in V1/V2 and
    // forwards their complete lanes here; current host callers keep Vector4 refs.
    // -------------------------------------------------------------------------
    template <typename V>
    void ImRenderBuffer<V>::PushBoostBarColours(const rw::math::vpu::Vector4& lrColour0,
                                                const rw::math::vpu::Vector4& lrColour1)
    {
        CGS_STATIC_ASSERT((ImCommandRecord<ImCommandPushBoostBarColours>::KU_BYTES == 48u),
                      "console record size 48");
        const u32 luRecord = ImCommandRecord<ImCommandPushBoostBarColours>::KU_BYTES;

        const u32 luPos = mpWriteBuffer->muCommandBufferWritePos;
        if (muCommandBufferSize >= luPos + luRecord)
        {
            ImCommandPushBoostBarColours* lpCommand = reinterpret_cast<ImCommandPushBoostBarColours*>(
                mpWriteBuffer->mpu8CommandBuffer + luPos);
            lpCommand->muSize = luRecord;
            lpCommand->muType = IM_CMD_PUSH_BOOST_BAR_COLOURS;               // 21
            mpWriteBuffer->muCommandBufferWritePos = luPos + luRecord;
            lpCommand->mv3OuterColour = rw::math::vpu::Vector3(lrColour0.mV);   // v1 -> +16
            lpCommand->mv3InnerColour = rw::math::vpu::Vector3(lrColour1.mV);   // v2 -> +32
        }
        else
        {
            SetBufferFullRewindToLastEndRender();
        }
    }

    // ARTIST 0x824502A8 takes Vector3 values in V1/V2, copies both complete
    // 128-bit registers, and stores them at +16/+32 in the 48-byte command. The
    // host Vector3 is the same 16-byte VPU storage (its W lane is unused, but the
    // console copies it); preserve every lane through the existing typed writer.
    void Im2dRenderBuffer::PushBoostBarColours(rw::math::vpu::Vector3 lv3OuterColour,
                                               rw::math::vpu::Vector3 lv3InnerColour)
    {
        ImCommandPushBoostBarColours* lpCommand = static_cast<ImCommandPushBoostBarColours*>(
            AllocateCommand(IM_CMD_PUSH_BOOST_BAR_COLOURS, sizeof(ImCommandPushBoostBarColours)));
        if (lpCommand)
        {
            lpCommand->mv3OuterColour = lv3OuterColour;
            lpCommand->mv3InnerColour = lv3InnerColour;
        }
    }

    // -------------------------------------------------------------------------
    // BatchTransformTextureBlendRenderStatic @0x8246F7D0 - append a "set-transform +
    // bound texture/blend + draw a static vertex run" batch: a 112-byte {muType=22,
    // muSize=112} record. The X360 body copies the 64-byte Im2dTransform into the
    // record at +16 (four lvx/stvx, same as SetTransform), then stores the six
    // trailing args -- texture (a3) @ +80, blend state (a4) @ +84, primitive type
    // (a5) @ +88, static vertices (a6) @ +92, vertex count (a7) @ +96, flag byte
    // (a8) @ +100. Reconstructed by name (the trailing pointers widen on x64).
    // Overflow rewinds. The lvx128/stvx128 are pure 16-byte payload copies (no VMX
    // math) -- fully paraphrased, nothing to FLAG.
    // -------------------------------------------------------------------------
    template <typename V>
    void ImRenderBuffer<V>::BatchTransformTextureBlendRenderStatic(
        const Im2dTransform& lrTransform,
        renderengine::Texture* lpTexture,
        const renderengine::BlendState* lpBlendState,
        renderengine::PrimitiveType lePrimitiveType,
        const V* lpVertices,
        u32 luNumVertices,
        u8 lu8Flags)
    {
        // RECORD SIZE: console literal 112. Three of the six trailing payload members are
        // POINTERS, so the x64 record is 120 and the reserved stride 128 - transcribing 112
        // would let the vertex count + flag byte spill into the next record. See
        // ImCommandRecord in CgsImRenderBufferTemplate.h.
        const u32 luRecord = ImCommandRecord<ImCommandBatchTransformTextureBlendRender<V> >::KU_BYTES;

        const u32 luPos = mpWriteBuffer->muCommandBufferWritePos;
        if (muCommandBufferSize >= luPos + luRecord)
        {
            ImCommandBatchTransformTextureBlendRender<V>* lpCommand =
                reinterpret_cast<ImCommandBatchTransformTextureBlendRender<V>*>(
                    mpWriteBuffer->mpu8CommandBuffer + luPos);
            lpCommand->muType = IM_CMD_BATCH_TRANSFORM_TEXTURE_BLEND_RENDER;  // 22
            lpCommand->muSize = luRecord;
            mpWriteBuffer->muCommandBufferWritePos = luPos + luRecord;
            lpCommand->mTransform      = lrTransform;      // -> +16 (64-byte copy)
            lpCommand->mpTexture       = lpTexture;        // a3 -> +80
            lpCommand->mpBlendState    = lpBlendState;     // a4 -> +84
            lpCommand->mePrimitiveType = lePrimitiveType;  // a5 -> +88
            lpCommand->mpVertices      = lpVertices;       // a6 -> +92
            lpCommand->muNumVertices   = luNumVertices;    // a7 -> +96
            lpCommand->mu8Flags        = lu8Flags;         // a8 -> +100
        }
        else
        {
            SetBufferFullRewindToLastEndRender();
        }
    }

    // -------------------------------------------------------------------------
    // Explicit instantiation (PER MEMBER) for the screen-space 2D buffer the Apt/
    // Flapt/GUI rasteriser fills -- the <Basic2dColouredTexturedVertex> instance the
    // X360 Im2dRenderBuffer bodies above were read from. Only the four members THIS
    // TU owns are instantiated. Generic members are instantiated individually in
    // CgsImRenderBufferTemplate.cpp; no whole-struct instantiation crosses TU bodies.
    // -------------------------------------------------------------------------
    template void ImRenderBuffer<Basic2dColouredTexturedVertex>::PushMask(
        const renderengine::TextureState*, const Basic2dColouredTexturedVertex*);
    template void ImRenderBuffer<Basic2dColouredTexturedVertex>::PopMask();
    template void ImRenderBuffer<Basic2dColouredTexturedVertex>::PushBoostBarColours(
        const rw::math::vpu::Vector4&, const rw::math::vpu::Vector4&);
    template void ImRenderBuffer<Basic2dColouredTexturedVertex>::BatchTransformTextureBlendRenderStatic(
        const Im2dTransform&, renderengine::Texture*, const renderengine::BlendState*,
        renderengine::PrimitiveType, const Basic2dColouredTexturedVertex*, u32, u8);
}

#undef CGS_ARTIST_FILE
