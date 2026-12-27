#pragma once

#include "types.hpp"
#include <xtl.h>
#include "rw/rwcore_structs.h"   // rw::ResourceDescriptor: GetResourceDescriptor is header-inline

namespace rw { struct Resource; }

namespace renderengine
{
// ARTIST 82B62100 initializes the SDK header and appends the index count.
class IndexBuffer : public D3DIndexBuffer
{
public:
    // Names from DecFIGS indexbuffer.h; ARTIST 82B60730 writes these words.
    struct Parameters
    {
        // DecFIGS indexbuffer.h:83 `Parameters()`: ARTIST zeroes the three words before GetParameters fills them
        // (CgsResource::RwRenderableResourceType::GetSerialisedResourceDescriptor 0x828A9B28..0x828A9B30).
        Parameters() : type(0), depth(0), numIndices(0) {}

        u32 type;
        u32 depth;
        u32 numIndices;

        // DWARF indexbuffer.h, in CreateGeometry's call list.
        void SetType(u32 value) { type = value; }
        void SetDepth(u32 value) { depth = value; }
        void SetNumIndices(u32 value) { numIndices = value; }
    };

    // DecFIGS names; ARTIST 82B60760 writes both words on a successful lock.
    struct Locked { void* indices; u32 indexStride; };
    enum { LOCK_READ = 1, LOCK_WRITE = 2, LOCK_NOOVERWRITE = 8 };
    // DecFIGS indexbuffer.h:112, a static member returning the descriptor by value. ARTIST has no out-of-line copy (the
    // renderable sizer 0x828A9AB0 and the sky dome 0x824076D8 expand it): lane 0 holds the header {0x24, 4} and lane 2
    // the 16-byte-rounded index bytes {n, 4}, as VertexBuffer::GetResourceDescriptor's lanes 0 and 2. The byte count is
    // Initialize's `Size`, 2 or 4 bytes an index by the buffer's depth.
    static rw::ResourceDescriptor GetResourceDescriptor(const Parameters& parameters)
    {
        rw::ResourceDescriptor descriptor;
        descriptor.m_baseResourceDescriptors[0] = rw::BaseResourceDescriptor(sizeof(IndexBuffer), 4);
        const u32 bytesPerIndex = parameters.depth == 16 ? 2u : 4u;
        const u32 size = bytesPerIndex * parameters.numIndices;
        descriptor.m_baseResourceDescriptors[2] = rw::BaseResourceDescriptor((size + 15) & ~15, 4);
        return descriptor;
    }

    static IndexBuffer* Initialize(const rw::Resource&, const Parameters&);
    bool Lock(u32 flags, Locked& locked);
    void Unlock(const Locked& locked);
    void GetParameters(Parameters&) const;
    void Xbox2CheckPhysicalMemoryFlags();

protected:
    u32 m_numIndices;
};

CGS_STATIC_ASSERT((sizeof(D3DIndexBuffer) == 0x20), "ARTIST SDK index header");
CGS_STATIC_ASSERT((offsetof(D3DIndexBuffer, Address) == 0x18), "ARTIST index GPU address");
CGS_STATIC_ASSERT((sizeof(IndexBuffer) == 0x24), "ARTIST index buffer");
CGS_STATIC_ASSERT((sizeof(IndexBuffer::Parameters) == 0x0C), "ARTIST index parameters");
}
