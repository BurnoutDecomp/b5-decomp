#define CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/LionParticleRender.cpp"
#include <xtl.h>
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"
// ============================================================================
// GameSource/Unity/../Effects/Particles/LionParticleRender.cpp
//
// BrnParticle::LionParticleRender -- Burnout's concrete iParticleRender over the Lion
// (eauk_lion) particle runtime. Reconstructed from the X360 ARTIST pseudocode + asm
// (behaviour authority) and the DecFIGS DWARF / burnout.wiki (declaration / layout shape).
//
// The process-wide tables (acquired textures, internal-material -> blend-state map, the
// depth-stencil state set, the cached bound texture) are file-scope statics in the
// original TU; they are modelled here as an anonymous-namespace state block. The X360
// build keeps them as raw .data globals (qword_82FAC3A0 / qword_82FAAD80 / dword_82FAB580
// etc.); the named members below preserve the same semantics.
// ============================================================================

#include "GameSource/Effects/Particles/LionParticleRender.h"

#include "GameSource/Effects/Particles/Native/BrnLionBlendRenderer.h"
#include "GameSource/Effects/Particles/Native/BrnLionBlendVertex.h"   // LionBlendVertex::GetStride (GetVertexStride)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // the [texreg] witness
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleDescriptor.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleEmitter.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"  // BlendState / BlendStateParameters
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"  // shadow::Device::SetState -- the rasteriser third BeginRendering binds

#include <cstdio>   // snprintf (the [texreg] / [lionmat] witnesses)
#include <cstdlib>  // malloc -- CreateInternalMaterial allocates the blend state with it
// D3DDevice_SetTexture -- the platform (Xbox 360 D3D) texture-bind entry point. X360 call:
// D3DDevice_SetTexture(off_83271608, 0, texture, 0x80000000) -- (device, sampler, texture,
// flags); the 0x80000000 flag requests the "set immediately / no GPU stall" path. Declared
// here as a free function so the texture-bind side effect is preserved (PC backend body / stub).
extern IDirect3DDevice9* gpD3DDevice;

namespace renderengine
{
    void LionBindProbe(const char* apcTag, const void* apRequestedTexture,
                       const void* apD3DTexture, unsigned int auTextureHandle,
                       unsigned int auMatchedEntry, unsigned int auEntryCount);
}

// The global D3D device the particle renderer binds textures on (off_83271608). Modelled as a
// file-scope pointer the platform layer fills; on PC it resolves to the active device.


// Depth-stencil state set built by LionParticleRender::Setup(): 4 z-test/z-write combinations plus the always-on
// default as element 4. DWARF LionParticleRender.cpp:37 prints it `extern DepthStencilState *[5]
// gpDepthStencilStates` at global scope (external linkage); ARTIST dword_82FAB580..82FAB590, and EndRendering
// reaches element 4 from the array's own anchor (0x82280970 addi 0x82FAB580 / lwz 0x10).
renderengine::DepthStencilState* gpDepthStencilStates[5] = { 0, 0, 0, 0, 0 };

// The rest of DWARF's file-scope set (LionParticleRender.cpp:47..:53), also in the global namespace; the three `extern`
// ones have external linkage, the two limits are plain consts.
//   gBlendStateMap / giNumBlendStates -- the internal-material -> blend-state map CreateInternalMaterial fills and
//       SetMaterial walks (ARTIST 0x82FAAD80 / 0x82FAB69C).
//   gVecTextures / giNumTextures -- the acquired-texture table AcquireTexture appends to and FindTexture reads back
//       (ARTIST 0x82FAC3A0 / 0x82FAB6A0).
const s32 KI_LION_MAX_BLEND_STATES = 256;
const s32 KI_LION_MAX_TEXTURES = 256;

struct BlendStateMapEntry
{
    u32 muHash;                                  // FNV-1a of the material render bytes
    BrnGraphics::BlendState* mpBlendState;
};

s32 giNumBlendStates = 0;
BlendStateMapEntry gBlendStateMap[KI_LION_MAX_BLEND_STATES];
s32 giNumTextures = 0;
CgsResource::SafeResourceHandle<renderengine::Texture> gVecTextures[KI_LION_MAX_TEXTURES];

namespace BrnParticle
{
namespace
{
    // ------------------------------------------------------------------------
    // Process-wide tables shared by every LionParticleRender instance (the X360
    // build keeps these as .data globals; reproduced here as file-scope state).
    // ------------------------------------------------------------------------

    // The stack matrix array the cVector Render overload (sub_82289158) expands into: 2048
    // bytes at sp+0x60 of a 0x880 frame == 32 cMatrix, the same run cParticleRender::
    // EmitterRender streams with.
    const u32 KU_VECTOR_DRAW_RUN = 32;


    // ⛔⛔ DELETED 2026-09-05 -- THIS WAS A PRIVATE FORK OF SHARED STATE.
    //     renderengine::Texture* spBoundTexture = 0;   // "(dword_830109E8 / dword_83010968)"
    //     s32 siBoundTextureDirty = 0;
    // The comment was right about WHICH words the console uses and wrong about WHOSE they are:
    // dword_830109E8 / dword_83010968 are shadow::Device's OWN per-unit shadows
    // (mapSamplerTexture / mapTextureState -- shadowingdevice.cpp:443-445 writes the same two
    // words from SetState(const TextureState*, u32)), and SetMaterial @0x822896B8 reads and
    // writes THOSE, not a cache of its own. A private copy agrees with the device only while
    // nothing else binds unit 0 between two Lion draws.
    //
    // MEASURED THE DAY THE QUARTER-RES CHAIN LANDED: BrnRendererMemory::BlitDepth binds the scene
    // DEPTH texture at unit 0 once a frame, the fork never saw it, `spBoundTexture == lpTexture`
    // held, SetMaterial skipped its D3DDevice_SetTexture -- and every boost-plume quad sampled the
    // DEPTH BUFFER. On film (BRN_LION_QRES_SHOW=1, scratch/QRES/SHOW/frames/bb_003500.bmp) that is
    // a hard-edged rectangular block carrying the CAR'S OWN SILHOUETTE where the plume should be,
    // with a clean compile, a clean link and nothing in any log. SetMaterial now goes through
    // shadow::Device::SetResource (DWARF's call, header-inline; ARTIST expands it at unit 0), i.e. the console's storage.

