#include <new>
#include "types.hpp"

#include <cmath>     // pow -- the vignette sharpness gradient (X360: a call to the CRT pow)
#include <cstring>   // memset

#include "SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxvignette.h"   // Vignette
#include "SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxhelper.h"     // PfxHelper::CreateProgram
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"           // BlendState
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/depthstencilstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/rasterizerstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"        // ProgramBuffer
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                         // CgsDev::Log::WriteToLog
#include "rw/rwcore_structs.h"                                                     // rw::IResourceAllocator / Resource
#include "rw/math/vpu/types.h"                                                     // rw::math::vpu::Vector4

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   rw::graphics::postfx::Vignette::Parameters::Parameters @ 0x823F5420
//   rw::graphics::postfx::Vignette::Release                @ 0x823F93D0
//   rw::graphics::postfx::Vignette::SetState               @ 0x823FE8B0
//   rw::graphics::postfx::Vignette::Vignette               @ 0x82403DB8
//
// Vignette is the post-fx screen-border darkening effect. The constructor builds the four render
// states the full-screen quad draws through (opaque-with-blend BlendState, Position+UV
// VertexDescriptor, no-depth DepthStencilState, no-cull RasterizerState) via the standard render-engine
// create idiom (build a Parameters block -> GetResourceDescriptor sizes it -> the allocator's
// vtable+0x10 call carves the rw::Resource -> Initialize constructs in place), compiles the vignette
// vertex + pixel programs and binds their shader-constant handles, then seeds the shader constants
// from the supplied State. Release hands every one of those resources back.
//
// ==================================================================================================
// ⚠ THE PREVIOUS REVISION OF SetState WAS A FABRICATION. READ THIS BEFORE "RESTORING" IT.
//
// It declared and called a twelve-parameter helper
//     f32 ComputeVignetteGradient(Vignette*, const State*, u32, u32, u32, const void* lpGradientTable,
//                                 const void*, void*, u32, u32, f32, f32);
// described as "the X360 SetState mapping helper (sub_82C09970) ... maps the sharpness through a
// 0.5-centred blend and a GRADIENT TABLE (unk_82040000)", and it minted three file-scope placeholder
// blobs (gauVignetteGradientTable and the two microcode symbols) to feed it.
//
// sub_82C09970 IS THE CRT `pow`. Its body calls _powhlp / _decomp / _d_inttype / _get_exp / _set_exp /
// log / copysign against the standard 16-entry log/exp tables at dbl_82188D28..dbl_82188E68, and its
// 31 xrefs include `pow` @0x82674CD0 itself plus XAUDIO::CSourceStream::SetPitch,
// BrnMath::RoundWithNumSignificantFigures, rw::audio::core::Butterworth::CalculateFilterCoefficients
// and CgsInput::DeviceX360Pad::SetRumble. There is no vignette gradient table: `unk_82040000` never
// appears in SetState's assembly at all -- it (and the nine phantom integer arguments) came from
// Hex-Rays inventing a prototype for an unnamed CRT routine that reads globals.
//
// What the assembly actually does, in nine instructions:
//     lvx128 v0, r0, r30 / vspltw v0, v0, 0     v0 = broadcast(state.m_gradientScalars.x)
//     vmaddfp v0, v0, v13(0.5), v12(0.5)        x = sharpness * 0.5 + 0.5
//     lfs f1, var_30(r1) ; lfd f2, dbl_82046258 f1 = x (promoted), f2 = 16.0
//     bl sub_82C09970                           f1 = pow(x, 16.0)
//     frsp f13, f1 ; fmuls f0, f13, flt_8200A034 (500.0)
//     fadds f13, f0, flt_82001C98 (1.0)         -> m_gradientScalars.z = g*500 + 1
//     fneg  f0, f0                              -> m_gradientScalars.w = -(g*500)
// The sibling BrnPostFxShader.cpp:1218-1221 had already decoded the SAME curve independently, from
// the composite's own copy of it, naming the two constants KF_VIGNETTE_GRADIENT_POWER (16.0,
// dbl_82046258) and KF_VIGNETTE_GRADIENT_LIMIT (500.0, flt_8200A034). Two functions, one curve, and
// no table.
// ==================================================================================================

