#pragma once

#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::ResourceDescriptor

// Shader::ParameterSemantic / ParameterSemanticBlock, DWARF parametersemantic.h:73 / :90. The data members are the
// whole DWARF set in declaration order (the block is three words, a semantic 28 bytes: ARTIST 0x827F7958 steps the
// semantics by 0x1C and reads the stride byte at +0x1A and the count halfword at +0x18); the methods are the ones
// a recovered body calls.

namespace Shader
{
    // parametersemantic.h:73.
    struct ParameterSemantic
    {
        void*       m_hParameter;   // h:75   +0x00
        const char* m_Namespace;    // h:76   +0x04
        uint32_t    m_NamespaceId;  // h:77   +0x08
        const char* m_Semantic;     // h:78   +0x0C
        uint32_t    m_SemanticId;   // h:79   +0x10
        void*       m_pData;        // h:80   +0x14
        uint16_t    m_uNum;         // h:81   +0x18
        uint8_t     m_uStride;      // h:82   +0x1A
        uint8_t     m_uType;        // h:83   +0x1B
    };

    // parametersemantic.h:90.
    struct ParameterSemanticBlock
    {
        // parametersemantic.h:94.
        struct Parameters
        {
            unsigned int  count;               // h:95   +0x00
            unsigned int  dataSize;            // h:96   +0x04
            unsigned int  semanticNameTotal;   // h:97   +0x08
            unsigned int* semanticNameSize;    // h:98   +0x0C
            unsigned int  namespaceNameTotal;  // h:99   +0x10
            unsigned int* namespaceNameSize;   // h:100  +0x14
        };

        // h:104. A static: ARTIST 0x827F7958 takes the result in r3 and the Parameters reference in r4.
        static rw::ResourceDescriptor GetResourceDescriptor(const Parameters& lrParameters);

        unsigned int GetCount() const { return mCount; }                          // h:120
        unsigned int GetDataSize() const { return mDataSize; }                    // h:121
        const ParameterSemantic* GetSemantics() const { return mpSemantics; }     // h:122

    protected:
        unsigned int       mCount;       // h:129   +0x00
        unsigned int       mDataSize;    // h:130   +0x04
        ParameterSemantic* mpSemantics;  // h:131   +0x08
    };
}
