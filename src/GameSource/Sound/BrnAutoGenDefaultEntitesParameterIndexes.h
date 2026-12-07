#ifndef GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESPARAMETERINDEXES_H
#define GAMESOURCE_SOUND_BRNAUTOGENDEFAULTENTITESPARAMETERINDEXES_H

#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"

// BrnSound::ParameterIndexes::<VoiceSpec> parameter-name arrays of the default entities (DWARF
// GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h; MusicVoiceSpec is :59..:70). Each array is a list of interned
// CgsSound::Playback::Name handles written at start-up by the array's dynamic initializer, like the AEMS arrays in
// BrnAutoGenAemsParameterIndexes.h. Only MusicVoiceSpec is defined so far: the streamed effects (SpeechEffect,
// PresentationEffect, MusicEffect, BoostEffect, AmbienceEffect, ...) pass its PauseControl entry to
// VoiceWrapper::SetParameter. The array is ARTIST's .bss object at 0x83008430 (two words; the initializers at
// 0x82C638A0.. store MakeHash of "~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~" and "PauseControl").

namespace BrnSound
{
namespace ParameterIndexes
{

namespace MusicVoiceSpec
{
    // The index the effects pass with the name (`li r4,1` at 0x826BCBF0 and the six other readers).
    const s32 PauseControl = 1;

    extern CgsSound::Playback::Name gaMusicVoiceSpecParameterNames[2];
}

}
}

#endif
