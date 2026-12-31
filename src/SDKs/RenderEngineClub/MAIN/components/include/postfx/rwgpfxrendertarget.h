#pragma once

#include "types.hpp"
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelformat.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"  // renderengine::Texture::Type (Target::Parameters)
#include "rw/rwcore_structs.h"                  // rw::IResourceAllocator (the render-target's allocator)
#include "rw/math/vpu/types.h"                  // rw::math::vpu::Vector4 (GetHalfPixelOffset)
// renderengine::TextureState is held only by pointer here (mpColourTextureState / Target::mpTextureState);
// forward-declared below rather than pulling its (header-less) home in, so consumers that re-declare
// the vendor render-state types locally (e.g. GameSource/Graphics/BrnRendererMemory.cpp) don't ODR-clash.

// rw::graphics::postfx::RenderTarget - the EATech RenderEngineClub post-fx render-target object
// (SDKs/RenderEngineClub/MAIN/components/include/postfx/rwgpfxrendertarget.h). A RenderTarget owns
// a set of colour Targets plus a depth/stencil Target and the per-section RenderTargetState the GPU
// binds; Begin/End wrap a draw pass into it, GetTexture / GetDepthStencilTexture hand back the
// resolved textures, and GetRenderTargetState returns the D3D surface-state to bind.
//
// Only the surface this build's CgsRenderTarget facade calls is declared here (the full class body
// + layout is reconstructed with its own TU). The member set / signatures come from the DecFIGS
// DWARF (rwgpfxrendertarget.h); the call shapes are confirmed against the X360 ARTIST asm that the
// CgsRenderTarget thin wrappers forward into:
//   RenderTarget::Begin(uint32_t)  @ guest rw__graphics__postfx__RenderTarget__Begin
//   RenderTarget::End(bool)        @ guest rw__graphics__postfx__RenderTarget__End
// This is a declaration-only home header (the compile gate needs the type's shape, not its body).

namespace renderengine
{
    class Texture;
    class PixelBuffer;
    class RenderTargetState;   // the D3D surface-state object Device::SetState binds
    class TextureState;        // the colour sampler state (held by pointer only)
}

namespace rw
{
namespace math { namespace vpu { class Vector4; } }
namespace graphics
{
namespace postfx
{
    // rwgpfxrendertarget.h:35 (DWARF) - one colour or depth surface owned by a RenderTarget: its GPU
    // PixelBuffer surface, the sampleable texture the surface resolves to, the sampler texture-state,
    // and (depth path) a hierarchical-Z companion texture. The X360 build (Target::CreateColor
    // @0x824034D0 / CreateDepth @0x82403688) fills these store-for-store; the offsets in the comments
    // are the X360 4-byte-pointer image (size 0x18). CgsRenderTarget also holds Target*/const Target*
    // by pointer (a provided / shared surface), so the full definition lives here.
    struct Target
    {
        // rwgpfxrendertarget.h:38 (DWARF) - the serialised description of ONE surface (a colour
        // section or the depth/stencil section) that Target::CreateColor / CreateDepth consume. The
        // member set, names and types are the DecFIGS DWARF; the offsets in the comments are the X360
        // image (4-byte pointers, sizeof == 0x48) and are confirmed store-for-store against
        // CgsRenderTarget::Construct @0x827ECC28, which fills one of these per section.
        //
        // 2026-08-12: RETYPED from the pre-DWARF placeholder spelling (muReserved14 / muMipBase /
        // maReserved2C[6] / a 4-byte `u32 mpAllocator`). The old block could not hold an x64 layout at
        // all - mpBufferAddress (+0x38) widens 4->8 and would have collided with mn8TileIndex (+0x3C),
        // and the u32 allocator slot TRUNCATED a 64-bit pointer. Offsets no longer transfer on the
        // host; every member is reached BY NAME.
        struct Parameters
        {
            Parameters();