namespace
{
    // The scalars the bodies below spell as literals are the X360 immediates: 0.0 (flt_82001CC0), 1.0 (flt_82001C98),
    // 0.5 (flt_82001DA0), and the sharpness curve's exponent 16.0 (dbl_82046258 == 0x4030000000000000, a double) and
    // scale 500.0 (flt_8200A034 == 0x43FA0000). No DWARF dump names any of them, so none is a named constant (in a
    // unity TU the same-named constants of two members collided: BrnGraphicsUnity).

    // ARTIST 0x82044E88; SHA-256 deb110070ec6d4b2673fc070457e5a6bdfd6c41d544b47208de99b0badb05190.
    __declspec(align(4)) const u8 gauVignetteVertexProgramMicrocode[] = {
        0x10, 0x2A, 0x11, 0x01, 0x00, 0x00, 0x00, 0xC0, 0x00, 0x00, 0x00, 0x60, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x88, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x53,
        0xFF, 0xFE, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x08,
        0x00, 0x00, 0x00, 0x4C, 0x00, 0x00, 0x00, 0x30, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x3C, 0x00, 0x00, 0x00, 0x00, 0x75, 0x76, 0x4F, 0x66, 0x66, 0x73, 0x65, 0x74,
        0x00, 0xAB, 0xAB, 0xAB, 0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x04, 0x00, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x76, 0x73, 0x5F, 0x33, 0x5F, 0x30, 0x00, 0x32, 0x2E, 0x30, 0x2E, 0x36,
        0x35, 0x33, 0x34, 0x2E, 0x31, 0x00, 0xAB, 0xAB, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60,
        0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x21,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x02, 0x90,
        0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x50, 0x05, 0x00, 0x00, 0x30, 0x50, 0x00, 0x00, 0x10, 0x06,
        0x10, 0x01, 0x10, 0x03, 0x00, 0x00, 0x12, 0x00, 0xC2, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x04,
        0x00, 0x00, 0x12, 0x00, 0xC4, 0x00, 0x00, 0x00, 0x10, 0x09, 0x20, 0x05, 0x00, 0x00, 0x22, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x05, 0xF8, 0x10, 0x00, 0x00, 0x00, 0x0A, 0x88, 0x00, 0x00, 0x00, 0x00,
        0xC8, 0x0F, 0x80, 0x3E, 0x00, 0x00, 0x00, 0x00, 0xE2, 0x01, 0x01, 0x00, 0x05, 0xF8, 0x00, 0x00,
        0x00, 0x00, 0x0F, 0xC8, 0x00, 0x00, 0x00, 0x00, 0xC8, 0x03, 0x80, 0x00, 0x00, 0xB0, 0xB0, 0x00,
        0xA0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    };

