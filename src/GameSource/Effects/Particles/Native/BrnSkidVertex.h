// GameSource/Effects/Particles/Native/BrnSkidVertex.h
//
// BrnGraphics::SkidVertex -- the skid-trail decal vertex (a Vector3 position + a Vector4
// UV/time/alpha attribute) and its writing iterator, feeding the
// CgsGraphics::ImRenderer<BrnGraphics::SkidVertex> instantiation TU (BrnSkidVertex.cpp).
//
// DWARF AUTHORITY (DecFIGS dumps -- GameSource/Effects/Particles/Native/BrnSkidVertex.h):
//   BrnSkidVertex.h:45  struct BrnGraphics::SkidVertex {
//                           Vector3 mv3Pos;          // :47
//                           Vector4 mv4UvTimeAlpha;  // :48
//                           void FillVertexDescriptorParameters(
//                               renderengine::VertexDescriptor::Parameters&); // :50
//                       }
//   BrnSkidVertex.h:64  struct SkidVertex::VertexIterator : public VertexIteratorBaseClass {
//                           void Write(const BrnGraphics::SkidVertex&); // :68
//                           uint32_t GetStride();                       // :75
//                       }
//
// Vector3 / Vector4 are the 16-byte rw::math::vpu types (BrnCommonTypes.h), so the in-memory
// SkidVertex is 32 bytes (position 16 + attribute 16). The GPU stream stride the Render path submits
// is 28 bytes (li r6, 0x1C in ImRenderer<SkidVertex>::Render @ 0x8228E068): pos.xyz (12) + uv/time/
// alpha.xyzw (16), skipping the position's w-pad lane. Only the SkidVertex member bodies of
// ImRenderer<SkidVertex> (AddProgram / BeginRendering / Construct / Render / SetProgram) live in the
// .cpp; the descriptor element words / offsets / stride all come from the X360 asm immediates.
#pragma once

#include "types.hpp"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/drvvertexiterator.h"   // VertexIteratorBaseClass
#include "BrnCommonTypes.h"   // Vector3 / Vector4 (rw::math::vpu)
// renderengine::VertexDescriptor::Parameters is named (by reference) in the declaration
// of FillVertexDescriptorParameters below, so the full descriptor type must be visible.
namespace BrnGraphics
{
    // BrnSkidVertex.h:45 (DWARF). The skid-trail decal vertex.
    struct SkidVertex
    {
        Vector3 mv3Pos;          // BrnSkidVertex.h:47  (+0x00, 16-byte vpu; xyz meaningful)
        Vector4 mv4UvTimeAlpha;  // BrnSkidVertex.h:48  (+0x10, uv.xy + time + alpha packed in a Vector4)

        // BrnSkidVertex.h:64, Write :68, GetStride :75. ARTIST expands it in ImRenderer<SkidVertex>::Render 0x8228E068: a 28-byte
        // stream vertex (0x8228E11C), the position's three lanes, then the four of the packed vector (0x8228E154..0x8228E1B8).
        struct VertexIterator : public renderengine::VertexIteratorBaseClass
        {
            void Write(const SkidVertex& lValue)
            {
                // Every lane is read out before the first store of its vector (0x8228E15C..0x8228E168, 0x8228E190..0x8228E19C). DWARF has
                // only the PS3 body of this function, so the names of the seven are ours.
                const __vector4 lX = __vspltw(lValue.mv3Pos.mV, 0);
                const __vector4 lY = __vspltw(lValue.mv3Pos.mV, 1);
                const __vector4 lZ = __vspltw(lValue.mv3Pos.mV, 2);
                __stvewx(lX, static_cast<u8*>(m_dest) + 4, 0);
                __stvewx(lY, static_cast<u8*>(m_dest) + 8, 0);
                __stvewx(lZ, static_cast<u8*>(m_dest) + 12, 0);
                m_dest = static_cast<u8*>(m_dest) + sizeof(renderengine::VertexTypeFloat3);

                const __vector4 lU     = __vspltw(lValue.mv4UvTimeAlpha.mV, 0);
                const __vector4 lV     = __vspltw(lValue.mv4UvTimeAlpha.mV, 1);
                const __vector4 lTime  = __vspltw(lValue.mv4UvTimeAlpha.mV, 2);
                const __vector4 lAlpha = __vspltw(lValue.mv4UvTimeAlpha.mV, 3);
                __stvewx(lU, static_cast<u8*>(m_dest) + 4, 0);
                __stvewx(lV, static_cast<u8*>(m_dest) + 8, 0);
                __stvewx(lTime, static_cast<u8*>(m_dest) + 12, 0);
                __stvewx(lAlpha, static_cast<u8*>(m_dest) + 16, 0);
                m_dest = static_cast<u8*>(m_dest) + sizeof(renderengine::VertexTypeFloat4);
            }

            static u32 GetStride() { return sizeof(renderengine::VertexTypeFloat3) + sizeof(renderengine::VertexTypeFloat4); }
        };

        // BrnSkidVertex.h:50 -- fill the vertex-descriptor parameter block for the skid stream. The
        // X360 ImRenderer<SkidVertex>::Construct inlines this (no out-of-line body attested for this
        // TU), so it is declaration-only here.
        // DWARF FillVertexDescriptorParameters, inlined into ImRenderer<SkidVertex>::Construct (0x8228E228..0x8228E26C).
        static void FillVertexDescriptorParameters(renderengine::VertexDescriptor::Parameters& lVertexDescriptorParameters)
        {
            lVertexDescriptorParameters.SetElementStream(0, 0);
            lVertexDescriptorParameters.SetElementOffset(0, 0);
            lVertexDescriptorParameters.SetElementFormat(0, renderengine::VERTEXFORMAT_FLOAT3);
            lVertexDescriptorParameters.SetElementType(0, renderengine::VertexDescriptor::ELEMENTTYPE_XYZ);
            lVertexDescriptorParameters.SetElementStream(1, 0);
            lVertexDescriptorParameters.SetElementOffset(1, 12);
            lVertexDescriptorParameters.SetElementFormat(1, renderengine::VERTEXFORMAT_FLOAT4);
            lVertexDescriptorParameters.SetElementType(1, renderengine::VertexDescriptor::ELEMENTTYPE_TEX0);
        }
    };
}
