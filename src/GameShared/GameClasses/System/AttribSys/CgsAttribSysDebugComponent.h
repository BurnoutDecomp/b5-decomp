#ifndef CGS_ATTRIB_SYS_DEBUG_COMPONENT_H
#define CGS_ATTRIB_SYS_DEBUG_COMPONENT_H

#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"

// CgsAttribSys::AttribSysDebugComponent -- the attribute-system's in-game debug component
// (name "AttribSys", path "Core"). Derives from CgsDev::DebugComponent. GetName @ 0x827DB668
// and GetPath @ 0x827DB678 each do an indirect lwz through a const char* rodata pointer
// (off_82F30E88 -> "AttribSys", off_82F30E8C -> "Core"), the header's file-local
// KPAC_DEBUG_COMPONENT_NAME / KPAC_DEBUG_COMPONENT_PATH (DWARF :43, :44). ARTIST holds a second copy
// in the GameTalk unit (0x82F32F98, 0x82F32F9C).

namespace CgsAttribSys
{
    static const char* KPAC_DEBUG_COMPONENT_NAME = "AttribSys";   // :43
    static const char* KPAC_DEBUG_COMPONENT_PATH = "Core";        // :44

    class AttribSysDebugComponent : public CgsDev::DebugComponent
    {
    protected:
        void OnActivate() ;
        const char* GetName() const { return KPAC_DEBUG_COMPONENT_NAME; }   // :135, ARTIST 0x827DB668
        const char* GetPath() const { return KPAC_DEBUG_COMPONENT_PATH; }   // ARTIST 0x827DB678
    };
}

#endif
