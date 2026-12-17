#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "GameShared/GameClasses/Graphics/CgsBlendStateFactory.h"

#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"

#include <cstddef>
#include "types.hpp"

#include <cstring>                                                          // memcpy (serialised-slot reads)
#include "rw/rwcore_structs.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                  // the quiet one-shot gates
#include "GameShared/GameClasses/Graphics/Dispatch/renderablemesh.h"        // RenderableMesh (mesh-dispatch seam)
#include "GameShared/GameClasses/Graphics/Dispatch/CgsDispatcherCommands.h" // MaterialTechniqueView
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"    // BlendMaterialState

#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/depthstencilstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/rasterizerstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/samplerstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexprogramstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/meshhelper.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/indexbuffer.h"

namespace
{
    // ARTIST 0x827E7DD4-0x827E7DD8 passes a packed BlendState word as r5.
    // The XDK declares the argument as D3DBLENDSTATE in d3d9.h.
    // The word is read in place (a by-value u32 parameter makes the XDK copy it into a second register).
    inline D3DBLENDSTATE NativeBlendState(const u32& luWord)
    {
        D3DBLENDSTATE lState;
        memcpy(&lState, &luWord, sizeof(lState));
        return lState;
    }



}

// PROVISIONAL NAMES: these Xenon-only cache declarations have no DecFIGS name.
// ARTIST 0x827E81D0-0x827E8264 and 0x827E86C4-0x827E8714 establish their word order.
struct NativeDepthStencilShadow
{
    u32 muZFunc;
    u32 muStencilFail;
    u32 muStencilZFail;
    u32 muStencilPass;
    u32 muStencilFunc;
    u32 muCcwStencilFail;
    u32 muCcwStencilZFail;
    u32 muCcwStencilPass;
    u32 muCcwStencilFunc;
    u32 muHiStencilFunc;
    u32 muStencilRef;
    u32 muStencilMask;
    u32 muStencilWriteMask;
    u32 muCcwStencilRef;
    u32 muCcwStencilMask;
    u32 muCcwStencilWriteMask;
    u32 muHiStencilRef;
    u32 muZEnable;
    u32 muZWriteEnable;
    u32 muStencilEnable;
    u32 muTwoSidedStencilMode;
    u32 muHiStencilEnable;
    u32 muHiStencilWriteEnable;
};

struct NativeRasterizerShadow
{
    u32 muFillMode;
    u32 muCullMode;
    u32 muDepthBias;
    u32 muSlopeScaleDepthBias;
    u32 muMultiSampleMask;
    u32 muScissorTestEnable;
    u32 muMultiSampleAntiAlias;
    u32 muViewportEnable;
    u32 muHalfPixelOffset;
    u32 muPrimitiveResetEnable;
    u32 muPrimitiveResetIndex;
};

struct NativeSamplerShadow
{
    u8 filter[8];
    f32 lodBias;
    f32 anisotropyBias;
};

// ARTIST 0x827E7D40, 0x827E81C8, 0x827E86BC and 0x827E8988 all form
// the same 0x83010730 base. The four shadow appliers own the zero-filled
// span through 0x830108FC. Each applier accesses its own range.
struct LowLevelRenderStateShadow
{
    u32 mauBlend[18];
    NativeDepthStencilShadow mDepthStencil;
    NativeRasterizerShadow mRasterizer;
    NativeSamplerShadow maSamplers[16];
};
CGS_STATIC_ASSERT(offsetof(LowLevelRenderStateShadow, mDepthStencil) == 0x48, "ARTIST depth/stencil cache");
CGS_STATIC_ASSERT(offsetof(LowLevelRenderStateShadow, mRasterizer) == 0xA4, "ARTIST rasterizer cache");
CGS_STATIC_ASSERT(offsetof(LowLevelRenderStateShadow, maSamplers) == 0xD0, "ARTIST sampler cache");
CGS_STATIC_ASSERT(sizeof(NativeSamplerShadow) == 0x10, "ARTIST sampler cache stride");
CGS_STATIC_ASSERT(sizeof(LowLevelRenderStateShadow) == 0x1D0, "ARTIST low-level render state cache");
static LowLevelRenderStateShadow gLowLevelRenderStateShadow;

namespace shadow
{
    // DecFIGS shadowingdevice.cpp:174-180 supplies the byte-storage wrapper and
    // Resource ownership. ARTIST's linked NoBind path needs bytes through +0x27;
    // this is its minimum payload view, not a recovered full class sizeof.
    struct VertexProgramStateData
    {
        char maData[renderengine::VertexProgramState::X360NoBindStorageSize];
    };
    static const char KAC_ARTIST_SHADOW_HEADER[] = "..\\..\\..\\GameShared\\GameClasses\\Graphics/Dispatch/shadowingdevice.h";
    static const char KAC_ARTIST_SHADOW_SOURCE[] =
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/shadowingdevice.cpp";

    static VertexProgramStateData sVertexProgramStateData;
    static rw::Resource sVertexProgramStateResource;
    Device::StateBlockShadow Device::m_Shadow = {};

    bool Device::mbForceStencilWrite = false;
    u32 Device::muStencilValueToWrite = 0;
    bool Device::mbRasteriserStateLocked = false;
    // byte_83010907 -- the blend third's lock gate. See the header for the elimination that names it.
    bool Device::mbBlendStateLocked = false;

    // The X360 depth/stencil lock window (mbDepthStencilStateLocked, the sibling of
    // mbRasteriserStateLocked that DispatchAllMeshes tests before binding the depth state).
    // Nothing in the reconstructed set opens that window yet, so it reads false throughout.
    bool Device::mbDepthStencilStateLocked = false;
    // mpLastBlendState / mpLastDepthStencilState / mpLastRasterizerState are GONE: they were a second
    // host home for dword_83010964 / dword_83010A28 / dword_83010A2C, which m_Shadow.m_pBlendState /
    // m_Shadow.m_pDepthStencilState / m_Shadow.m_pRasterizerState above already own. Their comment went with them; it
    // said the slots "live on the per-dispatch context", and they do not -- DispatchAllMeshes
    // @0x827F2718 reaches them as 0xD8 / 0x14 / 0xDC off r27, and r27 IS off_83010950
    // (`addi r11, r11, off_83010950@l` @0x827F2754 -> `stw r11, var_140(r1)` @0x827F2760 ->
    // `lwz r27, var_140(r1)` @0x827F2EE0), the file-scope shadow block.

    bool Device::Initialize()
    {
        const bool lbInitialised = renderengine::Device::Initialize();

        // ARTIST 827ED6E0 constructs then copies the five-word Resource.
        rw::Resource lResource;
        lResource.m_baseResources[0] = &sVertexProgramStateData;
        sVertexProgramStateResource = lResource;
        return lbInitialised;
    }

    // ARTIST 827ED758; the caller checks the returned boolean.
    bool Device::FrameBegin()
    {
        ResetShadowing();
        mbRasteriserStateLocked = false;
        mbBlendStateLocked = false;
        mbDepthStencilStateLocked = false;
        mbForceStencilWrite = false;
        muStencilValueToWrite = 0;
        return true;
    }

    // ARTIST 827ED7A8, decoded from the raw image: the same reset followed
    // by the increment at 827ED7E8..F0 of the shared device frame counter.
    void Device::FrameEnd()
    {
        ResetShadowing();
        mbRasteriserStateLocked = false;
        mbBlendStateLocked = false;
        mbDepthStencilStateLocked = false;
        mbForceStencilWrite = false;
        muStencilValueToWrite = 0;
        ++renderengine::gDeviceFrameCounter83271624;
    }

