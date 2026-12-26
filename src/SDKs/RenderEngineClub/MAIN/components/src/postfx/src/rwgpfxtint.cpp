#include "SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxtint.h"

namespace
{
    // ARTIST 0x82044D30, 344 bytes. SHA-256:
    // 42cea426788d4455c4cca2b7c9a97cdb5697feb0813f015e24adba9f2944d44d
    __declspec(align(4)) const u8 kTintPixelProgram[] = {
        0x10, 0x2A, 0x11, 0x00, 0x00, 0x00, 0x01, 0x10, 0x00, 0x00, 0x00, 0x48, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xEC, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC4, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0xB7,
        0xFF, 0xFF, 0x03, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x08,
        0x00, 0x00, 0x00, 0xB0, 0x00, 0x00, 0x00, 0x58, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x68, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x00, 0x02, 0x00, 0x00,
        0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x88, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x98,
        0x00, 0x03, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA0, 0x00, 0x00, 0x00, 0x00,
        0x63, 0x6F, 0x6C, 0x6F, 0x75, 0x72, 0x42, 0x75, 0x66, 0x66, 0x65, 0x72, 0x00, 0xAB, 0xAB, 0xAB,
        0x00, 0x04, 0x00, 0x0C, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x6C, 0x6F, 0x6F, 0x6B, 0x75, 0x70, 0x4F, 0x66, 0x66, 0x73, 0x65, 0x74, 0x00, 0xAB, 0xAB, 0xAB,
        0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x74, 0x69, 0x6E, 0x74, 0x4D, 0x61, 0x70, 0x00, 0x00, 0x04, 0x00, 0x0D, 0x00, 0x01, 0x00, 0x01,
        0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x70, 0x73, 0x5F, 0x33, 0x5F, 0x30, 0x00, 0x32,
        0x2E, 0x30, 0x2E, 0x36, 0x35, 0x33, 0x34, 0x2E, 0x31, 0x00, 0xAB, 0xAB, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x48, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x08, 0x21, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x30, 0x50,
        0x00, 0x00, 0x00, 0x00, 0x40, 0x01, 0xC4, 0x00, 0x22, 0x00, 0x00, 0x99, 0x10, 0x00, 0x00, 0x01,
        0x1F, 0x1F, 0xFE, 0x88, 0x00, 0x00, 0x40, 0x00, 0xC8, 0x07, 0x00, 0x00, 0x00, 0xC0, 0xC0, 0x00,
        0xA0, 0x00, 0x00, 0x00, 0x90, 0x18, 0x00, 0x01, 0x1F, 0x1F, 0xF6, 0x88, 0x00, 0x00, 0x80, 0x00,
        0xC8, 0x0F, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE2, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    };
    rw::Resource gTintPixelProgramResource;
    renderengine::ProgramBufferData* gpTintPixelProgram = 0;
}

namespace rw
{
namespace graphics
{
namespace postfx
{


    const renderengine::BlendState* Tint::s_blendState = 0;   // ARTIST 0x82FAEE88
}
}
}

namespace rw
{
namespace graphics
{
namespace postfx
{

    // DWARF rwgpfxtint.h:25; the PS3 BrnPostFx::Construct calls it, ARTIST's inlines it (0x8240A210..0x8240A274).
    rw::ResourceDescriptor Tint::GetResourceDescriptor(const Parameters&)
    {
        return rw::ResourceDescriptor(sizeof(Tint), 0x80);
    }

    // ARTIST 0x82403B48.
    Tint* Tint::Initialize(const rw::Resource& resource, const Parameters& parameters)
    {
        // DWARF rwgpfxtint.cpp:41, :42, :51, :66.
        rw::ResourceDescriptor descriptor;
        Tint* object = static_cast<Tint*>(resource.GetMemoryResource());
        object->m_blendLock = false;
        object->m_allocator = parameters.mpAllocator;

        renderengine::Texture::Parameters textureParameters;
        textureParameters.muFlags = 0;
        textureParameters.meType = renderengine::Texture::TYPE_3D;
        textureParameters.meFormat = static_cast<renderengine::PixelFormat>(0x18280186);
        textureParameters.muNumLevels = 1;
        textureParameters.muWidth = parameters.muSize;
        textureParameters.muHeight = parameters.muSize;
        textureParameters.muDepth = parameters.muSize;
        descriptor = renderengine::Texture::GetResourceDescriptor(textureParameters);
        object->m_textureTintMapResource = parameters.mpAllocator->Allocate(descriptor, 0);
        object->m_textureTintMap = renderengine::Texture::Initialize(object->m_textureTintMapResource, textureParameters);

        renderengine::TextureState::Parameters textureStateParameters;
        textureStateParameters.SetTexture(object->m_textureTintMap);
        textureStateParameters.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        textureStateParameters.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        textureStateParameters.SetMipFilter(renderengine::SamplerState::FILTERMODE_NEAREST);
        textureStateParameters.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        textureStateParameters.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        textureStateParameters.SetAddressW(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        textureStateParameters.muMagFilterZ = 1;
        textureStateParameters.muMinFilterZ = 1;
        descriptor = renderengine::TextureState::GetResourceDescriptor(textureStateParameters);
        object->m_textureStateTintMapResource = parameters.mpAllocator->Allocate(descriptor, 0);
        object->m_textureStateTintMap = renderengine::TextureState::Initialize(object->m_textureStateTintMapResource, textureStateParameters);

        renderengine::ProgramBuffer::GetVariableHandleByName(gpTintPixelProgram,
            reinterpret_cast<const u8*>("lookupOffset"), &object->m_colourLookupOffsetHandle);
        object->m_colourLookupOffset = rw::math::vpu::Vector4(0.0f, 0.0f, 0.0f, 0.0f);
        return object;
    }

    // ARTIST 0x823F8310.
    TintBlendParameters& Tint::BeginBlendJob()
    {
        m_textureTintMap->Lock(2, 0, 0, m_textureLock);
        m_blendParameters.size = m_textureTintMap->GetWidth();
        m_blendParameters.dstStride = m_textureLock.muStride;
        m_blendParameters.dstSliceStride = m_textureLock.muSliceStride;
        m_blendParameters.dst = static_cast<u8*>(m_textureLock.mpPixelData);
        return m_blendParameters;
    }

    void Tint::EndBlendJob()
    {
        m_textureTintMap->Unlock(m_textureLock);
    }

    void Tint::Release()
    {
        m_textureTintMap->Release();
        m_allocator->Free(m_textureTintMapResource);
        m_allocator->Free(m_textureStateTintMapResource);
    }

    // ARTIST 0x823FE7F0.
    renderengine::ProgramBufferData* Tint::InitializePixelProgram(rw::IResourceAllocator* allocator)
    {
        renderengine::ProgramBufferParameters params;
        params.mMicrocodeParts.cbCachedPartSize = 0;
        params.mMicrocodeParts.cbPhysicalPartSize = 0;
        params.muConstantTableSize = 0;
        params.muNumVariables = 0;
        params.mpFunction = kTintPixelProgram;
        params.miShaderType = 1;
        params.muProgramSize = sizeof(kTintPixelProgram);
        const rw::ResourceDescriptor descriptor =
            renderengine::ProgramBuffer::GetResourceDescriptor(params);
        gTintPixelProgramResource = allocator->Allocate(descriptor, 0);
        gpTintPixelProgram = renderengine::ProgramBuffer::Initialize(
            &gTintPixelProgramResource, &params);
        return gpTintPixelProgram;
    }
}
}
}
