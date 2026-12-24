#pragma once

#ifndef CGS_ARTIST_IM_RENDER_BUFFER_HEADER
#define CGS_ARTIST_IM_RENDER_BUFFER_HEADER "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBuffer.h"
#endif

#include "types.hpp"
#include <ppcintrinsics.h>
#include <cstring>
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "rw/rwcore_structs.h"                                       // rw::IResourceAllocator / ResourceDescriptor / Resource
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"  // renderengine::PrimitiveType / Texture / TextureState fwd-decls
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h"  // CgsGraphics::Basic2dColouredTexturedVertex
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredVertex.h"  // CgsGraphics::BasicColouredVertex
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredTexturedVertex.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h"  // CgsGraphics::Im2dTransform (the SetTransform command payload)

// =============================================================================
// CgsGraphics::ImRenderBuffer<V> - the immediate-mode command/vertex render buffer.
//
// This is the FAITHFUL templated buffer the X360/PS3 immediate renderers (Im2d /
// Im3d / Im3dUntex) fill and submit. It is a double-buffered (write / dispatch)
// command stream paired with a parallel vertex stream: a producer thread opens a
// BeginRendering block, appends typed ImCommands (set-state / set-texture / draw-
// primitives / set-program / ...) interleaved with vertex runs, closes the block
// with EndRendering, then Swap()s so the consumer ("Dispatch") walks the now-frozen
// dispatch buffer command-by-command and re-issues each command to the GPU device.
//
// LAYOUT + METHOD SET: DecFIGS PS3 DWARF (CgsImRenderBuffer.h) - the authoritative
// member names/order. Console (PS3, 4-byte ptr) byte-offsets are documented as
// [c:0xNN]; reconstructed here x64-native (8-byte ptrs).
// BODIES: PS3 External ELF dossiers for the <Basic2dColouredTexturedVertex>
// instantiation (Prepare @0x1EC844, Clear @0x1EA7D4, Swap @0x1EA834, Construct
// @0x1EA6F0, BeginRendering @0x24DD6C, EndRendering @0x24EF0C, AllocVertices
// @0x24DAE8, Render @0x24EDE0, RenderFromStaticVertexBuffer @0x5CF45C, SetTexture
// @0x24ED54, SetProgram @0x24ECC8, RenderStart @0x57E0A0, RenderEnd @0x57E5DC,
// GetFirstCommand @0x57E024, GetNextCommand @0x57E040, IsInARenderingBlock @0x5CEEA0,
// SetBufferFullRewindToLastEndRender @0x24DD54). Cross-checked vs the X360 ARTIST
// addresses noted in the task.
//
// A SECOND instantiation, <BasicColouredVertex> (the untextured 3D buffer behind
// CgsGraphics::Im3dUntex / Im3dRenderBufferUntex), is X360-ARTIST-attested for a
// subset of members (ledger key `class:CgsGraphics::BasicColouredVertex>`):
// Prepare @0x824045B0, BeginRendering @0x82459650, EndRendering @0x82459738,
// Render @0x82459828, SetState(RasterizerState*) @0x824599C0, SetTransform
// @0x82459CA8, Swap @0x823F9558, SetBufferFullRewindToLastEndRender @0x82449310.
// Every one of these X360 bodies byte-matches this template's PS3-sourced layout
// (mpWriteBuffer @32, mpDispatchBuffer @36, muVertexBufferSize @44,
// muCommandBufferSize @48, mbInRenderBlock @52, muLastEndRenderPos @60,
// mbBufferIsFull @64, mbFailGracefully @65 - console byte offsets), confirming this
// is the SAME ImRenderBuffer<V> template, not a fork. Only the X360-attested members
// are explicitly instantiated for <BasicColouredVertex> (see the .cpp) - the wave-30
// lesson: per-member instantiation, never a blind whole-struct `template struct`.
// (AddProgram / Construct / SetProgram / EndRendering / SetTransform(const void*) for
// `CgsGraphics::BasicColouredVertex>` belong to a DIFFERENT template, ImRenderer<V> -
// see CgsIm3dUntex.cpp - NOT this one; the ledger's flat function-name grouping
// conflated the two instantiations under one TU id.)
//
// The actual GPU submission (ImRenderBuffer<V>::Dispatch / Im2dRenderBuffer::Dispatch
// @0x575BD4) is the PLATFORM LEAF: on the PS3 it writes the RSX push-buffer through
// gCellGcmCurrentContext and shadow::Device, on the X360 the D3D ring. That device
// flush is NOT reconstructed here (see // FLAG in the .cpp); the portable shape -
// the command/vertex storage, the block bookkeeping, the command opcode encoding,
// the rewind-on-full logic, the double-buffer swap, and the command-walk
// (GetFirstCommand/GetNextCommand) the dispatcher drives - IS faithfully decompiled.
// =============================================================================

namespace renderengine
{
    class BlendState;
    class DepthStencilState;
    class RasterizerState;
    class RenderTargetState;
    class SamplerState;
    class TextureState;
    struct ClearColorParameters;
}

namespace CgsGraphics
{
    // -------------------------------------------------------------------------
    // ImCommand - the base header every command in the stream begins with.
    // DWARF CgsImRenderBuffer.h:67. muType is the opcode (see EImCommandType);
    // muSize is the byte length of THIS command record (header + payload, rounded
    // up to the command alignment) so GetNextCommand can stride to the next record.
    // [c:0x00 muType] [c:0x04 muSize] -- 8 bytes, layout identical on x64.
    // -------------------------------------------------------------------------
    struct ImCommand
    {
        u32 muType;   // [c:0x00] EImCommandType opcode
        u32 muSize;   // [c:0x04] size in bytes of this command record (stride to next)
    };

