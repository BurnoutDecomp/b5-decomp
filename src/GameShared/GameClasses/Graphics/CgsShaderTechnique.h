#pragma once

#include "GameShared/GameClasses/Graphics/CgsShaderConstantHashTable.h"
#include "GameShared/GameClasses/Graphics/CgsShaderConstants.h"

namespace CgsGraphics
{
    struct ShaderSampler;

    // DecFIGS CgsShaderTechnique.h:73. ARTIST 827EEB30 fixes the streamed
    // 32-bit image in place, including the six embedded constant blocks.
    struct ShaderTechnique
    {
        // DecFIGS CgsShaderTechnique.h:51, :54, :87 and the inlined reads
        // in ARTIST PostFixUp at 0x827EEC00, 0x827EEC04 and 0x827EED94.
        const renderengine::ProgramBuffer* GetVertexProgramBuffer() const { return mpVertexProgramBuffer; }
        const renderengine::ProgramBuffer* GetPixelProgramBuffer() const { return mpPixelProgramBuffer; }
        // DWARF CgsShaderTechnique.h:110 / :116: the two vertex-stage external constant blocks, read by
        // MaterialTechniqueResourceType::PostFixUp at ARTIST 0x828A7FF4 / 0x828A801C (+0x1C, +0x2C).
        const ShaderConstantsInternal& GetInternalVertexShaderConstants() const { return mInternalVertexShaderConstants; }
        const ShaderConstantsInternal& GetInternalPixelShaderConstants() const { return mInternalPixelShaderConstants; }
        const ShaderConstantHashTable* GetConstantHashTable() const { return &mShaderConstantHashTable; }
        const ShaderConstantsExternal& GetExternalObjectVertexShaderConstants() const { return mExternalObjectVertexShaderConstants; }
        const ShaderConstantsExternal& GetExternalGlobalVertexShaderConstants() const { return mExternalGlobalVertexShaderConstants; }
        // DWARF CgsShaderTechnique.h:128 / :134: the pixel-stage pair, read by DispatchAllMeshes at ARTIST 0x827F2DCC (+0x50, +0x60).
        const ShaderConstantsExternal& GetExternalObjectPixelShaderConstants() const { return mExternalObjectPixelShaderConstants; }
        const ShaderConstantsExternal& GetExternalGlobalPixelShaderConstants() const { return mExternalGlobalPixelShaderConstants; }
        const char* GetName() const { return mpacName; }

        renderengine::ProgramBuffer* mpVertexProgramBuffer;
        renderengine::ProgramBuffer* mpPixelProgramBuffer;
        ShaderConstantsInternal mInternalVertexShaderConstants;
        ShaderConstantsExternal mExternalObjectVertexShaderConstants;
        ShaderConstantsExternal mExternalGlobalVertexShaderConstants;
        ShaderConstantsInternal mInternalPixelShaderConstants;
        ShaderConstantsExternal mExternalObjectPixelShaderConstants;
        ShaderConstantsExternal mExternalGlobalPixelShaderConstants;
        ShaderConstantsCPU mCPUShaderConstants;
        ShaderConstantHashTable mShaderConstantHashTable;
        ShaderSampler* mpaSamplers;
        s8 miNumSamplers;
        char* mpacName;
    };

    CGS_STATIC_ASSERT((sizeof(ShaderTechnique) == 0x98), "ARTIST shader technique");
    CGS_STATIC_ASSERT((offsetof(ShaderTechnique, mExternalObjectVertexShaderConstants) == 0x1C),
        "ARTIST object vertex constants");
    CGS_STATIC_ASSERT((offsetof(ShaderTechnique, mExternalGlobalVertexShaderConstants) == 0x2C),
        "ARTIST global vertex constants");
    CGS_STATIC_ASSERT((offsetof(ShaderTechnique, mExternalObjectPixelShaderConstants) == 0x50),
        "ARTIST object pixel constants");
    CGS_STATIC_ASSERT((offsetof(ShaderTechnique, mExternalGlobalPixelShaderConstants) == 0x60),
        "ARTIST global pixel constants");
}
