#ifndef GAMESHARED_GAMECLASSES_SYSTEM_GAMETALK_CGSGAMETALKDEBUGCOMPONENT_H
#define GAMESHARED_GAMECLASSES_SYSTEM_GAMETALK_CGSGAMETALKDEBUGCOMPONENT_H

#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"

// CgsGameTalk::GameTalkDebugComponent -- the GameTalk system's in-game debug component
// (name "GameTalk", path "Core"). Derives from CgsDev::DebugComponent. GetName @ 0x827DB690
// and GetPath @ 0x827DB6A0 each do an indirect lwz through a const char* rodata pointer
// (off_82F30E90 -> "GameTalk", off_82F30E94 -> "Core"); those pointers are homed as the
// KAC_DEBUG_COMPONENT_NAME / KAC_DEBUG_COMPONENT_PATH translation-unit globals in CgsGameTalk.cpp.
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

    class GameTalkDebugComponent : public CgsDev::DebugComponent
    {
    public:
        GameTalkDebugComponent() {}

    protected:
        void OnActivate() ;
        const char* GetName() const ;
        const char* GetPath() const ;
    };
}

#endif // GAMESHARED_GAMECLASSES_SYSTEM_GAMETALK_CGSGAMETALKDEBUGCOMPONENT_H