    // -------------------------------------------------------------------------
    // The command-record stride, DERIVED rather than transcribed.
    //
    // Every console writer stores a LITERAL byte count into ImCommand::muSize and bumps
    // the write position by the same number: 16 for a header-only or single-word-payload
    // record, 32 for RenderPrimitives, 48 for PushBoostBarColours, 80 for SetTransform,
    // 112 for the FLAPT batch. Those literals are that record's struct size rounded up to
    // the writers' 16-byte command alignment - GetNextCommand strides by muSize, so the
    // record size and the stride are necessarily the same number.
    //
    // On the x64 target the payload POINTERS are 8 bytes wide, so some records no longer
    // fit their console literal. Transcribing the literal breaks the stream twice over:
    // the widened payload stores run PAST the reserved slot into the next record, and
    // GetNextCommand strides into the middle of the record it just read. That is exactly
    // what the Apt clip-mask ops did - {texture, corner-run} is two words (16 B) on
    // console but two pointers (24 B) here, so PushMaskGeometry's corner-run store landed
    // on the following record's header and Dispatch then read a {muType,muSize} pair back
    // as the corner-run pointer (0x0000001000000013 = {19,16} = an END_MASK header). Only
    // Apt content that actually carries masks reaches it, which is why the licence/photo
    // INTRO movie was the first thing to hit it.
    //
    // So each writer reserves ImCommandRecord<T>::KU_BYTES: sizeof(T) rounded up to the
    // same 16-byte command alignment. Every record whose payload holds no pointer (and
    // every single-pointer record) lands back on the console's own literal - the
    // static_asserts next to each writer pin that - so this stays a faithful translation
    // of the console rule rather than a new PC-side convention.
    // -------------------------------------------------------------------------
    enum { KU_IMCOMMAND_ALIGNMENT = 16u };

    template <typename T>
    struct ImCommandRecord
    {
        enum : u32
        {
            KU_BYTES = (static_cast<u32>(sizeof(T)) + (KU_IMCOMMAND_ALIGNMENT - 1u))
                       & ~static_cast<u32>(KU_IMCOMMAND_ALIGNMENT - 1u)
        };
    };

    // The command opcodes the dispatcher switches on (Im2dRenderBuffer::Dispatch
    // @0x575BD4). Values are the literals the PS3 command writers store into
    // ImCommand::muType (BeginRendering writes 0, EndRendering 1, Render 2, ...).
    enum EImCommandType : u32
    {
        IM_CMD_BEGIN_RENDERING       = 0,   // open a render block (BeginRendering)
        IM_CMD_END_RENDERING         = 1,   // close a render block (EndRendering)
        IM_CMD_RENDER_PRIMITIVES     = 2,   // draw a vertex run (Render / RenderEnd / RenderFromStaticVertexBuffer)
        IM_CMD_SET_STATE_BLEND       = 3,   // SetState(const BlendState*)
        IM_CMD_SET_STATE_DEPTH       = 4,   // SetState(const DepthStencilState*)
        IM_CMD_SET_STATE_DEPTH_REF   = 5,   // SetState(const DepthStencilState*, stencilRef)
        IM_CMD_SET_STATE_RASTERIZER  = 6,   // SetState(const RasterizerState*)
        IM_CMD_SET_STATE_RT          = 7,   // SetState(const RenderTargetState*)
        IM_CMD_SET_STATE_SAMPLER     = 8,   // SetState(const SamplerState*)
        IM_CMD_SET_STATE_TEXTURE     = 9,   // SetState(const TextureState*)
        IM_CMD_SET_TEXTURE           = 10,  // SetTexture(renderengine::Texture*)
        IM_CMD_SET_VIEWPORT          = 11,  // SetViewport(...)
        IM_CMD_SET_SCISSOR           = 12,  // SetScissor(...)
        IM_CMD_SET_CLEAR             = 13,  // SetClear(ClearColorParameters)
        IM_CMD_SET_SHADER_PROGRAM    = 15,  // SetProgram(s8)
        // The Apt rasteriser (AptRenderHandler::Render @0x5CB230 / @0x827D... X360) inlines a
        // command writer that stamps muType 16 with an 80-byte record carrying the 64-byte
        // CgsGraphics::Im2dTransform (the per-batch screen-space + colour transform). The
        // command's payload begins 16 bytes in (header @ +0/+4, an 8-byte pad, the transform
        // @ +16..+79). Emitted by SetTransform() below.
        IM_CMD_SET_TRANSFORM         = 16,  // SetTransform(const Im2dTransform&) -- 80-byte record
        // The Im2dRenderBuffer clip-mask stack (X360 Im2dRenderBuffer::PushMask @0x82450030 /
        // ::PopMask @0x824501C8, the <Basic2dColouredTexturedVertex> instance). muType 17 pushes a
        // mask built from a 2-vertex screen-space corner run (a 16-byte record carrying the bound
        // texture @ +8 and the corner-run pointer @ +12, plus a 40-byte 2-vertex alloc in the vertex
        // stream); muType 19 pops/clears the current mask (a 16-byte header-only record). This 17-push
        // is DISTINCT from the Apt rasteriser's own mask ADD op (muType 18 below) -- a different call
        // site with the same {texture,verts} record shape but its own opcode; the 19-pop is shared.
        IM_CMD_PUSH_MASK             = 17,  // Im2dRenderBuffer::PushMask -- push a clip mask (2 corner verts)
        // The Apt mask path (AptCallbackRender::DrawRenderingUnit @0x5CBA30) inlines two more
        // command writers: muType 18 begins a stencil mask from a rendering unit's shape AABB
        // (a 16-byte record carrying the bound texture id @ +8 and a 2-vertex screen-space corner
        // run @ +12), and muType 19 ends/clears the current mask (a 16-byte header-only record).
        // (The Subtract op writes 19; the Add op writes a 18 per mesh.)
        IM_CMD_PUSH_MASK_GEOMETRY    = 18,  // DrawRenderingUnit Add op -- begin a mask from the shape AABB
        IM_CMD_END_MASK              = 19,  // DrawRenderingUnit Subtract op -- end/clear the current mask (== Im2dRenderBuffer::PopMask)
        // The Im2dRenderBuffer GUI command writers (X360 <Basic2dColouredTexturedVertex> instance):
        // muType 21 pushes the boost-bar additive/base colour pair (a 48-byte record: header @ +0/+4,
        // an 8-byte gap, then two 16-byte colour Vector3s @ +16/+32 -- X360 PushBoostBarColours
        // @0x824502A8); muType 22 appends a "set-transform + bound texture/blend + draw a static vertex
        // run" batch (a 112-byte record: the 64-byte Im2dTransform @ +16, then texture/blend/prim/verts/
        // count/flags @ +80.. -- X360 BatchTransformTextureBlendRenderStatic @0x8246F7D0, called by
        // BrnFlapt::FlaptRenderer::RenderMesh).
        IM_CMD_PUSH_BOOST_BAR_COLOURS               = 21,  // Im2dRenderBuffer::PushBoostBarColours -- 48-byte record
        IM_CMD_BATCH_TRANSFORM_TEXTURE_BLEND_RENDER = 22,  // Im2dRenderBuffer::BatchTransformTextureBlendRenderStatic -- 112-byte record
    };