            rw::IResourceAllocator* mpAllocator;             // +0x00
            u32   mu32Width;                                  // +0x04
            u32   mu32Height;                                 // +0x08
            u32   mu32Pitch;                                  // +0x0C
            renderengine::PixelFormat mBufferFormat;                              // +0x10  renderengine::PixelFormat
            renderengine::PixelFormat mTextureFormat;                             // +0x14  renderengine::PixelFormat
            renderengine::Texture::Type mTextureType;         // +0x18  renderengine::Texture::Type
            u32   mu32MultiSampleFormat;                      // +0x1C
            u32   mFilterMode;                                // +0x20  SamplerState::FilterMode
            bool  mbUseStencil;                               // +0x24  (gates the hierarchical-Z companion)
            u32   mu32BaseEDRAM;                              // +0x28
            s32   mn32HierarchicalZAddress;                   // +0x2C
            s32   mn32CompressionBase;                        // +0x30  (PS3)
            bool  mbSystemMemory;                             // +0x34
            void* mpBufferAddress;                            // +0x38  shared-memory base, when shared
            s8    mn8TileIndex;                               // +0x3C
            s8    mn8ZCullIndex;                              // +0x3D
            s32   mn32ZCullAddress;                           // +0x40  (PS3)
            u8    mu8NumSections;                             // +0x44

            // The DWARF setter family (rwgpfxrendertarget.h:114-248). The X360 inlines these into its
            // callers (CgsRenderTarget::Construct appears as a flat run of stores); un-inlined here so
            // callers reach the named fields. Only the ones an X360-attested caller uses are added.
            void SetAllocator(rw::IResourceAllocator* lpAllocator) { mpAllocator = lpAllocator; }
            void SetWidth(u32 lu32Width)                           { mu32Width = lu32Width; }
            void SetHeight(u32 lu32Height)                         { mu32Height = lu32Height; }
            void SetBufferFormat(renderengine::PixelFormat lFormat)                      { mBufferFormat = lFormat; }
            void SetTextureFormat(renderengine::PixelFormat lFormat)                     { mTextureFormat = lFormat; }
            void SetTextureType(renderengine::Texture::Type lType)                    { mTextureType = lType; }
            void SetMultisampleFormat(u32 lu32Format)              { mu32MultiSampleFormat = lu32Format; }
            void SetFilterMode(u32 lMode)                          { mFilterMode = lMode; }
    u32 GetBaseEDRAM() const { return mu32BaseEDRAM; }
            void SetBaseEDRAM(u32 lu32Base)                        { mu32BaseEDRAM = lu32Base; }
            void SetUseSystemMemory(bool lbUse)                    { mbSystemMemory = lbUse; }
            void SetTileIndex(s8 ln8Index)                         { mn8TileIndex = ln8Index; }
            void SetZCullIndex(s8 ln8Index)                        { mn8ZCullIndex = ln8Index; }
            void SetZCullAddress(s32 ln32Address)                  { mn32ZCullAddress = ln32Address; }
            void SetPS3CompressionBase(s32 /*ln32Base*/)           {}   // DWARF: called for both sections; ARTIST 0x827ECD10..0x827ECD8C stores nothing
            void SetNumSections(u32 lu32NumSections)               { mu8NumSections = static_cast<u8>(lu32NumSections); }
            void SetUseStencil(bool lbUse)                         { mbUseStencil = lbUse; }                  // DWARF :241
            rw::IResourceAllocator* GetAllocator() const           { return mpAllocator; }                    // DWARF :254
            u32 GetWidth() const                                   { return mu32Width; }                      // DWARF :260
            u32 GetHeight() const                                  { return mu32Height; }                     // DWARF :266
            renderengine::PixelFormat GetBufferFormat() const      { return mBufferFormat; }                  // DWARF :278
            renderengine::PixelFormat GetTextureFormat() const     { return mTextureFormat; }                 // DWARF :284
            renderengine::Texture::Type GetTextureType() const     { return mTextureType; }                   // DWARF :290
            u32 GetMultisampleFormat() const                       { return mu32MultiSampleFormat; }          // DWARF :296
            bool GetUseStencil() const                             { return mbUseStencil; }                   // DWARF :302
            u32 GetFilterMode() const                              { return mFilterMode; }                    // DWARF :359
            u32 GetNumSections() const                             { return mu8NumSections; }                 // DWARF :372

