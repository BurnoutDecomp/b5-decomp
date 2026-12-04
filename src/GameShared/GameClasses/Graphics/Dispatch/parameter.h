#pragma once

#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::ResourceDescriptor
#include "GameShared/GameClasses/Graphics/Dispatch/parametersemantic.h"

// Shader::ParameterBlock, DWARF parameter.h:67: the data members are the whole DWARF set in declaration order
// (three words); the methods are the ones a recovered body calls.

namespace Shader
{
    struct ParameterBlock
    {
        // parameter.h:83.
        struct Parameters
        {
            ParameterSemanticBlock* pSemanticBlock;   // h:84   +0x00
        };

        // h:88. A static: ARTIST 0x827F78C8 takes the result in r3 and the Parameters reference in r4.
        static rw::ResourceDescriptor GetResourceDescriptor(const Parameters& lrParameters);

    protected:
        ParameterSemanticBlock* mpSemanticBlock;   // h:126   +0x00
        uint32_t*               mpParameterBlock;  // h:127   +0x04
        uint32_t                mDataSize;         // h:128   +0x08
    };
}
