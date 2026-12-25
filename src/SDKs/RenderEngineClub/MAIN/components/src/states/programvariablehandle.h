#pragma once

#include "types.hpp"

namespace renderengine
{
    struct ProgramVariableHandle
    {
        u8 mu8RegisterIndex;
        u8 mu8RegisterSet;
        u8 mu8ShaderType;
        u8 mu8RegisterCount;

        // DWARF _compile/CgsGraphicsUnity.cpp:6077 / :7592.
        u32 GetConstantIndex() const { return mu8RegisterIndex; }
        u32 GetProgramType() const { return mu8ShaderType; }
        u32 GetNumConstants() const { return mu8RegisterCount; }
        void SetNumConstants(u32 numConstants) { mu8RegisterCount = static_cast<u8>(numConstants); }
    };
}
