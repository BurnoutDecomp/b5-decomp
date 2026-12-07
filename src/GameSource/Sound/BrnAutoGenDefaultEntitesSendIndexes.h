#ifndef GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESSENDINDEXES_H
#define GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESSENDINDEXES_H

#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"

// BrnSound::SendIndexes::<VoiceSpec> send-name arrays of the default entities (DWARF
// GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h; MusicVoiceSpec is :56..:67), the send counterpart of
// BrnAutoGenDefaultEntitesParameterIndexes.h. The array is ARTIST's .bss object at 0x83006064 (initializer 0x82C634D4:
// MakeHash of "Send01" and "ReverbSend"); the streamed effects read element 0 as the Send01 name of their voice.

namespace BrnSound
{
namespace SendIndexes
{

namespace MusicVoiceSpec
{
    extern CgsSound::Playback::Name gaMusicVoiceSpecSendNames[2];
}

}
}

#endif
