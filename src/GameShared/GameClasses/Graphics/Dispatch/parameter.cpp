#include "GameShared/GameClasses/Graphics/Dispatch/parameter.h"

// ARTIST 0x827F78C8 (DWARF parameter.h:88). A static that takes the Parameters block by reference and returns
// the descriptor by value (the result pointer arrives in r3, the block in r4).

namespace Shader
{
    // The size is the 16-byte header and, for every semantic of the block, 4 bytes per element
    // (stride * count), then 1024 bytes more rounded up to 16. The descriptor is ResourceDescriptor(size, 16).
    rw::ResourceDescriptor ParameterBlock::GetResourceDescriptor(const Parameters& lrParameters)
    {
        const ParameterSemanticBlock* lpSemanticBlock = lrParameters.pSemanticBlock;
        unsigned int luSize = 16;
        for (unsigned int luIndex = 0; luIndex < lpSemanticBlock->GetCount(); ++luIndex)
        {
            const ParameterSemantic& lrSemantic = lpSemanticBlock->GetSemantics()[luIndex];
            luSize += 4u * (lrSemantic.m_uStride * lrSemantic.m_uNum);
        }
        luSize = (luSize + 1039) & ~15u;
        return rw::ResourceDescriptor(luSize, 16);
    }
}
