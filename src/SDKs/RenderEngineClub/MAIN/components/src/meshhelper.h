#pragma once

#include "types.hpp"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"

namespace rw { struct Resource; struct ResourceDescriptor; }

namespace renderengine
{
class Device;
class IndexBuffer;
class VertexBuffer;

// ARTIST stores the pointer tail directly after these two counts. Allocation
// size is (2 + indexCount + vertexCount) * sizeof(u32), not sizeof a wrapper.
class MeshHelper
{
public:
    struct Parameters
    {
        IndexBuffer* indexBuffers[1];
        VertexBuffer* vertexBuffers[16];

        // DWARF meshhelper.h:66, header-inline: ARTIST has no function of this name and PfxHelper::PfxHelper
        // 0x82408348 holds the stores (0x824085B4..0x824085D0: indexBuffers[0], then sixteen vertexBuffers).
        Parameters()
        {
            indexBuffers[0] = 0;
            for (u32 i = 0; i != 16; ++i) vertexBuffers[i] = 0;
        }
        void SetIndexBuffer(IndexBuffer* value, u32 index = 0) { indexBuffers[index] = value; }
        void SetVertexBuffer(VertexBuffer* value, u32 index = 0) { vertexBuffers[index] = value; }
        const IndexBuffer* GetIndexBuffer(u32 index) const { return indexBuffers[index]; }
        const VertexBuffer* GetVertexBuffer(u32 index) const { return vertexBuffers[index]; }
        u32 CountIndexBuffers() const;
        u32 CountVertexBuffers() const;
    };

    static rw::ResourceDescriptor GetResourceDescriptor(const Parameters&);
    static MeshHelper* Initialize(const rw::Resource&, const Parameters&);
    void Release();
    u32 GetNumIndexBuffers() const { return m_numIndexBuffers; }
    u32 GetNumVertexBuffers() const { return m_numVertexBuffers; }
    const VertexBuffer* GetVertexBuffer(u32 index) const
    {
        return static_cast<const VertexBuffer*>(m_buffers[m_numIndexBuffers + index]);
    }
    // Header inlines like the const form above: ARTIST keeps no copy of any of them, and FixUp 0x82678490 expands the
    // comparison its assert text prints.
    VertexBuffer* GetVertexBuffer(u32 index) { return static_cast<VertexBuffer*>(m_buffers[m_numIndexBuffers + index]); }
    const IndexBuffer* GetIndexBuffer(u32 index) const { return static_cast<const IndexBuffer*>(m_buffers[index]); }
    IndexBuffer* GetIndexBuffer(u32 index) { return static_cast<IndexBuffer*>(m_buffers[index]); }

    template<class TDevice> void Dispatch(TDevice*) const;

    // Not protected: the assert text of BrnVFXMeshCollectionResourceType::FixUp reads `lpMeshHelper->m_buffers[0]` (ARTIST 0x820A7F38).
    u32 m_numIndexBuffers;
    u32 m_numVertexBuffers;
    void* m_buffers[1];
};

// DWARF cmn/renderengine/meshhelper.h:172 defines Dispatch<TDevice>(TDevice* device) in this header (locals `i` and
// `bufferIdx`; the game's shadow::RwDevice is renderengine::Device on the console, shadowingdevice.h:450), so it is a
// header-inline COMDAT the game objects emit: ARTIST's one copy is 0x8227B530, called from BrnDebrisRenderer::RenderDebrisArray
// 0x8228B078 and PfxHelper::RenderQuad 0x823FE530. Its body binds the native singleton with SDK stride = 0 and offset = 0.
template<> inline void MeshHelper::Dispatch<Device>(Device*) const
{
    u32 i;
    u32 bufferIdx;
    for (i = 0; i < m_numIndexBuffers; ++i)
        D3DDevice_SetIndices(::gpD3DDevice, reinterpret_cast<D3DIndexBuffer*>(m_buffers[i]));
    for (bufferIdx = 0; bufferIdx < m_numVertexBuffers; ++bufferIdx)
        D3DDevice_SetStreamSource_Inline(::gpD3DDevice, bufferIdx,
            static_cast<VertexBuffer*>(m_buffers[i + bufferIdx]), 0, 0);
}

CGS_STATIC_ASSERT((sizeof(MeshHelper) == 12), "ARTIST mesh pointer tail");
CGS_STATIC_ASSERT((sizeof(MeshHelper::Parameters) == 68), "ARTIST mesh parameters");
}