            // rwgpfxrendertarget.h:114 (DWARF) - point this surface at another target's memory. The
            // X360 branch stores the shared base address and marks the surface as un-tiled (-1); it
            // does NOT store the shared Target* itself (the pointer is only tested), so neither does
            // this - the parameter is kept because the DWARF signature carries it.
            void ShareMemoryWithTarget(const Target* /*lpTarget*/, void* lpAddress)
            {
                mpBufferAddress = lpAddress;
                mn8TileIndex    = -1;
            }
        };

        rw::IResourceAllocator*                   mpAllocator;     // +0x00
        // +0x04. DWARF :479 declares an array (six on PS3) and Target::Target loops over it; the X360 has one entry
        // (ARTIST keeps the loop's clear last, 0x82408918, and does not unroll the four colour targets around it).
        renderengine::PixelBuffer*                mpPixelBuffer[1];
        renderengine::Texture*       mpTexture;       // +0x08  AllocateAndInitializeTexture result
        renderengine::TextureState*  mpTextureState;  // +0x0C  TextureState::Initialize result
        renderengine::TextureState* GetTextureState() const { return mpTextureState; }   // DWARF h:385
        void SetTextureState(renderengine::TextureState* lpState) { mpTextureState = lpState; }   // DWARF h:419
        void SetIsShared(bool lbShared) { mbIsShared = lbShared; }                       // DWARF h:426
        renderengine::Texture*       mpHiZTexture;    // +0x10  depth path: hierarchical-Z companion
        // THE SECTION COUNT AT +0x14 -- renamed from `mu8Format` 2026-08-17 (reflections step 2,
        // closing pre-audit F6; the step-1 delivery could only banner it because the two writers
        // live in the unmounted sibling TU, which this same edit renames).
        //
        // WHY IT IS A COUNT AND NOT A FORMAT, three independent attestations:
        //   * its own TU already stores a count into it -- rwgpfxrendertarget.cpp CreateColor and
        //     CreateDepth both do `<this byte> = lrParams.mu8NumSections;`, and the sibling reader
        //     multiplies the SAME parameter by the height to size the texture
        //     (`lrParams.mu8NumSections * lrParams.mu32Height`, the depth path);
        //   * the DecFIGS DWARF names the slot outright --
        //     references/DecFIGS/dwarfdump/SDKs/RenderEngineClub/MAIN/components/include/postfx/
        //     rwgpfxrendertarget.h:348 `uint8_t m_numSections;` (source line 490), sitting between
        //     m_pStencilTexture (:345 / source :488) and m_bIsShared (:351 / source :493);
        //   * the X360 image reads it with `lbz r11, 0x14(r3)` in Target::Resolve(u32) @0x823F9170
        //     and branches on `<= 1` -- "one section, or an atlas of several", a count test.
        //
        u8                           mu8NumSections;  // +0x14
        bool                         mbIsShared;      // +0x15, ARTIST constructor 0x82408A38

        // DWARF rwgpfxrendertarget.cpp:37, expanded in RenderTarget::RenderTarget (the array loop 0x824088FC..0x82408920 and
        // the depth target 0x82408924..0x82408938).
        Target();

        // X360 0x824034D0 -- build a colour surface (PixelBuffer + sampleable texture + sampler state).
        void CreateColor(const Parameters& lrParameters);
        // X360 0x82403688 -- build a depth/stencil surface (+ a hierarchical-Z companion when asked).
        void CreateDepth(const Parameters& lrParameters);
        // X360 0x823F9118 -- resolve the surface's tiled EDRAM PixelBuffer out to its texture.
        void Resolve();

