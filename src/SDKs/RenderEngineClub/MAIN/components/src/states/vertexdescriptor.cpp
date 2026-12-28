// XDK size optimization: ARTIST compiled the renderengine core (0x82B60000..0x82B64xxx) for
// size (record-form cr0 tests), like the state objects' resource descriptors.
#if defined(_XBOX) && defined(_MSC_VER)
#pragma optimize("s", on)
#endif
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexformat.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include <cstring>

// ARTIST 82B63080 uses the XDK libcMT memset call for the native descriptor.
#pragma function(memset)

namespace renderengine
{
// ARTIST8214AD50: sixteen native {usage, usageIndex} pairs. The PS3 enum's
// position/texture indices differ; the bytes here are the actual X360 table.
const u8 gauVertexFormatDefaults[16 * 2] =
{
    0xFF, 0,
    D3DDECLUSAGE_POSITION, 0,
    D3DDECLUSAGE_POSITION, 0,
    D3DDECLUSAGE_NORMAL, 0,
    D3DDECLUSAGE_COLOR, 0,
    D3DDECLUSAGE_COLOR, 1,
    D3DDECLUSAGE_TEXCOORD, 0,
    D3DDECLUSAGE_TEXCOORD, 1,
    D3DDECLUSAGE_TEXCOORD, 2,
    D3DDECLUSAGE_TEXCOORD, 3,
    D3DDECLUSAGE_TEXCOORD, 4,
    D3DDECLUSAGE_TEXCOORD, 5,
    D3DDECLUSAGE_TEXCOORD, 6,
    D3DDECLUSAGE_TEXCOORD, 7,
    D3DDECLUSAGE_BLENDINDICES, 0,
    D3DDECLUSAGE_BLENDWEIGHT, 0
};

// ARTIST82B611A0. The SDK declaration record is exactly twelve bytes; its
// trailing padding byte is left untouched, as in the original stores.
D3DVertexDeclaration* VertexDescriptor::CreateD3DObject(VertexDescriptorData* lpData)
{
    CGS_STATIC_ASSERT((sizeof(D3DVERTEXELEMENT9) == 12), "ARTIST SDK declaration stride");
    // Sixteen elements and the terminator: ARTIST's frame is 0x140 (stwu 0x82B611A8), which holds exactly 17 declarations of 12 bytes,
    // and every field is addressed through the array (indexed stores 0x82B61230..0x82B61248 for the terminator).
    D3DVERTEXELEMENT9 laElements[17];
    const VertexElement* lpElements = lpData->maElements;
    u32 luIndex = 0;
    do
    {
        laElements[luIndex].Stream = lpElements[luIndex].muStream;
        laElements[luIndex].Offset = lpElements[luIndex].muOffset;
        laElements[luIndex].Type = lpElements[luIndex].muType;
        laElements[luIndex].Method = lpElements[luIndex].mauTail[0];
        laElements[luIndex].Usage = lpElements[luIndex].mauTail[1];
        laElements[luIndex].UsageIndex = lpElements[luIndex].mauTail[2];
        ++luIndex;
    }
    while (luIndex < lpData->muElementCount);

    laElements[luIndex].Stream = 0xFF;
    laElements[luIndex].Offset = 0;
    laElements[luIndex].Type = D3DDECLTYPE_UNUSED;
    laElements[luIndex].Method = D3DDECLMETHOD_DEFAULT;
    laElements[luIndex].Usage = D3DDECLUSAGE_POSITION;
    laElements[luIndex].UsageIndex = 0;
    lpData->mpDeclaration = D3DDevice_CreateVertexDeclaration(laElements);
    return lpData->mpDeclaration;
}

// ARTIST82B63060. The resource owns a sixteen-byte header followed by a
// compacted element table and one stride byte per retained element.
VertexDescriptorData* VertexDescriptor::Initialize(rw::Resource* lpResource,
    const Parameters* lpParameters)
{
    VertexDescriptorData* const lpData =
        static_cast<VertexDescriptorData*>(lpResource->m_baseResources[0]);
    memset(lpData, 0, 0x20);
    lpData->muType2Mask = 0;
    u32 lauStreamStrides[16];
    u32 luCount = 0;
    u32 luIndex;
    for (luIndex = 0; luIndex < 16; ++luIndex)
        lauStreamStrides[luIndex] = 0;
    for (luIndex = 0; luIndex < 16; ++luIndex)
    {
        if (lpParameters->maElements[luIndex].miOffset != VERTEXFORMAT_NA)
        {
            // ARTIST 82B630CC..82B630EC transfers the whole compact element.
            CGS_STATIC_ASSERT((sizeof(VertexElement) == sizeof(Parameters::Element)), "ARTIST vertex element width");
            lpData->maElements[luCount] = reinterpret_cast<const VertexElement&>(lpParameters->maElements[luIndex]);
            lpData->muStreamMask |= 1u << lpParameters->maElements[luIndex].mu8UsageIndex;

            const u32 luSize = VertexFormatGetStride(static_cast<VertexFormat>(lpParameters->maElements[luIndex].miOffset));
            if (lpData->maElements[luCount].muOffset >= 0x100)
            {
                // ARTIST 82B6312C keeps the low byte of the stream's running stride.
                lpData->maElements[luCount].muOffset = static_cast<u8>(lauStreamStrides[lpParameters->maElements[luIndex].mu16Stream]);
                lauStreamStrides[lpParameters->maElements[luIndex].mu16Stream] += luSize;
            }
            else
            {
                const u32 luEnd = lpData->maElements[luCount].muOffset + luSize;
                if (lauStreamStrides[lpParameters->maElements[luIndex].mu16Stream] < luEnd)
                    lauStreamStrides[lpParameters->maElements[luIndex].mu16Stream] = luEnd;
            }

            if (lpParameters->maElements[luIndex].mu8Pad1 == 0xFF)
                lpData->maElements[luCount].mauTail[1] = gauVertexFormatDefaults[lpParameters->maElements[luIndex].mu8UsageIndex * 2];
            else
                lpData->maElements[luCount].mauTail[1] = lpParameters->maElements[luIndex].mu8Pad1;
            if (lpParameters->maElements[luIndex].mu8Usage == 0xFF)
                lpData->maElements[luCount].mauTail[2] = gauVertexFormatDefaults[lpParameters->maElements[luIndex].mu8UsageIndex * 2 + 1];
            else
                lpData->maElements[luCount].mauTail[2] = lpParameters->maElements[luIndex].mu8Usage;

            if (lpParameters->maElements[luIndex].muElementClass == 2)
                lpData->muType2Mask |= 1u << lpParameters->maElements[luIndex].mu16Stream;
            ++luCount;
        }
    }

    // ARTIST 82B631D8 keeps the low byte of the count.
    lpData->muElementCount = static_cast<u8>(luCount);
    u8* lpElementStrides = lpData->GetElementStrides();
    for (luIndex = 0; luIndex < luCount; ++luIndex)
    {
        if (lpParameters->GetElementStride(luIndex) == 0)
            lpElementStrides[luIndex] = static_cast<u8>(lauStreamStrides[lpData->maElements[luIndex].muStream]);
        else
            lpElementStrides[luIndex] = lpParameters->GetElementStride(luIndex);
    }
    lpData->muInitialised = 1;
    CreateD3DObject(lpData);
    return lpData;
}

// ARTIST82B63250; DWARF vertexdescriptor.h:225 declares void Release().
void VertexDescriptor::Release(VertexDescriptorData* lpData)
{
    if (lpData->mpDeclaration != 0)
    {
        Device::UnSetResource(lpData);   // ARTIST 0x82B61F90
        lpData->mpDeclaration->Release();
        lpData->mpDeclaration = 0;
    }
}

// ARTIST 82B61260 copies the compact descriptor elements back into their
// native parameter slots, then fills the unused slots with the format sentinel.
void VertexDescriptor::GetParameters(const void* lpData, Parameters* lpParamsOut)
{
    const VertexDescriptorData* lpDescriptor = static_cast<const VertexDescriptorData*>(lpData);
    u32 luIndex;
    for (luIndex = 0; luIndex < lpDescriptor->muElementCount; ++luIndex)
        reinterpret_cast<VertexElement&>(lpParamsOut->maElements[luIndex]) = lpDescriptor->maElements[luIndex];

    for (; luIndex < 16; ++luIndex)
    {
        Parameters::Element& lrElement = lpParamsOut->maElements[luIndex];
        lrElement.mu16Stream = 0;
        lrElement.mu16Pad0 = 0xFFFF;
        lrElement.miOffset = VERTEXFORMAT_NA;
        lrElement.mu8Type = 0;
        lrElement.mu8Pad1 = 0xFF;
        lrElement.mu8Usage = 0xFF;
        lrElement.mu8UsageIndex = 0;
        lrElement.muElementClass = 0;
    }
}

// ARTIST 82B637D0. Every retained element has a 16-byte record and a stride byte.
rw::ResourceDescriptor VertexDescriptor::GetResourceDescriptor(const Parameters& lrParameters)
{
    u32 luElementCount = 0;
    for (u32 luIndex = 0; luIndex < 16; ++luIndex)
    {
        if (lrParameters.maElements[luIndex].miOffset != VERTEXFORMAT_NA)
            ++luElementCount;
    }

    const u32 luSize = offsetof(VertexDescriptorData, maElements)
        + (sizeof(VertexElement) + sizeof(u8)) * luElementCount;
    return rw::ResourceDescriptor(luSize, 4);
}

// ARTIST 82B61310 includes a four-byte declaration using the SDK RGBA swizzle.
// Keep the stride decoder visible to the descriptor builder, whose native call
// at 82B63108 preserves live volatile registers across this specific callee.
static const DWORD KU_VERTEX_RGBA =
    MAKED3DDECLTYPE(GPUVERTEXFORMAT_8_8_8_8, GPUENDIAN_8IN32, GPUVERTEXSIGN_UNSIGNED,
                   GPUNUMFORMAT_FRACTION, GPUSWIZZLE_RGBA);

// Only the declaration words selected by ARTIST have a native stride here.
u32 VertexFormatGetStride(VertexFormat format)
{
    switch (static_cast<D3DDECLTYPE>(format))
    {
    case D3DDECLTYPE_FLOAT1: return 4;
    case D3DDECLTYPE_FLOAT2: return 8;
    case D3DDECLTYPE_FLOAT3: return 12;
    case D3DDECLTYPE_FLOAT4: return 16;
    case D3DDECLTYPE_INT1: return 4;
    case D3DDECLTYPE_INT2: return 8;
    case D3DDECLTYPE_INT4: return 16;
    case D3DDECLTYPE_UINT1: return 4;
    case D3DDECLTYPE_UINT2: return 8;
    case D3DDECLTYPE_UINT4: return 16;
    case D3DDECLTYPE_INT1N: return 4;
    case D3DDECLTYPE_INT2N: return 8;
    case D3DDECLTYPE_INT4N: return 16;
    case D3DDECLTYPE_UINT1N: return 4;
    case D3DDECLTYPE_UINT2N: return 8;
    case D3DDECLTYPE_UINT4N: return 16;
    case D3DDECLTYPE_D3DCOLOR: return 4;
    case D3DDECLTYPE_UBYTE4: return 4;
    case D3DDECLTYPE_BYTE4: return 4;
    case D3DDECLTYPE_UBYTE4N: return 4;
    case D3DDECLTYPE_BYTE4N: return 4;
    case D3DDECLTYPE_SHORT2: return 4;
    case D3DDECLTYPE_SHORT4: return 8;
    case D3DDECLTYPE_USHORT2: return 4;
    case D3DDECLTYPE_USHORT4: return 8;
    case D3DDECLTYPE_SHORT2N: return 4;
    case D3DDECLTYPE_SHORT4N: return 8;
    case D3DDECLTYPE_USHORT2N: return 4;
    case D3DDECLTYPE_USHORT4N: return 8;
    case D3DDECLTYPE_UDEC3: return 4;
    case D3DDECLTYPE_DEC3: return 4;
    case D3DDECLTYPE_UDEC3N: return 4;
    case D3DDECLTYPE_DEC3N: return 4;
    case D3DDECLTYPE_UDEC4: return 4;
    case D3DDECLTYPE_DEC4: return 4;
    case D3DDECLTYPE_UDEC4N: return 4;
    case D3DDECLTYPE_DEC4N: return 4;
    case D3DDECLTYPE_UHEND3: return 4;
    case D3DDECLTYPE_HEND3: return 4;
    case D3DDECLTYPE_UHEND3N: return 4;
    case D3DDECLTYPE_HEND3N: return 4;
    case D3DDECLTYPE_UDHEN3: return 4;
    case D3DDECLTYPE_DHEN3: return 4;
    case D3DDECLTYPE_UDHEN3N: return 4;
    case D3DDECLTYPE_DHEN3N: return 4;
    case D3DDECLTYPE_FLOAT16_2: return 4;
    case D3DDECLTYPE_FLOAT16_4: return 8;
    case KU_VERTEX_RGBA: return 4;
    default: return 0;
    }
}

}
