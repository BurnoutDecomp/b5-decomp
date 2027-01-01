#include "SDKs/RenderEngineClub/MAIN/components/include/postfx/rwgpfxrendertarget.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/rendertargetstate.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <new>
#define CGS_ARTIST_FILE_RWGPFXRENDERTARGET_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxrendertarget.cpp"

namespace rw
{
namespace graphics
{
namespace postfx
{


// ARTIST 82403420. Both descriptors and allocations have five native lanes.
static renderengine::Texture* AllocateAndInitializeTexture(
    const Target::Parameters& target, const renderengine::Texture::Parameters& parameters)
{
    const rw::ResourceDescriptor descriptor = renderengine::Texture::GetResourceDescriptor(parameters);
    void* lpMemory = NULL;
    rw::Resource resource(lpMemory);
    resource = target.mpAllocator->Allocate(descriptor, NULL);
    return renderengine::Texture::Initialize(resource, parameters);
}
}
}
}

namespace rw
{
namespace graphics
{
namespace postfx
{

// ARTIST 827E73B0 inlines the five Target parameter constructors.
Target::Parameters::Parameters()
    : mpAllocator(0), mu32Width(0), mu32Height(0), mu32Pitch(0),
      mBufferFormat(renderengine::PIXELFORMAT_NA), mTextureFormat(renderengine::PIXELFORMAT_NA), mTextureType(renderengine::Texture::TYPE_2D),
      mu32MultiSampleFormat(0), mFilterMode(1), mbUseStencil(false),
      mu32BaseEDRAM(0), mn32HierarchicalZAddress(0), mn32CompressionBase(-1),
      mbSystemMemory(false), mpBufferAddress(0), mn8TileIndex(-1),
      mn8ZCullIndex(-1), mn32ZCullAddress(-1), mu8NumSections(1)
{}

RenderTarget::Parameters::Parameters()
    : mpAllocator(0), mu32Width(0), mu32Height(0), mu32NumMipMaps(1),
      mColourMode(eRenderTarget_CREATE), mDepthStencilMode(eRenderTarget_CREATE), mbUseDepthStencilAsTexture(false),
      mu8NumSections(1)
{
    for (u32 i = 0; i < 4; ++i) mapProvidedColourTarget[i] = 0;
    mpProvidedDepthStencilTarget = 0;
}

// DWARF rwgpfxrendertarget.cpp:37 (its loop over the six PS3 pixel buffers is one member here). ARTIST expands it in
// RenderTarget::RenderTarget, 0x824088FC..0x82408938.
Target::Target()
{
    mpTexture = 0;
    mpTextureState = 0;
    mpHiZTexture = 0;
    mbIsShared = false;
    for (u32 i = 0; i < 1; ++i) mpPixelBuffer[i] = 0;
}

// ARTIST 824034D0.
void Target::CreateColor(const Parameters& params)
{
    mu8NumSections = static_cast<u8>(params.GetNumSections());

    renderengine::Texture::Parameters texParams;
    texParams.meType = params.GetTextureType();
    texParams.muFlags = 0;
    texParams.muWidth = params.GetWidth();
    texParams.muHeight = params.GetHeight();
    texParams.muDepth = 1;
    texParams.muNumLevels = 1;
    texParams.meFormat = params.GetTextureFormat();
    mpTexture = AllocateAndInitializeTexture(params, texParams);
    if (mpTexture)
    {
        renderengine::TextureState::Parameters tsParams;
        tsParams.SetTexture(mpTexture);
        tsParams.SetMagFilter(static_cast<renderengine::SamplerState::FilterMode>(params.GetFilterMode()));
        tsParams.SetMinFilter(static_cast<renderengine::SamplerState::FilterMode>(params.GetFilterMode()));
        tsParams.SetMipFilter(renderengine::SamplerState::FILTERMODE_NONE);
        tsParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        tsParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        rw::ResourceDescriptor resDesc = renderengine::TextureState::GetResourceDescriptor(tsParams);
        mpTextureState = renderengine::TextureState::Initialize(params.GetAllocator()->Allocate(resDesc, 0), tsParams);
    }

    renderengine::PixelBuffer::Parameters pixelBufferParams;
    pixelBufferParams.SetType(renderengine::PixelBuffer::TYPE_RENDERTARGET);
    pixelBufferParams.SetFlags(renderengine::PixelBuffer::FLAG_DONTALLOCATE);
    pixelBufferParams.SetWidth(params.GetWidth());
    pixelBufferParams.SetHeight(params.GetHeight());
    pixelBufferParams.SetFormat(params.GetBufferFormat());
    pixelBufferParams.SetMultiSampleType(static_cast<D3DMULTISAMPLE_TYPE>(params.GetMultisampleFormat()));
    rw::ResourceDescriptor bufferResDesc = renderengine::PixelBuffer::GetResourceDescriptor(pixelBufferParams);
    rw::Resource bufferResource = params.GetAllocator()->Allocate(bufferResDesc, 0);
    mpPixelBuffer[0] = renderengine::PixelBuffer::Initialize(bufferResource, pixelBufferParams);
    mpPixelBuffer[0]->Xbox2SetBaseEDRAM(params.GetBaseEDRAM());
}

// ARTIST 82403688.
void Target::CreateDepth(const Parameters& params)
{
    renderengine::Texture::Parameters depthTexParams;
    depthTexParams.muFlags = 0;
    depthTexParams.meType = renderengine::Texture::TYPE_2D;
    depthTexParams.muWidth = params.GetWidth();
    depthTexParams.muHeight = params.GetHeight() * params.GetNumSections();
    depthTexParams.muDepth = 1;
    depthTexParams.muNumLevels = 1;
    depthTexParams.meFormat = params.GetTextureFormat();
    mpTexture = AllocateAndInitializeTexture(params, depthTexParams);
    mpHiZTexture = 0;
    if (params.GetUseStencil())
    {
        depthTexParams.muFlags = 1;
        depthTexParams.meFormat = static_cast<renderengine::PixelFormat>(0x18280186);
        // X360 only, so the local's name is ours; ARTIST keeps the new texture in r3 over the store. The depth texture's base is made an
        // address and taken apart again (srwi 12 at 0x82403720, rlwimi 12 behind it): the compiler folds that away for two shifts, not for a
        // product. Both constants are the XDK's; no build shows how the line was spelled.
        renderengine::Texture* lpHiZTexture = AllocateAndInitializeTexture(params, depthTexParams);
        mpHiZTexture = lpHiZTexture;
        lpHiZTexture->Format.BaseAddress = (mpTexture->Format.BaseAddress * GPU_TEXTURE_ALIGNMENT) >> GPU_TEXTURE_ADDRESS_SHIFT;
        lpHiZTexture->Xbox2CheckPhysicalMemoryFlags();
    }

    renderengine::PixelBuffer::Parameters pixelBufferParams;
    pixelBufferParams.SetFlags(renderengine::PixelBuffer::FLAG_DONTALLOCATE);
    pixelBufferParams.SetType(renderengine::PixelBuffer::TYPE_DEPTHSTENCIL);
    pixelBufferParams.SetWidth(params.GetWidth());
    pixelBufferParams.SetHeight(params.GetHeight());
    pixelBufferParams.SetFormat(params.GetBufferFormat());
    pixelBufferParams.SetMultiSampleType(static_cast<D3DMULTISAMPLE_TYPE>(params.GetMultisampleFormat()));
    mu8NumSections = static_cast<u8>(params.GetNumSections());
    rw::ResourceDescriptor bufferResDesc = renderengine::PixelBuffer::GetResourceDescriptor(pixelBufferParams);
    rw::Resource bufferResource = params.GetAllocator()->Allocate(bufferResDesc, 0);
    mpPixelBuffer[0] = renderengine::PixelBuffer::Initialize(bufferResource, pixelBufferParams);
    mpPixelBuffer[0]->Xbox2SetBaseHierarchicalZ(params.mn32HierarchicalZAddress);
    mpPixelBuffer[0]->Xbox2SetBaseEDRAM(params.GetBaseEDRAM());
}

// ARTIST 823F9118.
void Target::Resolve()
{
    if (mpTexture)
        mpPixelBuffer[0]->Xbox2ResolveTo(mpTexture, 0, 0, 0, 0, 0, 0, 1.0f, 0);
}

// ARTIST 823F9170: a single section resolves to the destination face;
// multiple sections use a vertical atlas and the real XDK surface dimensions.
void Target::Resolve(u32 section)
{
    if (mpTexture)
    {
        if (mu8NumSections > 1)
        {
            D3DRECT source;
            source.x1 = 0; source.y1 = 0;
            source.x2 = mpPixelBuffer[0]->Width + 1;
            source.y2 = mpPixelBuffer[0]->Height + 1;
            D3DPOINT destination;
            destination.x = 0;
            destination.y = (mpPixelBuffer[0]->Height + 1) * section;
            D3DDevice_Resolve(gpD3DDevice, 4, &source, mpTexture, &destination, 0, 0, 0, 1.0f, 0, 0);
        }
        else
        {
            mpPixelBuffer[0]->Xbox2ResolveTo(mpTexture, 0, 0, 0, 0, section, 0, 1.0f, 0);
        }
    }
}

// ARTIST 8240A548/5D8/5E0 and 8240A5E4 inline these accessors.
renderengine::Texture* RenderTarget::GetTexture(u32 index)
{
    return maColourTargets[index].mpTexture;
}

// ARTIST 82409B60.
RenderTarget* RenderTarget::Initialize(const Parameters& parameters)
{
    // DWARF rwgpfxrendertarget.cpp:600 / :602 / :613. The allocator is chosen as in the constructor below, the accessor
    // tested directly (ARTIST 0x82409B94 `cmpwi r10, 0`).
    rw::ResourceDescriptor resDesc(sizeof(RenderTarget), 16);
    rw::IResourceAllocator* allocator;
    if (parameters.GetAllocator() == 0)
        allocator = rw::ResourceAllocatorRegistry::GetDefaultAllocator();
    else
        allocator = parameters.GetAllocator();
    RenderTarget* renderTarget = new (allocator->Allocate(resDesc, 0).GetMemoryResource()) RenderTarget(parameters);
    return renderTarget;
}

// ARTIST 824088B0; four colour records followed by the depth record.
RenderTarget::RenderTarget(const Parameters& params)
    : mpAllocator(0),
      muWidth(params.GetWidth()),
      muHeight(params.GetHeight()),
      muColourMode(params.GetColorMode()),
      muDepthStencilMode(params.GetDepthStencilMode()),
      mu8HasColour(params.GetUseDepthStencilAsTexture())
{
    if (params.GetAllocator() == 0)
        mpAllocator = rw::ResourceAllocatorRegistry::GetDefaultAllocator();
    else
        mpAllocator = params.GetAllocator();

    {
        Target::Parameters tParams = params.GetColorTargetParameters(0);
        tParams.SetWidth(params.GetWidth());
        tParams.SetHeight(params.GetHeight());
        tParams.SetAllocator(mpAllocator);
        tParams.SetNumSections(params.GetNumSections());
        if (muColourMode == eRenderTarget_CREATE)
            maColourTargets[0].CreateColor(tParams);
        else if (muColourMode == eRenderTarget_USE_DEVICE_FOR_WRITE)
            maColourTargets[0].mpPixelBuffer[0] = renderengine::Device::GetBackBuffer();
    }

    if (muDepthStencilMode == eRenderTarget_CREATE)
    {
        Target::Parameters tParams = params.GetDepthStencilParameters();
        tParams.SetWidth(params.GetWidth());
        tParams.SetHeight(params.GetHeight());
        tParams.SetAllocator(mpAllocator);
        tParams.SetUseStencil(params.GetUseDepthStencilAsTexture());
        tParams.SetNumSections(params.GetNumSections());
        mDepthTarget.CreateDepth(tParams);
    }
    else if (muDepthStencilMode == eRenderTarget_USE_PROVIDED)
    {
        mDepthTarget = *params.GetProvidedDepthStencilTarget();
        mDepthTarget.SetIsShared(true);
    }
    mpSection0State = 0;
    CreateStates(params);
}

// ARTIST 824037E8. The depth sampler is Target::mpTextureState at +8C.
void RenderTarget::CreateStates(const Parameters& params)
{
    rw::ResourceDescriptor resDesc;
    mu8NumSections = static_cast<u8>(params.GetNumSections());

    if (muColourMode == eRenderTarget_CREATE)
    {
        renderengine::RenderTargetState::Parameters rtParams;
        rtParams.SetTarget(renderengine::RenderTargetState::TARGETID_COLOR0, maColourTargets[0].mpPixelBuffer[0]);
        if (muDepthStencilMode == eRenderTarget_CREATE || muDepthStencilMode == eRenderTarget_USE_PROVIDED)
        {
            rtParams.SetTarget(renderengine::RenderTargetState::TARGETID_COLOR_ALL, mDepthTarget.mpPixelBuffer[0]);
        }
        else if (muDepthStencilMode == eRenderTarget_USE_DEVICE_FOR_WRITE)
        {
            rtParams.SetTarget(renderengine::RenderTargetState::TARGETID_COLOR_ALL, &renderengine::gOriginalDepthStencilBuffer);
        }
        resDesc = renderengine::RenderTargetState::GetResourceDescriptor(rtParams);
        mpSection0State = renderengine::RenderTargetState::Initialize(mpAllocator->Allocate(resDesc, 0), rtParams);
    }
    else if (muColourMode == eRenderTarget_NONE && muDepthStencilMode != eRenderTarget_NONE)
    {
        renderengine::RenderTargetState::Parameters rtParams;
        if (muDepthStencilMode == eRenderTarget_CREATE || muDepthStencilMode == eRenderTarget_USE_PROVIDED)
        {
            rtParams.SetTarget(renderengine::RenderTargetState::TARGETID_COLOR_ALL, mDepthTarget.mpPixelBuffer[0]);
        }
        else if (muDepthStencilMode == eRenderTarget_USE_DEVICE_FOR_WRITE)
        {
            rtParams.SetTarget(renderengine::RenderTargetState::TARGETID_COLOR_ALL, &renderengine::gOriginalDepthStencilBuffer);
        }
        resDesc = renderengine::RenderTargetState::GetResourceDescriptor(rtParams);
        mpSection0State = renderengine::RenderTargetState::Initialize(mpAllocator->Allocate(resDesc, 0), rtParams);
        if (params.GetNumSections() > 1)
        {
            CGS_ASSERT_AT(params.GetColorTargetParameters(0).GetTextureType() != renderengine::Texture::TYPE_CUBE,
                       "params.GetColorTargetParameters(0).GetTextureType() != Texture::TYPE_CUBE", CGS_ARTIST_FILE_RWGPFXRENDERTARGET_CPP, 784);
            CGS_ASSERT_AT(muDepthStencilMode != eRenderTarget_USE_DEVICE_FOR_WRITE, "m_depthStencilMode != eRenderTarget_USE_DEVICE_FOR_WRITE", CGS_ARTIST_FILE_RWGPFXRENDERTARGET_CPP, 785);
        }
    }

    if (params.GetUseDepthStencilAsTexture() && muDepthStencilMode != eRenderTarget_USE_PROVIDED)
    {
        renderengine::TextureState::Parameters dtsParams;
        if (mDepthTarget.mpHiZTexture)
            dtsParams.SetTexture(mDepthTarget.mpHiZTexture);
        else
            dtsParams.SetTexture(mDepthTarget.mpTexture);
        if (muColourMode == eRenderTarget_NONE && muDepthStencilMode != eRenderTarget_NONE)
        {
            dtsParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
            dtsParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
            dtsParams.SetMipFilter(renderengine::SamplerState::FILTERMODE_NONE);
            dtsParams.muAddressU = 6;
            dtsParams.muAddressV = 6;
            dtsParams.mbWhiteBorder = 1;
            dtsParams.muMaxAnisotropy = 1;
        }
        else
        {
            dtsParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
            dtsParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
            dtsParams.SetMipFilter(renderengine::SamplerState::FILTERMODE_NONE);
            dtsParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
            dtsParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        }
        resDesc = renderengine::TextureState::GetResourceDescriptor(dtsParams);
        mDepthTarget.SetTextureState(renderengine::TextureState::Initialize(mpAllocator->Allocate(resDesc, 0), dtsParams));
    }
    else
    {
        mDepthTarget.SetTextureState(0);
    }
}

// RenderTarget::GetDepthStencilTextureState is header-inline (rwgpfxrendertarget.h).




// ARTIST 823F9250.
void RenderTarget::Begin(u32 section)
{
    const renderengine::RenderTargetState* state = muColourMode == eRenderTarget_USE_DEVICE_FOR_WRITE
        ? renderengine::Device::GetDefaultRenderTargetState() : (&mpSection0State)[section];
    shadow::Device::SetState(state);
    renderengine::ViewportParameters viewport;
    viewport.SetRectangle(0, 0, muWidth, muHeight);
    D3DDevice_SetViewportF(gpD3DDevice, &viewport);

    renderengine::ScissorRectParameters scissor;
    scissor.SetRectangle(0, 0, muWidth, muHeight);
    D3DDevice_SetScissorRect(gpD3DDevice, &scissor);
}

// ARTIST 823FE648 and 823F9338.
void RenderTarget::End(bool resolve)
{
    if (resolve) Resolve(true, true);
}

void RenderTarget::Resolve(bool resolveDepth, bool resolveColour)
{
    if (resolveColour)
        maColourTargets[0].Resolve();
    if (mu8HasColour && resolveDepth)
        mDepthTarget.Resolve();
}
}
}
}

#undef CGS_ARTIST_FILE_RWGPFXRENDERTARGET_CPP
