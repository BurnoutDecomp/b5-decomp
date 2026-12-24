#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include <ppcintrinsics.h>
#include <cstring>
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"
namespace CgsGraphics
{
// DWARF CgsIm3dRenderBuffer.h:101 (body at :201, local lpCurrentCommand :201). ARTIST 0x823FEFE0 / 0x823FF0D8: walk the
// dispatch buffer's commands through the derived virtual handler, asserting each one was handled (header line 204).
template<class V> void Im3dRenderBufferBase<V>::Dispatch(Im3dBase<V>* lpImRenderer) const
{
    const ImCommand* lpCurrentCommand = this->GetFirstCommand();
    while (lpCurrentCommand != 0)
    {
        CGS_ASSERT_AT(this->HandleCommand(lpCurrentCommand, lpImRenderer), "HandleCommand( lpCurrentCommand, lpImRenderer )",
                      CGS_ARTIST_FILE, 204);
        lpCurrentCommand = this->GetNextCommand(lpCurrentCommand);
    }
}

// DWARF CgsIm3dRenderBuffer.h:190.
template<class V> void Im3dRenderBufferBase<V>::SetTransform(Matrix44::InParam lViewProjectionMatrix)
{
    ImCommandSetTransform3dVp lCommand;
    lCommand.mViewProjectionMatrix = lViewProjectionMatrix;
    this->PostCommand(16, &lCommand, sizeof(lCommand));
}

// DWARF CgsIm3dRenderBuffer.h:179.
template<class V> void Im3dRenderBufferBase<V>::SetTransform(Matrix44::InParam lModelToWorldMatrix, Matrix44::InParam lViewProjectionMatrix)
{
    ImCommandSetTransform3dMtwVp lCommand;
    lCommand.mModelToWorldMatrix = lModelToWorldMatrix;
    lCommand.mViewProjectionMatrix = lViewProjectionMatrix;
    this->PostCommand(20, &lCommand, sizeof(lCommand));
}

// DWARF CgsIm3dRenderBuffer.h:230..:299, one lpCommand per case.
template<class V> bool Im3dRenderBufferBase<V>::HandleCommand(const ImCommand* lpCurrentCommand, Im3dBase<V>* lpImRenderer) const
{
    switch (lpCurrentCommand->muType)
    {
    case 0: lpImRenderer->BeginRendering(); break;
    case 1: lpImRenderer->EndRendering(); break;
    case 2:
    {
        const ImCommandRenderPrimitives<V>* lpCommand = static_cast<const ImCommandRenderPrimitives<V>*>(lpCurrentCommand);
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
    case 12:
    {
        const ImCommandSetScissor* lpCommand = static_cast<const ImCommandSetScissor*>(lpCurrentCommand);
        renderengine::ScissorRectParameters lScissorParams;
        lScissorParams.SetRectangle(lpCommand->mu32StartPosX, lpCommand->mu32StartPosY, lpCommand->mu32Width, lpCommand->mu32Height);
        D3DDevice_SetScissorRect(gpD3DDevice, &lScissorParams);
        break;
    }
    // DecFIGS CgsIm3dRenderBuffer.h:293/:299 places the two-matrix case first.
    // ARTIST 0x827E1AA8 precedes the single-matrix case at 0x827E1AC8.
    case 20:
    {
        const ImCommandSetTransform3dMtwVp* lpCommand = static_cast<const ImCommandSetTransform3dMtwVp*>(lpCurrentCommand);
        lpImRenderer->SetTransform(lpCommand->mModelToWorldMatrix, lpCommand->mViewProjectionMatrix);
        break;
    }
    case 16:
    {
        const ImCommandSetTransform3dVp* lpCommand = static_cast<const ImCommandSetTransform3dVp*>(lpCurrentCommand);
        lpImRenderer->SetTransform(lpCommand->mViewProjectionMatrix);
        break;
    }
    default: return false;
    }
    return true;
}

// ARTIST827E1D78: the textured renderer handles its mask records then
// falls back to the common 3D command handler.
bool Im3dRenderBuffer::HandleCommand(const ImCommand* c, Im3dBase<BasicColouredTexturedVertex>* renderer) const
{
    if (!renderer)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpImRenderer", CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 316));
        CgsDev::Assert::EndAssert();
    }
    Im3d* r = static_cast<Im3d*>(renderer);
    // DWARF CgsIm3dRenderBuffer.h:315 / :322 / :328 (locals lpImRenderer and one lpCommand per mask case).
    // ARTIST 0x827E1DB8 compares the command type with 17, 18, 19 in turn (a switch), the two push
    // cases share one PushMask call (the two-argument overloads inline into it), PopMask returns true,
    // and every other type falls to the common 3D handler.
    switch (c->muType)
    {
    case 17:
        {
            const ImCommandPushMaskTextureState<BasicColouredTexturedVertex>* lpCommand =
                static_cast<const ImCommandPushMaskTextureState<BasicColouredTexturedVertex>*>(c);
            r->PushMask(const_cast<renderengine::TextureState*>(lpCommand->mpTextureState), lpCommand->mpVertices);
        }
        break;
    case 18:
        {
            const ImCommandPushMaskTexture<BasicColouredTexturedVertex>* lpCommand =
                static_cast<const ImCommandPushMaskTexture<BasicColouredTexturedVertex>*>(c);
            r->PushMask(lpCommand->mpTexture, lpCommand->mpVertices);
        }
        break;
    case 19:
        r->PopMask();
        break;
    default:
        return Im3dRenderBufferBase<BasicColouredTexturedVertex>::HandleCommand(c, renderer);
    }
    return true;
}

#define INSTANTIATE(V) \
template void Im3dRenderBufferBase<V>::Dispatch(Im3dBase<V>*) const; \
template void Im3dRenderBufferBase<V>::SetTransform(Matrix44::InParam); \
template void Im3dRenderBufferBase<V>::SetTransform(Matrix44::InParam,Matrix44::InParam); \
template bool Im3dRenderBufferBase<V>::HandleCommand(const ImCommand*, Im3dBase<V>*) const;
INSTANTIATE(BasicColouredTexturedVertex)
INSTANTIATE(BasicColouredVertex)
#undef INSTANTIATE
}

#undef CGS_ARTIST_FILE
