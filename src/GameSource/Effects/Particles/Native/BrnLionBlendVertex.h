#pragma once

// ============================================================================
// GameSource/Effects/Particles/Native/BrnLionBlendVertex.h
//
// BrnGraphics::LionBlendVertex -- the 36-byte Lion blend particle vertex
// (position Vector4 + packed RGBA8 colour + uv Vector4) and its writing iterator.
//
// DWARF AUTHORITY (DecFIGS dumps -- the dossier's 'DWARF none found' is a FALSE
// NEGATIVE; the real dumps exist at
//   references/DecFIGS/dwarfdump/GameSource/Effects/Particles/Native/BrnLionBlendVertex.h
//   references/DecFIGS/dwarfdump/GameSource/Effects/Particles/EffectsVertexBuffer.h):
//     BrnLionBlendVertex.h:49  struct LionBlendVertex {
//                                  void FillVertexDescriptorParameters(...);   // :61
//                                  uint32_t GetStride();                        // :92 (== 36)
//                                  struct VertexIterator : EffectsVertexBufferIterator { // :101
//                                      void Write(Vector4, const RGBA8&, Vector4); // :114
//                                  }
//                               }
//     EffectsVertexBuffer.h:20/66  struct EffectsVertexBufferIterator : public
//                                  VertexIteratorBaseClass { uint32_t GetVerticesFree();
//                                  uint32_t GetStride() const; ... }
//   The concrete engine iterator is renderengine::VertexIterator3<VertexTypeFloat4,
//   VertexTypePS3Color(RGBA8), VertexTypeFloat4> (Write<Vector4,RGBA8,Vector4>).
//   Mirrors the committed BrnParticle::NativeParticleVertex::VertexIterator sibling.
//
// STRIDE = 36 (0x24): asserted by Write @ 0x8227E568 (cmplwi r11, 0x24), and equals
//   sizeof(Vector4) + sizeof(RGBA8) + sizeof(Vector4) = 16 + 4 + 16.
//
// Write's asm uses the VertexIteratorBaseClass base fields: current@+0x00 (lwz/subf
// 0(r30)), top@+0x08 (lwz 8(r30)), stride@+0x0C (lwz 0xC(r30)==0x24). X360 pointers
// are 32-bit and widen on the 64-bit host, so absolute offsets are NOT assertable;
// members are pinned BY NAME/ORDER. GROW additively.
//
// EffectsVertexBufferIterator is defined in EffectsVertexBuffer.h, as DWARF has it.
// ============================================================================

#include "types.hpp"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/include/cmn/renderengine/types.h"
#include "SDKs/EATech/include/cmn/renderengine/vertexiterator.h"
#include "rw/math/vpu/types.h" // rw::math::vpu::Vector4
// VertexIteratorBaseClass (cursor/base/top/stride bookkeeping) -- committed home is the
// NativeParticle sibling header.
#include "GameSource/Effects/Particles/Native/BrnNativeParticleVertex.h"
// renderengine::VertexDescriptor::Parameters is named (by reference) in the declaration
// of FillVertexDescriptorParameters below, so the full descriptor type must be visible.
#include "GameSource/Effects/Particles/EffectsVertexBuffer.h"  // EffectsVertexBufferIterator -- the ONE definition


namespace BrnGraphics {

// BrnLionBlendVertex.h:49 (DWARF).
struct LionBlendVertex
{
    // BrnLionBlendVertex.h:61 -- describe the vertex layout to the render engine.
    // Declaration-only (mirrors committed CgsPositionOnlyVertex.h); the nested
    // renderengine::VertexDescriptor::Parameters is resolved at the definition site.
    void FillVertexDescriptorParameters(renderengine::VertexDescriptor::Parameters& arParameters);

    // BrnLionBlendVertex.h:92 -- on-disk vertex stride (asserted 36 in Write).
    static u32 GetStride() { return 36u; }

    // BrnLionBlendVertex.h:101 -- concrete VertexIterator3<Float4,PS3Color,Float4> writer.
    struct VertexIterator : public EffectsVertexBufferIterator
    {
        // X360 @ 0x8227E568. Called from LionBlendRenderer QuadDraw. Writes one 36-byte
        // vertex (position Vector4 @ cur+0, colour RGBA8 @ cur+16, uv Vector4 @ cur+20)
        // and advances mpCurrentAddress by the stride. The body delegates to the generic
        // renderengine::VertexIterator3::Write; only the two GetStride/GetVerticesFree
        // asserts are attested inline in the X360 asm.
        void Write(rw::math::vpu::Vector4 lv4Position,
                   const renderengine::RGBA8& lrColour,
                   rw::math::vpu::Vector4 lv4Uv);
    };
};


#define CGS_ARTIST_BRNLIONBLENDVERTEX_H_FILE "..\\..\\..\\GameSource\\Effects/Particles/Native/BrnLionBlendVertex.h"

// ARTIST 0x8227E568 (DWARF BrnLionBlendVertex.h:114).
inline void LionBlendVertex::VertexIterator::Write(
        rw::math::vpu::Vector4 lv4Position,
        const renderengine::RGBA8& lrColour,
        rw::math::vpu::Vector4 lv4Uv)
{
    // cmplwi r11(=muStride), 0x24 -> assert stride == LionBlendVertex::GetStride() (36).
    CGS_ASSERT_AT( GetStride() == LionBlendVertex::GetStride(),
                "GetStride() == LionBlendVertex::GetStride()" , CGS_ARTIST_BRNLIONBLENDVERTEX_H_FILE, 117);
    // (top - current) / stride != 0.
    CGS_ASSERT_AT( GetVerticesFree() != 0, "GetVerticesFree() != 0" , CGS_ARTIST_BRNLIONBLENDVERTEX_H_FILE, 118);

    typedef renderengine::VertexIterator3<renderengine::VertexTypeFloat4, renderengine::VertexTypePS3Color,
                                          renderengine::VertexTypeFloat4> LionBlendVertexIterator;
    reinterpret_cast<LionBlendVertexIterator*>(this)->Write(lv4Position, lrColour, lv4Uv);
}

#undef CGS_ARTIST_BRNLIONBLENDVERTEX_H_FILE

} // namespace BrnGraphics
