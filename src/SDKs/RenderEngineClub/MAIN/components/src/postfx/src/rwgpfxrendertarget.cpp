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

namespace rw { namespace graphics { namespace postfx {

// ARTIST 827E73B0 inlines the five Target parameter constructors.
Target::Parameters::Parameters()
    : mpAllocator(0), mu32Width(0), mu32Height(0), mu32Pitch(0),
      mBufferFormat(renderengine::PIXELFORMAT_NA), mTextureFormat(renderengine::PIXELFORMAT_NA), mTextureType(1),
      mu32MultiSampleFormat(0), mFilterMode(1), mbUseStencil(false),
      mn32BaseEDRAM(0), mn32HierarchicalZAddress(0), mn32CompressionBase(-1),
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

// ARTIST 824034D0.
void Target::CreateColor(const Parameters& parameters)
{
    mu8NumSections = parameters.mu8NumSections;
    renderengine::Texture::Parameters texture;
    texture.meType = static_cast<renderengine::Texture::Type>(parameters.mTextureType);
    texture.muFlags = 0;
    texture.muWidth = parameters.mu32Width;
    texture.muHeight = parameters.mu32Height;
    texture.muDepth = 1;
    texture.muNumLevels = 1;
    texture.meFormat = parameters.mTextureFormat;
    mpTexture = AllocateAndInitializeTexture(parameters, texture);
    if (mpTexture)
    {
        renderengine::TextureState::Parameters state;
        state.muAddressU = 2;
        state.muAddressV = 2;
        state.muMagFilter = parameters.mFilterMode;
        state.muMinFilter = parameters.mFilterMode;
        state.muMipFilter = 2;
        state.mpTexture = mpTexture;
        const rw::ResourceDescriptor descriptor = renderengine::TextureState::GetResourceDescriptor(state);
        const rw::Resource resource = parameters.mpAllocator->DoAllocate(descriptor, 0);
        mpTextureState = renderengine::TextureState::Initialize(resource, state);
    }
    renderengine::PixelBuffer::Parameters buffer;
    buffer.type = renderengine::PixelBuffer::TYPE_RENDERTARGET;
    buffer.flags = 1;
    buffer.width = parameters.mu32Width;
    buffer.height = parameters.mu32Height;
    buffer.format = parameters.mBufferFormat;
    buffer.multiSampleType = static_cast<D3DMULTISAMPLE_TYPE>(parameters.mu32MultiSampleFormat);
    buffer.colorExpBias = 0;
    const rw::ResourceDescriptor descriptor = renderengine::PixelBuffer::GetResourceDescriptor(buffer);
    const rw::Resource resource = parameters.mpAllocator->DoAllocate(descriptor, 0);
    mpPixelBuffer = renderengine::PixelBuffer::Initialize(resource, buffer);
    mpPixelBuffer->Xbox2SetBaseEDRAM(static_cast<s16>(parameters.mn32BaseEDRAM));
}

// ARTIST 82403688.
void Target::CreateDepth(const Parameters& parameters)
{
    renderengine::Texture::Parameters texture;
    texture.meType = renderengine::Texture::TYPE_2D;
    texture.muFlags = 0;
    texture.muWidth = parameters.mu32Width;
    texture.muHeight = parameters.mu8NumSections * parameters.mu32Height;
    texture.muDepth = 1;
    texture.muNumLevels = 1;
    texture.meFormat = parameters.mTextureFormat;
    mpTexture = AllocateAndInitializeTexture(parameters, texture);
    mpHiZTexture = 0;
    if (parameters.mbUseStencil)
    {
        texture.muFlags = 1;
        texture.meFormat = static_cast<renderengine::PixelFormat>(0x18280186);
        mpHiZTexture = AllocateAndInitializeTexture(parameters, texture);
        mpHiZTexture->Format.BaseAddress = mpTexture->Format.BaseAddress;
        mpHiZTexture->Xbox2CheckPhysicalMemoryFlags();
    }
    mu8NumSections = parameters.mu8NumSections;
    renderengine::PixelBuffer::Parameters buffer;
    buffer.type = renderengine::PixelBuffer::TYPE_DEPTHSTENCIL;
    buffer.flags = 1;
    buffer.width = parameters.mu32Width;
    buffer.height = parameters.mu32Height;
    buffer.format = parameters.mBufferFormat;
    buffer.multiSampleType = static_cast<D3DMULTISAMPLE_TYPE>(parameters.mu32MultiSampleFormat);
    buffer.colorExpBias = 0;
    const rw::ResourceDescriptor descriptor = renderengine::PixelBuffer::GetResourceDescriptor(buffer);
    const rw::Resource resource = parameters.mpAllocator->DoAllocate(descriptor, 0);
    mpPixelBuffer = renderengine::PixelBuffer::Initialize(resource, buffer);
    mpPixelBuffer->Xbox2SetBaseHierarchicalZ(parameters.mn32HierarchicalZAddress);
    mpPixelBuffer->Xbox2SetBaseEDRAM(static_cast<s16>(parameters.mn32BaseEDRAM));
}

// ARTIST 823F9118.
void Target::Resolve()
{
    if (mpTexture)
        mpPixelBuffer->Xbox2ResolveTo(mpTexture, 0, 0, 0, 0, 0, 0, 1.0f, 0);
}

// ARTIST 823F9170: a single section resolves to the destination face;
// multiple sections use a vertical atlas and the real XDK surface dimensions.
void Target::Resolve(u32 section)
{
    if (!mpTexture) return;
    if (mu8NumSections <= 1)
    {
        mpPixelBuffer->Xbox2ResolveTo(mpTexture, 0, 0, 0, 0, section, 0, 1.0f, 0);
        return;
    }
    D3DRECT source;
    source.x1 = 0; source.y1 = 0;
    source.x2 = mpPixelBuffer->Width + 1;
    source.y2 = mpPixelBuffer->Height + 1;
    D3DPOINT destination;
    destination.x = 0;
    destination.y = (mpPixelBuffer->Height + 1) * section;
    D3DDevice_Resolve(gpD3DDevice, 4, &source, mpTexture, &destination, 0, 0, 0, 1.0f, 0, 0);
}

// ARTIST 8240A548/5D8/5E0 and 8240A5E4 inline these accessors.
renderengine::Texture* RenderTarget::GetTexture(u32 index)
{
    return maColourTargets[index].mpTexture;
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

// ARTIST 824037E8. The depth sampler is Target::mpTextureState at +8C.
void RenderTarget::CreateStates(const Parameters& parameters)
{
    mu8NumSections = parameters.mu8NumSections;
    if (muColourMode == eRenderTarget_CREATE || (muColourMode == eRenderTarget_NONE && muDepthStencilMode != eRenderTarget_NONE))
    {
        renderengine::RenderTargetState::Parameters state;
        for (u32 i = 0; i < 5; ++i) state.targets[i] = 0;
        if (muColourMode == eRenderTarget_CREATE) state.targets[0] = maColourTargets[0].mpPixelBuffer;
        if (muDepthStencilMode == eRenderTarget_CREATE || muDepthStencilMode == eRenderTarget_USE_PROVIDED)
            state.targets[4] = mDepthTarget.mpPixelBuffer;
        else if (muDepthStencilMode == eRenderTarget_USE_DEVICE_FOR_WRITE)
            state.targets[4] = &renderengine::gOriginalDepthStencilBuffer;
        const rw::ResourceDescriptor descriptor = renderengine::RenderTargetState::GetResourceDescriptor(state);
        const rw::Resource resource = mpAllocator->DoAllocate(descriptor, 0);
        mpSection0State = renderengine::RenderTargetState::Initialize(resource, state);
        if (muColourMode == eRenderTarget_NONE && parameters.mu8NumSections > 1)
        {
            CGS_ASSERT_AT(parameters.maColourTargetParams[0].mTextureType != renderengine::Texture::TYPE_CUBE,
                       "params.GetColorTargetParameters(0).GetTextureType() != Texture::TYPE_CUBE", CGS_ARTIST_FILE_RWGPFXRENDERTARGET_CPP, 784);
            CGS_ASSERT_AT(muDepthStencilMode != eRenderTarget_USE_DEVICE_FOR_WRITE, "m_depthStencilMode != eRenderTarget_USE_DEVICE_FOR_WRITE", CGS_ARTIST_FILE_RWGPFXRENDERTARGET_CPP, 785);
        }
    }
    if (!parameters.mbUseDepthStencilAsTexture || muDepthStencilMode == eRenderTarget_USE_PROVIDED)
    {
        mDepthTarget.mpTextureState = 0;
        return;
    }
    renderengine::TextureState::Parameters state;
    state.mpTexture = mDepthTarget.mpHiZTexture ? mDepthTarget.mpHiZTexture : mDepthTarget.mpTexture;
    if (muColourMode == eRenderTarget_NONE && muDepthStencilMode != eRenderTarget_NONE)
    {
        state.mbWhiteBorder = 1;
        state.muAddressU = 6;
        state.muAddressV = 6;
    }
    else
    {
        state.muAddressU = 2;
        state.muAddressV = 2;
    }
    state.muMipFilter = 2;
    const rw::ResourceDescriptor descriptor = renderengine::TextureState::GetResourceDescriptor(state);
    const rw::Resource resource = mpAllocator->DoAllocate(descriptor, 0);
    mDepthTarget.mpTextureState = renderengine::TextureState::Initialize(resource, state);
}

// ARTIST 824088B0; four colour records followed by the depth record.
RenderTarget::RenderTarget(const Parameters& parameters)
{
    mpAllocator = 0;
    muWidth = parameters.mu32Width;
    muHeight = parameters.mu32Height;
    muColourMode = parameters.mColourMode;
    muDepthStencilMode = parameters.mDepthStencilMode;
    mu8HasColour = parameters.mbUseDepthStencilAsTexture;
    for (u32 i = 0; i < 4; ++i)
    {
        maColourTargets[i].mpPixelBuffer = 0;
        maColourTargets[i].mpTexture = 0;
        maColourTargets[i].mpTextureState = 0;
        maColourTargets[i].mpHiZTexture = 0;
        maColourTargets[i].mbIsShared = false;
    }
    mDepthTarget.mpPixelBuffer = 0;
    mDepthTarget.mpTexture = 0;
    mDepthTarget.mpTextureState = 0;
    mDepthTarget.mpHiZTexture = 0;
    mDepthTarget.mbIsShared = false;
    mpAllocator = parameters.mpAllocator ? parameters.mpAllocator : rw::ResourceAllocatorRegistry::GetDefaultAllocator();
    Target::Parameters target = parameters.maColourTargetParams[0];
    target.mpAllocator = mpAllocator;
    target.mu32Width = parameters.mu32Width;
    target.mu32Height = parameters.mu32Height;
    target.mu8NumSections = parameters.mu8NumSections;
    if (muColourMode == eRenderTarget_CREATE)
        maColourTargets[0].CreateColor(target);
    else if (muColourMode == eRenderTarget_USE_DEVICE_FOR_WRITE)
        maColourTargets[0].mpPixelBuffer = &renderengine::gOriginalColorBuffer;
    if (muDepthStencilMode == eRenderTarget_CREATE)
    {
        target = parameters.mDepthStencilParams;
        target.mpAllocator = mpAllocator;
        target.mu32Width = parameters.mu32Width;
        target.mu32Height = parameters.mu32Height;
        target.mbUseStencil = parameters.mbUseDepthStencilAsTexture;
        target.mu8NumSections = parameters.mu8NumSections;
        mDepthTarget.CreateDepth(target);
    }
    else if (muDepthStencilMode == eRenderTarget_USE_PROVIDED)
    {
        mDepthTarget = *parameters.mpProvidedDepthStencilTarget;
        mDepthTarget.mbIsShared = true;
    }
    mpSection0State = 0;
    CreateStates(parameters);
}

// ARTIST 82409B60.
RenderTarget* RenderTarget::Initialize(const Parameters& parameters)
{
    rw::ResourceDescriptor descriptor;
    descriptor.m_baseResourceDescriptors[0] = ::rw::BaseResourceDescriptor(sizeof(RenderTarget), 16);
    // DWARF rwgpfxrendertarget.cpp:598..:613 calls Parameters::GetAllocator (the accessor tested directly: ARTIST's
    // compare is the signed `cmpwi r10, 0` at 0x82409B94, which a stored local does not give).
    rw::IResourceAllocator* allocator = parameters.GetAllocator()
        ? parameters.GetAllocator() : rw::ResourceAllocatorRegistry::GetDefaultAllocator();
    const rw::Resource resource = allocator->Allocate(descriptor, 0);
    void* memory = resource.m_baseResources[0];
    return memory ? new (memory) RenderTarget(parameters) : 0;
}


}}}

#undef CGS_ARTIST_FILE_RWGPFXRENDERTARGET_CPP
