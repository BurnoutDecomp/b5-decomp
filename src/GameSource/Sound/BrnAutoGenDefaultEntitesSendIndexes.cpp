#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"

// Start-up definition of BrnSound::SendIndexes::MusicVoiceSpec::gaMusicVoiceSpecSendNames (ARTIST .bss 0x83006064,
// initializer 0x82C634D4: element 0 from the string at 0x820AF630, element 1 from 0x820B719C).
// See BrnAutoGenAemsParameterIndexes.cpp for the static-init-order note.

namespace BrnSound
{
namespace SendIndexes
{
namespace MusicVoiceSpec
{

CgsSound::Playback::Name gaMusicVoiceSpecSendNames[2] =
{
    CgsSound::Playback::Name("Send01"),       // [0]
    CgsSound::Playback::Name("ReverbSend"),   // [1]
};

}
}
}
