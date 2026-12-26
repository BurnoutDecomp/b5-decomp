#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstring>
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h"

namespace CgsGraphics
{
    struct Im2d;

    // DecFIGS CgsIm2dRenderBuffer.h:61; ARTIST827F9D8C consumes all three
    // 16-byte Vector2 registers and the depth at +64.
    struct ImCommandSetTransformBasic : public ImCommand
    {
        rw::math::vpu::Vector2 mOrigin;
        rw::math::vpu::Vector2 mRight;
        rw::math::vpu::Vector2 mUp;
        f32 mfZ;
    };

    CGS_STATIC_ASSERT((offsetof(ImCommandSetTransformBasic, mOrigin) == 16), "ARTIST basic origin");
    CGS_STATIC_ASSERT((offsetof(ImCommandSetTransformBasic, mRight) == 32), "ARTIST basic right");
    CGS_STATIC_ASSERT((offsetof(ImCommandSetTransformBasic, mUp) == 48), "ARTIST basic up");
    CGS_STATIC_ASSERT((offsetof(ImCommandSetTransformBasic, mfZ) == 64), "ARTIST basic depth");

    // ARTIST 0x827F9BA0 / DecFIGS CgsIm2dRenderBuffer.h:102: a polymorphic
    // ImRenderBuffer<Basic2dColouredTexturedVertex>, separate from Im2d.
    struct Im2dRenderBuffer : public Im2dColouredTexturedRenderBuffer
    {
        virtual void Dispatch(Im2d* lpRenderer) const;
        using Im2dColouredTexturedRenderBuffer::Dispatch;

        void SetTransform(const Im2dTransform& lrTransform);
        void PopMask();
        void BatchTransformTextureBlendRenderStatic(const Im2dTransform& lrTransform,
            renderengine::Texture* lpTexture, const renderengine::BlendState* lpBlendState,
            renderengine::PrimitiveType lePrimitiveType,
            const Basic2dColouredTexturedVertex* lpVertices, u32 luNumVertices, u8 lu8Flags);
        void PushMask(const renderengine::TextureState* lpTextureState,
                      const Basic2dColouredTexturedVertex* lpVertices);
        void PushMask(renderengine::Texture* lpTexture,
                      const Basic2dColouredTexturedVertex* lpaLogicalCorners);

        // ARTIST 0x824502A8 / DecFIGS CgsIm2dRenderBuffer.h:244: the derived
        // command API accepts two VPU Vector3 values. Keep the base Vector4-ref
        // helper visible for existing native callers.
        using Im2dColouredTexturedRenderBuffer::PushBoostBarColours;
        void PushBoostBarColours(rw::math::vpu::Vector3 lrColour0,
                                 rw::math::vpu::Vector3 lrColour1);
    };

}


namespace CgsGraphics {
    // ARTIST 0x8246F638 (DecFIGS CgsIm2dRenderBuffer.h:195-200): the command is appended first, then
    // two vertices are carved from the vertex stream; both must exist before anything is stored.
    inline void Im2dRenderBuffer::PushMask(renderengine::Texture* lpTexture,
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

    // ARTIST 0x82450030 (DecFIGS CgsIm2dRenderBuffer.h:176): the texture-state form of the function above, under command 17.
    inline void Im2dRenderBuffer::PushMask(const renderengine::TextureState* lpTextureState,
        const Basic2dColouredTexturedVertex* lpVertices)
    {
        ImCommandPushMaskTextureState<Basic2dColouredTexturedVertex>* lpCommand =
            static_cast<ImCommandPushMaskTextureState<Basic2dColouredTexturedVertex>*>(
                AllocateCommand(IM_CMD_PUSH_MASK,
                    ImCommandRecord<ImCommandPushMaskTextureState<Basic2dColouredTexturedVertex> >::KU_BYTES));
        Basic2dColouredTexturedVertex* lpDestVertices = AllocVertices(2);
        if (!lpDestVertices)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Im2dRenderBuffer: Push Mask, we have run out of vertex buffer space...",
                CGS_ASSERT_LOCATION("..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/ImRenderBuffer/CgsIm2dRenderBuffer.h", 178));
            CgsDev::Assert::EndAssert();
        }
        if (lpCommand && lpDestVertices)
        {
            lpCommand->mpTextureState = lpTextureState;
            lpCommand->mpVertices = lpDestVertices;
            std::memcpy(lpDestVertices, lpVertices, 2 * sizeof(Basic2dColouredTexturedVertex));
        }
    }
}
