#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"

// Start-up definition of BrnSound::ParameterIndexes::MusicVoiceSpec::gaMusicVoiceSpecParameterNames (ARTIST .bss
// 0x83008430, initializer 0x82C638A0: element 0 from the string at 0x820B9530, element 1 from 0x820B95A8).
// See BrnAutoGenAemsParameterIndexes.cpp for the static-init-order note.

namespace BrnSound
{
namespace ParameterIndexes
{
namespace MusicVoiceSpec
{

CgsSound::Playback::Name gaMusicVoiceSpecParameterNames[2] =
{
    CgsSound::Playback::Name("~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~"),   // [0]
    CgsSound::Playback::Name("PauseControl"),                                           // [1]
};

}
}
}