        // rwgpfxrendertarget.h:388 (DWARF) `void Resolve(uint32_t);` -- the PER-FACE / per-section
        // overload, sitting beside :383's `void Resolve();` on this same class. X360 0x823F9170.
        //
        // WHAT THE CONSOLE BODY DOES, from the asm (the Hex-Rays rendering under-counts the
        // arguments -- it prints `Xbox2ResolveTo(*(result + 4), 1.0)`, two of ten):
        //   0x823F917C  mr   r29, r4          ; r29 = the face/section index, live in BOTH arms
        //   0x823F9180  lwz  r4, 8(r3)        ; mpTexture -- null means nothing to resolve
        //   0x823F918C  lbz  r11, 0x14(r3)    ; the SECTION COUNT byte above
        //   0x823F9198  ble  cr6, loc_823F9220; <= 1 sections -> arm A
        //  arm A (the ENV MAP's -- CreateEnvmapBuffer leaves the count at the constructor's 1):
        //   r3=mpPixelBuffer r4=mpTexture r5=Flags 0 r6=DestX 0 r7=DestY 0 r8=DestLevel 0
        //   0x823F9230  mr r9, r29           ; ***DestSlice = the FACE***
        //   f1 = 1.0 (ClearZ), r10 = 0 (pClearColor), stack slot 10 = 0 (ClearStencil)
        //   -> renderengine::PixelBuffer::Xbox2ResolveTo -- i.e. "resolve into FACE `luFace`".
        //  arm B (> 1 sections -- the SHADOW cascade atlas): D3DDevice_Resolve with
        //   DestSliceOrFace = 0 (`li r9, 0` @0x823F91B0) and destPoint.y = height * index
        //   (`extrwi/addi/mullw r11, r11, r29` @0x823F9204-0x823F920C), i.e. a vertical strip.
        // So the index rides the SLICE for a cube and the Y OFFSET for an atlas; it is NOT
        // "only used in the >1 arm", which is what an earlier read of the pseudocode concluded.
        //
        // PC translation, defined in pc/gcm/renderengine/PostFxRenderTarget.cpp (the MOUNTED
        // leaf -- the faithful console sibling rwgpfxrendertarget.cpp is not on the link):
        // StretchRect the target's scratch colour surface into GetCubeMapSurface(luFace, 0) of its
        // IDirect3DCubeTexture9. For every NON-cube target it is the same documented no-op
        // Resolve() is, and for the same reason -- on PC the shadow cascade atlas is rendered
        // straight into its own texture, so there is nothing to copy out.
        void Resolve(u32 luFace);

    };

    // rwgpfxrendertarget.h:502 (DWARF). The fields are owned by this class's own TU; only the
    // accessors CgsRenderTarget uses are declared so callers reach the colour / depth textures and
    // the render-target state by name rather than by raw offset.
    class RenderTarget
    {
    public:
        // DWARF rwgpfxrendertarget.h:891 (its neighbours :885 / :897 are a body's worth of lines away, so the
        // member is defined in the header) and the PS3 line table: PfxHelper::Blur9's `uvOffset` (rwgpfxhelper.cpp:545) is
        // this call. ARTIST inlines it into Blur9 (0x82403204..0x82403298, the reciprocals scaled by a splatted 0.5 with
        // one vmulfp128) and keeps one out-of-line copy, 0x823FE668, that BrnSimpleParticleRenderer::Dispatch calls.
        rw::math::vpu::Vector4 GetHalfPixelOffset() const
        {
            return rw::math::vpu::Vector4(1.0f / static_cast<f32>(muWidth),
                                          1.0f / static_cast<f32>(muHeight), 0.0f, 0.0f) * 0.5f;
        }

        // rwgpfxrendertarget.h:504 (DWARF) - per-target creation mode (flag set).
        enum RenderTargetMode
        {
            eRenderTarget_NONE                 = 0,
            eRenderTarget_CREATE               = 1,
            eRenderTarget_USE_DEVICE_FOR_WRITE = 2,
            eRenderTarget_USE_PROVIDED         = 4,
        };

