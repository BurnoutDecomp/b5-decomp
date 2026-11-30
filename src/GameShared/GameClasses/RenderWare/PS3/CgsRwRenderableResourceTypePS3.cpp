#include "GameShared/GameClasses/RenderWare/cross/CgsRwRenderableResourceType.h"
#include "GameShared/GameClasses/Graphics/Dispatch/renderablemesh.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/indexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include "rw/rwcore_structs.h"

CGS_STATIC_ASSERT((offsetof(RenderableMesh, mu8NumVertexBuffers) == 0x26), "ARTIST mesh vertex count");
CGS_STATIC_ASSERT((offsetof(RenderableMesh, maBuffers) == 0x28), "ARTIST mesh buffer table");
CGS_STATIC_ASSERT((sizeof(rw::Resource) == 20), "ARTIST five resource lanes");

// ARTIST 828A8968; DecFIGS CgsRwRenderableResourceType.h declares the mesh
// and the original five-lane resource, which the caller forwards unchanged.
namespace CgsResource
{
    void RwRenderableResourceType::FixUpRenderableMesh(RenderableMesh* lpMesh,
                                                       const rw::Resource& lrResource) const
    {
        const uintptr_t luPointerBase = reinterpret_cast<uintptr_t>(lrResource.GetMemoryResource());

        for (u32 luI = 0; luI < lpMesh->GetNumVertexBuffers(); ++luI)
        {
            const uintptr_t luAddress = reinterpret_cast<uintptr_t>(lpMesh->maBuffers[1 + luI]) + luPointerBase;
            lpMesh->maBuffers[1 + luI] = reinterpret_cast<void*>(luAddress);
        }

        const uintptr_t luIndexAddress = reinterpret_cast<uintptr_t>(lpMesh->maBuffers[0]) + luPointerBase;
        lpMesh->maBuffers[0] = reinterpret_cast<void*>(luIndexAddress);
        renderengine::IndexBuffer* lpIndexBuffer = lpMesh->GetIndexBuffer();
        lpIndexBuffer->Address += reinterpret_cast<u32>(lrResource.GetPhysicalMemoryResource());
        lpIndexBuffer->Xbox2CheckPhysicalMemoryFlags();

        for (u32 luI = 0; luI < lpMesh->GetNumVertexBuffers(); ++luI)
        {
            renderengine::VertexBuffer* lpVertexBuffer = lpMesh->GetVertexBuffer(luI);
            // The XDK vertex base is in dwords. The physical lane is in bytes.
            const u32 luBufferOffset = reinterpret_cast<u32>(lrResource.GetPhysicalMemoryResource());
            lpVertexBuffer->Format.BaseAddress += luBufferOffset / sizeof(u32);
            lpVertexBuffer->Xbox2CheckPhysicalMemoryFlags();
        }
    }
}
