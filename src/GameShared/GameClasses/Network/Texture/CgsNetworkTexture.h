#pragma once
#include <cstddef>
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelformat.h"

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT (ClearPixels)
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"     // CgsCore::MemSet (ClearPixels)
// CgsNetwork::NetworkTexture - a network-transmissible texture: a pixel buffer plus its
// dimensions and pixel format. The image-manager debug component holds two of these by value
// (the encoded / DXT-compressed mugshot buffers), and the network image converter / unpacker
// read their geometry to resize and blit them.
//
// Layout recovered from the DecFIGS DWARF (CgsNetworkTexture.h, gated on the X360 ledger) and
// confirmed against the X360 ARTIST member loads in CgsNetworkImageConverter (offsets +0x04
// miBitsPerPixel, +0x08 miWidth, +0x0C miHeight, +0x10 mFormat, +0x14 mpcTexture). Pointers
// are native four-byte words; the object is28 bytes.
//
// The trivial geometry getters (GetWidth/GetHeight/GetFormat/GetTexture/GetTextureSize/
// GetBitsPerPixel()/IsUncompressedYUV) are NOT in the X360 function set: the compiler inlined
// them everywhere, so they are defined inline here. The non-trivial methods that ARE attested
// (GetStride, GetWidthInBlocks, GetHeightInBlocks, GetBitsPerPixel(PixelFormat), CopyPixelData,
// Construct/Destruct/Prepare/Release) are declared; their bodies link from the NetworkTexture TU.

namespace CgsMemory { class HeapMalloc; }   // pointer-only owner (CgsHeapMalloc.h)

namespace CgsNetwork
{
    class NetworkTexture
    {
    public:
        void Construct();
        bool Prepare(CgsMemory::HeapMalloc* lpHeapMalloc, s32 liWidth, s32 liHeight,
                     renderengine::PixelFormat lFormat);
        bool Prepare(char* lacTextureBuffer, s32 liTextureBufferSize, s32 liWidth, s32 liHeight,
                     renderengine::PixelFormat lFormat);
        bool Release();
        void Destruct();

        s32 GetHeight() const                       { return miHeight; }
        s32 GetWidth() const                        { return miWidth; }
        s32 GetBitsPerPixel() const                 { return miBitsPerPixel; }
        s32 GetStride() const;
        renderengine::PixelFormat GetFormat() const { return mFormat; }
        char* GetTexture()                          { return mpcTexture; }
        char* GetTexture() const                    { return mpcTexture; }
        s32 GetTextureSize() const                  { return (miWidth * miHeight * miBitsPerPixel + 7) / 8; }
        // DWARF CgsNetworkTexture.h:109, header-inline: ARTIST expands it in GameStateImageManagerBase::Prepare
        // 0x8236D858 with its assert on this header ("mpcTexture", line 227, 0x8236D8BC) and the XDK memset
        // (CgsCore::MemSet, DWARF call list of the BrnGameStateUnity entry) over GetTextureSize() bytes.
        void ClearPixels()
        {
            CGS_ASSERT_AT(mpcTexture, "mpcTexture",
                          "..\\..\\..\\GameShared\\GameClasses\\Network/CgsNetworkTexture.h", 227);
            CgsCore::MemSet(mpcTexture, 0, static_cast<size_t>(GetTextureSize()));
        }
        void SetIsUncompressedYUV(bool lbIsUncompressedYUV) { mbIsUncompressedYUV = lbIsUncompressedYUV; }
        bool IsUncompressedYUV() const              { return mbIsUncompressedYUV; }
        s32 GetWidthInBlocks() const;
        s32 GetHeightInBlocks() const;
        void CopyPixelData(const char* lpcPixelData, s32 liDataSizeInBytes,
                           renderengine::PixelFormat lePixelFormat);

    private:
        s32 GetBitsPerPixel(renderengine::PixelFormat lFormat);

        CgsMemory::HeapMalloc*    mpHeapMalloc;                 // +0x00 owning heap (null = caller buffer)
        s32                       miBitsPerPixel;               // +0x04
        s32                       miWidth;                      // +0x08
        s32                       miHeight;                     // +0x0C
        renderengine::PixelFormat mFormat;                      // +0x10
        char*                     mpcTexture;                   // +0x14 pixel buffer
        bool                      mbTextureAllocatedFromHeap;   // +0x18
        bool                      mbIsUncompressedYUV;          // +0x19

        static void AssertNativeLayout()
        {
            CGS_STATIC_ASSERT((sizeof(NetworkTexture) == 28), "X360 network texture size");
            CGS_STATIC_ASSERT((offsetof(NetworkTexture, mFormat) == 0x10), "X360 pixel format");
            CGS_STATIC_ASSERT((offsetof(NetworkTexture, mpcTexture) == 0x14), "X360 pixel buffer");
            CGS_STATIC_ASSERT((offsetof(NetworkTexture, mbIsUncompressedYUV) == 0x19), "X360 YUV flag");
        }
    };
}
