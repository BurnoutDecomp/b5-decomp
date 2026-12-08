#ifndef GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESSENDINDEXES_H
#define GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESSENDINDEXES_H

#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"

// BrnSound::SendIndexes::<VoiceSpec> send-name arrays of the default entities (DWARF
// GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h:23..:182; the arrays are the .cpp's :24..:151), the send
// counterpart of BrnAutoGenDefaultEntitesParameterIndexes.h. Each array is an ARTIST .bss object written at start-up by
// its own dynamic initializer (the .cpp lists every object's address and initializer): element 0 is the Send01 name of the
// voice, element 1 of the two-send specs the ReverbSend name. MasterVoiceSpec (DWARF :149) has no send array.

namespace BrnSound
{
namespace SendIndexes
{

namespace LoopVoiceSpec
{
    extern CgsSound::Playback::Name gaLoopVoiceSpecSendNames[1];
}

namespace StereoWavVoiceSpec
{
    extern CgsSound::Playback::Name gaStereoWavVoiceSpecSendNames[1];
}

namespace GinsuVoiceSpec
{
    extern CgsSound::Playback::Name gaGinsuVoiceSpecSendNames[1];
}

namespace MusicVoiceSpec
{
    extern CgsSound::Playback::Name gaMusicVoiceSpecSendNames[2];
}

namespace MusicFiltVoiceSpec
{
    extern CgsSound::Playback::Name gaMusicFiltVoiceSpecSendNames[1];
}

namespace CrashStreamVoiceSpec
{
    extern CgsSound::Playback::Name gaCrashStreamVoiceSpecSendNames[1];
}

namespace PlayerCarSubmixVoiceSpec
{
    extern CgsSound::Playback::Name gaPlayerCarSubmixVoiceSpecSendNames[2];
}

namespace AICarSubmixVoiceSpec
{
    extern CgsSound::Playback::Name gaAICarSubmixVoiceSpecSendNames[1];
}

namespace CollisionSubmixVoiceSpec
{
    extern CgsSound::Playback::Name gaCollisionSubmixVoiceSpecSendNames[2];
}

namespace AIReverbSubmixvoiceSpec
{
    extern CgsSound::Playback::Name gaAIReverbSubmixvoiceSpecSendNames[2];
}

namespace SubmixVoiceSpec
{
    extern CgsSound::Playback::Name gaSubmixVoiceSpecSendNames[2];
}

namespace GlobalReverbVoiceSpec
{
    extern CgsSound::Playback::Name gaGlobalReverbVoiceSpecSendNames[1];
}

namespace PositionalVoiceSpec
{
    extern CgsSound::Playback::Name gaPositionalVoiceSpecSendNames[2];
}

namespace SplicerVoiceSpec
{
    extern CgsSound::Playback::Name gaSplicerVoiceSpecSendNames[2];
}

}
}

#endif // GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESSENDINDEXES_H