    // ARTIST 0x82044FA8; SHA-256 7a93b31690c2fdb0ee27d16371b15d0966a85324f205d537084b2e6fbbb8f4da.
    __declspec(align(4)) const u8 gauVignettePixelProgramMicrocode[] = {
        0x10, 0x2A, 0x11, 0x00, 0x00, 0x00, 0x01, 0x18, 0x00, 0x00, 0x00, 0x88, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x24, 0x00, 0x00, 0x00, 0xCC, 0x00, 0x00, 0x00, 0xF4, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA4, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x97,
        0xFF, 0xFF, 0x03, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x08,
        0x00, 0x00, 0x00, 0x90, 0x00, 0x00, 0x00, 0x58, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x68, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x78, 0x00, 0x02, 0x00, 0x01,
        0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x68, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x84,
        0x00, 0x02, 0x00, 0x02, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x68, 0x00, 0x00, 0x00, 0x00,
        0x63, 0x6F, 0x6E, 0x74, 0x72, 0x6F, 0x6C, 0x53, 0x63, 0x61, 0x6C, 0x61, 0x72, 0x73, 0x00, 0xAB,
        0x00, 0x01, 0x00, 0x03, 0x00, 0x01, 0x00, 0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x69, 0x6E, 0x6E, 0x65, 0x72, 0x43, 0x6F, 0x6C, 0x6F, 0x75, 0x72, 0x00, 0x6F, 0x75, 0x74, 0x65,
        0x72, 0x43, 0x6F, 0x6C, 0x6F, 0x75, 0x72, 0x00, 0x70, 0x73, 0x5F, 0x33, 0x5F, 0x30, 0x00, 0x32,
        0x2E, 0x30, 0x2E, 0x36, 0x35, 0x33, 0x34, 0x2E, 0x31, 0x00, 0xAB, 0xAB, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14,
        0x01, 0xFC, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x48, 0x10, 0x00, 0x01, 0x00,
        0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x21, 0x00, 0x01, 0x00, 0x01,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x30, 0x50, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x01, 0xC4, 0x00,
        0x22, 0x00, 0x00, 0x00, 0xC8, 0x01, 0x00, 0x00, 0x00, 0xB0, 0xB0, 0x6C, 0xD1, 0x00, 0x00, 0xFF,
        0xA0, 0x1F, 0x00, 0x01, 0x02, 0x00, 0x00, 0x6C, 0x20, 0x02, 0x01, 0x80, 0xC9, 0x01, 0x00, 0x00,
        0x00, 0x6C, 0xC6, 0x1B, 0x8B, 0x00, 0x00, 0x00, 0xC8, 0x0F, 0x80, 0x00, 0x00, 0x00, 0x6C, 0x00,
        0xCB, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    };

    // The packed VertexDescriptor element words the constructor seeds (X360 immediates: v60 / v63).
    const u32 KU_VIGNETTE_VTX_ELEMENT0 = 2761657u;       // X360 0x2A23B9 (Position float3)
    const u32 KU_VIGNETTE_VTX_ELEMENT1 = 2892709u;       // X360 0x2C23A5 (UV float2)
}

namespace rw
{
namespace graphics
{
namespace postfx
{


    // Allocate a render-state resource through an allocator and copy the carved handle in (the X360
    // vtable+0x10 DoAllocate call + the 5-word copy loop; modelled as a single rw::Resource by value).
    static rw::Resource AllocateStateResource(rw::IResourceAllocator* lpAllocator,
                                              const rw::BaseResourceDescriptors<5>& lrDescriptor)
    {
        return lpAllocator->DoAllocate(
            reinterpret_cast<const rw::ResourceDescriptor&>(lrDescriptor), 0);
    }
}
}
}

namespace rw
{
namespace graphics
{
namespace postfx
{

    // DWARF statics; the PS3 BrnPostFx::Construct calls both and ARTIST's (0x82409F80) inlines them.
    rw::ResourceDescriptor Vignette::GetResourceDescriptor(const Parameters&)
    {
        return rw::ResourceDescriptor(sizeof(Vignette), 0x10);
    }

    Vignette* Vignette::Initialize(const rw::Resource& resource, const Parameters& parameters)
    {
        return new (resource.GetMemoryResource()) Vignette(parameters);
    }

