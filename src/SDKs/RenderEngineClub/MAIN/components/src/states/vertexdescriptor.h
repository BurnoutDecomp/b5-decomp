#pragma once

#include "types.hpp"
#include <cstddef>
#include "rw/rwcore_structs.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexformat.h"   // renderengine::VertexFormat (SetElementFormat)

struct D3DVertexDeclaration;

namespace renderengine
{
    typedef ::D3DVertexDeclaration D3DVertexDeclaration;

    struct VertexElement
    {
        u16 muStream;
        u16 muOffset;
        u32 muType;
        u8 mauTail[4];
        u32 muReserved0C;
    };

    // ARTIST header followed by count*16 element bytes and count stride bytes.
    struct VertexDescriptorData
    {
        D3DVertexDeclaration* mpDeclaration;
        u32 muStreamMask;
        u16 muElementCount;
        u16 muInitialised;
        u16 muType2Mask;
        u16 muPad0E;
        VertexElement maElements[1];

        const u8* GetElementStrides() const
        {
            return reinterpret_cast<const u8*>(maElements + muElementCount);
        }
        u8* GetElementStrides()
        {
            return reinterpret_cast<u8*>(maElements + muElementCount);
        }
    };

    struct VertexDescriptorWrapper
    {
        VertexDescriptorData* mpData;
    };

    class VertexDescriptor
    {
    public:
        // DecFIGS vertexdescriptor.h:64 / :149. The Xenon element type is the index of gauVertexFormatDefaults (ARTIST
        // 0x8214AD50, read by VertexDescriptor::Initialize 0x82B63060 with the type as index): 0 has no usage (the
        // Parameters constructor's default type, 0x82276870), 1 POSITION, 3 NORMAL, 4 / 5 COLOR 0 / 1, 6..13 TEXCOORD
        // 0..7, 14 BLENDINDICES, 15 BLENDWEIGHT. ARTIST's stores attest 1 / 4 / 6 for the position, colour and UV
        // elements of the immediate-mode vertices (Im3d / Im2d / Skid / Lion Construct, 0x8228E8E0..0x8228E93C); the
        // other enumerators are DecFIGS' names of the types whose D3D usage the table gives, and the PS3 numbering
        // (XYZ 0, TEX0 8, NA 255) does not apply. ELEMENTCLASS_PERINSTANCE is the class Initialize tests for (== 2,
        // its stream mask); the constructor's default is PERVERTEX.
        enum ElementType
        {
            ELEMENTTYPE_NA = 0,
            ELEMENTTYPE_XYZ = 1,
            ELEMENTTYPE_NORMAL = 3,
            ELEMENTTYPE_VERTEXCOLOR = 4,
            ELEMENTTYPE_SPECULAR = 5,
            ELEMENTTYPE_TEX0 = 6,
            ELEMENTTYPE_TEX1 = 7,
            ELEMENTTYPE_TEX2 = 8,
            ELEMENTTYPE_TEX3 = 9,
            ELEMENTTYPE_TEX4 = 10,
            ELEMENTTYPE_TEX5 = 11,
            ELEMENTTYPE_TEX6 = 12,
            ELEMENTTYPE_TEX7 = 13,
            ELEMENTTYPE_INDICES = 14,
            ELEMENTTYPE_WEIGHTS = 15
        };

        enum ElementClass
        {
            ELEMENTCLASS_NA = 0,
            ELEMENTCLASS_PERVERTEX = 1,
            ELEMENTCLASS_PERINSTANCE = 2
        };

        class Parameters
        {
        public:
            // Legacy names are retained except for the original u32 class word.
            // Native lanes: stream, offset, format, method, usage, usageIndex,
            // elementType, elementClass. ARTIST constructor82276870 stores them.
            // What each word is (the constructor's defaults, per element: sth 0 at +0, sth 0xFFFF at +2, stw -1 at +4,
            // stb 0 / 0xFF / 0xFF / 0 at +8..+0xB, stw 1 at +0xC, and a zero stride byte at +0x100 + index): +0 the
            // stream, +2 the element offset (mu16Pad0), +4 the VertexFormat word (miOffset; the immediate-mode
            // descriptors store D3D declaration words there, VertexFormatGetStride reads it as one), +8 the D3D method,
            // +9 the D3D usage and +0xA its index (0xFF takes the element type's default from gauVertexFormatDefaults),
            // +0xB the ELEMENT TYPE (mu8UsageIndex, a legacy name: Initialize 0x82B63060 reads it as that table's index
            // and as the stream-mask bit), +0xC the element class.
            struct Element
            {
                u16 mu16Stream;
                u16 mu16Pad0;
                s32 miOffset;
                u8 mu8Type;
                u8 mu8Pad1;
                u8 mu8Usage;
                u8 mu8UsageIndex;
                u32 muElementClass;
            };

