#ifndef GAMESHARED_GAMECLASSES_SYSTEM_GAMETALK_CGSGAMETALKDEBUGCOMPONENT_H
#define GAMESHARED_GAMECLASSES_SYSTEM_GAMETALK_CGSGAMETALKDEBUGCOMPONENT_H

#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"

// CgsGameTalk::GameTalkDebugComponent -- the GameTalk system's in-game debug component
// (name "GameTalk", path "Core"). Derives from CgsDev::DebugComponent. GetName @ 0x827DB690
// and GetPath @ 0x827DB6A0 each do an indirect lwz through a const char* rodata pointer
// (off_82F30E90 -> "GameTalk", off_82F30E94 -> "Core"). Both pointers are file-local and both bodies
// stand in this header, as in the AttribSys sibling: ARTIST emits the bodies next to that one's in
// another unit and holds a second copy of the pointers in the GameTalk unit (0x82F32FA0, 0x82F32FA4).
// OnActivate @ 0x82836C20 chains the (empty) base activation, then sizes the shared "Core/GameTalk"
// log window (off_82F32FD4 == sLogWindow, brought up by GameTalk::Construct) to 250x60.
//
// GameTalk embeds this concrete type; it adds vtable overrides but no data members.

namespace CgsDev { namespace DebugUI { struct LogWindow; } }

namespace CgsGameTalk
{
    // The "Core/GameTalk" log window, ARTIST 0x82F32FD4, defined in CgsGameTalk.cpp. The protocol streams its status
    // text into its mLog member (`addi r11,0x82F32FD4 ; addi r3,r11,0x38` at 0x828371FC, 0x8283760C, 0x82838224, 0x82838710).
    extern CgsDev::DebugUI::LogWindow sLogWindow;

    // Writable .data slots in ARTIST (each accessor loads its slot), so plain variables, not const pointers.
    static const char* KAC_DEBUG_COMPONENT_NAME = "GameTalk";
    static const char* KAC_DEBUG_COMPONENT_PATH = "Core";

    class GameTalkDebugComponent : public CgsDev::DebugComponent
    {
    public:
        GameTalkDebugComponent() {}

    protected:
        void OnActivate() ;
        const char* GetName() const { return KAC_DEBUG_COMPONENT_NAME; }   // ARTIST 0x827DB690
        const char* GetPath() const { return KAC_DEBUG_COMPONENT_PATH; }   // ARTIST 0x827DB6A0
    };
}

#endif // GAMESHARED_GAMECLASSES_SYSTEM_GAMETALK_CGSGAMETALKDEBUGCOMPONENT_H
