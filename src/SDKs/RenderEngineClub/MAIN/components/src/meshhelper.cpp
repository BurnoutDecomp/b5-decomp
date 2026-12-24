#include "SDKs/RenderEngineClub/MAIN/components/src/meshhelper.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "rw/rwcore_structs.h"

namespace renderengine
{

u32 MeshHelper::Parameters::CountIndexBuffers() const
{
    u32 count = 0;
    // ARTIST 82B63EB8 / 82B64070 evaluates the pointer before the upper bound.
    while (indexBuffers[count] && count < 1) ++count;
    return count;
}

u32 MeshHelper::Parameters::CountVertexBuffers() const
{
    u32 count = 0;
    while (vertexBuffers[count] && count < 16) ++count;
    return count;
}

// ARTIST 82B64070..82B64104, recovered from raw bytes (export set has a hole).
// Size optimization, as the other resource descriptors of this library: the loops enter at their test (0x82B6407C) and the
// descriptor constructor counts down with a record form (0x82B640DC); Initialize 82B63EB8 is the speed form.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
rw::ResourceDescriptor MeshHelper::GetResourceDescriptor(const Parameters& parameters)
{
    const u32 countVertex = parameters.CountVertexBuffers();
    const u32 countIndex = parameters.CountIndexBuffers();
    const u32 size = (2 + countIndex + countVertex) * 4;
    return rw::ResourceDescriptor(size, 4);
}
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", off)
#endif

// ARTIST 82B63EB8.
MeshHelper* MeshHelper::Initialize(const rw::Resource& resource, const Parameters& parameters)
{
    MeshHelper* const mesh = static_cast<MeshHelper*>(resource.m_baseResources[0]);
    u32 buffer = 0;
    mesh->m_numIndexBuffers = parameters.CountIndexBuffers();
    mesh->m_numVertexBuffers = parameters.CountVertexBuffers();
    for (u32 i = 0; i < mesh->m_numIndexBuffers; ++i)
        mesh->m_buffers[buffer++] = parameters.indexBuffers[i];
    for (u32 i = 0; i < mesh->m_numVertexBuffers; ++i)
        mesh->m_buffers[buffer++] = parameters.vertexBuffers[i];
    return mesh;
}

// ARTIST 82402F20 calls this ICF-folded body at 82AD5078: exactly 4E800020.
void MeshHelper::Release()
{
}

VertexBuffer* MeshHelper::GetVertexBuffer(u32 index)
{
    return static_cast<VertexBuffer*>(m_buffers[m_numIndexBuffers + index]);
}
const IndexBuffer* MeshHelper::GetIndexBuffer(u32 index) const
{
    return static_cast<const IndexBuffer*>(m_buffers[index]);
}
IndexBuffer* MeshHelper::GetIndexBuffer(u32 index)
{
    return static_cast<IndexBuffer*>(m_buffers[index]);
}
}
