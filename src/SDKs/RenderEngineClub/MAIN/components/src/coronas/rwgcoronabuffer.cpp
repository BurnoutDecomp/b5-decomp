#include "SDKs/RenderEngineClub/MAIN/components/include/coronas/rwgcoronabuffer.h"

namespace renderengine
{
// ARTIST 0x8228D6C0 initializes the five native descriptor lanes and assigns the memory lane.
rw::ResourceDescriptor CoronaBuffer::GetResourceDescriptor(Parameters& lrParameters)
{
    const u32 alignment = __alignof(Corona);
    const u32 headerSize = (sizeof(CoronaBuffer) + alignment - 1) & ~(alignment - 1);
    const u32 size = static_cast<u32>(lrParameters.miNumCoronas) * sizeof(Corona) + headerSize;
    return rw::ResourceDescriptor(size, alignment);
}

// ARTIST822850D8: the native header is eight bytes and data is aligned to16.
CoronaBuffer* CoronaBuffer::Initialize(const rw::Resource& lrResource, Parameters& lrParameters)
{
    CoronaBuffer* const lpBuffer = static_cast<CoronaBuffer*>(lrResource.m_baseResources[0]);
    lpBuffer->muNumCoronas = static_cast<u32>(lrParameters.miNumCoronas);
    const usize luData = (reinterpret_cast<usize>(lpBuffer) + sizeof(CoronaBuffer) + 15u) & ~static_cast<usize>(15u);
    lpBuffer->mpData = reinterpret_cast<Corona*>(luData);
    return lpBuffer;
}

// DecFIGS rwgcoronabuffer.cpp:37. ARTIST 0x823F7764/0x823F776C call
// the original out-of-line Release, folded to the return at 0x8284CB38.
void CoronaBuffer::Release()
{
}
}