            Parameters();
            Element maElements[16];
            u8 maElementFlags[16];

            // DecFIGS vertexdescriptor.h:193..:205 (renderengine::VertexDescriptor::Parameters): the per-element
            // setters and getters the immediate-mode descriptor builders expand inline (FillVertexDescriptorParameters,
            // _compile/CgsGraphicsUnity.cpp:5185 lists SetElementStream / Offset / Format / Type). ARTIST keeps no
            // out-of-line copy. Where each one stores (the stores of the Lion blend constructor 0x8228E8E0..0x8228E93C:
            // one sth at +0, one sth at +2, one stw at +4 and one stb at +0xB per element, nothing at +8..+0xA): the
            // stream, the element offset, the format word and the element type; the class goes to +0xC and the stride
            // to the byte array at +0x100 that Initialize reads as the per-element stride overrides.
            void SetElementStream(u32 luIndex, u32 luStream) { maElements[luIndex].mu16Stream = static_cast<u16>(luStream); }
            void SetElementOffset(u32 luIndex, u32 luOffset) { maElements[luIndex].mu16Pad0 = static_cast<u16>(luOffset); }
            void SetElementFormat(u32 luIndex, VertexFormat leFormat) { maElements[luIndex].miOffset = leFormat; }
            void SetElementType(u32 luIndex, ElementType leType) { maElements[luIndex].mu8UsageIndex = static_cast<u8>(leType); }
            void SetElementStride(u32 luIndex, u32 luStride) { maElementFlags[luIndex] = static_cast<u8>(luStride); }
            void SetElementClass(u32 luIndex, ElementClass leClass) { maElements[luIndex].muElementClass = leClass; }

            u32 GetElementStream(u32 luIndex) const { return maElements[luIndex].mu16Stream; }
            u32 GetElementOffset(u32 luIndex) const { return maElements[luIndex].mu16Pad0; }
            VertexFormat GetElementFormat(u32 luIndex) const { return static_cast<VertexFormat>(maElements[luIndex].miOffset); }
            ElementType GetElementType(u32 luIndex) const { return static_cast<ElementType>(maElements[luIndex].mu8UsageIndex); }
            u32 GetElementStride(u32 luIndex) const { return maElementFlags[luIndex]; }
            ElementClass GetElementClass(u32 luIndex) const { return static_cast<ElementClass>(maElements[luIndex].muElementClass); }
        };

        static void GetParameters(const void* lpData, Parameters* lpParamsOut);
        static rw::ResourceDescriptor GetResourceDescriptor(const Parameters& lrParameters);
        static VertexDescriptorData* Initialize(rw::Resource* lpResource, const Parameters* lpParameters);
        static D3DVertexDeclaration* CreateD3DObject(VertexDescriptorData* lpData);
        static void Release(VertexDescriptorData* lpData);
    };

    CGS_STATIC_ASSERT((sizeof(VertexElement) == 0x10), "X360 parsed vertex element");
    CGS_STATIC_ASSERT((offsetof(VertexDescriptorData, muElementCount) == 8), "X360 element count");
    CGS_STATIC_ASSERT((offsetof(VertexDescriptorData, maElements) == 0x10), "X360 variable element tail");
    CGS_STATIC_ASSERT((sizeof(VertexDescriptor::Parameters::Element) == 16), "X360 vertex parameter element");
    CGS_STATIC_ASSERT((offsetof(VertexDescriptor::Parameters::Element, muElementClass) == 12), "X360 u32 element class");
    CGS_STATIC_ASSERT((sizeof(VertexDescriptor::Parameters) == 0x110), "X360 vertex parameters");
    CGS_STATIC_ASSERT((offsetof(VertexDescriptor::Parameters, maElementFlags) == 0x100), "X360 vertex stride overrides");

    extern const u8 gauVertexFormatDefaults[16 * 2];
}
