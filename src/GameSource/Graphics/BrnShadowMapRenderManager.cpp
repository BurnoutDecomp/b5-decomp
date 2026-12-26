#define CGS_ARTIST_UNITY_BRNSHADOWMAPRENDERMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnShadowMapRenderManager.cpp"
#include "GameSource/Graphics/BrnShadowMapRenderManager.h"

#include "GameSource/Graphics/BrnRendererMemory.h"                  // BrnRendererMemory::GetShadowMapBuffer
#include "GameShared/GameClasses/Graphics/CgsRenderTarget.h"        // CgsRenderTarget (Get*/SetRenderTargetState/GetRenderTarget)
#include "GameShared/GameClasses/Graphics/CgsRasterizerStateFactory.h"
#include "GameShared/GameClasses/Graphics/CgsDepthStencilStateFactory.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "GameShared/GameClasses/Graphics/Dispatch/shadowingdevice.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                  // CGS_ASSERT
#include "SDKs/RenderEngineClub/MAIN/components/include/postfx/rwgpfxrendertarget.h" // RenderTarget::mDepthTarget.Resolve()
                                                                    // ImDeviceSetDepthStencilState,
                                                                    // DeviceClearDepthStencil

// BrnGraphics::ShadowMapRenderManager -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//   BeginRenderShadowMap @ 0x823F7858
//   EndRenderShadowMap   @ 0x823FD708

// X360 byte_82F2423F. Read out of the ARTIST image by the shadow-map wave's data dump as 0x01,
// alongside the shadow target's geometry (1280x1920, three 640-row sections) -- so the
// multi-section COMBINED branch below is the live one, and the definition is seeded to match
// rather than left zero-initialised (which would have selected the never-taken separate-target
// branch and asked BrnRendererMemory for three shadow buffers instead of one).

namespace BrnGraphics
{
 bool gbCombinedShadowMapViewport = true;
}

// Inlined in ARTIST BrnRendererModule::Construct @8240BF30..BF54: manager+0 = 3,
// manager+4 = 2, manager+8 = true. DWARF names the argument luBaseRenderTargetIndex.
void BrnGraphics::ShadowMapRenderManager::Construct(u32 luBaseRenderTargetIndex)
{
    muWriteBufferIndex = luBaseRenderTargetIndex + 1;
    muReadBufferIndex = luBaseRenderTargetIndex;
    mbForceFrontFaceCull = true;
}

// BrnGraphics::ShadowMapRenderManager::BeginRenderShadowMap  @ 0x823F7858
// Bind the shadow-map render target for one shadow face's draw pass, install the shared shadow-pass
// depth/stencil state, and (when lbClear) clear the depth/stencil. Two layouts, selected by the
// namespace-scope gbCombinedShadowMapViewport (X360 byte_82F2423F):
//   - COMBINED (set): all shadow faces share render-target slot 0 (GetShadowMapBuffer(0)).
//       * multi-section (GetNumSections() > 1): bind the whole target (SetRenderTargetState(liIndex)
//         selects the section) and view its full extent.
//       * single-section (GetNumSections() <= 1): pack the faces vertically into thirds; bind section 0
//         and view the liIndex'th (height/3) band.
//   - SEPARATE (clear): face liIndex owns its render target (GetShadowMapBuffer(liIndex)); bind section 0.
// After binding, the shared shadow-pass depth/stencil state (CgsDepthStencilStateFactory slot 0,
// Z-on / Z<= / Zwrite-on) is applied via ImRendererBase::SetState (sub_82276AD0), and when lbClear the
// depth/stencil is cleared to Z=1.0 / stencil 0 (flags 0x30).
void BrnGraphics::ShadowMapRenderManager::BeginRenderShadowMap(s32 liIndex, bool lbClear,
                                                              BrnRendererMemory* lpAllocatedRenderTargets)
{
    if (BrnGraphics::gbCombinedShadowMapViewport)
    {
        CGS_ASSERT_AT(lpAllocatedRenderTargets->GetShadowMapBuffer(0),
            "lpAllocatedRenderTargets->GetShadowMapBuffer(0)", CGS_ARTIST_UNITY_BRNSHADOWMAPRENDERMANAGER_CPP_FILE, 108);
        CGS_ASSERT_AT(lpAllocatedRenderTargets->GetShadowMapBuffer(0)->GetRenderTarget(),
            "lpAllocatedRenderTargets->GetShadowMapBuffer(0)->GetRenderTarget()", CGS_ARTIST_UNITY_BRNSHADOWMAPRENDERMANAGER_CPP_FILE, 109);

        if (lpAllocatedRenderTargets->GetShadowMapBuffer(0)->GetNumSections() > 1)
        {
            lpAllocatedRenderTargets->GetShadowMapBuffer(0)->SetRenderTargetState(liIndex);
            shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(
                E_FACTORY_DEPTH_STENCIL_STATE_ZON_ZLEQ_ZWRITEON));

            uint32_t luShadowMapWidth = lpAllocatedRenderTargets->GetShadowMapBuffer(0)->GetWidth();        // DWARF :119
            uint32_t luShadowMapHeight = lpAllocatedRenderTargets->GetShadowMapBuffer(0)->GetHeight();      // DWARF :120
            renderengine::ViewportParameters lViewportParams;
            lViewportParams.SetRectangle(0, 0, luShadowMapWidth, luShadowMapHeight);
            D3DDevice_SetViewportF(gpD3DDevice, &lViewportParams);
            renderengine::ScissorRectParameters lScissorParams;
            lScissorParams.SetRectangle(0, 0, luShadowMapWidth, luShadowMapHeight);
            D3DDevice_SetScissorRect(gpD3DDevice, &lScissorParams);
        }
        else
        {
            // The sections stand one above the other in a single surface: section liIndex is one third of its height.
            uint32_t luShadowMapWidth = lpAllocatedRenderTargets->GetShadowMapBuffer(0)->GetWidth();        // DWARF :149
            uint32_t luShadowMapHeight = lpAllocatedRenderTargets->GetShadowMapBuffer(0)->GetHeight() / 3;  // DWARF :150
            uint32_t luOffsetX = 0;                                                                         // DWARF :151
            uint32_t luOffsetY = luShadowMapHeight * liIndex;                                               // DWARF :152

            lpAllocatedRenderTargets->GetShadowMapBuffer(0)->SetRenderTargetState(0);
            shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(
                E_FACTORY_DEPTH_STENCIL_STATE_ZON_ZLEQ_ZWRITEON));

            renderengine::ViewportParameters lViewportParams;
            lViewportParams.SetRectangle(luOffsetX, luOffsetY, luShadowMapWidth, luShadowMapHeight);
            D3DDevice_SetViewportF(gpD3DDevice, &lViewportParams);
            renderengine::ScissorRectParameters lScissorParams;
            lScissorParams.SetRectangle(luOffsetX, luOffsetY, luShadowMapWidth, luShadowMapHeight);
            D3DDevice_SetScissorRect(gpD3DDevice, &lScissorParams);
        }
    }
    else
    {
        CGS_ASSERT_AT(lpAllocatedRenderTargets->GetShadowMapBuffer(liIndex),
            "lpAllocatedRenderTargets->GetShadowMapBuffer(liIndex)", CGS_ARTIST_UNITY_BRNSHADOWMAPRENDERMANAGER_CPP_FILE, 169);
        CGS_ASSERT_AT(lpAllocatedRenderTargets->GetShadowMapBuffer(liIndex)->GetRenderTarget(),
            "lpAllocatedRenderTargets->GetShadowMapBuffer(liIndex)->GetRenderTarget()", CGS_ARTIST_UNITY_BRNSHADOWMAPRENDERMANAGER_CPP_FILE, 170);

        lpAllocatedRenderTargets->GetShadowMapBuffer(liIndex)->SetRenderTargetState(0);
        shadow::Device::SetState(CgsDepthStencilStateFactory::GetState(
            E_FACTORY_DEPTH_STENCIL_STATE_ZON_ZLEQ_ZWRITEON));
    }

    if (lbClear)
    {
        renderengine::ClearDepthStencilParameters lClearZbuffer;                                            // DWARF :205
        lClearZbuffer.m_clearFlags = 0x30;
        lClearZbuffer.m_depth = 1.0f;
        lClearZbuffer.m_stencil = 0;
        renderengine::Device::Clear(lClearZbuffer);
    }
}

