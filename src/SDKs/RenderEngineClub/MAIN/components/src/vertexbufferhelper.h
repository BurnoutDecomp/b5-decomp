#pragma once

#include "rw/rwcore_structs.h"   // rw::ResourceDescriptor / rw::Resource (the inline members below)
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexformat.h"

namespace renderengine
{
class VertexBufferHelper : public VertexBuffer
{
public:
    struct Parameters : public VertexBuffer::Parameters
    {
        // DWARF vertexbufferhelper.h:72. ARTIST's inlined copies (0x824083DC..0x82408418) store the stride and the
        // sixteen VERTEXFORMAT_NA words; numElements is not written (CalculateBufferSize does).
        Parameters()
            : numVertices(0), stride(0)
        {
            for (u32 i = 0; i < 16; ++i)
                elementFormats[i] = VERTEXFORMAT_NA;
        }

        u32 numVertices;
        VertexFormat elementFormats[16];
        u32 numElements;
        u32 stride;

        void SetNumVertices(u32 value) { numVertices = value; }
        void SetElementFormat(u32 index, VertexFormat value) { elementFormats[index] = value; }
        u32 GetNumVertices() const { return numVertices; }
        VertexFormat GetElementFormat(u32 index) const { return elementFormats[index]; }
        void CalculateBufferSize();
    };

    // DWARF vertexbufferhelper.h:94 / :95 are header-inline: ARTIST has no function of either name, and
    // PfxHelper::PfxHelper 0x82408348 shows both expanded (CalculateBufferSize 0x823F8BF0, then
    // VertexBuffer::GetResourceDescriptor 0x82B63778 / VertexBuffer::Initialize 0x82B62ED8).
    static rw::ResourceDescriptor GetResourceDescriptor(Parameters& parameters)
    {
        parameters.CalculateBufferSize();
        return VertexBuffer::GetResourceDescriptor(parameters);
    }
    static VertexBufferHelper* Initialize(const rw::Resource& resource, Parameters& parameters)
    {
        parameters.CalculateBufferSize();
        return static_cast<VertexBufferHelper*>(VertexBuffer::Initialize(resource, parameters));
    }
    static u32 CalculateStride(const VertexFormat*, u32 count);
    bool Lock(BatchIterator&, const Parameters&, u32 flags, u32 offset = 0, u32 size = 0);
    void Unlock(const BatchIterator&, const Parameters&);
};

CGS_STATIC_ASSERT((sizeof(VertexBufferHelper) == 0x28), "ARTIST helper adds no vertex fields");
CGS_STATIC_ASSERT((sizeof(VertexBufferHelper::Parameters) == 0x54), "ARTIST helper parameters");
CGS_STATIC_ASSERT((offsetof(VertexBufferHelper::Parameters, elementFormats) == 0xC), "ARTIST helper formats");
CGS_STATIC_ASSERT((offsetof(VertexBufferHelper::Parameters, numElements) == 0x4C), "ARTIST helper count");
CGS_STATIC_ASSERT((offsetof(VertexBufferHelper::Parameters, stride) == 0x50), "ARTIST helper stride");
}