        // rwgpfxrendertarget.h:516 (DWARF) - the whole render target's serialised description: the
        // shared dimensions/allocator, the per-target creation modes, and one Target::Parameters
        // record per colour section plus one for the depth/stencil section. This is the block
        // CgsRenderTarget::Construct @0x827ECC28 builds on its stack and hands to Initialize.
        //
        // ARRAY SIZES ARE THE X360 SET, NOT THE PS3 DWARF's. The DWARF (Internal PS3) declares
        // m_aColorTargetParams[5] / m_apProvidedColorTarget[5]; the X360 ARTIST build carries FOUR of
        // each. Proven from the Construct asm, which is self-consistent only at four:
        //   colour loop  = 4 iterations (0x827ECD10..0x827ECDA0, dst stride 0x48 from +0x1C)
        //   depth block  @ +0x13C == 0x1C + 4*0x48   (var_C4 .. var_80)
        //   provided DS  @ +0x194 == 0x13C + 0x48 + 4*4   (var_6C)
        // The same 5->4 merge-window delta shows in CgsRenderTarget (4 colour surfaces + 1 depth,
        // sizeof 0x110), which is the class that fills this block.
        struct Parameters
        {
            rw::IResourceAllocator* mpAllocator;               // +0x000
            u32                mu32Width;                      // +0x004
            u32                mu32Height;                     // +0x008
            u32                mu32NumMipMaps;                 // +0x00C
            RenderTargetMode                mColourMode;                    // +0x010  RenderTargetMode
            RenderTargetMode                mDepthStencilMode;              // +0x014  RenderTargetMode
            bool               mbUseDepthStencilAsTexture;     // +0x018
            u8                 mu8NumSections;                 // +0x019
            Target::Parameters maColourTargetParams[4];        // +0x01C  (stride 0x48)
            Target::Parameters mDepthStencilParams;            // +0x13C
            Target*            mapProvidedColourTarget[4];     // +0x184
            Target*            mpProvidedDepthStencilTarget;   // +0x194

            // rwgpfxrendertarget.h:535 (DWARF). Seeds the block to its "nothing requested" defaults.
            // NOT reconstructed yet - the body lives in the postfx TU (the X360 calls it out of line,
            // rw__graphics__postfx__RenderTarget__Parameters__Parameters, from Construct @0x827ECCCC).
            Parameters();

            void SetAllocator(rw::IResourceAllocator* lpAllocator) { mpAllocator = lpAllocator; }
            rw::IResourceAllocator* GetAllocator() const           { return mpAllocator; }   // DWARF rwgpfxrendertarget.h:267
            u32 GetWidth() const                                   { return mu32Width; }                      // DWARF :641
            u32 GetHeight() const                                  { return mu32Height; }                     // DWARF :647
            RenderTargetMode GetColorMode() const                  { return mColourMode; }                    // DWARF :659
            RenderTargetMode GetDepthStencilMode() const           { return mDepthStencilMode; }              // DWARF :665
            bool GetUseDepthStencilAsTexture() const               { return mbUseDepthStencilAsTexture; }     // DWARF :671
            const Target::Parameters& GetColorTargetParameters(u32 luIndex) const { return maColourTargetParams[luIndex]; }   // DWARF :678
            const Target::Parameters& GetDepthStencilParameters() const { return mDepthStencilParams; }       // DWARF :685
            const Target* GetProvidedDepthStencilTarget() const    { return mpProvidedDepthStencilTarget; }   // DWARF :713
            u32 GetNumSections() const                             { return mu8NumSections; }                 // DWARF :719
            void SetWidth(u32 lu32Width)                           { mu32Width = lu32Width; }
            void SetHeight(u32 lu32Height)                         { mu32Height = lu32Height; }
            void SetNumMipMaps(u32 lu32NumMipMaps)                 { mu32NumMipMaps = lu32NumMipMaps; }
            void SetColorMode(RenderTargetMode lMode)              { mColourMode = lMode; }
            void SetDepthStencilMode(RenderTargetMode lMode)       { mDepthStencilMode = lMode; }
            void SetUseDepthStencilAsTexture(bool lbUse)           { mbUseDepthStencilAsTexture = lbUse; }
            void SetNumSections(u32 lu32NumSections)               { mu8NumSections = static_cast<u8>(lu32NumSections); }

            Target::Parameters& GetColorTargetParameters(u32 luIndex) { return maColourTargetParams[luIndex]; }
            Target::Parameters& GetDepthStencilParameters()           { return mDepthStencilParams; }

            void SetProvidedDepthStencilTarget(Target* lpTarget) { mpProvidedDepthStencilTarget = lpTarget; }
        };

        // Bind this render-target for a draw pass writing into the given slice/face, then resolve
        // (luDestSliceOrFace selects the cube face / array slice; the 2D path passes 0).
        void Begin(u32 luDestSliceOrFace);
        // End the pass; lbResolve resolves the colour surface back to its sampleable texture.
        void End(bool lbResolve);

