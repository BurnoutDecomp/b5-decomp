#pragma once

#include "types.hpp"
#include <xtl.h>
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelformat.h"

#include "rw/rwcore_structs.h"

namespace renderengine
{
class Texture;

class PixelBuffer : public D3DSurface
{
public:
    enum Type { TYPE_NA = -1, TYPE_RENDERTARGET = 0, TYPE_DEPTHSTENCIL = 1 };
    enum { FLAG_DONTALLOCATE = 1 };
    struct Parameters
    {
        // DWARF pixelbuffer.h:70..:95. ARTIST stores the exponent bias, which no setter writes, before the other fields
        // (0x824035EC, 0x82403738): it comes from the constructor.
        Parameters()
        {
            type = TYPE_RENDERTARGET;
            flags = 0;
            width = 0;
            height = 0;
            format = PIXELFORMAT_NA;
            multiSampleType = D3DMULTISAMPLE_NONE;
            colorExpBias = 0;
        }
        void SetType(Type leType) { type = leType; }
        void SetFlags(u32 luFlags) { flags = luFlags; }
        void SetWidth(u32 luWidth) { width = luWidth; }
        void SetHeight(u32 luHeight) { height = luHeight; }
        void SetFormat(PixelFormat leFormat) { format = leFormat; }
        void SetMultiSampleType(D3DMULTISAMPLE_TYPE leType) { multiSampleType = leType; }

        Type type;
        u32 flags;
        u32 width;
        u32 height;
        PixelFormat format;
        D3DMULTISAMPLE_TYPE multiSampleType;
        s32 colorExpBias;
    };

    // Header-inline: ARTIST has no out-of-line copy and expands it in Target::CreateColor (0x824035E4..0x82403654)
    // and Target::CreateDepth (0x82403730..0x824037A8).
    static rw::ResourceDescriptor GetResourceDescriptor(const Parameters&)
    {
        return rw::ResourceDescriptor(sizeof(PixelBuffer), 4);
    }
    static PixelBuffer* Initialize(const rw::Resource&, const Parameters&);
    void Xbox2SetBaseEDRAM(s16 base);
    void Xbox2SetBaseHierarchicalZ(u32 base);
    bool Xbox2ResolveTo(Texture*, u32 flags, u32 x, u32 y, u32 destLevel,
        u32 destSlice, const D3DVECTOR4* clearColor, float clearZ, u32 clearStencil);

protected:
    Type m_type;
};

CGS_STATIC_ASSERT((sizeof(D3DSurface) == 0x30), "ARTIST SDK surface");
CGS_STATIC_ASSERT((sizeof(PixelBuffer) == 0x34), "ARTIST pixel buffer");
CGS_STATIC_ASSERT((sizeof(PixelBuffer::Parameters) == 0x1C), "ARTIST pixel parameters");
}
