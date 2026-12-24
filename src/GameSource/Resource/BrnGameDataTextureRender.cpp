#include "GameSource/Resource/BrnGameDataModule.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm2dRenderBuffer.h"

namespace BrnResource
{
    // ARTIST 0x8266ACC8; DWARF BrnGameDataModule.cpp:5474 (locals :5476, the static :5483, lVertexList :5502). The last flag is
    // not read by this build.
    void GameDataModule::TextureRenderCallback(renderengine::Texture* lpTexture, const Vector2 lPosition,
                                               const Vector2 lSize, void* lpUserData, bool lbIsFirst, bool /*lbIsLast*/)
    {
        GameDataModule* lpThis = static_cast<GameDataModule*>(lpUserData);

        if (lpThis->mpDebug2dRenderBuffer != 0)
        {
            static renderengine::Texture* _lpLastTexture = 0;
            if (_lpLastTexture != lpTexture && lpTexture != 0)
            {
                _lpLastTexture = lpTexture;
            }

            if (lbIsFirst)
            {
                lpThis->mpDebug2dRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetDefault());
                lpThis->mpDebug2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
                lpThis->mpDebug2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
                lpThis->mpDebug2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOff);
            }

            if (lpTexture != 0)
            {
                CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];
                lVertexList[0].mv2Pos.Set(lPosition.X(), lPosition.Y());
                lVertexList[1].mv2Pos.Set(lPosition.X(), lPosition.Y() + lSize.Y());
                lVertexList[2].mv2Pos.Set(lPosition.X() + lSize.X(), lPosition.Y());
                lVertexList[3].mv2Pos.Set(lPosition.X() + lSize.X(), lPosition.Y() + lSize.Y());
                lVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
                lVertexList[1].mv2Tex0UV.Set(0.0f, 1.0f);
                lVertexList[2].mv2Tex0UV.Set(1.0f, 0.0f);
                lVertexList[3].mv2Tex0UV.Set(1.0f, 1.0f);
                lVertexList[0].mv4Colour = renderengine::RGBA8(255, 255, 255, 255);
                lVertexList[1].mv4Colour = renderengine::RGBA8(255, 255, 255, 255);
                lVertexList[2].mv4Colour = renderengine::RGBA8(255, 255, 255, 255);
                lVertexList[3].mv4Colour = renderengine::RGBA8(255, 255, 255, 255);

                lpThis->mpDebug2dRenderBuffer->SetTexture(lpTexture);
                lpThis->mpDebug2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);
            }
        }
    }
}
