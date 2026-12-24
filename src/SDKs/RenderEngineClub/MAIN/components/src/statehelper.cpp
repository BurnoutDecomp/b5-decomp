// Size optimization, as the rest of the renderengine core (device.cpp): the descriptor constructor in StateHelper::Initialize
// counts down with a record form (0x82B64130 `addic.`).
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
#include "SDKs/RenderEngineClub/MAIN/components/src/statehelper.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/blendstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/depthstencilstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/rasterizerstate.h"
#include "rw/rwcore_structs.h"
#include <cstring>

namespace renderengine
{
namespace StateHelper
{
BlendState* m_blendStates[4];
DepthStencilState* m_defaultDepthStencilState;
RasterizerState* m_defaultRasterizerState;
// Initial image82F87B64: zero rectangle/minZ, maxZ1, flags0.
D3DVIEWPORTF9 m_defaultViewportParams = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0 };
D3DRECT m_defaultScissorRectParams;

// ARTIST82B64108: original publication order is blend0,1,3,2, depth, raster.
int Initialize()
{
    rw::ResourceDescriptor descriptor;
    for (u32 i = 0; i != 4; ++i) m_blendStates[i] = 0;
    BlendState::Parameters opaque;
    opaque.SetBlendEnable(false);
    rw::ResourceDescriptor opaqueDescriptor = BlendState::GetResourceDescriptor(opaque);
    rw::Resource opaqueResource = rw::ResourceAllocatorRegistry::GetDefaultAllocator()->Allocate(opaqueDescriptor, 0);
    m_blendStates[0] = BlendState::Initialize(opaqueResource, opaque);
    BlendState::Parameters additive;
    additive.SetBlendEnable(true);
    additive.SetSource(RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
    additive.SetDestination(RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
    additive.SetOperation(RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
    rw::ResourceDescriptor additiveDescriptor = BlendState::GetResourceDescriptor(additive);
    rw::Resource additiveResource = rw::ResourceAllocatorRegistry::GetDefaultAllocator()->Allocate(additiveDescriptor, 0);
    m_blendStates[1] = BlendState::Initialize(additiveResource, additive);
    BlendState::Parameters colour;
    colour.SetBlendEnable(true);
    colour.SetSource(RenderTargetState::TARGETID_COLOR0, D3DBLEND_INVDESTCOLOR);
    colour.SetDestination(RenderTargetState::TARGETID_COLOR0, D3DBLEND_ONE);
    colour.SetOperation(RenderTargetState::TARGETID_COLOR0, D3DBLENDOP_ADD);
    rw::ResourceDescriptor colourDescriptor = BlendState::GetResourceDescriptor(colour);
    rw::Resource colourResource = rw::ResourceAllocatorRegistry::GetDefaultAllocator()->Allocate(colourDescriptor, 0);
    m_blendStates[3] = BlendState::Initialize(colourResource, colour);
    BlendState::Parameters standard;
    standard.SetBlendEnable(true);
    rw::ResourceDescriptor standardDescriptor = BlendState::GetResourceDescriptor(standard);
    rw::Resource standardResource = rw::ResourceAllocatorRegistry::GetDefaultAllocator()->Allocate(standardDescriptor, 0);
    m_blendStates[2] = BlendState::Initialize(standardResource, standard);
    DepthStencilState::Parameters depth;
    descriptor = DepthStencilState::GetResourceDescriptor(depth);
    rw::Resource depthResource = rw::ResourceAllocatorRegistry::GetDefaultAllocator()->Allocate(descriptor, 0);
    m_defaultDepthStencilState = DepthStencilState::Initialize(depthResource, depth);
    RasterizerState::Parameters raster;
    descriptor = RasterizerState::GetResourceDescriptor(raster);
    rw::Resource rasterResource = rw::ResourceAllocatorRegistry::GetDefaultAllocator()->Allocate(descriptor, 0);
    m_defaultRasterizerState = RasterizerState::Initialize(rasterResource, raster);
    if (Device::GetState() != Device::STATE_START) return 0;
    ResizeDefaultScissorRectAndViewportParameters();
    return 1;
}

// ARTIST82B63D30: both dimensions come from the original SDK surface header.
void ResizeDefaultScissorRectAndViewportParameters()
{
    const u32 width = gOriginalColorBuffer.Width + 1;
    const u32 height = gOriginalColorBuffer.Height + 1;
    const D3DVIEWPORTF9 viewport =
        { 0.0f, 0.0f, static_cast<f32>(width), static_cast<f32>(height), 0.0f, 1.0f, 0 };
    m_defaultViewportParams = viewport;
    const D3DRECT scissor = { 0, 0, width, height };
    m_defaultScissorRectParams = scissor;
}
}
}

// Closed at the end of the unit, as in device.cpp: the vector constructor iterator is emitted at the state in effect here,
// and ARTIST's copy (0x821F0000) is the speed form.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", off)
#endif
