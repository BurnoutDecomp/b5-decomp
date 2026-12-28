#include "SDKs/RenderEngineClub/MAIN/components/src/pixelbuffer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "rw/rwcore_structs.h"
#include <xgraphics.h>
#include <cstring>

// D10 (the renderengine core is a size build, as texture.cpp / device.cpp): every ARTIST function of this file tests with the
// record-form cr0 compare (PixelBuffer::Initialize `clrlwi. r11,r11,0x1f` 0x82B621DC and 0x82B622D4, Xbox2SetBaseEDRAM 0x82B60870),
// so the pragma covers the whole file instead of the one region it opened before.
#pragma optimize("s", on)

namespace renderengine
{
namespace
{
// ARTIST 832716C0/832716C4, both initially zero in the original image.
u32 nextEDRAM = 0;
u32 nextHierarchicalZ = 0;
}

// ARTIST 82B621A8. The cursors count EDRAM/Hierarchical-Z tiles, not bytes.
PixelBuffer* PixelBuffer::Initialize(const rw::Resource& resource, const Parameters& parameters)
{
    PixelBuffer* const buffer = static_cast<PixelBuffer*>(resource.m_baseResources[0]);
    std::memset(buffer, 0, sizeof(PixelBuffer));
    D3DSURFACE_PARAMETERS sdkParameters;
    sdkParameters.Base = 0;
    sdkParameters.HierarchicalZBase = 0;
    UINT hierarchicalZSize;
    if (!(parameters.flags & FLAG_DONTALLOCATE))
    {
        const UINT size = XGSurfaceSize(parameters.width, parameters.height,
            static_cast<D3DFORMAT>(parameters.format), parameters.multiSampleType);
        if (nextEDRAM + size > GPU_EDRAM_TILES) nextEDRAM = 0;
        const u32 base = nextEDRAM;
        nextEDRAM += size;
        sdkParameters.Base = base;
        if (parameters.type == TYPE_DEPTHSTENCIL)
        {
            u32 width = parameters.width;
            u32 height = parameters.height;
            if (parameters.multiSampleType >= 1) height *= 2;
            if (parameters.multiSampleType == 2) width *= 2;
            const u32 tiles = (((width + 31) >> 5) * ((height + 15) >> 4)) & 0x7FFFFF;
            hierarchicalZSize = tiles;
            if (tiles <= 0xE10)
            {
                if (nextHierarchicalZ + tiles > 0xE10) nextHierarchicalZ = 0;
                const u32 base = nextHierarchicalZ;
                nextHierarchicalZ += tiles;
                sdkParameters.HierarchicalZBase = base;
            }
            else
                sdkParameters.HierarchicalZBase = ~0u;
        }
    }
    sdkParameters.ColorExpBias = parameters.colorExpBias;
    XGSetSurfaceHeader(parameters.width, parameters.height, static_cast<D3DFORMAT>(parameters.format),
        parameters.multiSampleType, &sdkParameters, buffer, &hierarchicalZSize);
    buffer->Fence = 0;
    buffer->BaseFlush = D3DFLUSH_INITIAL_VALUE;
    if (!(parameters.flags & FLAG_DONTALLOCATE)) buffer->Common |= D3DCOMMON_SURFACE_D3D_EDRAM_ALLOCATED;
    buffer->m_type = parameters.type;
    return buffer;
}

// ARTIST 82B60870. Both native surface kinds encode the EDRAM base at +1C.
// ARTIST uses a CR0 test for the first surface type. The base is a 64-bit argument: the caller passes the whole word
// (lwz r4, 0x82403678) and the insert keeps it in r4 (0x82B60888); a 16 or 32-bit parameter gives neither.
void PixelBuffer::Xbox2SetBaseEDRAM(u64 base)
{
    if (m_type == TYPE_RENDERTARGET || m_type == TYPE_DEPTHSTENCIL)
        ColorInfo.ColorBase = base;
}

// ARTIST 82B60898.
void PixelBuffer::Xbox2SetBaseHierarchicalZ(u32 base)
{
    HiControl.HiBaseAddr = base;
}

// ARTIST 82B62300. The float argument consumes its native parameter slot, so
// clearStencil arrives at incoming SP+5C; clearColor is in r10, clearZ in f1.
bool PixelBuffer::Xbox2ResolveTo(Texture* texture, u32 flags, u32 x, u32 y,
    u32 destLevel, u32 destSlice, const D3DVECTOR4* clearColor, float clearZ, u32 clearStencil)
{
    D3DDevice* const device = ::gpD3DDevice;
    bool original;
    if (m_type == TYPE_DEPTHSTENCIL)
    {
        D3DDevice_SetDepthStencilSurface(device, this);
        flags |= 4;
        original = this == &gOriginalDepthStencilBuffer;
    }
    else
    {
        D3DDevice_SetRenderTarget(device, 0, this);
        original = this == &gOriginalColorBuffer;
    }
    if (original && guTilingEnabled)
        D3DDevice_EndTiling(device, flags, 0, texture, clearColor, clearZ, clearStencil, 0);
    else
    {
        D3DRECT rectangle;
        rectangle.x1 = x;
        rectangle.y1 = y;
        const u32 width = Width + 1;
        rectangle.x2 = x + (texture->GetWidth() < width ? texture->GetWidth() : width);
        const u32 height = Height + 1;
        rectangle.y2 = y + (texture->GetHeight() < height ? texture->GetHeight() : height);
        D3DDevice_Resolve(device, flags, &rectangle, texture, 0, destLevel,
            destSlice, clearColor, clearZ, clearStencil, 0);
    }
    return true;
}
}

// The region is closed at the end of the unit: the compiler-generated helpers (vector constructor iterator) are emitted at the
// optimisation state in effect at the end of the TU, and ARTIST's copy of the iterator is the speed form (0x821F0000).
#pragma optimize("s", off)