        // The resolved colour texture for colour target luIndex.
        renderengine::Texture* GetTexture(u32 luIndex);
        // The resolved depth/stencil texture (the depth target sampled as a texture).
        renderengine::Texture* GetDepthStencilTexture();

        // DWARF rwgpfxrendertarget.h:497 GetDepthStencilTextureState (:488 GetDepthStencilTarget, :385 Target::GetTextureState),
        // header-inline: ARTIST reads the depth Target sampler at +0x8C where it is used (8240A5E4, and BrnSimpleParticleRenderer::
        // Dispatch 0x8228CB7C). Replaces this tree's invented GetDepthTextureState.
        Target* GetDepthStencilTarget() { return &mDepthTarget; }
        renderengine::TextureState* GetDepthStencilTextureState() { return GetDepthStencilTarget()->GetTextureState(); }

        // The per-section D3D surface state to bind (Device::SetState). luSection selects the
        // section; the wrapper binds section 0.
        renderengine::RenderTargetState* GetRenderTargetState(u32 luSection);

        // The per-section render-target-state pointer array (X360: +0x1C + luSection*4, read by
        // RenderTarget::Begin). CreateBackBuffer patches section 0 to the engine default state and
        // copies section 4 (the resolved depth-stencil state) from the down-sample buffer so the back
        // buffer shares its depth surface. Declaration-only here (no asm in this TU); naming the
        // operation keeps the caller off raw offsets.
        renderengine::RenderTargetState* GetSectionRenderTargetState(u32 luSection);
        void SetSectionRenderTargetState(u32 luSection, renderengine::RenderTargetState* lpState);

        // --- the build-side surface (X360 ARTIST asm; reconstructed in rwgpfxrendertarget.cpp) -------
        // X360 0x82409B60 -- allocate the render-target object through the parameters' allocator (or the
        // registry default) and construct it; returns null when the allocation fails.
        //
        // rwgpfxrendertarget.h:744 (DWARF) is the REAL signature: it takes the whole
        // RenderTarget::Parameters block, and that is what CgsRenderTarget::Construct @0x827ECC28
        // passes.
        static RenderTarget* Initialize(const Parameters& lrParameters);

        RenderTarget(const Parameters& lrParameters);

        // X360 0x823F9338 -- resolve the colour and/or depth surfaces back to their textures.
        void Resolve(bool lbResolveDepthStencil, bool lbResolveColour);

        // X360 0x824037E8 -- build the surface state and optional depth-sampling TextureState.
        void CreateStates(const Parameters& lrParameters);

        // --- layout (X360 4-byte-pointer image; size 0x98). Reached by name; offsets are docs. -------
        rw::IResourceAllocator*          mpAllocator;          // +0x00
        u32                              muWidth;              // +0x04
        u32                              muHeight;             // +0x08
        u32                              muReserved0C;         // +0x0C
        RenderTargetMode                              muColourMode;         // +0x10  RenderTargetMode
        RenderTargetMode                              muDepthStencilMode;   // +0x14  RenderTargetMode
        u8                               mu8HasColour;         // +0x18: use depth/stencil as texture
        u8                               mu8NumSections;        // +0x19
        renderengine::RenderTargetState* mpSection0State;      // +0x1C  CreateStates' section-0 state
        Target                           maColourTargets[4];   // +0x20, four 0x18-byte targets
        Target                           mDepthTarget;         // +0x80

    };

    CGS_STATIC_ASSERT((sizeof(Target) == 0x18), "ARTIST target size");
    CGS_STATIC_ASSERT((offsetof(RenderTarget, mDepthTarget) == 0x80), "ARTIST depth target");
    CGS_STATIC_ASSERT((sizeof(RenderTarget) == 0x98), "ARTIST render target size");

    // The engine's default render-target state (X360 dword_83271614, installed by
    // renderengine::Device::Start). Used as section 0's state for targets that have none of their own.
    extern renderengine::RenderTargetState* gpDefaultRenderTargetState;
}
}
}
