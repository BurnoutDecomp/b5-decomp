#ifndef GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESPARAMETERINDEXES_H
#define GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESPARAMETERINDEXES_H

#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"

// BrnSound::ParameterIndexes::<VoiceSpec> parameter-name arrays of the default entities (DWARF
// GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h:23..:234; the arrays are the .cpp's). Each array is a list of
// interned CgsSound::Playback::Name handles written at start-up by the array's dynamic initializer, like the AEMS arrays in
// BrnAutoGenAemsParameterIndexes.h. The streamed effects (SpeechEffect, PresentationEffect, MusicEffect, BoostEffect,
// AmbienceEffect, ...) pass the MusicVoiceSpec PauseControl entry to VoiceWrapper::SetParameter; the sound effects pass
// the others (AICarSubmixVoiceSpec, PositionalVoiceSpec, MasterVoiceSpec, ...) by value.

namespace BrnSound
{
namespace ParameterIndexes
{

namespace LoopVoiceSpec
{
    extern CgsSound::Playback::Name gaLoopVoiceSpecParameterNames[1];
}

namespace StereoWavVoiceSpec
{
    extern CgsSound::Playback::Name gaStereoWavVoiceSpecParameterNames[1];
}

namespace GinsuVoiceSpec
{
    extern CgsSound::Playback::Name gaGinsuVoiceSpecParameterNames[4];
}

namespace MusicVoiceSpec
{
    // The index the effects pass with the name (`li r4,1` at 0x826BCBF0 and the six other readers).
    const s32 PauseControl = 1;

    extern CgsSound::Playback::Name gaMusicVoiceSpecParameterNames[2];
}

namespace MusicFiltVoiceSpec
{
    extern CgsSound::Playback::Name gaMusicFiltVoiceSpecParameterNames[8];
}

namespace CrashStreamVoiceSpec
{
    extern CgsSound::Playback::Name gaCrashStreamVoiceSpecParameterNames[8];
}

namespace PlayerCarSubmixVoiceSpec
{
    extern CgsSound::Playback::Name gaPlayerCarSubmixVoiceSpecParameterNames[15];
}

namespace AICarSubmixVoiceSpec
{
    extern CgsSound::Playback::Name gaAICarSubmixVoiceSpecParameterNames[10];
}

namespace CollisionSubmixVoiceSpec
{
    extern CgsSound::Playback::Name gaCollisionSubmixVoiceSpecParameterNames[1];
}

namespace MasterVoiceSpec
{
    extern CgsSound::Playback::Name gaMasterVoiceSpecParameterNames[12];
}

namespace GlobalReverbVoiceSpec
{
    extern CgsSound::Playback::Name gaGlobalReverbVoiceSpecParameterNames[3];
}

namespace PositionalVoiceSpec
{
    extern CgsSound::Playback::Name gaPositionalVoiceSpecParameterNames[6];
}

namespace SplicerVoiceSpec
{
    extern CgsSound::Playback::Name gaSplicerVoiceSpecParameterNames[3];
}

}
}

#endif // GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESPARAMETERINDEXES_H