    // ============================================================================================
    // Vignette::Parameters::Parameters  @ 0x823F5420      (DWARF rwgpfxvignette.h:92)
    //
    // Seeds the construction block. Two things the assembly says that are easy to get wrong:
    //
    // 1. THE OBJECT IS 0x50 BYTES, NOT 0x90. Hex-Rays shows twelve 16-byte stack slots (v20..v31);
    //    only FOUR of them reach the object. The write set is
    //        stw r9(=0), 0(r3)                                       -> m_allocator = NULL
    //        stvx128 v0,  r0, r11        (r11 = r3 + 0x10)           -> m_state.m_gradientScalars
    //        stvx128 v13, r11, r7(0x10)                              -> m_state.m_innerColour
    //        stvx128 v12, r11, r6(0x20)                              -> m_state.m_outerColour
    //        stvx128 v11, r11, r5(0x30)                              -> m_state.m_centerScale
    //    and then a `mtctr 8` / `ld;std` loop that copies 64 bytes from the stack image at var_40
    //    back over r3+0x10..r3+0x4F. The loop's source (v28/v29/v30/v31) holds byte-for-byte the same
    //    four vectors the stvx group just stored -- it is the compiler emitting both the inlined
    //    State() default construction and the `Parameters::m_state = <temp>` copy. Sixteen bytes of
    //    object, four vectors, one redundant memcpy.
    //
    // 2. THE FOUR VALUES. v0 = {0,0,0,0} (flt_82001CC0), v13 = v12 = {1,1,1,1} (flt_82001C98),
    //    v11 = {0.5,0.5,1,1} (flt_82001DA0 for the first two lanes). Independently corroborated by
    //    BrnPostFx's own constructor, which seeds its cached copy of this state with exactly
    //    {0,0,0,0} / {1,1,1,1} / {1,1,1,1} / {0.5,0.5,1,1} -- and by the composite, which reads the
    //    last one as centre (0.5, 0.5) with scale (1, 1), the screen centre at unit scale.
    //
    // NOTE ON THE DUPLICATE DEFINITION THAT USED TO EXIST. GameShared/GameClasses/RenderWare/PostFX/
    // RwVignetteParameters.{h,cpp} defined this same mangled symbol against a SECOND, forked
    // rw::graphics::postfx::Vignette whose Parameters held `u32 muFlags` plus EIGHT Vector4s -- all
    // twelve Hex-Rays stack temporaries promoted to members. Both files were DELETED in the 2026-08-15
    // gate-flip wave; this is the one definition.
    // ============================================================================================
    Vignette::Parameters::Parameters()
        : m_allocator(0)                                        // stw r9(=0), 0(r3)
    {
        m_state = State();
    }

