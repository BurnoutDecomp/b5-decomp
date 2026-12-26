#pragma once

// ============================================================================
// GameSource/Effects/Particles/Native/BrnNativeParticleVertex.h
//
// BrnParticle::NativeParticleVertex -- the 24-byte native particle vertex
// (position float3 + packed colour u32 + uv float2) and its writing iterator.
//
// DWARF AUTHORITY (DecFIGS dumps -- the dossier's 'DWARF none found' is a FALSE
// NEGATIVE; the real dumps exist):
//   BrnNativeParticleVertex.h:45  struct NativeParticleVertex {
//                                     VertexDescriptor* mpVertexDescriptor; // :100
//                                     void Construct(rw::IResourceAllocator*); // :62
//                                     VertexDescriptor* GetVertexDescriptor(); // :65
//                                     uint32_t GetStride();                    // :69 (== 24)
//                                  }
// ============================================================================

#include "types.hpp"
#include "rw/math/vpu/types.h" // rw::math::vpu::Vector4
#include "GameSource/Effects/Particles/EffectsVertexBuffer.h" // EffectsVertexBufferIterator
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // rw::math::fpu::Vector2Template
#include "SDKs/EATech/include/cmn/renderengine/types.h"            // RGBA8
#include "SDKs/EATech/include/cmn/renderengine/vertexiterator.h"   // VertexIterator3

namespace renderengine { class VertexDescriptor; struct VertexDescriptorData; }
namespace rw { class IResourceAllocator; }

namespace BrnParticle {

// BrnNativeParticleVertex.h:45 (DWARF).
struct NativeParticleVertex
{
    // BrnNativeParticleVertex.h:100 -- DWARF `extern VertexDescriptor* mpVertexDescriptor`, a STATIC: ARTIST
    // reads it from one global (0x82FAB6A4) in SparkRenderer::Dispatch / BrnSimpleParticleRenderer::Dispatch.
    // The native descriptor object is renderengine::VertexDescriptorData (states/vertexdescriptor.h).
    static renderengine::VertexDescriptorData* mpVertexDescriptor;

    static void Construct(rw::IResourceAllocator* lpAllocator);   // :62; the allocator arrives in r3 (0x8229C074)
    // :65 -- header-inline (no .cpp line in DWARF; ARTIST has no out-of-line copy): the static's value.
    static renderengine::VertexDescriptorData* GetVertexDescriptor() { return mpVertexDescriptor; }

    // BrnNativeParticleVertex.h:69 -- the on-disk vertex stride (asserted 24 in Write).
    static u32 GetStride() { return 24u; }

    // The writing iterator, an EffectsVertexBufferIterator as LionBlendVertex's is (DWARF BrnLionBlendVertex.h:101): the
    // builders hand the one object to BeginBatch, Write and EndBatch (SparkVertexBufferBuilder 0x82920E40..0x82920EC8).
    struct VertexIterator : public EffectsVertexBufferIterator
    {
        void Write(const rw::math::vpu::Vector4 lv4Position,
                   const renderengine::RGBA8& lrColour,
                   const rw::math::fpu::Vector2Template<f32>& lrUv);
    };
};

// ARTIST 0x82101320: the path both asserts load.
#define CGS_ARTIST_NATIVEPARTICLEVERTEX_H_FILE "..\\..\\..\\GameSource\\Effects/Particles/Native/BrnNativeParticleVertex.h"

// ARTIST 0x8291E478. Its asserts name this header (lines 88 and 89), so the body stands here; only the particle job
// uses it, in the job form of the assertions.
inline void NativeParticleVertex::VertexIterator::Write(const rw::math::vpu::Vector4 lv4Position,
                                                        const renderengine::RGBA8& lrColour,
                                                        const rw::math::fpu::Vector2Template<f32>& lrUv)
{
    CGS_ASSERT_AT(GetStride() == NativeParticleVertex::GetStride(),
                  "GetStride() == NativeParticleVertex::GetStride()", CGS_ARTIST_NATIVEPARTICLEVERTEX_H_FILE, 88);
    CGS_ASSERT_AT(GetVerticesFree() != 0, "GetVerticesFree() != 0", CGS_ARTIST_NATIVEPARTICLEVERTEX_H_FILE, 89);

    // DWARF names the element iterators' Write (drvvertexiterator.h:80, :580) and VertexIterator3 that chains them.
    typedef renderengine::VertexIterator3<renderengine::VertexTypeFloat3, renderengine::VertexTypePS3Color,
                                          renderengine::VertexTypeFloat2> NativeParticleVertexIterator;
    reinterpret_cast<NativeParticleVertexIterator*>(this)->Write(rw::math::vpu::Vector3(lv4Position.mV), lrColour, lrUv);
}

#undef CGS_ARTIST_NATIVEPARTICLEVERTEX_H_FILE

} // namespace BrnParticle