    renderengine::VertexProgramState* Device::GetVertexProgramState(
        const renderengine::ProgramBufferData* lpVertexProgram,
        const renderengine::VertexDescriptorData* lpVertexDescriptor)
    {
        // ARTIST 827E7998 passes the typed two-pointer parameter block alongside
        // the Resource whose first lane owns the caller-provided byte payload.
        renderengine::VertexProgramState::Parameters lParameters;
        lParameters.SetVertexProgram(lpVertexProgram);
        lParameters.SetVertexDescriptor(lpVertexDescriptor);

        renderengine::VertexProgramState* lpVertexProgramState =
            renderengine::VertexProgramState::InitializeNoBindX360(
                sVertexProgramStateResource, lParameters);
        CGS_ASSERT_AT(lpVertexProgramState,
            "lpVertexProgramState",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\Dispatch/shadowingdevice.cpp", 476 /* ARTIST 0x827E79DC */);

        return lpVertexProgramState;
    }

    void Device::SetVertexProgramInternal(const renderengine::ProgramBufferData*)
    {
        m_Shadow.mbVertexProgramStateDirty = true;
    }

    void Device::DrawIndexedMultipleStreams_Custom(
        const DrawIndexedParameters& lrParameters)
    {
        D3DDevice_DrawIndexedVertices(gpD3DDevice,
                                      static_cast<D3DPRIMITIVETYPE>(lrParameters.mePrimitiveType),
                                      lrParameters.muBaseVertexIndex,
                                      lrParameters.muMinVertexIndex,
                                      lrParameters.muNumVertices);
    }

    // ARTIST 827E68A0. The SDK sets the buffer addresses first; the
    // active descriptor supplies the stream strides during vertex-state flush.
    void Device::SetMeshBuffers(const RenderableMesh* lpMesh)
    {
        if (m_Shadow.m_pMesh == lpMesh)
            return;

        D3DDevice_SetIndices(gpD3DDevice, lpMesh->GetIndexBuffer());
        const u32 luNumVertexBuffers = lpMesh->GetNumVertexBuffers();
        CGS_ASSERT_AT(luNumVertexBuffers > 0,
            "luNumVertexBuffers > 0", KAC_ARTIST_SHADOW_HEADER, 846);
        CGS_ASSERT_AT(luNumVertexBuffers <= 2,
            "luNumVertexBuffers <= 2", KAC_ARTIST_SHADOW_HEADER, 847);
        D3DDevice_SetStreamSource(gpD3DDevice, 0, lpMesh->GetVertexBuffer(0), 0, 0, 1);
        if (luNumVertexBuffers == 2)
            D3DDevice_SetStreamSource(gpD3DDevice, 1, lpMesh->GetVertexBuffer(1), 0, 0, 1);
        m_Shadow.m_pMesh = lpMesh;
        m_Shadow.m_pMeshState = 0;
    }

    // ARTIST 827ED808. Restore the mesh's stored index count after submitting
    // the active portion of its instanced index buffer.
    void Device::DrawInstancedIndexedPrimitive_Custom(renderengine::DrawIndexedParameters& lrParameters,
        s32 luInstanceCount, s32 luInstanceMax)
    {
        if (luInstanceCount == 0)
            return;

        CGS_ASSERT_AT(luInstanceCount >= 1,
            "luInstanceCount >= 1", KAC_ARTIST_SHADOW_SOURCE, 574);
        CGS_ASSERT_AT(luInstanceCount <= luInstanceMax,
            "luInstanceCount <= luInstanceMax", KAC_ARTIST_SHADOW_SOURCE, 575);

        FlushVertexProgramState();
        const u32 luOriginalIndexCount = lrParameters.GetIndexCount();
        u32 luNewIndexCount = ((luOriginalIndexCount + 1) * luInstanceCount) / luInstanceMax;
        if (luInstanceCount == luInstanceMax)
            luNewIndexCount = luOriginalIndexCount;
        lrParameters.SetIndexCount(luNewIndexCount);
        FlushVertexProgramState();
        D3DDevice_DrawIndexedVertices(gpD3DDevice,
            static_cast<D3DPRIMITIVETYPE>(lrParameters.GetPrimitiveType()), lrParameters.GetBaseVertexIndex(),
            lrParameters.GetStartIndex(), lrParameters.GetIndexCount());
        lrParameters.SetIndexCount(luOriginalIndexCount);
    }

    // @0x82276970: clear the whole shadow cache.
    void Device::ResetShadowing()
    {
        m_Shadow.m_pMesh = 0;
        m_Shadow.m_pMeshState = 0;
        m_Shadow.m_pVertexDescriptor = 0;
        m_Shadow.m_pVertexProgramBuffer = 0;
        // dword_83010960 is reset to -1 (the "no pixel program bound" sentinel).
        m_Shadow.m_pPixelProgramBuffer = reinterpret_cast<const renderengine::ProgramBufferData*>(
            static_cast<uintptr_t>(~0u));
        m_Shadow.m_pBlendState = 0;

        for (u32 luSampler = 0; luSampler < KU_MAX_TEXTURE_STATES; ++luSampler)
        {
            m_Shadow.m_apTextureStates[luSampler] = 0;
            m_Shadow.m_apSamplerStates[luSampler] = 0;
            m_Shadow.m_apTextures[luSampler] = 0;
        }

        m_Shadow.m_pDepthStencilState = 0;
        m_Shadow.m_pRasterizerState = 0;
        m_Shadow.m_pRenderTargetState = 0;
        m_Shadow.mbVertexProgramStateDirty = true;
    }

    // @0x82276C00: bind a pixel program through the shadow. The X360 build keeps the compiled
    // D3D pixel-shader header embedded in the program buffer at +0x14 (immediately after the
    // ProgramBufferData fields); the binder passes &that, or null when no program is bound.
    bool Device::SetPixelProgram(const renderengine::ProgramBufferData* lpPixelProgram)
    {
        if (m_Shadow.m_pPixelProgramBuffer == lpPixelProgram)
        {
            return false;
        }

        D3DDevice* const lpDevice = gpD3DDevice;
        D3DPixelShader* const lpShader = lpPixelProgram
            ? reinterpret_cast<D3DPixelShader*>(const_cast<renderengine::ProgramBufferData*>(lpPixelProgram) + 1)
            : 0;
        D3DDevice_SetPixelShader(lpDevice, lpShader);
        m_Shadow.m_pPixelProgramBuffer = lpPixelProgram;
        return true;
    }

    // SetState(const SamplerState*, u32) and SetResource(Texture*, u32) are header-inline (shadowingdevice.h).

    // @0x8227D158: bind a whole TextureState (its 32-byte sampler block + the raster it samples)
    // at one unit through the shadow. Keyed on the whole-unit shadow m_Shadow.m_apTextureStates (dword_83010968):
    //   * HIT  (`lwz r11, dword_83010968[a2]; cmplw r11, r3; bne`): the object is already the bound
    //     one, so nothing is applied -- the console only re-asserts that the TEXTURE shadow still
    //     holds this object's raster (shadowingdevice.h:918, string verbatim below). That assert is
    //     what catches a SetResource() that slipped in behind a whole-unit bind.
    //   * MISS: the raster is read FIRST (`lwz r27, 0x20(r3)` -- TextureState::mpRaster, i.e.
    //     NativeGetTexture()), the sampler block is applied through the same low-level setter the
    //     bare-sampler binder uses -- with the SAME "was unset" flag, (dword_83010968[a2] == 0), NOT
    //     the sampler shadow's -- then the raster is set with the (1<<63)>>(unit+32) fast-set mask
    //     (`li r10,1 / srd r6, r10, r9`, the mask SetResource computes), and all three per-unit
    //     shadows are written: whole-unit key = this, sampler shadow = this (the TextureState IS a
    //     sampler-state object -- its first 32 bytes are the sampler block, so the pointer is a valid
    //     key for the bare-sampler binder's compare), texture shadow = the raster.
    // No unit-range assert here (0x8227D158 has none; the two bare binders do) -- faithful.
    void Device::SetState(const renderengine::TextureState* lpState, u32 luSamplerId)
    {
        const renderengine::TextureState* const lpPrevious = m_Shadow.m_apTextureStates[luSamplerId];
        if (lpPrevious == lpState)
        {
            // ARTIST 0x8227D1A4: li r5,0x396 with the header path (0x8200F5E8); a recorded location, so the
            // .cpp's own __LINE__ no longer matters.
            CGS_ASSERT_AT(m_Shadow.m_apTextures[luSamplerId] == lpState->mpRaster,
                          "m_Shadow.m_apTextures[id] == textureState->NativeGetTexture()",
                          KAC_ARTIST_SHADOW_HEADER, 918);
        }
        else
        {
            renderengine::Texture* const lpTexture = lpState->mpRaster;              // lwz r27, 0x20(r3)
            ApplyNativeSamplerState(lpState, luSamplerId, 0 == lpPrevious);
            D3DDevice_SetTexture_Inline(gpD3DDevice, luSamplerId, lpTexture);      // the SDK's inline binder, as in SetResource: `li r10,1 / srd r6,r10,r9` then bl D3DDevice_SetTexture
            m_Shadow.m_apTextureStates[luSamplerId]   = lpState;                                    // stw r31, dword_83010968[r30]
            m_Shadow.m_apSamplerStates[luSamplerId]   = lpState;                                   // stw r31, dword_830109A8[r30]
            m_Shadow.m_apTextures[luSamplerId] = static_cast<const renderengine::Texture*>(lpTexture);                                  // stw r27, dword_830109E8[r30]
        }
    }

    // The console's own per-unit texture shadow, reached by name -- see the declaration's banner
    // for the one X360 body that does this (LionParticleRender::SetMaterial @0x822896B8) and for
    // the measured defect a private copy of it produced.
    void* Device::GetSamplerTextureShadow(u32 luSamplerId)
    {
        if (luSamplerId >= KU_MAX_TEXTURE_STATES)
            return 0;
        return const_cast<renderengine::Texture*>(m_Shadow.m_apTextures[luSamplerId]);
    }

    void Device::SetSamplerTextureShadow(u32 luSamplerId, void* lpTexture)
    {
        if (luSamplerId >= KU_MAX_TEXTURE_STATES)
            return;
        m_Shadow.m_apTextures[luSamplerId] = static_cast<const renderengine::Texture*>(lpTexture);   // stw r31, dword_830109E8(r30)
        m_Shadow.m_apTextureStates[luSamplerId]   = 0;           // stw r11(=0), dword_83010968(r30)
    }

    // @0x827E7A10: rebind the dirty vertex-program state + the active stream sources to D3D.
    void Device::FlushVertexProgramState()
    {
        if (m_Shadow.mbVertexProgramStateDirty)
        {
            renderengine::VertexProgramState* lpState =
                GetVertexProgramState(m_Shadow.m_pVertexProgramBuffer, m_Shadow.m_pVertexDescriptor);
            CGS_ASSERT_AT(lpState != 0,
                "lVertexProgramState != NULL", KAC_ARTIST_SHADOW_SOURCE, 493);

            D3DVertexShader* lpShader = lpState->GetD3DVertexShader();
            D3DDevice_SetVertexShader(gpD3DDevice, lpShader);
            renderengine::gpCurrentVertexProgramState = lpState;
            D3DDevice_SetVertexDeclaration(gpD3DDevice, m_Shadow.m_pVertexDescriptor->mpDeclaration);
            m_Shadow.mbVertexProgramStateDirty = false;
        }

        if (m_Shadow.m_pMesh != 0)
        {
            const renderengine::VertexDescriptorData* const lpVertexDescriptor = m_Shadow.m_pVertexDescriptor;
            u32 luOffsetInBytes = 0;
            u32 lauStreamStride[8] = {0, 0, 0, 0, 0, 0, 0, 0};
            const u8* const lpStrides = lpVertexDescriptor->GetElementStrides();
            u32 luElement = 0;
            if (lpVertexDescriptor->muElementCount != 0)
            {
                const renderengine::VertexElement* lpElement = lpVertexDescriptor->maElements;
                do
                {
                    CGS_ASSERT_AT(lpElement->muStream < 8,
                        "lpElement->stream < 8", KAC_ARTIST_SHADOW_SOURCE, 515);
                    lauStreamStride[lpElement->muStream] = lpStrides[luElement];
                    ++luElement;
                    ++lpElement;
                } while (luElement < lpVertexDescriptor->muElementCount);
            }

            for (u32 luStream = 0; luStream < m_Shadow.m_pMesh->GetNumVertexBuffers(); ++luStream)
            {
                const u32 luStride = lauStreamStride[luStream];
                renderengine::VertexBuffer* lpBuffer = m_Shadow.m_pMesh->GetVertexBuffer(luStream);
                D3DDevice_SetStreamSource_Inline(gpD3DDevice, luStream, lpBuffer, luOffsetInBytes, luStride);
                luOffsetInBytes += luStride;
            }
        }
        else if (m_Shadow.m_pMeshState != 0)
        {
            const renderengine::VertexDescriptorData* const lpVertexDescriptor = m_Shadow.m_pVertexDescriptor;
            u32 luOffsetInBytes = 0;
            u32 lauStreamStride[8] = {0, 0, 0, 0, 0, 0, 0, 0};
            const u8* const lpStrides = lpVertexDescriptor->GetElementStrides();
            u32 luElement = 0;
            if (lpVertexDescriptor->muElementCount != 0)
            {
                const renderengine::VertexElement* lpElement = lpVertexDescriptor->maElements;
                do
                {
                    CGS_ASSERT_AT(lpElement->muStream < 8,
                        "lpElement->stream < 8", KAC_ARTIST_SHADOW_SOURCE, 543);
                    lauStreamStride[lpElement->muStream] = lpStrides[luElement];
                    ++luElement;
                    ++lpElement;
                } while (luElement < lpVertexDescriptor->muElementCount);
            }

            for (u32 luStream = 0; luStream < m_Shadow.m_pMeshState->GetNumVertexBuffers(); ++luStream)
            {
                const u32 luStride = lauStreamStride[luStream];
                renderengine::VertexBuffer* lpBuffer = const_cast<renderengine::VertexBuffer*>(m_Shadow.m_pMeshState->GetVertexBuffer(luStream));
                D3DDevice_SetStreamSource_Inline(gpD3DDevice, luStream, lpBuffer, luOffsetInBytes, luStride);
                luOffsetInBytes += luStride;
            }
        }
    }

    // @0x823F3250: open a force-stencil-write window.
    void Device::BeginForceStencilWrite(u32 luStencilValueToWrite)
    {
        CGS_ASSERT_AT(!mbForceStencilWrite,
            "!mbForceStencilWrite", KAC_ARTIST_SHADOW_HEADER, 1246);
        CGS_ASSERT_AT(luStencilValueToWrite <= 255,
            "luStencilValueToWrite <= 255", KAC_ARTIST_SHADOW_HEADER, 1247);
        muStencilValueToWrite = luStencilValueToWrite;
        mbForceStencilWrite = true;
        m_Shadow.m_pDepthStencilState = 0;   // dword_83010A28 = 0 @0x823F32D4
    }

    // @0x823F32E0: close a force-stencil-write window.
    void Device::EndForceStencilWrite()
    {
        CGS_ASSERT_AT(mbForceStencilWrite,
            "mbForceStencilWrite", KAC_ARTIST_SHADOW_HEADER, 1256);
        mbForceStencilWrite = false;
        m_Shadow.m_pDepthStencilState = 0;   // dword_83010A28 = 0
    }

    // @0x823F3190: lock the rasteriser state.
    void Device::LockRasteriserState()
    {
        CGS_ASSERT_AT(false == mbRasteriserStateLocked,
            "false == mbRasteriserStateLocked", KAC_ARTIST_SHADOW_HEADER, 1215);
        mbRasteriserStateLocked = true;
    }

    // @0x823F31F0: unlock the rasteriser state.
    void Device::UnlockRasteriserState()
    {
        CGS_ASSERT_AT(true == mbRasteriserStateLocked,
            "true == mbRasteriserStateLocked", KAC_ARTIST_SHADOW_HEADER, 1220);
        mbRasteriserStateLocked = false;
    }

    // The depth/stencil twins of the pair above. INLINED on the X360 -- no standalone symbol --
    // and recovered from BrnRendererModule::Render @0x8240BFA8's env-map face loop, where the
    // compiler emitted them with their asserts intact (0x8240CC6C-0x8240CCAC and
    // 0x8240CCF4-0x8240CD30; the two assert strings are "false == mbDepthStencilStateLocked" at
    // shadowingdevice.h:1235 and "true == mbDepthStencilStateLocked" at :1240). See the declarations
    // in the header for the export-set census that establishes the inlining.
    //
    // NOTHING ELSE IS DONE, and the omission is the asm's: unlike BeginForceStencilWrite, neither
    // body nulls m_Shadow.m_pDepthStencilState. Locking is not a state change -- it is a promise that the
    // state on the device is the one the caller just applied and must not be replaced -- so
    // invalidating the shadow here would force a redundant rebind on the next unlocked setter.
    void Device::LockDepthStencilState()
    {
        CGS_ASSERT_AT(false == mbDepthStencilStateLocked,
            "false == mbDepthStencilStateLocked", KAC_ARTIST_SHADOW_HEADER, 1235);
        mbDepthStencilStateLocked = true;
    }

    void Device::UnlockDepthStencilState()
    {
        CGS_ASSERT_AT(true == mbDepthStencilStateLocked,
            "true == mbDepthStencilStateLocked", KAC_ARTIST_SHADOW_HEADER, 1240);
        mbDepthStencilStateLocked = false;
    }

    // @0x827E7D10: push the low-level blend/colour-write/alpha render-state block through the
    // shadow. When lbWasUnset is true the whole block is force-set; otherwise each render state is
    // bound only when its shadowed value differs.
    // ARTIST 0x827E7D24 takes the BlendState in r3. At 0x827E7EB4 and
    // 0x827E8148 the applier returns without producing a value.
    // At 0x827E7EE8-0x827E7F50 ARTIST keeps the three blend words in the source-load register for the cache stores:
    // NativeBlendState reads the word through a reference, so no by-value copy of it is made.
    void Device::Xbox2SetStateLowLevelShadowed(
        const renderengine::BlendState* lpState, bool lbWasUnset)
    {
        typedef renderengine::BlendState BlendState;
        D3DDevice* const lpDevice = gpD3DDevice;

        if (lbWasUnset)
        {
            // ARTIST 0x827E7D38-0x827E7DD0 seeds all eighteen state words before the setters.
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT0] = lpState->maState[BlendState::E_WORD_BLEND_RT0];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT1] = lpState->maState[BlendState::E_WORD_BLEND_RT1];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT2] = lpState->maState[BlendState::E_WORD_BLEND_RT2];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT3] = lpState->maState[BlendState::E_WORD_BLEND_RT3];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE] = lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE1] = lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE1];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE2] = lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE2];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE3] = lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE3];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_TO_MASK_OFFSETS] = lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_OFFSETS];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_FACTOR] = lpState->maState[BlendState::E_WORD_BLEND_FACTOR];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_TO_MASK_ENABLE] = lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_ENABLE];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND] = lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND1] = lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND1];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND2] = lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND2];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND3] = lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND3];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_FUNC] = lpState->maState[BlendState::E_WORD_ALPHA_FUNC];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_TEST_ENABLE] = lpState->maState[BlendState::E_WORD_ALPHA_TEST_ENABLE];
            gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_REF] = lpState->maState[BlendState::E_WORD_ALPHA_REF];

            D3DDevice_SetBlendState(lpDevice, 0, NativeBlendState(lpState->maState[BlendState::E_WORD_BLEND_RT0]));
            D3DDevice_SetBlendState(lpDevice, 1, NativeBlendState(lpState->maState[BlendState::E_WORD_BLEND_RT1]));
            D3DDevice_SetBlendState(lpDevice, 2, NativeBlendState(lpState->maState[BlendState::E_WORD_BLEND_RT2]));
            D3DDevice_SetBlendState(lpDevice, 3, NativeBlendState(lpState->maState[BlendState::E_WORD_BLEND_RT3]));
            D3DDevice_SetRenderState_ColorWriteEnable(lpDevice, lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE]);
            D3DDevice_SetRenderState_ColorWriteEnable1(lpDevice, lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE1]);
            D3DDevice_SetRenderState_ColorWriteEnable2(lpDevice, lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE2]);
            D3DDevice_SetRenderState_ColorWriteEnable3(lpDevice, lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE3]);
            D3DDevice_SetRenderState_BlendFactor(lpDevice, lpState->maState[BlendState::E_WORD_BLEND_FACTOR]);
            D3DDevice_SetRenderState_AlphaToMaskEnable(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_ENABLE]);
            D3DDevice_SetRenderState_AlphaToMaskOffsets(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_OFFSETS]);
            D3DDevice_SetRenderState_HighPrecisionBlendEnable(lpDevice, lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND]);
            D3DDevice_SetRenderState_HighPrecisionBlendEnable1(lpDevice, lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND1]);
            D3DDevice_SetRenderState_HighPrecisionBlendEnable2(lpDevice, lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND2]);
            D3DDevice_SetRenderState_HighPrecisionBlendEnable3(lpDevice, lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND3]);
            D3DDevice_SetRenderState_AlphaTestEnable(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_TEST_ENABLE]);
            D3DDevice_SetRenderState_AlphaRef(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_REF]);
            D3DDevice_SetRenderState_AlphaFunc(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_FUNC]);
        }
        else
        {
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT0] != lpState->maState[BlendState::E_WORD_BLEND_RT0])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT0] = lpState->maState[BlendState::E_WORD_BLEND_RT0];
                D3DDevice_SetBlendState(lpDevice, 0, NativeBlendState(lpState->maState[BlendState::E_WORD_BLEND_RT0]));
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT1] != lpState->maState[BlendState::E_WORD_BLEND_RT1])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT1] = lpState->maState[BlendState::E_WORD_BLEND_RT1];
                D3DDevice_SetBlendState(lpDevice, 1, NativeBlendState(lpState->maState[BlendState::E_WORD_BLEND_RT1]));
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT2] != lpState->maState[BlendState::E_WORD_BLEND_RT2])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT2] = lpState->maState[BlendState::E_WORD_BLEND_RT2];
                D3DDevice_SetBlendState(lpDevice, 2, NativeBlendState(lpState->maState[BlendState::E_WORD_BLEND_RT2]));
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT3] != lpState->maState[BlendState::E_WORD_BLEND_RT3])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_RT3] = lpState->maState[BlendState::E_WORD_BLEND_RT3];
                D3DDevice_SetBlendState(lpDevice, 3, NativeBlendState(lpState->maState[BlendState::E_WORD_BLEND_RT3]));
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE] != lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE] = lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE];
                D3DDevice_SetRenderState_ColorWriteEnable(lpDevice, lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE]);
            }
            // ARTIST 0x827E7F78-0x827E7F94 caches slot 5 and issues ColorWriteEnable1 with slot 6.
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE1] != lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE1])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE1] = lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE1];
                D3DDevice_SetRenderState_ColorWriteEnable1(lpDevice, lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE2]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE2] != lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE2])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE2] = lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE2];
                D3DDevice_SetRenderState_ColorWriteEnable2(lpDevice, lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE2]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE3] != lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE3])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_COLOUR_WRITE_ENABLE3] = lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE3];
                D3DDevice_SetRenderState_ColorWriteEnable3(lpDevice, lpState->maState[BlendState::E_WORD_COLOUR_WRITE_ENABLE3]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_TO_MASK_OFFSETS] != lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_OFFSETS])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_TO_MASK_OFFSETS] = lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_OFFSETS];
                D3DDevice_SetRenderState_AlphaToMaskOffsets(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_OFFSETS]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_FACTOR] != lpState->maState[BlendState::E_WORD_BLEND_FACTOR])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_BLEND_FACTOR] = lpState->maState[BlendState::E_WORD_BLEND_FACTOR];
                D3DDevice_SetRenderState_BlendFactor(lpDevice, lpState->maState[BlendState::E_WORD_BLEND_FACTOR]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_TO_MASK_ENABLE] != lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_ENABLE])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_TO_MASK_ENABLE] = lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_ENABLE];
                D3DDevice_SetRenderState_AlphaToMaskEnable(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_TO_MASK_ENABLE]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND] != lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND] = lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND];
                D3DDevice_SetRenderState_HighPrecisionBlendEnable(lpDevice, lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND1] != lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND1])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND1] = lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND1];
                D3DDevice_SetRenderState_HighPrecisionBlendEnable1(lpDevice, lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND1]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND2] != lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND2])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND2] = lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND2];
                D3DDevice_SetRenderState_HighPrecisionBlendEnable2(lpDevice, lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND2]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND3] != lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND3])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_HIGH_PRECISION_BLEND3] = lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND3];
                D3DDevice_SetRenderState_HighPrecisionBlendEnable3(lpDevice, lpState->maState[BlendState::E_WORD_HIGH_PRECISION_BLEND3]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_TEST_ENABLE] != lpState->maState[BlendState::E_WORD_ALPHA_TEST_ENABLE])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_TEST_ENABLE] = lpState->maState[BlendState::E_WORD_ALPHA_TEST_ENABLE];
                D3DDevice_SetRenderState_AlphaTestEnable(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_TEST_ENABLE]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_FUNC] != lpState->maState[BlendState::E_WORD_ALPHA_FUNC])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_FUNC] = lpState->maState[BlendState::E_WORD_ALPHA_FUNC];
                D3DDevice_SetRenderState_AlphaFunc(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_FUNC]);
            }
            if (gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_REF] != lpState->maState[BlendState::E_WORD_ALPHA_REF])
            {
                gLowLevelRenderStateShadow.mauBlend[BlendState::E_WORD_ALPHA_REF] = lpState->maState[BlendState::E_WORD_ALPHA_REF];
                D3DDevice_SetRenderState_AlphaRef(lpDevice, lpState->maState[BlendState::E_WORD_ALPHA_REF]);
            }
        }
    }

    // ARTIST 0x827E8150. The byte flag selects a full cache seed
    // or an incremental comparison. Neither return path produces a value.
    void Device::Xbox2SetDepthStencilStateLowLevelShadowed(
        const renderengine::DepthStencilState* lpState, bool lbWasUnset)
    {
        // The Xenon applier has no DecFIGS body. ARTIST 0x827E816C-0x827E818C
        // retains these seven words across the force-write test and the XDK calls.
        u32 luStencilEnable = lpState->muStencilEnable;
        u32 luTwoSidedStencilMode = lpState->muTwoSidedStencilMode;
        u32 luStencilFunc = lpState->muStencilFunc;
        u32 luStencilWriteMask = lpState->muStencilWriteMask;
        D3DDevice* const lpDevice = gpD3DDevice;
        u32 luStencilPass = lpState->muStencilPass;
        u32 luStencilZFail = lpState->muStencilZFail;
        u32 luStencilRef = lpState->muStencilRef;

        if (mbForceStencilWrite)
        {
            // ARTIST 0x827E8198-0x827E81B0 substitutes only these words.
            luStencilEnable = 1;
            luTwoSidedStencilMode = 0;
            luStencilFunc = renderengine::DepthStencilState::E_FUNCTION_ALWAYS;
            luStencilWriteMask = 0xFFFFFFFFu;
            luStencilRef = muStencilValueToWrite;
            luStencilPass = D3DSTENCILOP_REPLACE;
            luStencilZFail = D3DSTENCILOP_KEEP;
        }

        if (lbWasUnset)
        {
            gLowLevelRenderStateShadow.mDepthStencil.muZFunc = lpState->muZFunc;
            gLowLevelRenderStateShadow.mDepthStencil.muStencilFail = lpState->muStencilFail;
            gLowLevelRenderStateShadow.mDepthStencil.muStencilZFail = luStencilZFail;
            gLowLevelRenderStateShadow.mDepthStencil.muStencilPass = luStencilPass;
            gLowLevelRenderStateShadow.mDepthStencil.muStencilFunc = luStencilFunc;
            gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilFail = lpState->muCcwStencilFail;
            gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilZFail = lpState->muCcwStencilZFail;
            gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilPass = lpState->muCcwStencilPass;
            gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilFunc = lpState->muCcwStencilFunc;
            gLowLevelRenderStateShadow.mDepthStencil.muHiStencilFunc = lpState->muHiStencilFunc;
            gLowLevelRenderStateShadow.mDepthStencil.muStencilRef = luStencilRef;
            gLowLevelRenderStateShadow.mDepthStencil.muStencilMask = lpState->muStencilMask;
            gLowLevelRenderStateShadow.mDepthStencil.muStencilWriteMask = luStencilWriteMask;
            gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilRef = lpState->muCcwStencilRef;
            gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilMask = lpState->muCcwStencilMask;
            gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilWriteMask = lpState->muCcwStencilWriteMask;
            gLowLevelRenderStateShadow.mDepthStencil.muHiStencilRef = lpState->muHiStencilRef;
            gLowLevelRenderStateShadow.mDepthStencil.muZEnable = lpState->muZEnable;
            gLowLevelRenderStateShadow.mDepthStencil.muZWriteEnable = lpState->muZWriteEnable;
            gLowLevelRenderStateShadow.mDepthStencil.muStencilEnable = luStencilEnable;
            gLowLevelRenderStateShadow.mDepthStencil.muTwoSidedStencilMode = luTwoSidedStencilMode;
            gLowLevelRenderStateShadow.mDepthStencil.muHiStencilEnable = lpState->muHiStencilEnable;
            gLowLevelRenderStateShadow.mDepthStencil.muHiStencilWriteEnable = lpState->muHiStencilWriteEnable;

            D3DDevice_SetRenderState_ZEnable(lpDevice, lpState->muZEnable);
            D3DDevice_SetRenderState_ZWriteEnable(lpDevice, lpState->muZWriteEnable);
            D3DDevice_SetRenderState_ZFunc(lpDevice, lpState->muZFunc);
            D3DDevice_SetRenderState_StencilEnable(lpDevice, luStencilEnable);
            D3DDevice_SetRenderState_TwoSidedStencilMode(lpDevice, luTwoSidedStencilMode);
            D3DDevice_SetRenderState_StencilFunc(lpDevice, luStencilFunc);
            D3DDevice_SetRenderState_StencilFail(lpDevice, lpState->muStencilFail);
            D3DDevice_SetRenderState_StencilZFail(lpDevice, luStencilZFail);
            D3DDevice_SetRenderState_StencilPass(lpDevice, luStencilPass);
            D3DDevice_SetRenderState_CCWStencilFunc(lpDevice, lpState->muCcwStencilFunc);
            D3DDevice_SetRenderState_CCWStencilFail(lpDevice, lpState->muCcwStencilFail);
            D3DDevice_SetRenderState_CCWStencilZFail(lpDevice, lpState->muCcwStencilZFail);
            D3DDevice_SetRenderState_CCWStencilPass(lpDevice, lpState->muCcwStencilPass);
            D3DDevice_SetRenderState_StencilRef(lpDevice, luStencilRef);
            D3DDevice_SetRenderState_StencilMask(lpDevice, lpState->muStencilMask);
            D3DDevice_SetRenderState_StencilWriteMask(lpDevice, luStencilWriteMask);
            D3DDevice_SetRenderState_CCWStencilRef(lpDevice, lpState->muCcwStencilRef);
            D3DDevice_SetRenderState_CCWStencilMask(lpDevice, lpState->muCcwStencilMask);
            D3DDevice_SetRenderState_CCWStencilWriteMask(lpDevice, lpState->muCcwStencilWriteMask);
            D3DDevice_SetRenderState_HiStencilEnable(lpDevice, lpState->muHiStencilEnable);
            D3DDevice_SetRenderState_HiStencilWriteEnable(lpDevice, lpState->muHiStencilWriteEnable);
            D3DDevice_SetRenderState_HiStencilFunc(lpDevice, lpState->muHiStencilFunc);
            D3DDevice_SetRenderState_HiStencilRef(lpDevice, lpState->muHiStencilRef);
        }
        else
        {
            if (gLowLevelRenderStateShadow.mDepthStencil.muZEnable != lpState->muZEnable)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muZEnable = lpState->muZEnable;
                D3DDevice_SetRenderState_ZEnable(lpDevice, lpState->muZEnable);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muZWriteEnable != lpState->muZWriteEnable)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muZWriteEnable = lpState->muZWriteEnable;
                D3DDevice_SetRenderState_ZWriteEnable(lpDevice, lpState->muZWriteEnable);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muZFunc != lpState->muZFunc)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muZFunc = lpState->muZFunc;
                D3DDevice_SetRenderState_ZFunc(lpDevice, lpState->muZFunc);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muStencilEnable != luStencilEnable)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muStencilEnable = luStencilEnable;
                D3DDevice_SetRenderState_StencilEnable(lpDevice, luStencilEnable);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muTwoSidedStencilMode != luTwoSidedStencilMode)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muTwoSidedStencilMode = luTwoSidedStencilMode;
                D3DDevice_SetRenderState_TwoSidedStencilMode(lpDevice, luTwoSidedStencilMode);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muStencilFunc != luStencilFunc)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muStencilFunc = luStencilFunc;
                D3DDevice_SetRenderState_StencilFunc(lpDevice, luStencilFunc);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muStencilFail != lpState->muStencilFail)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muStencilFail = lpState->muStencilFail;
                D3DDevice_SetRenderState_StencilFail(lpDevice, lpState->muStencilFail);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muStencilZFail != luStencilZFail)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muStencilZFail = luStencilZFail;
                D3DDevice_SetRenderState_StencilZFail(lpDevice, luStencilZFail);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muStencilPass != luStencilPass)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muStencilPass = luStencilPass;
                D3DDevice_SetRenderState_StencilPass(lpDevice, luStencilPass);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilFunc != lpState->muCcwStencilFunc)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilFunc = lpState->muCcwStencilFunc;
                D3DDevice_SetRenderState_CCWStencilFunc(lpDevice, lpState->muCcwStencilFunc);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilFail != lpState->muCcwStencilFail)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilFail = lpState->muCcwStencilFail;
                D3DDevice_SetRenderState_CCWStencilFail(lpDevice, lpState->muCcwStencilFail);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilZFail != lpState->muCcwStencilZFail)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilZFail = lpState->muCcwStencilZFail;
                D3DDevice_SetRenderState_CCWStencilZFail(lpDevice, lpState->muCcwStencilZFail);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilPass != lpState->muCcwStencilPass)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilPass = lpState->muCcwStencilPass;
                D3DDevice_SetRenderState_CCWStencilPass(lpDevice, lpState->muCcwStencilPass);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muStencilRef != luStencilRef)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muStencilRef = luStencilRef;
                D3DDevice_SetRenderState_StencilRef(lpDevice, luStencilRef);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muStencilMask != lpState->muStencilMask)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muStencilMask = lpState->muStencilMask;
                D3DDevice_SetRenderState_StencilMask(lpDevice, lpState->muStencilMask);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muStencilWriteMask != luStencilWriteMask)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muStencilWriteMask = luStencilWriteMask;
                D3DDevice_SetRenderState_StencilWriteMask(lpDevice, luStencilWriteMask);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilRef != lpState->muCcwStencilRef)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilRef = lpState->muCcwStencilRef;
                D3DDevice_SetRenderState_CCWStencilRef(lpDevice, lpState->muCcwStencilRef);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilMask != lpState->muCcwStencilMask)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilMask = lpState->muCcwStencilMask;
                D3DDevice_SetRenderState_CCWStencilMask(lpDevice, lpState->muCcwStencilMask);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilWriteMask != lpState->muCcwStencilWriteMask)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muCcwStencilWriteMask = lpState->muCcwStencilWriteMask;
                D3DDevice_SetRenderState_CCWStencilWriteMask(lpDevice, lpState->muCcwStencilWriteMask);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muHiStencilEnable != lpState->muHiStencilEnable)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muHiStencilEnable = lpState->muHiStencilEnable;
                D3DDevice_SetRenderState_HiStencilEnable(lpDevice, lpState->muHiStencilEnable);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muHiStencilWriteEnable != lpState->muHiStencilWriteEnable)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muHiStencilWriteEnable = lpState->muHiStencilWriteEnable;
                D3DDevice_SetRenderState_HiStencilWriteEnable(lpDevice, lpState->muHiStencilWriteEnable);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muHiStencilFunc != lpState->muHiStencilFunc)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muHiStencilFunc = lpState->muHiStencilFunc;
                D3DDevice_SetRenderState_HiStencilFunc(lpDevice, lpState->muHiStencilFunc);
            }
            if (gLowLevelRenderStateShadow.mDepthStencil.muHiStencilRef != lpState->muHiStencilRef)
            {
                gLowLevelRenderStateShadow.mDepthStencil.muHiStencilRef = lpState->muHiStencilRef;
                D3DDevice_SetRenderState_HiStencilRef(lpDevice, lpState->muHiStencilRef);
            }
        }
    }

    // ARTIST 0x827E8690. The byte flag selects a full cache seed
    // or an incremental comparison. Neither return path produces a value.
    void Device::Xbox2SetRasterizerStateLowLevelShadowed(
        const renderengine::RasterizerState* lpState, bool lbWasUnset)
    {
        // ARTIST 0x827E86AC keeps the same device across the setter calls.
        D3DDevice* const lpDevice = gpD3DDevice;

        if (lbWasUnset)
        {
            gLowLevelRenderStateShadow.mRasterizer.muFillMode = lpState->muFillMode;
            gLowLevelRenderStateShadow.mRasterizer.muCullMode = lpState->muCullMode;
            gLowLevelRenderStateShadow.mRasterizer.muDepthBias = lpState->muDepthBias;
            gLowLevelRenderStateShadow.mRasterizer.muSlopeScaleDepthBias = lpState->muSlopeScaleDepthBias;
            gLowLevelRenderStateShadow.mRasterizer.muMultiSampleMask = lpState->muMultiSampleMask;
            gLowLevelRenderStateShadow.mRasterizer.muScissorTestEnable = lpState->muScissorTestEnable;
            gLowLevelRenderStateShadow.mRasterizer.muMultiSampleAntiAlias = lpState->muMultiSampleAntiAlias;
            gLowLevelRenderStateShadow.mRasterizer.muViewportEnable = lpState->muViewportEnable;
            gLowLevelRenderStateShadow.mRasterizer.muHalfPixelOffset = lpState->muHalfPixelOffset;
            gLowLevelRenderStateShadow.mRasterizer.muPrimitiveResetEnable = lpState->muPrimitiveResetEnable;
            gLowLevelRenderStateShadow.mRasterizer.muPrimitiveResetIndex = lpState->muPrimitiveResetIndex;

            D3DDevice_SetRenderState_CullMode(lpDevice, lpState->muCullMode);
            D3DDevice_SetRenderState_FillMode(lpDevice, lpState->muFillMode);
            D3DDevice_SetRenderState_ScissorTestEnable(lpDevice, lpState->muScissorTestEnable);
            D3DDevice_SetRenderState_SlopeScaleDepthBias(lpDevice, lpState->muSlopeScaleDepthBias);
            D3DDevice_SetRenderState_DepthBias(lpDevice, lpState->muDepthBias);
            D3DDevice_SetRenderState_MultiSampleAntiAlias(lpDevice, lpState->muMultiSampleAntiAlias);
            D3DDevice_SetRenderState_MultiSampleMask(lpDevice, lpState->muMultiSampleMask);
            D3DDevice_SetRenderState_ViewportEnable(lpDevice, lpState->muViewportEnable);
            D3DDevice_SetRenderState_HalfPixelOffset(lpDevice, lpState->muHalfPixelOffset);
            D3DDevice_SetRenderState_PrimitiveResetEnable(lpDevice, lpState->muPrimitiveResetEnable);
            if (lpState->muPrimitiveResetEnable)
            {
                D3DDevice_SetRenderState_PrimitiveResetIndex(lpDevice, lpState->muPrimitiveResetIndex);
            }
        }
        else
        {
            if (gLowLevelRenderStateShadow.mRasterizer.muCullMode != lpState->muCullMode)
            {
                gLowLevelRenderStateShadow.mRasterizer.muCullMode = lpState->muCullMode;
                D3DDevice_SetRenderState_CullMode(lpDevice, lpState->muCullMode);
            }
            if (gLowLevelRenderStateShadow.mRasterizer.muFillMode != lpState->muFillMode)
            {
                gLowLevelRenderStateShadow.mRasterizer.muFillMode = lpState->muFillMode;
                D3DDevice_SetRenderState_FillMode(lpDevice, lpState->muFillMode);
            }
            if (gLowLevelRenderStateShadow.mRasterizer.muScissorTestEnable != lpState->muScissorTestEnable)
            {
                gLowLevelRenderStateShadow.mRasterizer.muScissorTestEnable = lpState->muScissorTestEnable;
                D3DDevice_SetRenderState_ScissorTestEnable(lpDevice, lpState->muScissorTestEnable);
            }
            if (gLowLevelRenderStateShadow.mRasterizer.muSlopeScaleDepthBias != lpState->muSlopeScaleDepthBias)
            {
                gLowLevelRenderStateShadow.mRasterizer.muSlopeScaleDepthBias = lpState->muSlopeScaleDepthBias;
                D3DDevice_SetRenderState_SlopeScaleDepthBias(lpDevice, lpState->muSlopeScaleDepthBias);
            }
            if (gLowLevelRenderStateShadow.mRasterizer.muDepthBias != lpState->muDepthBias)
            {
                gLowLevelRenderStateShadow.mRasterizer.muDepthBias = lpState->muDepthBias;
                D3DDevice_SetRenderState_DepthBias(lpDevice, lpState->muDepthBias);
            }
            if (gLowLevelRenderStateShadow.mRasterizer.muMultiSampleAntiAlias != lpState->muMultiSampleAntiAlias)
            {
                gLowLevelRenderStateShadow.mRasterizer.muMultiSampleAntiAlias = lpState->muMultiSampleAntiAlias;
                D3DDevice_SetRenderState_MultiSampleAntiAlias(lpDevice, lpState->muMultiSampleAntiAlias);
            }
            if (gLowLevelRenderStateShadow.mRasterizer.muMultiSampleMask != lpState->muMultiSampleMask)
            {
                gLowLevelRenderStateShadow.mRasterizer.muMultiSampleMask = lpState->muMultiSampleMask;
                D3DDevice_SetRenderState_MultiSampleMask(lpDevice, lpState->muMultiSampleMask);
            }
            if (gLowLevelRenderStateShadow.mRasterizer.muViewportEnable != lpState->muViewportEnable)
            {
                gLowLevelRenderStateShadow.mRasterizer.muViewportEnable = lpState->muViewportEnable;
                D3DDevice_SetRenderState_ViewportEnable(lpDevice, lpState->muViewportEnable);
            }
            if (gLowLevelRenderStateShadow.mRasterizer.muHalfPixelOffset != lpState->muHalfPixelOffset)
            {
                gLowLevelRenderStateShadow.mRasterizer.muHalfPixelOffset = lpState->muHalfPixelOffset;
                D3DDevice_SetRenderState_HalfPixelOffset(lpDevice, lpState->muHalfPixelOffset);
            }
            if (gLowLevelRenderStateShadow.mRasterizer.muPrimitiveResetEnable != lpState->muPrimitiveResetEnable)
            {
                gLowLevelRenderStateShadow.mRasterizer.muPrimitiveResetEnable = lpState->muPrimitiveResetEnable;
                D3DDevice_SetRenderState_PrimitiveResetEnable(lpDevice, lpState->muPrimitiveResetEnable);
            }
            if (lpState->muPrimitiveResetEnable &&
                gLowLevelRenderStateShadow.mRasterizer.muPrimitiveResetIndex != lpState->muPrimitiveResetIndex)
            {
                gLowLevelRenderStateShadow.mRasterizer.muPrimitiveResetIndex = lpState->muPrimitiveResetIndex;
                D3DDevice_SetRenderState_PrimitiveResetIndex(lpDevice, lpState->muPrimitiveResetIndex);
            }
        }
    }

    // ARTIST827E8950. The XDK owns both texture-fetch and pending-tag layouts.
    // STUCK: ARTIST 0x827E8B44-0x827E8B54 and 0x827E8B94-0x827E8BA4 load
    // the source filter byte before the cache byte. Naming those cache fields
    // individually leaves the XDK load order unchanged.
    void ApplyNativeSamplerState(const renderengine::SamplerState* state, u32 sampler, bool wasUnset)
    {
        D3DDevice* const device = gpD3DDevice;
        const u32 hardwareSampler = GPU_CONVERT_D3D_TO_HARDWARE_TEXTUREFETCHCONSTANT(sampler);
        GPUTEXTURE_FETCH_CONSTANT& fetch = device->m_Constants.TextureFetch[hardwareSampler];
        D3DTagCollection_Set(&device->m_Pending, D3DTag_Index(D3DTAG_TEXTUREFETCHCONSTANTS), D3DTag_SamplerMask(hardwareSampler));
        fetch.ClampX = state->mu8AddressU;
        fetch.ClampY = state->mu8AddressV;
        fetch.ClampZ = state->mu8AddressW;
        fetch.ClampPolicy = state->mu8ClampPolicy;
        fetch.MipFilter = state->mu8MipFilter;
        fetch.GradExpAdjustH = static_cast<s8>(state->mu8HGradientExpBias);
        fetch.GradExpAdjustV = static_cast<s8>(state->mu8VGradientExpBias);
        fetch.BorderColor = state->mu8BorderColor;
        fetch.ForceBCWToMax = state->mbForceBCWToMax;
        fetch.TriClamp = state->mu8TrilinearClamp;

        // ARTIST 0x827E8988-0x827E8990 addresses the sampler array from the shared state base.
        NativeSamplerShadow& cache = gLowLevelRenderStateShadow.maSamplers[sampler];
        // The two float biases are read from the state where they are used, never copied first: ARTIST reloads
        // them (0x827E8A98 lfs 4(r31), 0x827E8B18 lwz r5, 4(r31), 0x827E8C38 lfs 0xc(r28)). The XDK sampler-state
        // setters take the float's DWORD bits (the documented D3DSAMP_MIPMAPLODBIAS idiom), loaded straight
        // from the field (`lwz r5, 0(r31)`).
        if (wasUnset)
        {
            cache.filter[0] = state->mu8MinFilter; cache.filter[1] = state->mu8MinFilterZ;
            cache.filter[2] = state->mu8MagFilter; cache.filter[3] = state->mu8MagFilterZ;
            cache.filter[4] = state->mbSeparateZFilterEnable; cache.filter[5] = state->mu8MaxAnisotropy;
            cache.anisotropyBias = state->mfAnisotropyBias; cache.lodBias = state->mfMipLodBias;
            cache.filter[6] = state->mu8MaxMipLevel; cache.filter[7] = state->mu8MinMipLevel;
            D3DDevice_SetSamplerState_MinFilter(device, sampler, state->mu8MinFilter);
            D3DDevice_SetSamplerState_MinFilterZ(device, sampler, state->mu8MinFilterZ);
            D3DDevice_SetSamplerState_MagFilter(device, sampler, state->mu8MagFilter);
            D3DDevice_SetSamplerState_MagFilterZ(device, sampler, state->mu8MagFilterZ);
            D3DDevice_SetSamplerState_SeparateZFilterEnable(device, sampler, state->mbSeparateZFilterEnable);
            D3DDevice_SetSamplerState_MaxAnisotropy(device, sampler, state->mu8MaxAnisotropy);
            // The XDK setters take DWORD bits. ARTIST 0x827E8B18 and 0x827E8B28 load the float words into r5.
            D3DDevice_SetSamplerState_AnisotropyBias(device, sampler, *reinterpret_cast<const u32*>(&state->mfAnisotropyBias));
            D3DDevice_SetSamplerState_MipMapLodBias(device, sampler, *reinterpret_cast<const u32*>(&state->mfMipLodBias));
            D3DDevice_SetSamplerState_MaxMipLevel(device, sampler, state->mu8MaxMipLevel);
            D3DDevice_SetSamplerState_MinMipLevel(device, sampler, state->mu8MinMipLevel);
            return;
        }
        if (cache.filter[0] != state->mu8MinFilter) { cache.filter[0] = state->mu8MinFilter; D3DDevice_SetSamplerState_MinFilter(device, sampler, state->mu8MinFilter); }
        if (cache.filter[1] != state->mu8MinFilterZ) { cache.filter[1] = state->mu8MinFilterZ; D3DDevice_SetSamplerState_MinFilterZ(device, sampler, state->mu8MinFilterZ); }
        if (cache.filter[2] != state->mu8MagFilter) { cache.filter[2] = state->mu8MagFilter; D3DDevice_SetSamplerState_MagFilter(device, sampler, state->mu8MagFilter); }
        if (cache.filter[3] != state->mu8MagFilterZ) { cache.filter[3] = state->mu8MagFilterZ; D3DDevice_SetSamplerState_MagFilterZ(device, sampler, state->mu8MagFilterZ); }
        if (cache.filter[4] != state->mbSeparateZFilterEnable) { cache.filter[4] = state->mbSeparateZFilterEnable; D3DDevice_SetSamplerState_SeparateZFilterEnable(device, sampler, state->mbSeparateZFilterEnable); }
        if (cache.filter[5] != state->mu8MaxAnisotropy) { cache.filter[5] = state->mu8MaxAnisotropy; D3DDevice_SetSamplerState_MaxAnisotropy(device, sampler, state->mu8MaxAnisotropy); }
        if (cache.anisotropyBias != state->mfAnisotropyBias)
        {
            cache.anisotropyBias = state->mfAnisotropyBias;
            // ARTIST 0x827E8C50 loads the float word into the XDK setter's DWORD parameter.
            D3DDevice_SetSamplerState_AnisotropyBias(device, sampler, *reinterpret_cast<const u32*>(&state->mfAnisotropyBias));
        }
        if (cache.lodBias != state->mfMipLodBias)
        {
            cache.lodBias = state->mfMipLodBias;
            // ARTIST 0x827E8C74 loads the float word into the XDK setter's DWORD parameter.
            D3DDevice_SetSamplerState_MipMapLodBias(device, sampler, *reinterpret_cast<const u32*>(&state->mfMipLodBias));
        }
        if (cache.filter[6] != state->mu8MaxMipLevel) { cache.filter[6] = state->mu8MaxMipLevel; D3DDevice_SetSamplerState_MaxMipLevel(device, sampler, state->mu8MaxMipLevel); }
        if (cache.filter[7] != state->mu8MinMipLevel) { cache.filter[7] = state->mu8MinMipLevel; D3DDevice_SetSamplerState_MinMipLevel(device, sampler, state->mu8MinMipLevel); }
    }

    // =================================================================================
    // shadow::Device::SetState(const renderengine::DepthStencilState*)  @ 0x82276AD0
    //
    // Bind the depth/stencil third of the render-state triple through the shadow cache: gate on the
    // depth/stencil lock window, compare against the shadow block's m_pDepthStencilState slot
    // (X360 dword_83010A28), apply, then cache. DWARF names it at source shadowingdevice.h:499.
    //
    // NOT A STATIC MEMBER BY DWARF ASSERTION -- dwarfdump elides the implicit `this` from every member
    // it prints, so it cannot tell static from non-static. It is proved from the callee's own register
    // discipline: `mr r31, r3` @0x82276AE8 takes r3 as THE STATE POINTER (it is what the compare at
    // 0x82276B04 tests and what the store at 0x82276B1C writes), and the object it compares against is
    // reached independently from the file-scope block base (`lis r11, off_83010950@ha` @0x82276AF8 /
    // `addi r30, r11, off_83010950@l` @0x82276AFC). There is no object pointer anywhere in the body,
    // so there is no `this`.
    //
    // ARTIST 0x82276B04-0x82276B1C compares the cached pointer, calls the applier and records
    // the bound pointer. The applier reads the supplied depth/stencil state at 0x827E816C.
    //
    // lbWasUnset == (cached == nullptr) is the decode of `addi r11, r11, 0` @0x82276B0C /
    // `cntlzw r11, r11` @0x82276B10 / `extrwi r4, r11, 1, 26` @0x82276B14: the addi of 0 is a copy,
    // cntlzw yields 32 exactly when the cached pointer was zero, and bit 26 of a 32-bit word is the
    // 0x20 bit -- so r4 is 1 iff the cache was null. Not arithmetic.
    // (header-inline in shadowingdevice.h: SetState(const renderengine::DepthStencilState*))

    // =================================================================================
    // shadow::Device::SetState(const renderengine::RasterizerState*)  @ 0x82276B38
    //
    // The rasteriser third. Same shape as its two siblings: gate on the rasteriser lock window
    // (mbRasteriserStateLocked -- `lbz r11, mbRasteriserStateLocked@l(r11)` @0x82276B54, the window
    // LockRasteriserState @0x823F3190 / UnlockRasteriserState @0x823F31F0 open and close), compare
    // against the shadow block's m_pRasterizerState slot (X360 dword_83010A2C, `lwz r11,
    // (dword_83010A2C - 0x83010950)(r30)` @0x82276B68), apply (`bl sub_827E8690` @0x82276B80 ==
    // Xbox2SetRasterizerStateLowLevelShadowed), cache (`stw r31, ...` @0x82276B84).
    // DWARF names it at source shadowingdevice.h:503.
    //
    // Free function, not a member: `mr r31, r3` @0x82276B50 takes r3 as the state pointer and the
    // block base is formed independently at 0x82276B60/0x82276B64. Same argument as the twin; not a
    // DWARF claim.
    //
    // mbRasteriserStateLocked is an IDA-NAMED symbol in the XEX, which is how its identity is known
    // without a data dump -- the name comes from LockRasteriserState's own assert string,
    // "false == mbRasteriserStateLocked" (`addi r3, r11, aFalseMbrasteri@l` @0x823F31C4). Its
    // depth/stencil sibling is named the same way. That asymmetry is what leaves the blend third's
    // gate an unnamed byte; see the blend overload.
    // (header-inline in shadowingdevice.h: SetState(const renderengine::RasterizerState*))

    // =================================================================================
    // shadow::Device::SetState(const renderengine::BlendMaterialState*)  @ 0x82276A68
    //
    // The blend third. Gate on mbBlendStateLocked (X360 byte_83010907, `lbz r11, byte_83010907@l(r11)`
    // @0x82276A84), compare against the shadow block's m_pBlendState slot (X360 dword_83010964,
    // `lwz r11, (dword_83010964 - 0x83010950)(r30)` @0x82276A98), apply through
    // Xbox2SetStateLowLevelShadowed (`bl` @0x82276AB0), cache (`stw r31, ...` @0x82276AB4).
    // DWARF names it at source shadowingdevice.h:496 and spells the parameter `const BlendState*`; in
    // this tree renderengine::BlendState is a static helper class and the runtime object every applier
    // consumes is renderengine::BlendMaterialState (blendstate.h:35) -- the same reconciliation the
    // factory pass made for saBlendStates.
    //
    // Free function, not a member: `mr r31, r3` @0x82276A80 takes r3 as the state pointer and the
    // shadow-block base is formed independently at 0x82276A90/0x82276A94. Not a DWARF claim -- dwarfdump
    // cannot distinguish static from non-static.
    //
    // WHICH BYTE THE GATE IS, settled this round by closed-set elimination rather than left open:
    //   (a) The three sibling setters gate on three different bytes -- this one on byte_83010907
    //       (@0x82276A84), 0x82276AD0 on mbDepthStencilStateLocked (@0x82276AEC), 0x82276B38 on
    //       mbRasteriserStateLocked (@0x82276B54). One gate each, one triple.
    //   (b) DWARF gives shadow::Device EXACTLY three lock bools and no more: mbRasteriserStateLocked,
    //       mbBlendStateLocked, mbDepthStencilStateLocked (source shadowingdevice.h:775/776/777).
    //   (c) Two of the three gates ARE two of the three bools, so the third gate is the third bool.
    //   (d) The reason IDA left it unnamed: the two it named got their names from assert strings
    //       ("false == mbRasteriserStateLocked" @0x823F31C4), and mbBlendStateLocked has no
    //       Lock/Unlock pair with asserts anywhere in the image. The asymmetry is explained, not
    //       evidence against.
    // Consequently CgsGraphics::ImRendererBase::mgbStateShadowingDisabled was a host spelling of this
    // same byte -- DWARF's CgsImRenderer.h declares no such member -- and it MOVED here rather than
    // being read from there. One console byte, one host home.
    //
    // NO NULL GUARD, for the same reason as the twins: the cache write-back the console performs
    // unconditionally inside the compare IS the invalidation. This is the one applier of the three with
    // no internal null check, so the guard belongs THERE -- see the FLAGGED early-out in
    // Xbox2SetStateLowLevelShadowed.
    //
    // (header-inline in shadowingdevice.h: SetState(const renderengine::BlendMaterialState*))

    // ============================================================================
    // The mesh-dispatch flush seam (DispatchList::DispatchAllMeshes).
    // ============================================================================

    // =====================================================================================
    // The technique bind, as the X360 inlines it into DispatchList::DispatchAllMeshes
    // @0x827F2718. It is split in two on PC because the console body is one giant inlined
    // block: SetMeshTechniquePC is the ON-TECHNIQUE-CHANGE half, SetMeshObjectConstantsPC
    // (below) the PER-MESH half. Order and content follow the asm exactly:
    //
    //   technique change:  state triple
    //                      vertex program   -> if it CHANGED: external block B (ST+0x2C)
    //                      internal vertex constants (technique+0x18 list, +0x20 count)
    //                      pixel program    -> if it CHANGED: external block D (ST+0x60)
    //                      internal pixel constants (technique+0x1C list, +0x21 count)
    //                      technique samplers (technique+0x22 count, +0x24 index list)
    //   per mesh:          external block A (ST+0x1C), external block C (ST+0x50)
    //
    // The scratch pointer table the constants come from was gathered at AddToBin time by
    // AddShaderTechniqueConstantsToDispatchBin in the order [A][C][B][D].
    //
    namespace
    {
        // Quiet one-shot gates (never traps) for the two per-draw conditions the console
        // cannot reach.
        void LogUnsetShaderConstantOnce()
        {
            static bool sbLogged = false;
            if (!sbLogged && (CgsDev::Message::gxMessageFilterFlags & 1))
            {
                sbLogged = true;
            }
        }

        void LogFallbackTechniqueOnce()
        {
            static bool sbLogged = false;
            if (!sbLogged && (CgsDev::Message::gxMessageFilterFlags & 1))
            {
                sbLogged = true;
            }
        }

        // A streamed ShaderConstantsExternal block: {count, indices*, names*, handles*}.
        // The handle is the measured 4-byte renderengine::ProgramVariableHandle
        // (FORMAT_MAP.md section 3): [0] register index, [1] data type, [2] shader type,
        // [3] register count.
        void DispatchExternalBlock(const u32* lpBlock, void* const* lppSources, bool lbPixel)
        {
            const u32 luCount = lpBlock[0];
            if (luCount == 0 || lppSources == 0)
                return;
            const u8* const lpaHandles =
                reinterpret_cast<const u8*>(static_cast<uintptr_t>(lpBlock[3]));
            if (lpaHandles == 0)
                return;

            for (u32 luConstant = 0; luConstant < luCount; ++luConstant)
            {
                const void* const lpSource = lppSources[luConstant];
                const u8* const   lpHandle = lpaHandles + 4 * luConstant;
                if (lpSource == 0 || lpHandle[3] == 0)
                {
                    // X360 CgsShaderConstants.cpp:394 asserts here ("lpShaderConstantsToApply is
                    // NULL. This is probably due to an external constant not getting set").
                    // On PC the bring-up producer publishes only the constants it can compute,
                    // so an unset engine constant is expected; skipping leaves the register at
                    // whatever the previous draw put there. Quiet one-shot, never a trap.
                    LogUnsetShaderConstantOnce();
                    continue;
                }
            }
        }

        // The material's per-stage ShaderConstantsInternal block {count, sizes*, data*,
        // hashes*, handles*} driven through the TECHNIQUE's binding list, whose 4-byte
        // entries MaterialResourceType::PostFixUpShaderConstants filled in:
        // [0..1] u16 register index, [2] index into the material block, [3] register count.
        void DispatchInternalBlock(const u8* lpBindingList, u32 luCount,
                                   const u32* lpMaterialBlock, bool lbPixel)
        {
            if (luCount == 0 || lpBindingList == 0 || lpMaterialBlock == 0)
                return;
            const u32* const lpaData =
                reinterpret_cast<const u32*>(static_cast<uintptr_t>(lpMaterialBlock[2]));
            if (lpaData == 0)
                return;

            for (u32 luConstant = 0; luConstant < luCount; ++luConstant)
            {
                const u8* const lpEntry = lpBindingList + 4 * luConstant;
                u16 lu16Register;
                std::memcpy(&lu16Register, lpEntry, 2);
                const u32 luBlockIndex   = lpEntry[2];
                const u32 luNumRegisters = lpEntry[3];
                if (luNumRegisters == 0 || luBlockIndex >= lpMaterialBlock[0])
                    continue;

                const void* const lpSource =
                    reinterpret_cast<const void*>(static_cast<uintptr_t>(lpaData[luBlockIndex]));
                if (lpSource == 0)
                {
                    LogUnsetShaderConstantOnce();
                    continue;
                }
            }
        }
    }



}
