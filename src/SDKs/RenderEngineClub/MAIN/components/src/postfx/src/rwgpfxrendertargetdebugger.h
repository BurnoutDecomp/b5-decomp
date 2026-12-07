#pragma once

#include "rw/rwcore_structs.h"   // rw::ResourceDescriptor / rw::Resource
#include "SDKs/RenderEngineClub/MAIN/components/src/states/programbuffer.h"

namespace renderengine { struct VertexDescriptorData; }

namespace rw
{
namespace graphics
{
namespace postfx
{
    class RenderTargetDebugger
    {
    public:
        // DWARF rwgpfxrendertargetdebugger.h:33 / :34, defined in rwgpfxrendertargetdebugger.cpp (:37 / :43).
        static rw::ResourceDescriptor GetResourceDescriptor();
        static RenderTargetDebugger* Initialize(const rw::Resource& resource);

    protected:
        // :41
        RenderTargetDebugger();

    private:
        renderengine::VertexDescriptorData* mpVertexDescriptor;
        renderengine::ProgramBufferData* mpVertexProgram;
        renderengine::ProgramBufferData* mpPixelProgram;
    };
}
}
}