// BrnGraphics::ShadowMapRenderManager::EndRenderShadowMap  @ 0x823FD708
// Resolve the shadow-map depth surface out of tiled EDRAM into its sampleable texture at the end of a
// shadow pass. In combined mode all faces live in render-target slot 0, so the single combined buffer's
// depth target is resolved into section liIndex: ARTIST 0x823FD728 hands the target (+0x80) and the incoming
// liIndex to the out-of-line Target::Resolve(uint32_t) (0x823F9170, DWARF rwgpfxrendertarget.h:361). In separate
// mode face liIndex's own render target is resolved by the plain Resolve() (the Xbox2ResolveTo at 0x823FD784).
void BrnGraphics::ShadowMapRenderManager::EndRenderShadowMap(s32 liIndex,
                                                            BrnRendererMemory* lpAllocatedRenderTargets)
{
    if (BrnGraphics::gbCombinedShadowMapViewport)
    {
        lpAllocatedRenderTargets->GetShadowMapBuffer(0)->GetRenderTarget()->mDepthTarget.Resolve(liIndex);
        return;
    }

    lpAllocatedRenderTargets->GetShadowMapBuffer(liIndex)->GetRenderTarget()->mDepthTarget.Resolve();
}

// ARTIST Render @8240C84C..C864 and 8240C8B0..C8C4, repeated for lists 1 and 4.
// Factory Construct @827EBF30 stores BACK at 83010A38 and FRONT at 83010A3C;
// these are initialized states, with zero depth/slope bias, not unresolved data.
void BrnGraphics::ShadowMapRenderManager::BeginFrontFaceCullRender()
{
    if (!mbForceFrontFaceCull)
    {
        shadow::Device::SetState(CgsRasterizerStateFactory::GetState(
            E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_FRONT));
        shadow::Device::LockRasteriserState();
    }
}

void BrnGraphics::ShadowMapRenderManager::EndFrontFaceCullRender()
{
    if (!mbForceFrontFaceCull)
    {
        shadow::Device::UnlockRasteriserState();
        shadow::Device::SetState(CgsRasterizerStateFactory::GetState(
            E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_BACK));
    }
}

// ARTIST Render @8240C8F0..C908 and 8240C924..C938, repeated for list 3.
// The flag selects which caster group receives the SAME fixed front-cull state.
void BrnGraphics::ShadowMapRenderManager::BeginBackFaceCullRender()
{
    if (mbForceFrontFaceCull)
    {
        shadow::Device::SetState(CgsRasterizerStateFactory::GetState(
            E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_FRONT));
        shadow::Device::LockRasteriserState();
    }
}

void BrnGraphics::ShadowMapRenderManager::EndBackFaceCullRender()
{
    if (mbForceFrontFaceCull)
    {
        shadow::Device::UnlockRasteriserState();
        shadow::Device::SetState(CgsRasterizerStateFactory::GetState(
            E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_BACK));
    }
}
