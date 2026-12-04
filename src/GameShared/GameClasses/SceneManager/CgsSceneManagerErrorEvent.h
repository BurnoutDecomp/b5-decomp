#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsBaseEventQueue.h"   // CgsModule::Event, the record base (DWARF h:46)

namespace CgsSceneManager
{
    // Every record here derives from CgsModule::Event, the one event base the DWARF declares
    // (CgsBaseEventQueue.h:46); the dump's `: public Event` names it.

    // DecFIGS CgsSceneManagerTypes.h:114.
    enum EErrorOrigin
    {
        E_ERROR_ORIGIN_SCENE_MANAGER = 0,
        E_ERROR_ORIGIN_FINE_TEST_MODULE,
        E_ERROR_ORIGIN_SCENE_GRAPH_MODULE,
        E_ERROR_ORIGIN_COUNT
    };

    // DecFIGS CgsSceneManagerTypes.h:125. ARTIST OutputBuffer::Construct
    // (0x828C7CA0) places 128 of these records between +0x30C4C and +0x3504C.
    struct ErrorEvent : public CgsModule::Event
    {
        char macMessage[128];
        s32 miUserData;
        EErrorOrigin meOrigin;
    };
}