    // ============================================================================================
    // Vignette::Vignette  @ 0x82403DB8                    (DWARF rwgpfxvignette.h:139)
    // ============================================================================================
    Vignette::Vignette(const Parameters& params)
    {
        // The four Resource members and the four handles are default-constructed before the body runs (DWARF's
        // call list opens with ProgramVariableHandle / Resource / BaseResources constructors); ARTIST
        // 0x82403DE0..0x82403E70 zeroes each Resource's five words and then lane 0 again.

        // The allocator the effect keeps (`stw r10, 0xC0(r30)` @0x82403E88).
        m_allocator = params.m_allocator;

        // --- the multiplying BlendState (DWARF rwgpfxvignette.cpp:78 blendStateParams, :85 blendStateResDesc) -----
        // ARTIST 0x82403E8C..0x82403E98 folds the three setters into one rlwimi of 1 << 10 into the low half of
        // blend word 0: source ZERO (0), operation ADD (0), destination SRCCOLOR (4 << 8), blending on (the flag
        // byte `stb r24, 0xA0`). The fold into ONE rlwimi needs SetBlendEnable ahead of the three word setters
        // (six orders of the three setters after it measured exact, the others 87-99); the dumped call list is not
        // the source order.
        renderengine::BlendState::Parameters blendStateParams;
        blendStateParams.SetBlendEnable(true);
        blendStateParams.SetDestination(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_SRCCOLOR);
        blendStateParams.SetOperation(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
        blendStateParams.SetSource(renderengine::RenderTargetState::TARGETID_COLOR0, D3DBLEND_ZERO);
        rw::ResourceDescriptor blendStateResDesc = renderengine::BlendState::GetResourceDescriptor(blendStateParams);
        m_blendStateResource = m_allocator->Allocate(blendStateResDesc, 0);
        m_blendState = renderengine::BlendState::Initialize(m_blendStateResource, blendStateParams);

        // --- the Position+UV VertexDescriptor (:92 vertexDescriptorParams, :101 vertexDescriptorResDesc) ----------
        // Parameters() @0x82276870 seeds the block and the console then makes exactly SIX stores into it
        // (asm 0x82403F2C-0x82403F5C): stream 0 / FLOAT3 / type 1 for element 0, stream 0 / FLOAT2 / type 6 for
        // element 1.
        renderengine::VertexDescriptor::Parameters vertexDescriptorParams;
        vertexDescriptorParams.maElements[0].mu16Stream    = 0;
        vertexDescriptorParams.maElements[0].miOffset      = static_cast<s32>(KU_VIGNETTE_VTX_ELEMENT0);
        vertexDescriptorParams.maElements[0].mu8UsageIndex = 1;   // ELEMENTTYPE_XYZ  (stb r24, 0x24B(r1))
        vertexDescriptorParams.maElements[1].mu16Stream    = 0;
        vertexDescriptorParams.maElements[1].miOffset      = static_cast<s32>(KU_VIGNETTE_VTX_ELEMENT1);
        vertexDescriptorParams.maElements[1].mu8UsageIndex = 6;   // ELEMENTTYPE_TEX0 (stb r11, 0x25B(r1))
        rw::ResourceDescriptor vertexDescriptorResDesc =
            renderengine::VertexDescriptor::GetResourceDescriptor(vertexDescriptorParams);
        m_vertexDescriptorResource = m_allocator->Allocate(vertexDescriptorResDesc, 0);
        m_vertexDescriptor = renderengine::VertexDescriptor::Initialize(&m_vertexDescriptorResource, &vertexDescriptorParams);

        // --- the no-depth DepthStencilState (:108 dsParams, :113 dsResDesc) ---------------------------------------
        renderengine::DepthStencilState::Parameters dsParams;
        dsParams.SetDepthEnable(false);
        dsParams.SetDepthWriteEnable(false);
        rw::ResourceDescriptor dsResDesc = renderengine::DepthStencilState::GetResourceDescriptor(dsParams);
        m_depthStencilResource = m_allocator->Allocate(dsResDesc, 0);
        m_depthStencilState = renderengine::DepthStencilState::Initialize(m_depthStencilResource, dsParams);

        // --- the no-cull RasterizerState (:120 rasterizerStateParams, :124 rasterizerStateResDesc) ---------------
        renderengine::RasterizerState::Parameters rasterizerStateParams;
        rasterizerStateParams.SetCullMode(renderengine::RasterizerState::E_CULL_NONE);
        rw::ResourceDescriptor rasterizerStateResDesc =
            renderengine::RasterizerState::GetResourceDescriptor(rasterizerStateParams);
        m_rasterizerStateResource = m_allocator->Allocate(rasterizerStateResDesc, 0);
        m_rasterizerState = renderengine::RasterizerState::Initialize(m_rasterizerStateResource, rasterizerStateParams);

        // --- the vignette vertex + pixel programs and their shader-constant handles --------------------
        m_vertexProgram = PfxHelper::CreateProgram(0, gauVignetteVertexProgramMicrocode,
            sizeof(gauVignetteVertexProgramMicrocode), m_allocator);
        renderengine::ProgramBuffer::GetVariableHandleByName(
            m_vertexProgram, reinterpret_cast<const u8*>("uvOffset"), &m_uvOffsetHandle);
        m_pixelProgram = PfxHelper::CreateProgram(1, gauVignettePixelProgramMicrocode,
            sizeof(gauVignettePixelProgramMicrocode), m_allocator);
        renderengine::ProgramBuffer::GetVariableHandleByName(
            m_pixelProgram, reinterpret_cast<const u8*>("controlScalars"), &m_controlScalarsHandle);
        renderengine::ProgramBuffer::GetVariableHandleByName(
            m_pixelProgram, reinterpret_cast<const u8*>("innerColour"), &m_innerColourHandle);
        renderengine::ProgramBuffer::GetVariableHandleByName(
            m_pixelProgram, reinterpret_cast<const u8*>("outerColour"), &m_outerColourHandle);

        // Seed the shader constants from the supplied state (`addi r4, r22, 0x10` @0x824041A0).
        SetState(params.m_state);
    }

    // ============================================================================================
    // Vignette::Release  @ 0x823F93D0                     (DWARF rwgpfxvignette.h:125)
    //
    // Seven operations, in the assembly's order, and the order matters only in that it is the order
    // the binary uses:
    //     lwz r3, 0xA8 -> ProgramBuffer::Release            the PIXEL program first
    //     lwz r3, 0xA4 -> ProgramBuffer::Release            then the vertex program
    //     m_allocator->vtbl[0x14](this + 0x90)              the rasterizer state's resource
    //     m_allocator->vtbl[0x14](this + 0x7C)              the depth/stencil state's resource
    //     lwz r3, 0xB8 -> VertexDescriptor::Release         the vertex descriptor object
    //     m_allocator->vtbl[0x14](this + 0x68)              the vertex descriptor's resource
    //     m_allocator->vtbl[0x14](this + 0x54)              the blend state's resource
    // vtbl+0x14 is the established DoFree slot (rwcore_structs.h: IResourceAllocator_vtbl::DoFree).
    //
    // ASYMMETRY THAT IS REAL, NOT A DROPPED CALL: only the VertexDescriptor gets a type-specific
    // Release. Blend / depth-stencil / rasterizer states are plain marshalled word blocks with
    // nothing to tear down, so the console frees their memory and stops. Nothing is set to null --
    // Release is only ever called from BrnPostFx::Destruct @0x824081FC, on an object about to go.
    // ============================================================================================
    void Vignette::Release()
    {
        renderengine::ProgramBuffer::Release(m_pixelProgram);
        renderengine::ProgramBuffer::Release(m_vertexProgram);

        m_allocator->DoFree(m_rasterizerStateResource);
        m_allocator->DoFree(m_depthStencilResource);

        renderengine::VertexDescriptor::Release(
            static_cast<renderengine::VertexDescriptorData*>(m_vertexDescriptor));

        m_allocator->DoFree(m_vertexDescriptorResource);
        m_allocator->DoFree(m_blendStateResource);
    }

    // ============================================================================================
    // Vignette::SetState  @ 0x823FE8B0                    (DWARF rwgpfxvignette.h:131)
    // ============================================================================================
    void Vignette::SetState(const State& lrState)
    {
        // sharpness -> [0,1] about the midpoint, then the 16th power. The console promotes to double
        // for the CRT pow and rounds the result back with `frsp`; reproduced exactly. (The sibling
        // BrnPostFxShader.cpp:1219 spells the same curve with single-precision powf -- a sub-ulp
        // divergence between two sites that compute the same value; unifying them is a follow-up.)
        // DWARF's call list names operator*<VectorAxisX>, operator+ and VecFloat::operator float: the mapping is
        // VMX (ARTIST 0x823FE8EC..0x823FE934: splat, vmaddfp, one stvx, lfs).
        const f32 lfSharpParam = lrState.m_gradientScalars.GetX() * 0.5f + 0.5f;
        const f32 lfGradient   = static_cast<f32>(
            std::pow(static_cast<f64>(lfSharpParam), 16.0));
        const f32 lfScaled     = lfGradient * 500.0f;

        // The controlScalars constant: { 0, 0, gradient*500 + 1, -(gradient*500) } -- the MUL/ADD
        // pair the pixel program applies to the gradient ramp. Lanes x and y are the two 0.0 stores
        // at var_40 / var_3C; the vector is assembled on the stack and stored with one stvx.
        m_gradientScalars.Set(0.0f, 0.0f, lfScaled + 1.0f, -lfScaled);

        // The three remaining vectors copy straight across (three lvx/stvx pairs at +0x10/+0x20/+0x30).
        m_innerColour = lrState.m_innerColour;
        m_outerColour = lrState.m_outerColour;
        m_centerScale = lrState.m_centerScale;

        // `lfs f0, 4(r30)` / `stfs f0, 0x40(r31)`: the state's SECOND gradient scalar is the rotation
        // angle, and it lands in the object's own m_angle.
        m_angle = lrState.m_gradientScalars.GetY().GetFloat();
    }
}
}
}
