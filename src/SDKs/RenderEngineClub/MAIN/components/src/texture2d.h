#pragma once
#include "SDKs/RenderEngineClub/MAIN/components/src/texture.h"

namespace renderengine
{
class Texture2D : public Texture
{
public:
    // Five words read by ARTIST 82B610D8 and 82B62E78. Depth belongs only
    // to Texture::Parameters; a 2D texture always supplies depth one.
    struct Parameters
    {
        u32 muFlags;
        u32 muWidth;
        u32 muHeight;
        u32 muNumLevels;
        PixelFormat meFormat;

        // DWARF texture.h:68 / :81-:87 (Texture::Parameters::Parameters and its setters; the PS3 dump
        // is the older layout with type / depth / pitch). ARTIST 0x82451560 (NetworkPlayerImageRenderer::
        // Prepare) keeps the constructor's five zero stores of two parameter blocks live across the
        // GetResourceDescriptor call that precedes their setters (0x824515D8..0x824516AC), so the
        // 5-word X360 block zero-fills in its constructor.
        Parameters() : muFlags(0), muWidth(0), muHeight(0), muNumLevels(0), meFormat(static_cast<PixelFormat>(0)) {}
        void SetFlags(u32 luFlags) { muFlags = luFlags; }
        void SetWidth(u32 luWidth) { muWidth = luWidth; }
        void SetHeight(u32 luHeight) { muHeight = luHeight; }
        void SetMipLevels(u32 luMipLevels) { muNumLevels = luMipLevels; }
        void SetFormat(PixelFormat leFormat) { meFormat = leFormat; }
    };
    typedef rw::ResourceDescriptor ResourceDescriptor;
    static ResourceDescriptor GetResourceDescriptor(const Parameters&);
    static Texture2D* Initialize(const rw::Resource&, const Parameters&);
    static u32 Xbox2GetPhysicalMemorySize(const Parameters&);
};
CGS_STATIC_ASSERT((sizeof(Texture2D) == 0x34), "ARTIST 2D texture header");
CGS_STATIC_ASSERT((sizeof(Texture2D::Parameters) == 20), "ARTIST 2D texture parameters");
CGS_STATIC_ASSERT((offsetof(Texture2D::Parameters, meFormat) == 16), "ARTIST 2D format");
}
