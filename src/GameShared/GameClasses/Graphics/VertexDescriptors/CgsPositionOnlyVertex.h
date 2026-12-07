#pragma once
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"

#include "types.hpp"
#include "BrnCommonTypes.h"  // Vector3 (rw::math::vpu::Vector3)

namespace renderengine
{
    class VertexDescriptor;
}

// CgsGraphics::PositionOnlyVertex - the position-only vertex used by the depth/occlusion
// immediate-mode 3D renderer (CgsGraphics::Im3dZOnly, the debug-line / occludee bounding-box
// path). Layout from the DecFIGS DWARF (CgsPositionOnlyVertex.h:42/44):
//   Vector3 mv3Pos;   // +0x00 (the only attested member)
// The vertex carries no colour / texcoord - it feeds a position-only vertex descriptor (the
// X360 Construct inlines FillVertexDescriptorParameters, building a single 16-byte position
// element; see CgsIm3dZOnly.cpp).
namespace CgsGraphics
{
    struct PositionOnlyVertex
    {
        Vector3 mv3Pos;  // DWARF CgsPositionOnlyVertex.h:44

        // DecFIGS CgsPositionOnlyVertex.h and ARTIST 0x827F89F4-0x827F8A28.
        static void FillVertexDescriptorParameters(renderengine::VertexDescriptor::Parameters& lVertexDescriptorParameters)
        {
            lVertexDescriptorParameters.maElements[0].mu16Stream    = 0;
            lVertexDescriptorParameters.maElements[0].mu16Pad0      = 0;
            lVertexDescriptorParameters.maElements[0].miOffset      = 0x2A23B9;
            lVertexDescriptorParameters.maElements[0].mu8Type       = 0;
            lVertexDescriptorParameters.maElements[0].mu8Pad1       = 0;
            lVertexDescriptorParameters.maElements[0].mu8Usage      = 0;
            lVertexDescriptorParameters.maElements[0].mu8UsageIndex = 1;
        }
    };
}
