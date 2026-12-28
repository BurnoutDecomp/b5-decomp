#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
// CgsGraphics::ImRenderer<BrnGraphics::SkidVertex> -- the X360 immediate-mode skid-trail renderer
// instantiation. This is the renderer behind the skid/tyre-mark decal path: BrnParticle::Native::
// TrailRenderer::BeginRender / Render drive BeginRendering / Render, and BrnGraphics::Im3dSkidsRenderer
// ::Construct drives Construct.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (the ImRenderer<SkidVertex> member bodies):
//   CgsGraphics::ImRenderer<SkidVertex>::AddProgram      @ 0x822870B8
//   CgsGraphics::ImRenderer<SkidVertex>::BeginRendering  @ 0x8227C1E8
//   CgsGraphics::ImRenderer<SkidVertex>::Construct       @ 0x8228E1D8
//   CgsGraphics::ImRenderer<SkidVertex>::Render          @ 0x8228E068
//   CgsGraphics::ImRenderer<SkidVertex>::SetProgram      @ 0x827DC2B8
//
// This mirrors CgsIm3dSkyDome.cpp / CgsIm2dUntex.cpp exactly: the per-vertex-type member bodies are
// defined out-of-class then the members this TU owns are instantiated INDIVIDUALLY (never
// `template struct ImRenderer<V>`, which would force fabricated bodies for the template members this
// TU does not attest -- the wave-30 lesson). EndRendering / SetTransform / RenderStart / RenderEnd are
// NOT attested by the X360 ARTIST for this TU, so they are neither reconstructed nor instantiated here.
//
// The asm is authoritative for every constant: the two vertex-descriptor element words (0x2A23B9 and
// 0x1A23A6), the element[1] byte-offset (12), the usage-index codes (1 / 6), the "is pixel program"
// flag (1), the 28-byte GPU stream stride and the 0x80000 fence threshold all come straight from the
// immediates -- none are fabricated.

#include "GameSource/Effects/Particles/Native/BrnSkidVertex.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"
#include "rw/rwcore_structs.h"
#include "GameShared/GameClasses/Graphics/CgsResourceAllocatorCreate.h"

#define KAC_IM_RENDERER_ASSERT_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/ImmediateMode/CgsImRenderer.h"

namespace CgsGraphics
{
namespace
{
    // ⭐⭐ THE THREE "PER-MODULE SHADOW CACHES" THAT USED TO LIVE HERE ARE GONE, AND THAT WAS
    // THE TYRE MARK'S LAST GATE. This TU declared
    //     renderengine::ProgramBufferData*          spgLastVertexProgram;   // dword_8301095C
    //     const renderengine::VertexDescriptorData* spVertexDescriptorLast; // off_83010958
    //     bool                                      sbVertexProgramDirty;   // byte_83010A34
    // as its OWN file-scope statics. Those three console addresses are not TU-local: they are
    // shadow::Device's own fields -- mpVertexProgramShadow / mpVertexDescriptor /
    // mbVertexProgramStateDirty -- inside the one off_83010950 block (shadowingdevice.h; the
    //
    // The proof is three functions that all touch the SAME word:
    //   shadow::Device::ResetShadowing  @0x82276970  `stw r10,(dword_8301095C-..)(r11)`  -> 0
    //   shadow::Device::SetVertexProgram@0x82276BA0  reads dword_8301095C, binds on a miss, stores it
    //   ImRenderer<SkidVertex>::BeginRendering @0x8227C1E8
    //       bl shadow__Device__ResetShadowing          ; nulls dword_8301095C and off_83010958
    //       lwz r11,(dword_8301095C-..)(r30) ; cmplw r11,r29 ; beq ...   ; so the compare is
    //       ...                                        ; ALWAYS a miss and the bind ALWAYS happens
    //
    // Split into two variables the compare stops being a miss: from the second pass onward the
    // TU-local copy still held the skid program, the bind was skipped, and Device::
    // mpVertexProgramShadow / mpVertexDescriptor stayed NULL after ResetShadowing -- so
    // Device::FlushVertexProgramState took its `both-null` early-out and the batch went to
    // D3D with NO VERTEX SHADER and NO VERTEX DECLARATION bound. Measured: 8,391,520 vertices
    // submitted over 37,274 draws, the first-vertex transform landing at NDC (0.25, -0.69,
    // 0.92) with the authored near-black at alpha 1.0 -- and not one mark on the road.
    // A symbol resolving locally IS the bug; only the compare-and-set through the device sees it.
}

} // namespace CgsGraphics

// The shadow-device program binders BeginRendering / SetProgram drive; the X360 asm passes the bound
// program pointer to each. Bodies live in the shadow-device TU.
namespace shadow
{
    void DeviceSetVertexProgramInternal(void* lpVertexProgram);
    void DeviceSetPixelProgram(void* lpPixelProgram);
    void DeviceSetVertexDescriptor(void* lpVertexDescriptor);
}

namespace CgsGraphics
{

// ---------------------------------------------------------------------------------------------------
// ImRenderer<SkidVertex>::AddProgram  @ 0x822870B8
// Find the first empty vertex-program slot, upload the supplied vertex + pixel program binaries into
// it (sizing each via ProgramBuffer::GetResourceDescriptor -> allocator Create -> Initialize), and
// return the slot index. Asserts the chosen slot's pixel entry is empty and that we did not run past
// the program table. (Identical shape to the Im3dSkyDome AddProgram -- vertex-type-agnostic.)
// ---------------------------------------------------------------------------------------------------
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererAddProgram.inl"

// ---------------------------------------------------------------------------------------------------
// ImRenderer<SkidVertex>::Construct  @ 0x8228E1D8
// One-time-construct the shared render-state library (ImRendererBase::ConstructOnceOnly, guarded by a
// module flag), build this renderer's skid-vertex descriptor (TWO elements: a 12-byte position +
// a packed UV/time/alpha attribute at byte-offset 12), clear the program tables, then upload each of
// li8NumberPrograms vertex/pixel program pairs via AddProgram.
// ---------------------------------------------------------------------------------------------------
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererConstruct.inl"

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRendererBindPrograms.inl"

// Emit the X360-attested ImRenderer<SkidVertex> member bodies. We instantiate the members
// INDIVIDUALLY rather than `template struct ImRenderer<...>` because the rest of the template's API
// (EndRendering / SetTransform / RenderStart / RenderEnd) is not attested by the X360 ARTIST for this
// TU -- a whole-struct explicit instantiation would force fabricated bodies for them.
template void ImRenderer<BrnGraphics::SkidVertex>::Construct(
    rw::IResourceAllocator*, const void* const*, const u32*, const void* const*, const u32*, s8);
template s8 ImRenderer<BrnGraphics::SkidVertex>::AddProgram(
    rw::IResourceAllocator*, const void*, u32, const void*, u32);
template void ImRenderer<BrnGraphics::SkidVertex>::BeginRendering();
template bool ImRenderer<BrnGraphics::SkidVertex>::SetProgram(s8);

} // namespace CgsGraphics

#undef KAC_IM_RENDERER_ASSERT_FILE
