// NativeParticleVertex::Construct and its static. The iterator's Write is in the header.
#include "GameSource/Effects/Particles/Native/BrnNativeParticleVertex.h"
#include "GameShared/GameClasses/Core/CgsAssert.h" // CGS_ASSERT_AT
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"   // VertexDescriptor::Parameters / GetResourceDescriptor / Initialize
#include <cstdlib>   // malloc (ARTIST 0x822811B8..0x8228122C)

namespace BrnParticle {

// NativeParticleVertex::Construct (DWARF BrnNativeParticleVertex.cpp:62; ARTIST 0x822811A0, 300 B): build the three-element
// vertex descriptor (position at +0, colour at +12, uv at +16, all stream 0; DWARF locals
// lVertexDescriptorParameters :58, lVertexDescriptorResDesc :84, lVertexDescriptorRes :85) and keep it in the static
// mpVertexDescriptor (:100). The allocator argument is never read: ARTIST sizes the descriptor with
// VertexDescriptor::GetResourceDescriptor and takes its memory from malloc (0x822811B8..0x8228122C), then wraps the
// pointer in a rw::Resource (five zero words and the lane-0 pointer, as 0x8227D06C does). The two asserts bake this
// file's unity path with lines 87 / 89 (li r5, 0x57 / 0x59).
#define CGS_ARTIST_UNITY_BRNNATIVEPARTICLEVERTEX_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/Native/BrnNativeParticleVertex.cpp"
void NativeParticleVertex::Construct(rw::IResourceAllocator* lpAllocator)
{
    (void)lpAllocator;
    renderengine::VertexDescriptor::Parameters lVertexDescriptorParameters;
    // The element words are the X360 native lanes (stream, offset, format word, usage index): 0x2A23B9 / 0x14C86 /
    // 0x2C23A5 and usage indices 1 / 4 / 6 as ARTIST stores them at 0x822811D0..0x82281220.
    lVertexDescriptorParameters.maElements[0].mu16Stream    = 0;
    lVertexDescriptorParameters.maElements[0].miOffset      = 0x002A23B9;
    lVertexDescriptorParameters.maElements[0].mu16Pad0      = 0;
    lVertexDescriptorParameters.maElements[0].mu8UsageIndex = 1;
    lVertexDescriptorParameters.maElements[1].mu16Stream    = 0;
    lVertexDescriptorParameters.maElements[1].mu16Pad0      = 12;
    lVertexDescriptorParameters.maElements[1].miOffset      = 0x00014C86;
    lVertexDescriptorParameters.maElements[1].mu8UsageIndex = 4;
    lVertexDescriptorParameters.maElements[2].mu16Stream    = 0;
    lVertexDescriptorParameters.maElements[2].mu16Pad0      = 16;
    lVertexDescriptorParameters.maElements[2].miOffset      = 0x002C23A5;
    lVertexDescriptorParameters.maElements[2].mu8UsageIndex = 6;

    const rw::ResourceDescriptor lVertexDescriptorResDesc =
        renderengine::VertexDescriptor::GetResourceDescriptor(lVertexDescriptorParameters);
    void* const lpDescriptorMemory = malloc(lVertexDescriptorResDesc.m_baseResourceDescriptors[0].m_size);
    rw::Resource lVertexDescriptorRes(lpDescriptorMemory);

    CGS_ASSERT_AT(mpVertexDescriptor == 0, "mpVertexDescriptor == NULL",
                  CGS_ARTIST_UNITY_BRNNATIVEPARTICLEVERTEX_CPP_FILE, 87);
    mpVertexDescriptor = renderengine::VertexDescriptor::Initialize(&lVertexDescriptorRes, &lVertexDescriptorParameters);
    CGS_ASSERT_AT(mpVertexDescriptor != 0, "mpVertexDescriptor",
                  CGS_ARTIST_UNITY_BRNNATIVEPARTICLEVERTEX_CPP_FILE, 89);
}

// DWARF BrnNativeParticleVertex.h:100 `extern VertexDescriptor* mpVertexDescriptor` (ARTIST global 0x82FAB6A4).
// Written by NativeParticleVertex::Construct (:62, above); zero until then.
renderengine::VertexDescriptorData* NativeParticleVertex::mpVertexDescriptor = 0;

} // namespace BrnParticle