    // -------------------------------------------------------------------------
    // The concrete command records, each prefixed by ImCommand. DWARF
    // CgsImRenderBuffer.h:86..216. Payload layout matches the offsets the PS3
    // command writers and the dispatcher use (payload begins at +8, after the
    // 8-byte ImCommand header). Reconstructed x64-native (8-byte payload ptrs;
    // the records are still bump-allocated into the byte command buffer).
    // -------------------------------------------------------------------------

    // RenderPrimitives: a draw of muNumVertices vertices of topology mePrimitiveType
    // from mpVertices. The vertices either live inline in the parallel vertex buffer
    // (Render path) or in a caller-owned static buffer (RenderFromStaticVertexBuffer
    // / RenderEnd). DWARF :86 (templated on V).
    template <typename V>
    struct ImCommandRenderPrimitives : public ImCommand
    {
        renderengine::PrimitiveType mePrimitiveType;  // [c:0x08]
        const V*                    mpVertices;       // [c:0x0C console / +0x10 here]
        u32                         muNumVertices;    // [c:0x10 console / +0x18 here]
    };

    struct ImCommandSetStateBlend : public ImCommand                 // DWARF :95
    {
        const renderengine::BlendState* mpBlendState;                // [c:0x08]
    };

    struct ImCommandSetStateDepthStencil : public ImCommand          // DWARF :102
    {
        const renderengine::DepthStencilState* mpDepthStencilState;  // [c:0x08]
    };

    struct ImCommandSetStateDepthStencilStencilRef : public ImCommand // DWARF :109
    {
        const renderengine::DepthStencilState* mpDepthStencilState;  // [c:0x08]
        const u32                              muStencilRef;         // [c:0x0C console]
    };

    struct ImCommandSetStateRasterizer : public ImCommand            // DWARF :117
    {
        const renderengine::RasterizerState* mpRasterizerState;      // [c:0x08]
    };

    struct ImCommandSetStateRenderTarget : public ImCommand          // DWARF :124
    {
        const renderengine::RenderTargetState* mpRenderTargetState;  // [c:0x08]
    };

    struct ImCommandSetStateTexture : public ImCommand               // DWARF :131
    {
        const renderengine::TextureState* mpTextureState;            // [c:0x08]
    };

    struct ImCommandSetStateSampler : public ImCommand               // DWARF :138
    {
        const renderengine::SamplerState* mpSamplerState;            // [c:0x08]
    };

    struct ImCommandSetViewport : public ImCommand                   // DWARF :145
    {
        u32 mu32RenderTarget;  // [c:0x08]
        u32 mu32StartPosX;     // [c:0x0C]
        u32 mu32StartPosY;     // [c:0x10]
        u32 mu32Width;         // [c:0x14]
        u32 mu32Height;        // [c:0x18]
    };

    struct ImCommandSetScissor : public ImCommand                    // DWARF :156
    {
        u32 mu32RenderTarget;  // [c:0x08]
        u32 mu32StartPosX;     // [c:0x0C]
        u32 mu32StartPosY;     // [c:0x10]
        u32 mu32Width;         // [c:0x14]
        u32 mu32Height;        // [c:0x18]
    };

    struct ImCommandSetClear : public ImCommand                      // DWARF :167
    {
        renderengine::ClearColorParameters mClearParams;             // ARTIST8245904C: aligned by value at +0x10
    };

    CGS_STATIC_ASSERT((offsetof(ImCommandSetClear, mClearParams) == 16), "ARTIST clear payload offset");
    CGS_STATIC_ASSERT((sizeof(ImCommandSetClear) == 32), "ARTIST clear command size");

    // ARTIST827F9F18: Xbox resolve flag, source pixel buffer and target texture.
    struct ImCommandResolve : public ImCommand
    {
        bool mbResolve;
        renderengine::PixelBuffer* mpPixelBuffer;
        renderengine::Texture* mpTexture;
    };

    CGS_STATIC_ASSERT((offsetof(ImCommandResolve, mbResolve) == 8), "ARTIST resolve flag");
    CGS_STATIC_ASSERT((offsetof(ImCommandResolve, mpPixelBuffer) == 12), "ARTIST resolve source");
    CGS_STATIC_ASSERT((offsetof(ImCommandResolve, mpTexture) == 16), "ARTIST resolve destination");

    struct ImCommandSetTexture : public ImCommand                    // DWARF :183
    {
        renderengine::Texture* mpTexture;                            // [c:0x08]
    };

    // PushMask records (DWARF :191/:200): a stencil-mask push carrying the two
    // screen-space corner vertices. Templated on V (the GUI/Flapt mask path).
    template <typename V>
    struct ImCommandPushMaskTextureState : public ImCommand          // DWARF :191
    {
        const renderengine::TextureState* mpTextureState;  // [c:0x08]
        V*                  mpVertices;      // [c:0x0C console]
    };

    template <typename V>
    struct ImCommandPushMaskTexture : public ImCommand               // DWARF :200
    {
        renderengine::Texture* mpTexture;   // [c:0x08]
        V*                     mpVertices;  // [c:0x0C console]
    };

    struct ImCommandPopMask : public ImCommand {};                   // DWARF :208 (header only)

    struct ImCommandSetShaderProgram : public ImCommand              // DWARF :214
    {
        s8 mi8ShaderProgram;                                         // [c:0x08]
    };

