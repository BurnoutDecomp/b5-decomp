#include "GameShared/GameClasses/Graphics/Dispatch/parametersemantic.h"

// ARTIST 0x827F7958 (DWARF parametersemantic.h:104). A static that takes the Parameters block by reference and
// returns the descriptor by value (the result pointer arrives in r3, the block in r4).

namespace Shader
{
    // The size is the 16-byte header and 28 bytes per semantic (sizeof(ParameterSemantic), rounded up to 16),
    // plus every semantic-name and namespace-name size, each rounded up to 16. The descriptor is
    // ResourceDescriptor(size, 16).
    rw::ResourceDescriptor ParameterSemanticBlock::GetResourceDescriptor(const Parameters& lrParameters)
    {
        const unsigned int luCount = lrParameters.count;
        unsigned int luSize = ((sizeof(ParameterSemantic) * luCount + 15) & ~15u) + 16;
        for (unsigned int luIndex = 0; luIndex < luCount; ++luIndex)
            luSize += (lrParameters.semanticNameSize[luIndex] + 15) & ~15u;
        for (unsigned int luIndex = 0; luIndex < luCount; ++luIndex)
            luSize += (lrParameters.namespaceNameSize[luIndex] + 15) & ~15u;
        return rw::ResourceDescriptor(luSize, 16);
    }
}