    // Default render states BeginRendering binds after starting the immediate-mode batch
    // (dword_83010F48 / dword_83010F3C): a default depth-stencil state and a default blend
    // state the renderer resets to at the start of each rendering pass. They are configured by
    // the renderer-construction path (out of this TU's scope); modelled as file-scope pointers.
    renderengine::DepthStencilState* spBeginDepthStencilState = 0;   // dword_83010F48
    // ⭐ CORRECTED 2026-09-05: dword_83010F3C IS A RASTERISER STATE, NOT A BLEND STATE, and the
    // asm has always said so -- LionParticleRender::BeginRendering @0x82289568 word 18 calls
    // sub_82276E48, whose lock byte is mbRasteriserStateLocked and whose cache slot is
    // dword_83010A2C (the rasteriser third), NOT the blend wrapper @0x82276D08. This global was
    // typed BlendState* and that mis-typing is what made the SetState pair look like a
    // contradiction for two waves: they read a call LionParticleRender makes for ITSELF as if it
    // came through LionBlendRenderer::SetState. It does not. See the header banner in
    // BrnLionBlendRenderer.h.
    const renderengine::RasterizerState* spBeginRasterizerState = 0;   // dword_83010F3C

    // =========================================================================================
    // THE PACKED BLEND WORD CreateInternalMaterial BUILDS -- Xenos RB_BLENDCONTROL.
    //
    // renderengine::BlendMaterialState::maState[0..3] are the four per-render-target
    // RB_BLENDCONTROL registers (blendstate.h:35); the host applier decodes exactly this split
    // in D3DDevice_SetBlendState (XenonD3D9Shims.cpp), and the X360's own D3D thunks pack it:
    //     D3DDevice_SetRenderState_SrcBlend  @0x82938D10   Value & 0x1F         -> [4:0]
    //     D3DDevice_SetRenderState_BlendOp   @0x82938C20   (32 * Value) & 0xE0  -> [7:5]
    //     COLOR_DESTBLEND [12:8]   ALPHA_SRCBLEND [20:16]
    //     ALPHA_COMB_FCN [23:21]   ALPHA_DESTBLEND [28:24]
    // Those thunks pass the D3D argument through UNTRANSLATED, so the Xbox 360 D3DBLEND
    // enumeration IS the hardware field, which is what makes the enum below a fact about this
    // binary rather than a convention borrowed from somewhere else.
    //
    // ⛔⛔ THE FIELD POSITIONS ARE THE WHOLE POINT, AND THEY ARE NOT WHAT THE HEX-RAYS
    // PSEUDOCODE LOOKS LIKE ON A LITTLE-ENDIAN HOST. IDA renders the console's two destination
    // stores as `BYTE2(v20[0]) = n` and `HIBYTE(v20[0]) = n`, and IDA's defs.h defines
    // BYTE2(x) as *((_BYTE*)&x + 2) -- a MEMORY offset -- while HIBYTE(x) resolves through
    // HIGH_IND, which on a big-endian target is offset 0. So on the X360:
    //     HIBYTE -> memory byte 0 -> value bits [31:24] == ALPHA_DESTBLEND
    //     BYTE2  -> memory byte 2 -> value bits [15:8]  == COLOR_DESTBLEND
    // and the asm says exactly that (`stb r30, var_80(r1)` @0x82280D78 for the first,
    // `stb r31, var_80+2(r1)` @0x82280E08 for the second). Transcribing those macros into
    // host C++ as &x+2 / &x+3 -- which an earlier draft of this body did -- puts the
    // DESTINATION COLOUR FACTOR into the ALPHA source lane on a little-endian host and leaves
    // COLOR_DESTBLEND at whatever the template held. The material's blend mode then cannot
    // change the destination factor AT ALL: every mode draws with the template's
    // INV_SRC_ALPHA destination, so eBLEND_SRCALPHA_ADD comes out as an ordinary alpha blend.
    // That is a silent, invisible discard of the entire switch below.
    //
    // The widths are the console's own: the two destination factors are BYTE stores (so they
    // clear the reserved bits above each 5-bit field as well), the source factors are 5-bit
    // inserts (`insrwi` / `rlwimi ..., 27, 31`), and the colour blend op is a 3-bit insert.
    // =========================================================================================
    enum EXenosBlendFactor
    {
        E_XBLEND_ZERO         = 0,
        E_XBLEND_ONE          = 1,
        E_XBLEND_SRCCOLOR     = 4,
        E_XBLEND_INVSRCCOLOR  = 5,
        E_XBLEND_SRCALPHA     = 6,
        E_XBLEND_INVSRCALPHA  = 7,
        E_XBLEND_DESTCOLOR    = 8,
        E_XBLEND_INVDESTCOLOR = 9,
        E_XBLEND_DESTALPHA    = 10,
        E_XBLEND_INVDESTALPHA = 11,
    };

    enum EXenosBlendOp
    {
        E_XBLENDOP_ADD         = 0,
        E_XBLENDOP_SUBTRACT    = 1,
        E_XBLENDOP_MIN         = 2,
        E_XBLENDOP_MAX         = 3,
        E_XBLENDOP_REVSUBTRACT = 4,
    };

    // The GPU's zero-based comparison enumeration (the alpha-test switch's OUTPUT; the Lion
    // material's own eAlphaTestMode is its input and the two orders differ).
    enum EXenosCompare
    {
        E_XCMP_NEVER    = 0,
        E_XCMP_LESS     = 1,
        E_XCMP_EQUAL    = 2,
        E_XCMP_LEQUAL   = 3,
        E_XCMP_GREATER  = 4,
        E_XCMP_NOTEQUAL = 5,
        E_XCMP_GEQUAL   = 6,
        E_XCMP_ALWAYS   = 7,
    };

    inline void SetColourSrcFactor(u32& aruWord, u32 auFactor)      // insrwi/rlwimi 5,27
    {
        aruWord = (aruWord & ~0x0000001Fu) | (auFactor & 0x1Fu);
    }

    inline void SetColourBlendOp(u32& aruWord, u32 auOp)            // rlwimi ..., 7, 24, 26
    {
        aruWord = (aruWord & ~0x000000E0u) | ((auOp << 5) & 0xE0u);
    }

    inline void SetColourDstFactorByte(u32& aruWord, u32 auFactor)  // stb <state>+2  (BE byte 2)
    {
        aruWord = (aruWord & ~0x0000FF00u) | ((auFactor & 0xFFu) << 8);
    }

    inline void SetAlphaSrcFactorAndOp(u32& aruWord, u32 auFactor, u32 auOp)
    {
        aruWord = (aruWord & ~0x00FF0000u)
                | ((auFactor & 0x1Fu) << 16) | ((auOp & 0x07u) << 21);
    }

    inline void SetAlphaDstFactorByte(u32& aruWord, u32 auFactor)   // stb <state>+0  (BE byte 0)
    {
        aruWord = (aruWord & ~0xFF000000u) | ((auFactor & 0xFFu) << 24);
    }

    // The BlendStateParameters block the console default-constructs on the stack before it
    // reads the shared template. Every value is from the X360 prologue @0x82280CA4..0x82280D14.
    // The standard state-library entry is built by ImRendererBase::ConstructOnceOnly @0x827F1C20
    // as ConstructBlendState(alloc, 6, 7, 0), and its first blend word is
    // (6 & 0x1F) | (32*((7*8) & 0x7F8)) & 0xFFE0 | 0x07060000 == 0x07060706. These local defaults
    // reproduce that standard template before the material-specific overrides below.
    const u32 KU_TEMPLATE_BLEND_WORD = 0x07060706u;   // SRC_ALPHA / INV_SRC_ALPHA, add, both halves