    // SetTransform: the per-batch screen-space + colour transform the Apt rasteriser stamps
    // ahead of its shape draws (AptRenderHandler::Render @0x5CB230). The PS3 inline writer
    // stores {muType=16, muSize=80} then copies the 64-byte Im2dTransform with four lvx/stvx
    // into the record 16 bytes past its head -- so the header occupies +0/+4, +8..+15 is an
    // unconsumed gap (the 16-byte command alignment the writer rounds to), and the transform
    // lands at +16. Reconstructed with the named transform member at that offset.
    struct ImCommandSetTransform : public ImCommand                  // muType IM_CMD_SET_TRANSFORM
    {
        u32                       mau32Pad[2];   // [c:0x08..0x0F] alignment gap (untouched by the writer)
        CgsGraphics::Im2dTransform mTransform;   // [c:0x10..0x4F] the 64-byte batch transform
    };

    // PushBoostBarColours record (muType IM_CMD_PUSH_BOOST_BAR_COLOURS): the boost-bar colour pair
    // Im2dRenderBuffer::PushBoostBarColours @0x824502A8 pushes. The X360 writer stores {muType=21,
    // muSize=48} then two stvx128 copy the two 16-byte colour Vector3s (passed in v1/v2) into the
    // record at +16 and +32 -- so, like SetTransform, the header occupies +0/+4 and +8..0x0F is the
    // 16-byte-alignment gap the writer skips before the first vector lands at +16.
    struct ImCommandPushBoostBarColours : public ImCommand           // muType IM_CMD_PUSH_BOOST_BAR_COLOURS
    {
        u32                    mau32Pad[2];    // [c:0x08..0x0F] alignment gap (untouched by the writer)
        rw::math::vpu::Vector3 mv3OuterColour;  // +0x10, ARTIST 0x8245035C
        rw::math::vpu::Vector3 mv3InnerColour;  // +0x20, ARTIST 0x82450360
    };

    // BatchTransformTextureBlendRenderStatic record (muType IM_CMD_BATCH_TRANSFORM_TEXTURE_BLEND_RENDER):
    // the "set-transform + bound texture/blend + draw a static vertex run" batch command
    // Im2dRenderBuffer::BatchTransformTextureBlendRenderStatic @0x8246F7D0 appends. The X360 writer
    // stores {muType=22, muSize=112}, copies the 64-byte Im2dTransform into the record at +16 (four
    // lvx/stvx, like SetTransform), then stores the six trailing args as words/byte at the console
    // offsets +80/+84/+88/+92/+96 and the flag byte at +100. Reconstructed x64-native (the trailing
    // pointer members widen; reached by name, not pinned to the console byte offsets). muFlags is the
    // KU_FLAG_SETTEXTURE(1)/KU_FLAG_SETBLEND(2) bitmask telling the dispatcher which bound state changed.
    template <typename V>
    struct ImCommandBatchTransformTextureBlendRender : public ImCommand // muType IM_CMD_BATCH_TRANSFORM_TEXTURE_BLEND_RENDER
    {
        u32                             mau32Pad[2];      // [c:0x08..0x0F] alignment gap (untouched by the writer)
        CgsGraphics::Im2dTransform      mTransform;       // [c:0x10..0x4F] the 64-byte batch transform
        renderengine::Texture*          mpTexture;        // [c:0x50 console] the bound texture (a3)
        const renderengine::BlendState* mpBlendState;     // [c:0x54 console] the bound blend state (a4)
        renderengine::PrimitiveType     mePrimitiveType;  // [c:0x58 console] the primitive topology (a5)
        const V*                        mpVertices;        // [c:0x5C console] the static vertex run (a6)
        u32                             muNumVertices;    // [c:0x60 console] vertex count (a7)
        u8                              mu8Flags;         // [c:0x64 console] KU_FLAG_SETTEXTURE/SETBLEND bitmask (a8)
    };

    // -------------------------------------------------------------------------
    // ImRenderBuffer<V> - the double-buffered command+vertex stream itself.
    // DWARF CgsImRenderBuffer.h:229. Member order/names authoritative from the
    // DWARF; reconstructed x64-native.
    // -------------------------------------------------------------------------
    template <typename V>
    struct ImRenderBuffer
    {
        // A single (vertex stream + command stream) pair. Two of these are owned;
        // one is the write buffer (producer fills it) and one is the dispatch
        // buffer (consumer drains it); Swap() rotates them. DWARF :232.
        // Console layout (16 bytes): [c:0x00 mpu8VertexBuffer] [c:0x04 mpu8CommandBuffer]
        // [c:0x08 muCommandBufferWritePos] [c:0x0C muVertexBufferWritePos].
        struct SingleBuffer
        {
            u8* mpu8VertexBuffer;          // base of this buffer's vertex stream
            u8* mpu8CommandBuffer;         // base of this buffer's command stream
            u32 muCommandBufferWritePos;   // bytes written into the command stream
            u32 muVertexBufferWritePos;    // bytes written into the vertex stream
        };

        // ---- typed accessors (DWARF declares these aliases inline) ----------
        typedef V VertexType;

        // ----- lifecycle -----
        // ARTIST8240AA20..ACCC: stream reset belongs to engine Construct.
        // The native code preserves miNumRendersStarted and natural padding here.
        void Construct()
        {
            for (u32 i = 0; i != 2; ++i)
            {
                maBuffers[i].mpu8VertexBuffer = 0;
                maBuffers[i].mpu8CommandBuffer = 0;
                maBuffers[i].muCommandBufferWritePos = 0;
                maBuffers[i].muVertexBufferWritePos = 0;
            }
            mpWriteBuffer = 0;
            mpDispatchBuffer = 0;
            miWriteBufferIndex = 0;
            muVertexBufferSize = 0;
            muCommandBufferSize = 0;
            mbInRenderBlock = false;
            muLastEndRenderPos = 0;
            mbBufferIsFull = false;
            mbFailGracefully = false;
        }
        bool Prepare(u32 luCommandBufferSizeBytes, u32 luVertexBufferSizeBytes,
                     rw::IResourceAllocator* lpAllocator, bool lbFailGracefully);            // @0x1EC844
        bool Release();
        void Destruct();

