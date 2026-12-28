#pragma once

#include "types.hpp"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // Vector3Template, Vector2Template

// BrnGraphics::Im3dSkyDomeVertex - the vertex used by the immediate-mode 3D sky-dome renderer
// (CgsGraphics::ImRenderer<BrnGraphics::Im3dSkyDomeVertex>, driven by BrnSkyDomeManager::Render /
// RenderToEnvironmentMap).
//
// Descriptor elements the X360 renderer Construct builds (BURNOUT_X360_ARTIST.XEX @ 0x82404CF8):
//   element[0]: stream 0, byte-offset 0,  type-word 0x2A23B9  -> the ray direction   @ off 0
//   element[1]: stream 0, byte-offset 12, type-word 0x2C23A5  -> the two distances   @ off 12
// Both type-words are GENERIC -- BrnSunCorona::Construct stores the identical pair for a totally
// different vertex format -- so they do not by themselves pin the second element's width.
//
// The second element is a FLOAT2, which makes the vertex 20 bytes. Four independent sources agree,
// and together they corrected the earlier 16-byte "packed u32" model of this struct (which would
// have mis-strided every sky-dome vertex fetch):
//   1. BrnSkyDomeManager::CreateGeometry @0x824076D8 sizes the vertex buffer at 20 * vertexCount
//      and writes FIVE floats per vertex (see BrnSkyDomeManager.cpp).
//   2. The DecFIGS DWARF (GameSource/Graphics/ImmediateMode/BrnSkyDomeVertex.h:41-44) names the
//      two members `Vector3 mDirection` + `Vector2U_32 mDistances` -- 12 + 8 bytes.
//   3. FillVertexDescriptorParameters sets element[1]'s format to VERTEXFORMAT_FLOAT2 and its type
//      to ELEMENTTYPE_TEX0, at offset sizeof(float3).
//   4. The sky-dome vertex shader takes its input as
//         float3 direction : POSITION;   float2 distanceAndLength : TEXCOORD0;
//
// The two distances are exactly what CreateGeometry computes per vertex: the ray-sphere distance
// along the dome normal, and that normal's XZ-plane length -- hence the shader's "distanceAndLength".
namespace BrnGraphics
{
    struct Im3dSkyDomeVertex
    {
        rw::math::fpu::Vector3Template<f32> mDirection;   // BrnSkyDomeVertex.h:43; the unit direction of the vertex
        rw::math::fpu::Vector2Template<f32> mDistances;   // BrnSkyDomeVertex.h:44; ray-sphere distance, XZ length

        // DWARF BrnSkyDomeVertex.h:46, inlined into ImRenderer<Im3dSkyDomeVertex>::Construct (ARTIST 0x82404D48..0x82404DA8).
        static void FillVertexDescriptorParameters(renderengine::VertexDescriptor::Parameters& lVertexDescriptorParameters)
        {
            lVertexDescriptorParameters.maElements[0].mu16Stream    = 0;
            lVertexDescriptorParameters.maElements[0].mu16Pad0      = 0;
            lVertexDescriptorParameters.maElements[0].miOffset      = 0x2A23B9;
            lVertexDescriptorParameters.maElements[0].mu8Type       = 0;
            lVertexDescriptorParameters.maElements[0].mu8Pad1       = 0;
            lVertexDescriptorParameters.maElements[0].mu8Usage      = 0;
            lVertexDescriptorParameters.maElements[0].mu8UsageIndex = 1;

            lVertexDescriptorParameters.maElements[1].mu16Stream    = 0;
            lVertexDescriptorParameters.maElements[1].mu16Pad0      = 12;
            lVertexDescriptorParameters.maElements[1].miOffset      = 0x2C23A5;
            lVertexDescriptorParameters.maElements[1].mu8Type       = 0;
            lVertexDescriptorParameters.maElements[1].mu8UsageIndex = 6;
            lVertexDescriptorParameters.maElements[1].mu8Pad1       = 5;
            lVertexDescriptorParameters.maElements[1].mu8Usage      = 0;
        }
    };

    // The stride BrnSkyDomeManager::CreateGeometry allocates (20 * vertexCount).
    CGS_STATIC_ASSERT((sizeof(Im3dSkyDomeVertex) == 20),
                  "Im3dSkyDomeVertex is the 20-byte float3 + float2 sky-dome vertex");
}