    void DefaultConstructBlendParameters(renderengine::BlendStateParameters& arParams)
    {
        arParams.maBlendFactor[0] = KU_TEMPLATE_BLEND_WORD;
        arParams.maBlendFactor[1] = KU_TEMPLATE_BLEND_WORD;
        arParams.maBlendFactor[2] = KU_TEMPLATE_BLEND_WORD;
        arParams.maBlendFactor[3] = KU_TEMPLATE_BLEND_WORD;
        arParams.muState15 = E_XCMP_ALWAYS;   // AlphaFunc
        arParams.muState4  = 15u;             // ColorWriteEnable  (all four channels)
        arParams.muState5  = 15u;
        arParams.muState6  = 15u;
        arParams.muState7  = 15u;
        arParams.muState8  = 135u;            // AlphaToMaskOffsets
        arParams.muState17 = 0u;              // AlphaRef
        arParams.muState9  = 0xFFFFFFFFu;     // BlendFactor
        arParams.mbHasCustomBlendFactors = 0u;
        arParams.mbState10 = 0u;
        arParams.mbState11 = 0u;
        arParams.mbState12 = 0u;
        arParams.mbState13 = 0u;
        arParams.mbState14 = 0u;
        arParams.mbState16 = 0u;              // AlphaTestEnable
    }
}

// ----------------------------------------------------------------------------
// LionParticleRender::LionParticleRender (X360 0x82280948)
// The ctor only clears the two renderer pointers; the heavyweight state (matrices,
// the name map, the heap) is configured later by SetCameraData / SetAllocator / Setup.
// ----------------------------------------------------------------------------
LionParticleRender::LionParticleRender()
{
    mpRenderer        = 0;
    mpCurrentRenderer = 0;
}

// ----------------------------------------------------------------------------
// LionParticleRender::HashMaterial (X360 0x82279CC0)
// FNV-1a over the four render-state bytes mBlendMode / mAlphaTestMode / mAlphaTestValue /
// mZTestMode (material bytes +0x3A..+0x3D). This is the key that identifies an internal
// material (a unique depth/blend render-state combination).
// ----------------------------------------------------------------------------
U32 LionParticleRender::HashMaterial(const cParticleMaterial* apMaterial)
{
    CGS_ASSERT_AT(apMaterial != 0,
        "apMaterial != NULL", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 501 /* ARTIST 0x82279CE4 */);

    const u32 KU_FNV_OFFSET_BASIS = 0x811C9DC5u;
    const u32 KU_FNV_PRIME        = 0x01000193u;

    u32 luHash = KU_FNV_OFFSET_BASIS;
    luHash = (luHash ^ apMaterial->mBlendMode)      * KU_FNV_PRIME;
    luHash = (luHash ^ apMaterial->mAlphaTestMode)  * KU_FNV_PRIME;
    luHash = (luHash ^ apMaterial->mAlphaTestValue) * KU_FNV_PRIME;
    luHash = (luHash ^ apMaterial->mZTestMode)      * KU_FNV_PRIME;
    return luHash;
}

// ----------------------------------------------------------------------------
// LionParticleRender::GetMaterialHandle (X360 0x82279D50)
// Look a material hash up in the internal-material table. Returns the hash itself as the
// "handle" when an entry with that hash already exists, otherwise 0 (caller then creates
// a fresh internal material).
// ----------------------------------------------------------------------------
U32 LionParticleRender::GetMaterialHandle(U32 luMaterialHash)
{
    CGS_ASSERT_AT(luMaterialHash != 0,
        "luMaterialHash != 0", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 513 /* ARTIST 0x82279D74 */);

    // DWARF :516 `int32_t liBlendStateIndex`.
    for (s32 liBlendStateIndex = 0; liBlendStateIndex < giNumBlendStates; ++liBlendStateIndex)
    {
        if (gBlendStateMap[liBlendStateIndex].muHash == luMaterialHash)
            return luMaterialHash;
    }
    return 0;
}

// ----------------------------------------------------------------------------
// LionParticleRender::CreateInternalMaterial (X360 0x82280C30, 244 instructions)
//
// Build the per-material blend state -- the object LionParticleRender::SetMaterial binds
// through LionBlendRenderer::SetState -- and append {hash, state} to the process-wide
// internal-material table. The console's own assert strings put this body in THIS file
// (LionParticleRender.cpp:530 / :534 / :539 / :687), which is why it lives here and not in the
// orphan LionParticleRenderMaterial.cpp this replaces.
//
// ⛔⛔ WHY THE ORPHAN HAD TO GO RATHER THAN BE MOUNTED. That file declared
// `extern BlendStateMapEntry gBlendStateMap[256]` at GLOBAL scope while this TU owns
// gBlendStateMap / giNumBlendStates in an ANONYMOUS namespace. Mounting it would have linked --
// against a DIFFERENT object. CreateInternalMaterial would have filled a table SetMaterial
// never reads, every material would still have bound no blend state, and the compile gate, the
// link and the parity check would all have been green. The table and its only two writers
// belong in one TU because the console keeps them in one TU.
//
// ⭐ WHAT IT DOES, IN THE CONSOLE'S ORDER:
//   1. hash the material's four render-state bytes (HashMaterial, +0x3A..+0x3D);
//   2. default-construct a BlendStateParameters, then read the shared template over it;
//   3. force COLOR_COMB_FCN = add and the ALPHA half to ONE / add / INV_SRC_ALPHA, enable the
//      alpha test at GREATER with reference 1, and mark the factors custom;
//   4. switch on mBlendMode (+0x3A) to set the two COLOUR factors and, for the two _SUB modes,
//      the colour blend op;
//   5. if the material's ALPHA_TEST_ENABLE flag (+0x24 bit 2) is set, override the alpha-test
//      function from mAlphaTestMode (+0x3B) and the reference from mAlphaTestValue (+0x3C);
//   6. size, allocate and initialise the BlendState, and append it under the hash.
//
// ⚠ STEP 3 IS UNCONDITIONAL, INCLUDING THE ALPHA TEST. Every particle material this build
// creates draws with ALPHATESTENABLE on, ALPHAFUNC GREATER and ALPHAREF 1 unless its own
// ALPHA_TEST_ENABLE flag replaces the function and the reference -- the flag does not turn the
// test ON, it takes the test OVER. asm 0x82280D64 (`stb r10, var_4A`, AlphaTestEnable),
// 0x82280D6C (`stw r6, var_70`, AlphaFunc = 4) and 0x82280D80 (`stw r10, var_58`, AlphaRef = 1)
// all sit ahead of the switch, and the flag arm at 0x82280EE8 re-stores the same enable byte.
// ----------------------------------------------------------------------------
U32 LionParticleRender::CreateInternalMaterial(const cParticleMaterial* apMaterial)
{
    CGS_ASSERT_AT(apMaterial != 0, "apMaterial != NULL", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 530);

    const U32 luMaterialHash = HashMaterial(apMaterial);                                   // DWARF :533
    CGS_ASSERT_AT(luMaterialHash != 0, "luMaterialHash != 0", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 534);

    // DWARF :537 / :538. ARTIST 0x82280D1C..0x82280D44: the parameters are default-constructed, then the shared standard blend
    // state (the library's standard entry, dword_83010F20) is read over them with BlendState::GetParameters.
    const renderengine::RenderTargetState::TargetID lTargetID = renderengine::RenderTargetState::TARGETID_COLOR0;
    renderengine::BlendState::Parameters params;

    CGS_ASSERT_AT(mpRenderer != 0, "mpRenderer != NULL", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 539);
    CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard->GetParameters(params);

    // asm 0x82280D4C..0x82280D90 -- the fixed part, ahead of the switch.
    params.SetOperation(lTargetID, D3DBLENDOP_ADD);
    params.SetAlphaTestEnable(true);
    params.SetAlphaTestFunction(D3DCMP_GREATER);
    params.SetDestinationAlpha(lTargetID, D3DBLEND_INVSRCALPHA);
    params.SetAlphaTestReference(1u);
    params.SetOperationAlpha(lTargetID, D3DBLENDOP_ADD);
    params.SetSourceAlpha(lTargetID, D3DBLEND_ONE);
    params.SetBlendEnable(true);

    // asm 0x82280D94..0x82280ECC -- the twenty-case blend-mode switch. The case groupings are the jump table at 0x82280DB0
    // read out of the image: the "_KEEP" variant of every mode shares its base mode's arm, and eBLEND_SRCDEST_5050 shares
    // eBLEND_COPYRGB's (jump-table slot 10 == 0x82280E00). Modes 20..25 are above the `cmplwi r9, 0x13` bound and fall
    // through unchanged, as does eBLEND_COPYALPHA, which has no arm of its own.
    switch (apMaterial->mBlendMode)
    {
    case cParticleMaterial::eBLEND_COPYRGB:                    // 0
    case cParticleMaterial::eBLEND_SRCDEST_5050:               // 10
    case cParticleMaterial::eBLEND_COPYRGB_KEEP:               // 13
        params.SetSource(lTargetID, D3DBLEND_ONE);
        params.SetDestination(lTargetID, D3DBLEND_ZERO);
        break;

    case cParticleMaterial::eBLEND_SRCALPHA:                   // 1
    case cParticleMaterial::eBLEND_SRCALPHA_KEEP:              // 2
        params.SetSource(lTargetID, D3DBLEND_SRCALPHA);
        params.SetDestination(lTargetID, D3DBLEND_INVSRCALPHA);
        break;

    case cParticleMaterial::eBLEND_DESTALPHA:                  // 4
    case cParticleMaterial::eBLEND_DESTALPHA_KEEP:             // 5
        params.SetSource(lTargetID, D3DBLEND_DESTALPHA);
        params.SetDestination(lTargetID, D3DBLEND_INVDESTALPHA);
        break;

    case cParticleMaterial::eBLEND_SRCALPHA_ADD:               // 6   -- THE ADDITIVE ONE
    case cParticleMaterial::eBLEND_SRCALPHA_ADD_KEEP:          // 11
        params.SetSource(lTargetID, D3DBLEND_SRCALPHA);
        params.SetDestination(lTargetID, D3DBLEND_ONE);
        // asm 0x82280E3C/0x82280E44 -- and the ALPHA half goes ZERO / add / ONE with it.
        params.SetDestinationAlpha(lTargetID, D3DBLEND_ONE);
        params.SetSourceAlpha(lTargetID, D3DBLEND_ZERO);
        params.SetOperationAlpha(lTargetID, D3DBLENDOP_ADD);
        break;

    case cParticleMaterial::eBLEND_DESTALPHA_ADD:              // 7
    case cParticleMaterial::eBLEND_DESTALPHA_ADD_KEEP:         // 12
        params.SetSource(lTargetID, D3DBLEND_DESTALPHA);
        params.SetDestination(lTargetID, D3DBLEND_ONE);
        break;

    case cParticleMaterial::eBLEND_SRCALPHA_SUB:               // 8
        params.SetSource(lTargetID, D3DBLEND_SRCALPHA);
        params.SetDestination(lTargetID, D3DBLEND_ONE);
        params.SetOperation(lTargetID, D3DBLENDOP_REVSUBTRACT);
        break;

    case cParticleMaterial::eBLEND_DESTALPHA_SUB:              // 9
        params.SetSource(lTargetID, D3DBLEND_DESTALPHA);
        params.SetDestination(lTargetID, D3DBLEND_INVDESTALPHA);
        params.SetOperation(lTargetID, D3DBLENDOP_REVSUBTRACT);
        break;

    case cParticleMaterial::eBLEND_SRCINVALPHA:                // 14
    case cParticleMaterial::eBLEND_SRCINVALPHA_KEEP:           // 15
        params.SetSource(lTargetID, D3DBLEND_INVSRCALPHA);
        params.SetDestination(lTargetID, D3DBLEND_SRCALPHA);
        break;

    case cParticleMaterial::eBLEND_DESTINVALPHA:               // 16
    case cParticleMaterial::eBLEND_DESTINVALPHA_KEEP:          // 17
        params.SetSource(lTargetID, D3DBLEND_INVDESTALPHA);
        params.SetDestination(lTargetID, D3DBLEND_DESTALPHA);
        break;

    case cParticleMaterial::eBLEND_SRCALPHA_LIGHTMAP:          // 18
    case cParticleMaterial::eBLEND_SRCALPHA_LIGHTMAP_KEEP:     // 19
        params.SetSource(lTargetID, D3DBLEND_SRCCOLOR);
        params.SetDestination(lTargetID, D3DBLEND_DESTCOLOR);
        break;

    default:
        break;
    }

    // asm 0x82280ED0..0x82280F6C -- the alpha-test override. The Lion authoring enum and the GPU's comparison enum are in
    // different orders, which is what this switch is for.
    if ((apMaterial->mFlags & cParticleMaterial::eFLAG_ALPHA_TEST_ENABLE) != 0u)
    {
        params.SetAlphaTestReference(static_cast<u32>(apMaterial->mAlphaTestValue));
        params.SetAlphaTestEnable(true);
        switch (apMaterial->mAlphaTestMode)
        {
        case cParticleMaterial::eALPHATEST_NEVER:    params.SetAlphaTestFunction(D3DCMP_NEVER);        break;
        case cParticleMaterial::eALPHATEST_ALWAYS:   params.SetAlphaTestFunction(D3DCMP_ALWAYS);       break;
        case cParticleMaterial::eALPHATEST_LESS:     params.SetAlphaTestFunction(D3DCMP_LESS);         break;
        case cParticleMaterial::eALPHATEST_LEQUAL:   params.SetAlphaTestFunction(D3DCMP_LESSEQUAL);    break;
        case cParticleMaterial::eALPHATEST_EQUAL:    params.SetAlphaTestFunction(D3DCMP_EQUAL);        break;
        case cParticleMaterial::eALPHATEST_GEQUAL:   params.SetAlphaTestFunction(D3DCMP_GREATEREQUAL); break;
        case cParticleMaterial::eALPHATEST_GREATER:  params.SetAlphaTestFunction(D3DCMP_GREATER);      break;
        case cParticleMaterial::eALPHATEST_NOTEQUAL: params.SetAlphaTestFunction(D3DCMP_NOTEQUAL);     break;
        default: break;
        }
    }

    // asm 0x82280F70..0x82281000 -- size it, allocate it, initialise it (DWARF :681 / :683 / :684).
    const rw::ResourceDescriptor resourceDescriptor = renderengine::BlendState::GetResourceDescriptor(params);
    rw::Resource resource(malloc(resourceDescriptor.m_baseResourceDescriptors[0].m_size));
    BrnGraphics::BlendState* const lpBlendState = renderengine::BlendState::Initialize(resource, params);

    // asm 0x82281000..0x8228105C -- append under the hash (DWARF :687 lStrStream, :688 lEntry): the console packs the pair into
    // one 64-bit store (`stdx r8, r9, r10`, hash high word, pointer low word).
    CGS_ASSERT_STREAM_AT(giNumBlendStates < KI_LION_MAX_BLEND_STATES, "Out of space for more blend states", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 687);
    if (giNumBlendStates < KI_LION_MAX_BLEND_STATES)
    {
        BlendStateMapEntry lEntry;
        lEntry.muHash = luMaterialHash;
        lEntry.mpBlendState = lpBlendState;
        gBlendStateMap[giNumBlendStates] = lEntry;
        ++giNumBlendStates;
    }

    return luMaterialHash;
}

// ----------------------------------------------------------------------------
// LionParticleRender::GetCameraMatrix (X360 0x82279C98)
// Return the stored camera transform by value (the asm copies the 64-byte matrix).
// ----------------------------------------------------------------------------
cMatrix LionParticleRender::GetCameraMatrix()
{
    return mCameraTransform;
}

// ----------------------------------------------------------------------------
// LionParticleRender::GetVertexStride (X360 0x82279DF8)
// The Lion blend renderer always emits a 36-byte vertex. Two debug asserts guard that the
// material is a Lion-shader material and that a renderer is bound. DWARF locals: lpShader
// (const LionBlendRenderer* const, cpp:724) and luVertexStride (const uint32_t, cpp:727); the
// asserts sit on cpp:722 and :725 (li r5 at 0x82279E2C / 0x82279E54). The stride is
// LionBlendRenderer::GetVertexStride() (DWARF BrnLionBlendRenderer.h:51, no out-of-line copy in
// ARTIST or the PS3 build) == LionBlendVertex::GetStride() == 36.
// ----------------------------------------------------------------------------
U32 LionParticleRender::GetVertexStride(const cParticleMaterial& lMaterial)
{
    CGS_ASSERT_AT(lMaterial.GetShaderType() == cParticleMaterial::eSHADER_LION,
               "lMaterial.GetShaderType() == cParticleMaterial::eSHADER_LION", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 722);

    const BrnGraphics::LionBlendRenderer* const lpShader = mpRenderer;
    CGS_ASSERT_AT(NULL != lpShader, "NULL != lpShader", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 725);

    const uint32_t luVertexStride = BrnGraphics::LionBlendVertex::GetStride();
    return luVertexStride;
}

// ----------------------------------------------------------------------------
// LionParticleRender::RenderGroupEnd (X360 0x82279C80)
// Clear the current renderer (only when one is set).
// ----------------------------------------------------------------------------
void LionParticleRender::RenderGroupEnd()
{
    if (mpCurrentRenderer != 0)
        mpCurrentRenderer = 0;
}

// ----------------------------------------------------------------------------
// LionParticleRender::RenderGroupEndLite (X360 0x82279C70)
// Unconditionally clear the current renderer.
// ----------------------------------------------------------------------------
void LionParticleRender::RenderGroupEndLite()
{
    mpCurrentRenderer = 0;
}

// ----------------------------------------------------------------------------
// LionParticleRender::RenderGroupBegin (X360 0x82294198)
// Select the bound renderer as the current renderer and load the per-material render state.
// ----------------------------------------------------------------------------
void LionParticleRender::RenderGroupBegin(const cParticleMaterial& arMaterial)
{
    CGS_ASSERT_AT(arMaterial.GetShaderType() == cParticleMaterial::eSHADER_LION,
        "lMaterial.GetShaderType() == cParticleMaterial::eSHADER_LION",
            CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 265 /* ARTIST 0x822941C8 */);


    mpCurrentRenderer = mpRenderer;
    CGS_ASSERT_AT(mpCurrentRenderer != 0,
        "A valid renderer is expected here.",
            CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 269 /* ARTIST 0x822941F4 */);


    SetMaterial(&arMaterial);
}

// ----------------------------------------------------------------------------
// LionParticleRender::RenderGroupBeginLite (X360 0x822894C8)
// The "lite" path: select the renderer and push the camera matrices, but does not bind a
// material (used by the emitter-render fast path).
// ----------------------------------------------------------------------------
void LionParticleRender::RenderGroupBeginLite(const cParticleMaterial& arMaterial)
{
    CGS_ASSERT_AT(arMaterial.GetShaderType() == cParticleMaterial::eSHADER_LION,
        "lMaterial.GetShaderType() == cParticleMaterial::eSHADER_LION",
            CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 211 /* ARTIST 0x822894FC */);


    mpCurrentRenderer = mpRenderer;
    CGS_ASSERT_AT(mpCurrentRenderer != 0,
        "A valid renderer is expected here.",
            CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 215 /* ARTIST 0x82289528 */);


    mpCurrentRenderer->SetCameraData(mBackMat, mViewMat, mViewProjection);
}

// ----------------------------------------------------------------------------
// LionParticleRender::FindTexture (X360 0x822895D8)
// Resolve a texture-map hash to the acquired texture: walk the texture-name map for the
// matching entry index, then return that slot from the acquired-texture table.
// ----------------------------------------------------------------------------
renderengine::Texture* LionParticleRender::FindTexture(U32 auTextureMapHandle) const
{
    // Assert lines and locals: ARTIST 0x822895FC / 0x8228968C bake LionParticleRender.cpp:355 / :377;
    // DWARF LionParticleRender.cpp:361 lpTexture, :363 lpEntries, :365 texture_count, :367 uIndex.
    CGS_ASSERT_AT(auTextureMapHandle != 0, "aTextureMapHandle != NULL",
        CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 355);

    renderengine::Texture* lpTexture = 0;

    const BrnParticle::TextureNameMap::Entry* lpEntries = mTextureNameMap->GetEntries();
    const u32 texture_count = mTextureNameMap->GetEntryCount();

    for (u32 uIndex = 0; uIndex < texture_count; ++uIndex)
    {
        if (lpEntries[uIndex].muHashedLionTextureName == auTextureMapHandle)
        {
            lpTexture = gVecTextures[uIndex];
            break;
        }
    }

    CGS_ASSERT_AT(lpTexture != 0, "lpTexture != NULL",
        CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 377);
    return lpTexture;
}


// ----------------------------------------------------------------------------
// LionParticleRender::SetMaterial (X360 0x822896B8)
// Bind the texture, depth-stencil and blend render-states for a material on the current
// renderer. The texture is only re-bound on the D3D device when it changes.
// ----------------------------------------------------------------------------
void LionParticleRender::SetMaterial(const cParticleMaterial* apMaterial)
{
    if (apMaterial == 0)
    {
        CGS_ASSERT_AT(apMaterial, "apMaterial", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 384);
        return;
    }

    CGS_ASSERT_AT(mpCurrentRenderer != 0, "mpCurrentRenderer != NULL", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 392);
    BrnGraphics::LionBlendRenderer& lRenderer = *mpCurrentRenderer;                       // DWARF :393

    // DWARF :395 / :397 and the DWARF call list's shadow::Device::SetResource: ARTIST expands the header-inline binder at unit 0
    // (0x82289744..0x82289774: the shadow compare, D3DDevice_SetTexture with the 0x80000000 mask, then the two shadow stores).
    u32 lTextureHandle = apMaterial->mTextureHandle;
    renderengine::Texture* lpTexture = FindTexture(lTextureHandle);
    shadow::Device::SetResource(lpTexture, 0);

    // DWARF :421 .. :429: the depth-stencil state from the material's z-test / z-write flag bits (a set flag disables that
    // test), then the blend state the internal-material map holds for the material handle.
    const u32 lMaterialFlags = apMaterial->mFlags;
    u32 luDepthStateIndex = (lMaterialFlags & cParticleMaterial::eFLAG_Z_WRITE_ENABLE ? 0 : 1) +
                            (lMaterialFlags & cParticleMaterial::eFLAG_Z_TEST_ENABLE ? 0 : 2);
    lRenderer.SetState(gpDepthStencilStates[luDepthStateIndex]);

    s32 liBlendStateIndex = 0;
    if (giNumBlendStates > 0)
    {
        while (liBlendStateIndex < giNumBlendStates)
        {
            if (gBlendStateMap[liBlendStateIndex].muHash == apMaterial->mMaterialHandle)
                break;
            ++liBlendStateIndex;
        }
    }
    if (liBlendStateIndex != giNumBlendStates)
        lRenderer.SetState(gBlendStateMap[liBlendStateIndex].mpBlendState);
}

// ----------------------------------------------------------------------------
// LionParticleRender::TextureRegister (X360 0x82289398)
// Register a material's texture (+ optional normal map) with the renderer: ensure the
// material has an internal-material handle, then store the resolved texture / normal-map
// name hashes back into the material.
// ----------------------------------------------------------------------------
void LionParticleRender::TextureRegister(cParticleMaterial* apMaterial, char* apcTextureName)
{
    CGS_ASSERT_AT(apMaterial,
        "apMaterial", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 141 /* ARTIST 0x822893C8 */);
    CGS_ASSERT_AT(apMaterial->GetShaderType() == cParticleMaterial::eSHADER_LION,
        "apMaterial->GetShaderType() == cParticleMaterial::eSHADER_LION",
            CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 143 /* ARTIST 0x822893F0 */);

    CGS_ASSERT_AT(apMaterial->mUCoordOption != cParticleMaterial::eUVOPTION_FLIPPED,
        "apMaterial->mUCoordOption != cParticleMaterial::eUVOPTION_FLIPPED",
            CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 144 /* ARTIST 0x82289418 */);

    CGS_ASSERT_AT(apMaterial->mVCoordOption != cParticleMaterial::eUVOPTION_FLIPPED,
        "apMaterial->mVCoordOption != cParticleMaterial::eUVOPTION_FLIPPED",
            CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 145 /* ARTIST 0x82289440 */);


    const u32 luMaterialHash = HashMaterial(apMaterial);
    u32 luMaterialHandle = GetMaterialHandle(luMaterialHash);
    if (luMaterialHandle == 0)
        luMaterialHandle = CreateInternalMaterial(apMaterial);
    apMaterial->mMaterialHandle = luMaterialHandle;

    // Entry::HashString ignores `this` (the X360 body takes only the string in r3); the
    // committed design declares it as a non-static Entry member, so it is invoked through an
    // instance (matching the sibling BrnSimpleParticleArray usage).
    BrnParticle::TextureNameMap::Entry lHasher;
    const u32 luTextureHash = lHasher.HashString(apcTextureName);
    apMaterial->SetTextureMapHandle(luTextureHash);

    char* lpcNormalMapName = apMaterial->mpNormalMapName;
    if (lpcNormalMapName != 0)
    {
        const u32 luNormalHash = lHasher.HashString(lpcNormalMapName);
        apMaterial->SetNormalMapHandle(luNormalHash);
    }

}

// ----------------------------------------------------------------------------
// LionParticleRender::AcquireTexture (X360 0x82280B60)
// Append a resolved texture handle to the process-wide acquired-texture table.
// ----------------------------------------------------------------------------
void LionParticleRender::AcquireTexture(U32 uLionTextureNameHash,
                                        CgsResource::SafeResourceHandle<renderengine::Texture> lTexture)
{
    // DWARF :483 `CgsDev::StrStream lStrStream` with one `operator<<`: a streamed assert whose text ends in a newline
    // (ARTIST 0x82280B80..0x82280BF4, message at 0x82011418).
    CGS_ASSERT_STREAM_AT(giNumTextures < KI_LION_MAX_TEXTURES, "Too many textures\n", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 483);
    gVecTextures[giNumTextures] = lTexture;
    ++giNumTextures;
}

// ----------------------------------------------------------------------------
// LionParticleRender::Render (X360 0x82289050)
// Dispatch one particle group to the current renderer, selecting the draw shape from the
// emitter's descriptor render mode (0 sprites, 1 quads, 3/4 tilts; 2/other = nothing).
// Does nothing when the group is empty (auCount == 0).
// ----------------------------------------------------------------------------
void LionParticleRender::Render(EffectsVertexBufferIterator& arIterator,
                                RenderedParticle* apParticle,
                                const cMatrix* apMatrix,
                                U32 auCount,
                                U32 /*auFlags*/,
                                const cParticleEmitter* apEmitter,
                                const cLionFog* /*apFog*/,
                                const cTime& arTime)
{
    CGS_ASSERT_AT(mpCurrentRenderer != 0,
               "No renderer set up. RenderGroupBegin not called", CGS_ARTIST_UNITY_LIONPARTICLERENDER_CPP_FILE, 83);   // ARTIST 0x82289088

    if (auCount == 0)
        return;

    BrnGraphics::LionBlendRenderer* lpRenderer = mpCurrentRenderer;
    const cParticleDescriptor* lpDescriptor = apEmitter->GetDescriptor();

    switch (lpDescriptor->GetRenderMode())
    {
        case 0:  // sprites
            lpRenderer->RenderSprites(arIterator, apParticle, apMatrix, auCount, apEmitter, arTime);
            break;
        case 1:  // quads
            lpRenderer->RenderQuads(arIterator, apParticle, apMatrix, auCount, apEmitter, arTime);
            break;
        case 3:  // tilts
        case 4:
            lpRenderer->RenderTilts(arIterator, apParticle, apMatrix, auCount, apEmitter, arTime);
            break;
        default: // case 2 + everything else: no geometry for this shape
            break;
    }
}

// ----------------------------------------------------------------------------
// LionParticleRender::BeginRendering (X360 0x82289568)
// Start the bound renderer's immediate-mode batch with the stored view-projection matrix and
// the fog / alpha-test parameters, then reset the renderer to the default depth-stencil and
// blend states for the pass. The X360 build emits the begin call against mpRenderer's Im3dBlend
// sub-object and then two SetState calls against its immediate-mode renderer.
// ----------------------------------------------------------------------------
void LionParticleRender::BeginRendering(float32_t afNear, bool8_t abFogEnable,
                                        float32_t afFogNear, float32_t afFogFar,
                                        float32_t afD, float32_t afE, float32_t afF,
                                        renderengine::TextureState* apTextureState)
{
    mpRenderer->BeginRendering(mViewProjection, afNear, abFogEnable, afFogNear, afFogFar,
                               afD, afE, afF, apTextureState);
    mpRenderer->SetState(spBeginDepthStencilState);  // sub_82276DA8(mpRenderer+4, dword_83010F48)

    // sub_82276E48(mpRenderer+4, dword_83010F3C) -- the RASTERISER third, bound by this class
    // directly on the renderer's ImRendererBase rather than through LionBlendRenderer (which the
    // DWARF gives only the DepthStencilState and BlendState overloads). shadow::Device::SetState
    // is what that wrapper's body is, minus the mgpActiveRenderer assert.
    shadow::Device::SetState(spBeginRasterizerState);
}

// ----------------------------------------------------------------------------
// LionParticleRender::EndRendering (X360 0x82280958)
// End the bound renderer's immediate-mode batch and restore the always-on default depth-stencil
// state for the next pass. The function IS X360-attested -- it is called by cParticleRender::
// Dispatch (xref @0x82911E98). The asm:
//   r10 = mpRenderer       (lwz r10,0x160(r31))
//   sub_82276DA8(mpRenderer+4, dword_82FAB590)   ; depth-stencil setter <- gpDepthStencilStates[4]
//   LionBlendRenderer::EndRendering(mpRenderer)   (lwz r3,0x160(r31); bl ...)
// dword_82FAB590 is gpDepthStencilStates[4] -- the always-on default depth-stencil state built by
// Setup() and restored at batch end (NOT spBeginDepthStencilState / dword_83010F48, which is the
// per-pass begin state bound in BeginRendering). sub_82276DA8 is the depth-stencil setter, the
// same routine BeginRendering routes through; LionBlendRenderer::SetState is the header-inline forward onto
// mRenderer (the ImRendererBase at +4).
// ----------------------------------------------------------------------------
void LionParticleRender::EndRendering()
{
    mpRenderer->SetState(gpDepthStencilStates[4]);  // ImRendererBase::SetState(mpRenderer + 4, dword_82FAB590)
    mpRenderer->EndRendering();
}

// ----------------------------------------------------------------------------
// LionParticleRender::TextureUnRegister (declared by the interface; the X360 body for this
// class is a no-op stub -- the acquired-texture table is torn down wholesale elsewhere).
// ----------------------------------------------------------------------------
void LionParticleRender::TextureUnRegister(cParticleMaterial* /*apMaterial*/)
{
}

// ----------------------------------------------------------------------------
// LionParticleRender::Setup (X360 0x822809A0)
// Build the process-wide depth-stencil state set: four z-test/z-write combinations plus the
// always-on default. Each state is allocated from the configured heap and initialised from a
// positionally-filled DepthStencilState::Parameters block.
// ----------------------------------------------------------------------------
void LionParticleRender::Setup()
{
    using renderengine::DepthStencilState;

    // The four z-test / z-write combinations (DWARF :449 luZTest, :451 luZWrite; params :454, resourceDescriptor :461, resource
    // :462 at the innermost depth). SetMaterial indexes the result with the material's two disable bits: slot = 2 * (test
    // off) + (write off), so luZTest / luZWrite == 0 is the enabled half. SetDepthFunction(LESSEQUAL) is the 3 the constructor
    // also stores (ARTIST 0x82280A44 `stw r24, 0x50(r1)`, r24 == 3).
    for (u32 luZTest = 0; luZTest < 2; ++luZTest)
    {
        for (u32 luZWrite = 0; luZWrite < 2; ++luZWrite)
        {
            DepthStencilState::Parameters params;
            params.SetDepthEnable(luZTest == 0);
            params.SetDepthWriteEnable(luZWrite == 0);
            params.SetDepthFunction(static_cast<DepthStencilState::Function>(D3DCMP_LESSEQUAL));

            const rw::ResourceDescriptor resourceDescriptor = DepthStencilState::GetResourceDescriptor(params);
            rw::Resource resource(mpHeapMalloc->Malloc(resourceDescriptor.m_baseResourceDescriptors[0].m_size,
                                                       resourceDescriptor.m_baseResourceDescriptors[0].m_alignment));
            gpDepthStencilStates[luZTest * 2 + luZWrite] = DepthStencilState::Initialize(resource, params);
        }
    }

    // The always-on default state (DWARF :469 / :472 / :473): the constructor's own depth test + write enable.
    DepthStencilState::Parameters params;

    const rw::ResourceDescriptor resourceDescriptor = DepthStencilState::GetResourceDescriptor(params);
    rw::Resource resource(mpHeapMalloc->Malloc(resourceDescriptor.m_baseResourceDescriptors[0].m_size,
                                               resourceDescriptor.m_baseResourceDescriptors[0].m_alignment));
    gpDepthStencilStates[4] = DepthStencilState::Initialize(resource, params);
}

// =================================================================================================
// Landed 2026-09-05 by the boost-exhaust wave: the frame's camera publish and the cVector draw
// adapter. Both sit between ParticleModule::BuildLionVertexBuffers and cParticleRender.
// =================================================================================================

// ------------------------------------------------------------------------------------------------
// LionParticleRender::SetCameraData  @ 0x82281068  (76 instructions)
//
// Publish the frame's camera to the Lion renderer. Its ONLY caller is
// ParticleModule::BuildLionVertexBuffers @0x8228AC20 (`bl` @0x8228B1B8 with r3 == module + 21104
// == &mLionRenderer), once per frame, immediately before cLionFX::Render.
//
// It is the FIVE-argument sibling of BrnGraphics::LionBlendRenderer::SetCameraData @0x822824F8 --
// same two halves, plus a fourth matrix:
//
//   1. mCameraTransform (this+0x20) is built SCALAR, three floats per row, with the fourth lane
//      FORCED: 0.0 on the three basis rows (flt_82001CC0, read out of the image as 00000000) and
//      1.0 on the translation row (flt_82001C98 == 3F800000). Twelve `lfs` from arBackMat and
//      sixteen `stfs` into +0x20..+0x5C. ⚠ The w lanes are NOT copied from arBackMat -- the
//      console overwrites them, which is the whole reason this scalar path exists beside the
//      vector copies below. cParticleRender::Render then reads its za row as the camera DIRECTION
//      and its wa row as the camera POSITION.
//   2. mBackMat / mViewMat / mViewProjection / mPackedFrustumLrtb are copied WHOLE -- four
//      lvx128/stvx128 pairs each into +0x60 / +0xA0 / +0xE0 / +0x120, w lanes included, verbatim.
//
// ⭐ THE FOURTH MATRIX IS THE ONE THAT MATTERS FOR CULLING and it is not a camera matrix at all:
// BuildLionVertexBuffers transposes CgsGraphics::Camera::GetFrustum's planes 2..5 (left / right /
// top / bottom) into SoA rows -- (Lx,Rx,Tx,Bx), (Ly,Ry,Ty,By), (Lz,Rz,Tz,Bz), (Ld,Rd,Td,Bd) --
// with six vperm and three vsldoi, and hands the result here. cParticleRender::Render tests all
// four planes in one pass against it. Copying it as if it were a transform would still compile
// and would cull the whole world.
// ------------------------------------------------------------------------------------------------
void LionParticleRender::SetCameraData(const rw::math::vpu::Matrix44Affine& lCameraTransform,
                                       const rw::math::vpu::Matrix44Affine& lView,
                                       const rw::math::vpu::Matrix44& lViewProj,
                                       const rw::math::vpu::Matrix44& lPackedFrustumLrtb)
{
    // --- half 1: the Lion cMatrix built through DWARF's four-float axis setters (DWARF calls: cMatrix::SetAxisX / Y / Z / W,
    // each argument a VecFloatRef lane converted to float). The fourth lane is FORCED: 0.0 on the three basis rows
    // (0x82001CC0) and 1.0 on the translation row (0x82001C98), as ARTIST's `lfs f0, 0x1cc0(r11)` / `0x1c98(r11)` show.
    mCameraTransform.SetAxisX(lCameraTransform.xAxis.X(), lCameraTransform.xAxis.Y(), lCameraTransform.xAxis.Z(), 0.0f);
    mCameraTransform.SetAxisY(lCameraTransform.yAxis.X(), lCameraTransform.yAxis.Y(), lCameraTransform.yAxis.Z(), 0.0f);
    mCameraTransform.SetAxisZ(lCameraTransform.zAxis.X(), lCameraTransform.zAxis.Y(), lCameraTransform.zAxis.Z(), 0.0f);
    mCameraTransform.SetAxisW(lCameraTransform.wAxis.X(), lCameraTransform.wAxis.Y(), lCameraTransform.wAxis.Z(), 1.0f);

    // --- half 2: the four verbatim 64-byte copies (asm words 41-76) ---------------------------
    mBackMat           = lCameraTransform;
    mViewMat           = lView;
    mViewProjection    = lViewProj;
    mPackedFrustumLrtb = lPackedFrustumLrtb;
}

// ------------------------------------------------------------------------------------------------
// LionParticleRender::Render(..., const cVector*, ...)  @ sub_82289158  (143 instructions)
//   DWARF ParticleRender.h:8 / :170 declares it on iParticleRender AND on LionParticleRender; the
//   idb leaves it unnamed, which is why two waves recorded it as "the VECTOR-bucket draw".
//
// ⭐ IT IS AN ADAPTER, NOT A SECOND DRAW PATH. It expands the run's per-particle cVector POSITIONS
// into a stack array of full cMatrix -- identity rotation, the vector as the translation row --
// and tail-calls the cMatrix overload (`bl BrnParticle__LionParticleRender__Render` @0x8228938C,
// with the ninth argument re-pushed from its own frame at 0x82289380). So a vector bucket draws
// through exactly the same RenderSprites / RenderQuads / RenderTilts as a matrix bucket; the only
// difference is that its particles carry no orientation.
//
// Every lane is written explicitly, in the console's own order (the loop is unrolled x4 with a
// remainder loop; re-rolled here per the project's de-optimisation rule):
//     {  1, 0, 0, 0 }
//     {  0, 1, 0, 0 }
//     {  0, 0, 1, 0 }
//     { v.x, v.y, v.z, 1 }
// The two constants are flt_82001C98 (1.0) and flt_82001CC0 (0.0), read out of the image.
//
// ⚠ THE ARRAY IS 32 MATRICES ON THE STACK (2048 bytes at sp+0x60, frame 0x880) -- the same
// KU_SIMULATION_RUN cParticleRender::EmitterRender streams with, which is what bounds auCount.
// ------------------------------------------------------------------------------------------------
void LionParticleRender::Render(EffectsVertexBufferIterator& arIterator,
                                RenderedParticle* apParticle,
                                const cVector* apVectors,
                                U32 auCount,
                                U32 auFirstIndex,
                                const cParticleEmitter* apEmitter,
                                const cLionFog* apFog,
                                const cTime& arTime)
{
    cMatrix laMatrices[KU_VECTOR_DRAW_RUN];


    for (U32 luIndex = 0; luIndex < auCount; ++luIndex)
    {
        cMatrix& lrMatrix = laMatrices[luIndex];
        lrMatrix.xa.x = 1.0f; lrMatrix.xa.y = 0.0f; lrMatrix.xa.z = 0.0f; lrMatrix.xa.w = 0.0f;
        lrMatrix.ya.x = 0.0f; lrMatrix.ya.y = 1.0f; lrMatrix.ya.z = 0.0f; lrMatrix.ya.w = 0.0f;
        lrMatrix.za.x = 0.0f; lrMatrix.za.y = 0.0f; lrMatrix.za.z = 1.0f; lrMatrix.za.w = 0.0f;
        lrMatrix.wa.x = apVectors[luIndex].x;
        lrMatrix.wa.y = apVectors[luIndex].y;
        lrMatrix.wa.z = apVectors[luIndex].z;
        lrMatrix.wa.w = 1.0f;
    }

    Render(arIterator, apParticle, laMatrices, auCount, auFirstIndex, apEmitter, apFog, arTime);
}

}  // namespace BrnParticle