        // ----- double-buffer management -----
        // ARTIST823F9470/9558/9850: diagnose before re-reading the index.
        // Rotation preserves both streams; StartOfFrame clears the new writer.
        void Swap()
        {
            if (miWriteBufferIndex != 0 && miWriteBufferIndex != 1)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::StrStream message(CgsDev::Assert::gpcMessageBuffer,
                    CgsDev::Assert::giMessageBufferSize);
                const s32 index = miWriteBufferIndex;
                message << "Oh dear we are in trouble, miWriteBufferIndex is :" << index << "\n";
                CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                    CGS_ASSERT_LOCATION("..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBuffer.h", 572));
                CgsDev::Assert::EndAssert();
            }
            mbInRenderBlock = false;
            mbBufferIsFull = false;
            muLastEndRenderPos = 0;
            miWriteBufferIndex = 1 - miWriteBufferIndex;
            mpWriteBuffer = &maBuffers[miWriteBufferIndex];
            mpDispatchBuffer = &maBuffers[1 - miWriteBufferIndex];
        }

        // ARTIST823FC1C0..823FC2A0, seven inline instantiations.
        void Clear()
        {
            mpWriteBuffer->muCommandBufferWritePos = 0;
            mpWriteBuffer->muVertexBufferWritePos = 0;
            mbInRenderBlock = false;
            mbBufferIsFull = false;
            muLastEndRenderPos = 0;
        }

        // ----- render block bookkeeping -----
        bool IsInARenderingBlock() { return mbInRenderBlock; }
        void BeginRendering();                                                               // @0x24DD6C
        void EndRendering();                                                                 // @0x24EF0C

        // ----- drawing -----
        void Render(renderengine::PrimitiveType lePrimitiveType,
                    const V* lpVertices, u32 luNumVertices);                                 // @0x24EDE0
        void RenderFromStaticVertexBuffer(renderengine::PrimitiveType lePrimitiveType,
                                          const V* lpVertices, u32 luNumVertices);           // @0x5CF45C
        V*   RenderStart(u32 luNumVertices);                                                 // @0x57E0A0
        void RenderEnd(renderengine::PrimitiveType lePrimitiveType,
                       const V* lpVerticesFromRenderStart, u32 luNumVertices);              // @0x57E5DC

        // ----- state setters (append a command) -----
        // ARTIST82458FB8: opcode 13, 32-byte command with the aligned
        // four-float colour copied into the stream (the caller may be temporary).
        void SetClear(renderengine::ClearColorParameters lClear)
        {
            const char* lpFile = "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBuffer.h";
            if (!mbInRenderBlock)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("Command called outside of a BeginRendering/EndRendering block", CGS_ASSERT_LOCATION(lpFile, 1216));
                CgsDev::Assert::EndAssert();
            }
            __dcbz128(static_cast<int>(mpWriteBuffer->muCommandBufferWritePos + 128u), mpWriteBuffer->mpu8CommandBuffer);
            const u32 luPos = mpWriteBuffer->muCommandBufferWritePos;
            const u32 luNext = luPos + 32u;
            if (luNext <= muCommandBufferSize)
            {
                ImCommandSetClear* lpCommand = reinterpret_cast<ImCommandSetClear*>(mpWriteBuffer->mpu8CommandBuffer + luPos);
                lpCommand->muSize = 32;
                lpCommand->muType = IM_CMD_SET_CLEAR;
                mpWriteBuffer->muCommandBufferWritePos = luNext;
                lpCommand->mClearParams = lClear;
            }
            else
            {
                SetBufferFullRewindToLastEndRender();
                if (!mbFailGracefully)
                {
                    CgsDev::Assert::BeginAssert();
                    CgsDev::Assert::FireAssert("ImRenderBuffer command buffer is full", CGS_ASSERT_LOCATION(lpFile, 1254));
                    CgsDev::Assert::EndAssert();
                }
            }
        }
        void SetTexture(renderengine::Texture* lpTexture);                                   // @0x24ED54
        void SetProgram(s8 li8Program);                                                      // @0x24ECC8
        // Append a 16-byte {type:IM_CMD_SET_STATE_RASTERIZER} command binding a rasterizer
        // state. Decompiled from the <BasicColouredVertex> (Im3dUntex) instantiation
        // (X360 @0x824599C0): asserts lpRasterizerState is non-null and we are inside a
        // BeginRendering/EndRendering block, then the same 16-byte overflow-checked append
        // as SetTexture/SetProgram (payload @ +8 is the state pointer).
        void SetState(const renderengine::RasterizerState* lpRasterizerState);               // @0x824599C0
        // The typed SetState overloads the buffered GUI renderers append (X360-attested via the
        // <Basic2dColouredTexturedVertex> instantiation driven by CgsGui::BillboardRenderer::Render
        // @0x828577E0: SetState(TextureState*) @0x82458C.., SetState(BlendState*) @0x82458EC0,
        // SetState(DepthStencilState*) @0x82458DC8). Each appends a 16-byte command binding one state
        // (IM_CMD_SET_STATE_TEXTURE / _BLEND / _DEPTH); the payload @ +8 is the state pointer.
        void SetState(const renderengine::TextureState* lpTextureState);
        void SetState(const renderengine::BlendState* lpBlendState);
        void SetState(const renderengine::DepthStencilState* lpDepthStencilState);
        // Append a 16-byte {type:IM_CMD_SET_STATE_TEXTURE} command binding a resolved
        // renderengine::TextureState. Decompiled from the inline writer in
        // AptRenderHandler::Render @0x5CB230 (stores muType=9, muSize=16, the state ptr @ +8).
        void SetTextureState(const renderengine::TextureState* lpTextureState);
        // Append an 80-byte {type:IM_CMD_SET_TRANSFORM} command carrying the batch transform.
        // Decompiled from the inline writer in AptRenderHandler::Render @0x5CB230 (stores
        // muType=16, muSize=80, then copies the 64-byte transform 16 bytes into the record).
        void SetTransform(const Im2dTransform& lrTransform);

        // Begin a stencil mask from a shape's two screen-space corner vertices (the Apt mask
        // ADD op). Decompiled from the inline writer in AptCallbackRender::DrawRenderingUnit
        // @0x5CBA30: pre-warm the command line (dcbz, dropped), AllocVertices(2) for the corner
        // run (mask buffer-full rewinds), then a 16-byte {muType=18, muSize=16} record with the
        // bound texture id @ +8 and the corner-run pointer @ +12. Copies the two filled corner
        // vertices into the allocated run. luTextureId is the GuiTexture id (or the white-texture
        // pointer) the console stores at the record's +8 slot.
        void PushMaskGeometry(uintptr_t luTextureId, const V& lrCorner0, const V& lrCorner1);

        // End/clear the current stencil mask (the Apt mask SUBTRACT op). Decompiled from the
        // terminal branch of DrawRenderingUnit @0x5CBA30 (loc_5CBF24): a 16-byte header-only
        // {muType=19, muSize=16} record (overflow rewinds, matching the other writers).
        void EndMask();

        // ---- Im2dRenderBuffer command writers (ledger key class:CgsGraphics::Im2dRenderBuffer) ----
        // The X360 build's Im2dRenderBuffer is the <Basic2dColouredTexturedVertex> instantiation of
        // this buffer (its methods index this same layout: mpWriteBuffer @+0x20, muCommandBufferSize
        // @+0x30, mbInRenderBlock @+0x34, mbFailGracefully @+0x41, muVertexBufferSize @+0x2C -- the
        // asm reaches them at buffer_subobject+off, matching these members exactly). These four command
        // writers are its own clip-mask / boost-bar / static-batch API, appended exactly like the base
        // writers above (overflow rewinds to the last EndRendering). Bodies in CgsIm2dRenderBuffer.cpp.
        // (Its fifth command writer, SetTransform @0x8244FF30, IS the SetTransform(const Im2dTransform&)
        // already defined above -- byte-identical opcode-16/80-byte append -- so it is not re-declared.)

        // Push a clip mask built from a 2-vertex (min-corner, max-corner) screen-space run bound to
        // lpTextureState (X360 Im2dRenderBuffer::PushMask @0x82450030): a 16-byte {muType=17} record
        // with the state @ +8 and the corner-run pointer @ +12, plus a 40-byte AllocVertices(2) run
        // the two corners are copied into. Distinct opcode from the Apt PushMaskGeometry (18), and a
        // different +8 binding: this record is the DWARF :191 TextureState variant -- its one X360
        // caller, BrnGui::SetMaskRect @0x82450BE0, passes a resolved renderengine::TextureState*
        // (the boost bar's mask/white/multiplier states), which the dispatcher unwraps to its
        // raster exactly like SET_STATE_TEXTURE.
        void PushMask(const renderengine::TextureState* lpTextureState, const V* lpaMaskVertices);

        // Pop/clear the current clip mask (X360 Im2dRenderBuffer::PopMask @0x824501C8): a 16-byte
        // header-only {muType=19} record. Same opcode/record as EndMask (a different X360 call site).
        void PopMask();

        // Shared native command writer for the boost-bar colour pair: a 48-byte {muType=21} record
        // carrying two 16-byte vectors at +16/+32. Existing host callers use this Vector4-reference
        // overload; the ARTIST-derived Im2dRenderBuffer(Vector3, Vector3) API preserves its V1/V2
        // lanes and forwards here (see CgsIm2dRenderBuffer.h/.cpp and X360 0x824502A8).
        void PushBoostBarColours(const rw::math::vpu::Vector4& lrColour0,
                                 const rw::math::vpu::Vector4& lrColour1);

        // Append a "set-transform + bound texture/blend + draw a static vertex run" batch (X360
        // Im2dRenderBuffer::BatchTransformTextureBlendRenderStatic @0x8246F7D0, called by
        // BrnFlapt::FlaptRenderer::RenderMesh): a 112-byte {muType=22} record carrying the 64-byte
        // transform @ +16 then texture/blend/prim/verts/count/flags. lu8Flags is the
        // KU_FLAG_SETTEXTURE(1)/KU_FLAG_SETBLEND(2) "which bound state changed" bitmask.
        void BatchTransformTextureBlendRenderStatic(const Im2dTransform& lrTransform,
                                                    renderengine::Texture* lpTexture,
                                                    const renderengine::BlendState* lpBlendState,
                                                    renderengine::PrimitiveType lePrimitiveType,
                                                    const V* lpVertices,
                                                    u32 luNumVertices,
                                                    u8 lu8Flags);

        // ----- command-stream walk (the dispatcher drives these) -----
        // DWARF CgsImRenderBuffer.h:1273 / :1296, header-inline: ARTIST expands both in Im3dRenderBufferBase<V>::Dispatch
        // (0x823FEFE0 / 0x823FF0D8, 0x823FEFF8..0x823FF010 and 0x823FF074..0x823FF0C4) and keeps no out-of-line copy. The
        // first command is the dispatch buffer's start when it holds anything; the next one is the position plus this
        // command's size, asserted to lie in the written run (assert on the header's line 1301) and ended at the write
        // position.
        const ImCommand* GetFirstCommand() const
        {
            if (mpDispatchBuffer->muCommandBufferWritePos == 0 || mpDispatchBuffer->mpu8CommandBuffer == 0)
            {
                return 0;
            }
            return reinterpret_cast<const ImCommand*>(mpDispatchBuffer->mpu8CommandBuffer);
        }
        const ImCommand* GetNextCommand(const ImCommand* lpCurrentCommand) const
        {
            const u32 luCurrentCommandPos = static_cast<u32>(reinterpret_cast<const u8*>(lpCurrentCommand) - mpDispatchBuffer->mpu8CommandBuffer);
            const u32 luNextCommandPos = luCurrentCommandPos + lpCurrentCommand->muSize;
            CGS_ASSERT_AT(luCurrentCommandPos < mpDispatchBuffer->muCommandBufferWritePos,
                          "luCurrentCommandPos >= 0 && luCurrentCommandPos < mpDispatchBuffer->muCommandBufferWritePos",
                          "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBuffer.h", 1301);
            if (luNextCommandPos >= mpDispatchBuffer->muCommandBufferWritePos)
            {
                return 0;
            }
            return reinterpret_cast<const ImCommand*>(mpDispatchBuffer->mpu8CommandBuffer + luNextCommandPos);
        }

        // ----- GPU dispatch (the consumer side) ------------------------------
        // Im2dRenderBuffer::Dispatch @0x575BD4 - walk the frozen DISPATCH buffer command-by-
        // command (GetFirstCommand/GetNextCommand) and re-issue each ImCommand to the graphics
        // device. The PS3/X360 bodies push the RSX/D3D ring through shadow::Device + cellGcm*;
        // the PC realisation (in CgsImRenderBufferTemplate.cpp) translates each EImCommandType
        // opcode into the existing src/pc/gcm/renderengine D3D9 device (renderengine::gDevice)
        // exactly as CgsIm2d.cpp's immediate path does (state -> SetRenderState/SetTexture,
        // RENDER_PRIMITIVES -> DrawPrimitiveUP of the per-batch SET_TRANSFORM-folded vertices).
        void Dispatch() const;

        // ----- vertex sub-allocation -----
        V* AllocVertices(u32 luNumVertices);                                                 // @0x24DAE8

    protected:
        // DecFIGS CgsImRenderBuffer.h:1154.
        void PostCommand(s32 liCommandType, ImCommand* lpCommand, u32 luCommandSize);

        // DecFIGS CgsImRenderBuffer.h:1213.
        void* AllocateCommand(s32 liCommandType, u32 luCommandSize);

        // Buffer-full handler: discard everything written since the last EndRender
        // and latch the "full" flag so the producer stops appending. @0x24DD54.
        void SetBufferFullRewindToLastEndRender();

    public:
        // ---- members (DWARF :424..436) -------------------------------------
        SingleBuffer  maBuffers[2];        // [c:0x00 .. 0x20] the two stream pairs
        SingleBuffer* mpWriteBuffer;       // [c:0x20] producer-side (current write)
        SingleBuffer* mpDispatchBuffer;    // [c:0x24] consumer-side (frozen for dispatch)
        s32           miWriteBufferIndex;  // [c:0x28] which of maBuffers[] is the write buffer
        u32           muVertexBufferSize;  // [c:0x2C] capacity (bytes) of each vertex stream
        u32           muCommandBufferSize; // [c:0x30] capacity (bytes) of each command stream
        bool          mbInRenderBlock;     // [c:0x34] inside a BeginRendering/EndRendering pair
        s32           miNumRendersStarted; // [c:0x38] RenderStart depth counter
        u32           muLastEndRenderPos;  // [c:0x3C] command write-pos at last EndRendering (rewind target)
        bool          mbBufferIsFull;      // [c:0x40] latched once a write overflowed
        bool          mbFailGracefully;    // [c:0x41] true => overflow rewinds instead of asserting
    };

    // The screen-space 2D immediate buffer the Apt/Flapt/GUI rasteriser fills and
    // submits (the <Basic2dColouredTexturedVertex> member instantiations - 20-byte
    // pos+RGBA8+UV vertex). Generic bodies are instantiated in this template TU;
    // the four Im2d-specific writers are instantiated in CgsIm2dRenderBuffer.cpp.
    typedef ImRenderBuffer<Basic2dColouredTexturedVertex> Im2dColouredTexturedRenderBuffer;

    // The untextured 3D immediate buffer (the <BasicColouredVertex> explicit
    // instantiation - 16-byte pos+RGBA8 vertex) X360-attested for
    // `class:CgsGraphics::BasicColouredVertex>` (see the top-of-file note). NOT aliased
    // to the committed `CgsGraphics::Im3dRenderBufferUntex` name (CgsIm3d.h) - that name
    // is already wired to `Im3dUntex` (the ImRenderer<V>-derived renderer) by
    // BrnRendererModuleIO.h / BrnProgressBarRenderer.cpp's real, already-compiling call
    // sites (`->SetTransform(Matrix44)`, a DIFFERENT overload than this type's
    // SetTransform(const Im2dTransform&)); re-pointing that name would break those
    // callers. This is the buffer's own real type, reachable by writing out the
    // template explicitly: ImRenderBuffer<BasicColouredVertex>.
    typedef ImRenderBuffer<BasicColouredVertex> BasicColouredVertexRenderBuffer;

    // The 3D immediate render-buffer vertex (DWARF Im3dVertex; the SIMD-aligned spelling of
    // BasicColouredTexturedVertex): 16B pos + 4B RGBA8 + 8B UV + pad = 32-byte stride.
    // X360-attested stride from ImRenderBuffer<Im3dVertex>::RenderStart @0x827EF548 (slwi r28,5
    // == 32*luNumVertices). The name is DWARF-attested (CgsIm3d.h / CgsIm3dRenderBuffer.h
    // PushMask signatures). This is the same typed32-byte CPU vertex as
    // BasicColouredTexturedVertex; the immediate renderer packs a distinct24-byte
    // GPU stream rather than copying CPU records at the GPU stride.
    typedef BasicColouredTexturedVertex Im3dVertex;
    CGS_STATIC_ASSERT((sizeof(Im3dVertex) == 32), "Im3dVertex stride is X360-attested at 32 bytes");

    // The 3D-text immediate buffer (Im3dRenderBuffer) the TextRenderer 3D path reserves runs
    // in via RenderStart @0x827EF548 / RenderEnd. Only RenderStart is X360-attested for this
    // instantiation in this wave.
    typedef ImRenderBuffer<Im3dVertex> Im3dTextRenderBuffer;

    // DecFIGS CgsImRenderBuffer.h:1154, locals :1163/:1164/:1167 (luAddress, :1160, belongs to the PS3 form of the cache-line
    // clear, which takes one address; the console's __dcbz128 takes offset and base). ARTIST expands it in both SetTransform bodies of
    // Im3dRenderBufferBase (0x8244FCCC-0x8244FD84, asserts 1157 and 1195) and keeps no separate copy.
    template<class V>
    __forceinline void ImRenderBuffer<V>::PostCommand(s32 liCommandType, ImCommand* lpCommand, u32 luCommandSize)
    {
        CGS_ASSERT_AT(mbInRenderBlock,
            "Command called outside of a BeginRendering/EndRendering block", CGS_ARTIST_IM_RENDER_BUFFER_HEADER, 1157);

        __dcbz128(static_cast<s32>(mpWriteBuffer->muCommandBufferWritePos + 128),
            mpWriteBuffer->mpu8CommandBuffer);
        const u32 luCommandBufferWritePos = mpWriteBuffer->muCommandBufferWritePos;
        u8* const lpuCommandBuffer = mpWriteBuffer->mpu8CommandBuffer;
        const u32 luAlignedSize = (luCommandSize + 15u) & ~15u;
        if (luCommandBufferWritePos + luAlignedSize <= muCommandBufferSize)
        {
            lpCommand->muSize = luAlignedSize;
            lpCommand->muType = liCommandType;
            mpWriteBuffer->muCommandBufferWritePos = luCommandBufferWritePos + luAlignedSize;
            std::memcpy(&lpuCommandBuffer[luCommandBufferWritePos], lpCommand, luCommandSize);
        }
        else
        {
            SetBufferFullRewindToLastEndRender();
            CGS_ASSERT_AT(mbFailGracefully,
                "ImRenderBuffer command buffer is full", CGS_ARTIST_IM_RENDER_BUFFER_HEADER, 1195);
        }
    }

    // DecFIGS places AllocateCommand at CgsImRenderBuffer.h:1213.
    // ARTIST inlines it in PopMask (0x824501DC-0x8245028C) and keeps no separate copy.
    // The XDK retains a tail call there with plain header inlining.
    template<class V>
    __forceinline void* ImRenderBuffer<V>::AllocateCommand(s32 liCommandType, u32 luCommandSize)
    {
        if (liCommandType != IM_CMD_BEGIN_RENDERING && liCommandType != IM_CMD_END_RENDERING)
        {
            CGS_ASSERT_AT(mbInRenderBlock,
                "Command called outside of a BeginRendering/EndRendering block", CGS_ARTIST_IM_RENDER_BUFFER_HEADER, 1216);
        }

        __dcbz128(static_cast<s32>(mpWriteBuffer->muCommandBufferWritePos + 128),
            mpWriteBuffer->mpu8CommandBuffer);
        const u32 luCommandBufferWritePos = mpWriteBuffer->muCommandBufferWritePos;
        u8* const lpuCommandBuffer = mpWriteBuffer->mpu8CommandBuffer;
        const u32 luAlignedSize = (luCommandSize + 15u) & ~15u;
        if (luCommandBufferWritePos + luAlignedSize <= muCommandBufferSize)
        {
            // ARTIST 0x82450240-0x82450250 writes the ImCommand header at byte buffer + write position.
            ImCommand* lpCommand = reinterpret_cast<ImCommand*>(&lpuCommandBuffer[luCommandBufferWritePos]);
            lpCommand->muSize = luAlignedSize;
            lpCommand->muType = liCommandType;
            mpWriteBuffer->muCommandBufferWritePos = luCommandBufferWritePos + luAlignedSize;
            if (liCommandType == IM_CMD_END_RENDERING)
            {
                muLastEndRenderPos = luCommandBufferWritePos;
            }
            return lpCommand;
        }

        SetBufferFullRewindToLastEndRender();
        CGS_ASSERT_AT(mbFailGracefully,
            "ImRenderBuffer command buffer is full", CGS_ARTIST_IM_RENDER_BUFFER_HEADER, 1254);
        return NULL;
    }

    // DecFIGS CgsImRenderBuffer.h:1326-1335. ARTIST 0x8281B528-0x8281B540
    // reloads the cursor and forms the vertex address after the dcbzl at 0x8281B524.
    template<class V>
    inline V* ImRenderBuffer<V>::AllocVertices(u32 luNumVertices)
    {
        const u32 luNewWritePos = mpWriteBuffer->muVertexBufferWritePos + sizeof(V) * luNumVertices;
        if (luNewWritePos > muVertexBufferSize)
            return NULL;

        __dcbz128(128, mpWriteBuffer->mpu8VertexBuffer + mpWriteBuffer->muVertexBufferWritePos);
        // DecFIGS h:1334 gives uintptr_t; ARTIST 0x8281B53C adds the byte offset.
        const uintptr_t luAddress = reinterpret_cast<uintptr_t>(mpWriteBuffer->mpu8VertexBuffer)
            + mpWriteBuffer->muVertexBufferWritePos;
        // ARTIST 0x8281B544 saves that address for the vertex pointer and copy.
        V* lpVertexPtr = reinterpret_cast<V*>(luAddress);
        mpWriteBuffer->muVertexBufferWritePos = luNewWritePos;
        return lpVertexPtr;
    }

    // DecFIGS CgsImRenderBuffer.h:689-708. ARTIST 0x8281B6C0 loads the line 708 message.
    template<class V>
    inline void ImRenderBuffer<V>::Render(renderengine::PrimitiveType lePrimitiveType, const V* lpVertices, u32 luNumVertices)
    {
        if (!mbBufferIsFull)
        {
            V* lpAllocatedVerts = AllocVertices(luNumVertices);
            if (lpAllocatedVerts)
            {
                ImCommandRenderPrimitives<V>* lpCommand = static_cast<ImCommandRenderPrimitives<V>*>(
                    AllocateCommand(IM_CMD_RENDER_PRIMITIVES, 32));
                if (lpCommand)
                {
                    lpCommand->mePrimitiveType = lePrimitiveType;
                    lpCommand->muNumVertices = luNumVertices;
                    lpCommand->mpVertices = lpAllocatedVerts;
                    std::memcpy(lpAllocatedVerts, lpVertices, sizeof(V) * luNumVertices);
                }
            }
            else
            {
                CGS_ASSERT_AT(mbFailGracefully, "ImRenderBuffer vertex buffer is full", CGS_ARTIST_IM_RENDER_BUFFER_HEADER, 708);
                SetBufferFullRewindToLastEndRender();
            }
        }
    }
}
