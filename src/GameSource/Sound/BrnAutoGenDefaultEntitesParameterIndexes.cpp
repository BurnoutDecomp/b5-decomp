#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"

// Start-up definitions of the BrnSound::ParameterIndexes::<VoiceSpec>::ga<VoiceSpec>ParameterNames arrays (DWARF
// BrnAutoGenDefaultEntitesParameterIndexes.cpp). Every value is read from ARTIST: the dynamic initializers
// 0x82C637B8..0x82C63F08 store MakeHash of the strings below into the objects listed per array.
// See BrnAutoGenAemsParameterIndexes.cpp for the static-init-order note.

namespace BrnSound
{
namespace ParameterIndexes
{

namespace LoopVoiceSpec
{

// ARTIST .bss 0x8300A690, initializer 0x82C637B8
CgsSound::Playback::Name gaLoopVoiceSpecParameterNames[1] =
{
    CgsSound::Playback::Name("~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~"), // [0]
};

}

namespace StereoWavVoiceSpec
{

// ARTIST .bss 0x830082D4, initializer 0x82C637E8
CgsSound::Playback::Name gaStereoWavVoiceSpecParameterNames[1] =
{
    CgsSound::Playback::Name("~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~"), // [0]
};

}

namespace GinsuVoiceSpec
{

// ARTIST .bss 0x83008300, initializer 0x82C63818
CgsSound::Playback::Name gaGinsuVoiceSpecParameterNames[4] =
{
    CgsSound::Playback::Name("GinsuFrequency"),                    // [0]
    CgsSound::Playback::Name("GinsuSetPitch"),                     // [1]
    CgsSound::Playback::Name("GinsuSetShuffleWidth"),              // [2]
    CgsSound::Playback::Name("GinsuPause"),                        // [3]
};

}

namespace MusicVoiceSpec
{

// ARTIST .bss 0x83008430, initializer 0x82C63890
CgsSound::Playback::Name gaMusicVoiceSpecParameterNames[2] =
{
    CgsSound::Playback::Name("~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~"), // [0]
    CgsSound::Playback::Name("PauseControl"),                      // [1]
};

}

namespace MusicFiltVoiceSpec
{

// ARTIST .bss 0x82FFBEE0, initializer 0x82C638E0
CgsSound::Playback::Name gaMusicFiltVoiceSpecParameterNames[8] =
{
    CgsSound::Playback::Name("~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~"), // [0]
    CgsSound::Playback::Name("PauseControl"),                      // [1]
    CgsSound::Playback::Name("HighPassFrequency"),                 // [2]
    CgsSound::Playback::Name("HighPassOrder"),                     // [3]
    CgsSound::Playback::Name("HighPassQ"),                         // [4]
    CgsSound::Playback::Name("LowPassFrequency"),                  // [5]
    CgsSound::Playback::Name("LowPassOrder"),                      // [6]
    CgsSound::Playback::Name("LowPassQ"),                          // [7]
};

}

namespace CrashStreamVoiceSpec
{

// ARTIST .bss 0x82FFBEA0, initializer 0x82C639A8
CgsSound::Playback::Name gaCrashStreamVoiceSpecParameterNames[8] =
{
    CgsSound::Playback::Name("~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~"), // [0]
    CgsSound::Playback::Name("PauseControl"),                      // [1]
    CgsSound::Playback::Name("Gain0"),                             // [2]
    CgsSound::Playback::Name("Gain1"),                             // [3]
    CgsSound::Playback::Name("Gain2"),                             // [4]
    CgsSound::Playback::Name("Gain3"),                             // [5]
    CgsSound::Playback::Name("Gain4"),                             // [6]
    CgsSound::Playback::Name("Gain5"),                             // [7]
};

}

namespace PlayerCarSubmixVoiceSpec
{

// ARTIST .bss 0x8300811C, initializer 0x82C63A70
CgsSound::Playback::Name gaPlayerCarSubmixVoiceSpecParameterNames[15] =
{
    CgsSound::Playback::Name("PeakingFreq"),                       // [0]
    CgsSound::Playback::Name("PeakingGain"),                       // [1]
    CgsSound::Playback::Name("PeakingQ"),                          // [2]
    CgsSound::Playback::Name("LowShelfFreq"),                      // [3]
    CgsSound::Playback::Name("LowShelfGain"),                      // [4]
    CgsSound::Playback::Name("HighShelfFreq"),                     // [5]
    CgsSound::Playback::Name("HighShelfGain"),                     // [6]
    CgsSound::Playback::Name("CutoffFreq"),                        // [7]
    CgsSound::Playback::Name("PanningAngle"),                      // [8]
    CgsSound::Playback::Name("PanningDistance"),                   // [9]
    CgsSound::Playback::Name("PanningSize"),                       // [10]
    CgsSound::Playback::Name("PanningTwist"),                      // [11]
    CgsSound::Playback::Name("PanningCentreLevel"),                // [12]
    CgsSound::Playback::Name("PanningMainLevel"),                  // [13]
    CgsSound::Playback::Name("PanningLfeLevel"),                   // [14]
};

}

namespace AICarSubmixVoiceSpec
{

// ARTIST .bss 0x82FFBE78, initializer 0x82C63BC4
CgsSound::Playback::Name gaAICarSubmixVoiceSpecParameterNames[10] =
{
    CgsSound::Playback::Name("LowPassFrequency"),                  // [0]
    CgsSound::Playback::Name("LowPassOrder"),                      // [1]
    CgsSound::Playback::Name("LowPassQ"),                          // [2]
    CgsSound::Playback::Name("PanningAngle"),                      // [3]
    CgsSound::Playback::Name("PanningDistance"),                   // [4]
    CgsSound::Playback::Name("PanningSize"),                       // [5]
    CgsSound::Playback::Name("PanningTwist"),                      // [6]
    CgsSound::Playback::Name("PanningCentreLevel"),                // [7]
    CgsSound::Playback::Name("PanningMainLevel"),                  // [8]
    CgsSound::Playback::Name("PanningLfeLevel"),                   // [9]
};

}

namespace CollisionSubmixVoiceSpec
{

// ARTIST .bss 0x83008158, initializer 0x82C63CB8
CgsSound::Playback::Name gaCollisionSubmixVoiceSpecParameterNames[1] =
{
    CgsSound::Playback::Name("CutoffFreq"),                        // [0]
};

}

namespace MasterVoiceSpec
{

// ARTIST .bss 0x83005F50, initializer 0x82C63CE8
CgsSound::Playback::Name gaMasterVoiceSpecParameterNames[12] =
{
    CgsSound::Playback::Name("LowShelfFreq"),                      // [0]
    CgsSound::Playback::Name("LowShelfGain"),                      // [1]
    CgsSound::Playback::Name("Gain0"),                             // [2]
    CgsSound::Playback::Name("Gain1"),                             // [3]
    CgsSound::Playback::Name("Gain2"),                             // [4]
    CgsSound::Playback::Name("Gain3"),                             // [5]
    CgsSound::Playback::Name("Gain4"),                             // [6]
    CgsSound::Playback::Name("Gain5"),                             // [7]
    CgsSound::Playback::Name("Gain"),                              // [8]
    CgsSound::Playback::Name("LimiterThreshold"),                  // [9]
    CgsSound::Playback::Name("LimiterReleaseTime"),                // [10]
    CgsSound::Playback::Name("LimiterChannelMode"),                // [11]
};

}

namespace GlobalReverbVoiceSpec
{

// ARTIST .bss 0x82FFBEC0, initializer 0x82C63E00
CgsSound::Playback::Name gaGlobalReverbVoiceSpecParameterNames[3] =
{
    CgsSound::Playback::Name("ParamReverbTime"),                   // [0]
    CgsSound::Playback::Name("ParamReverbSpaceSize"),              // [1]
    CgsSound::Playback::Name("ParamReverbBrightness"),             // [2]
};

}

namespace PositionalVoiceSpec
{

// ARTIST .bss 0x83008314, initializer 0x82C63E64
CgsSound::Playback::Name gaPositionalVoiceSpecParameterNames[6] =
{
    CgsSound::Playback::Name("~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~"), // [0]
    CgsSound::Playback::Name("SimplePanningAzimuth"),              // [1]
    CgsSound::Playback::Name("SimplePanningRadius"),               // [2]
    CgsSound::Playback::Name("SimplePanningCentreLevel"),          // [3]
    CgsSound::Playback::Name("SimplePanningMainLevel"),            // [4]
    CgsSound::Playback::Name("SimplePanningLfeLevel"),             // [5]
};

}

namespace SplicerVoiceSpec
{

// ARTIST .bss 0x8300832C, initializer 0x82C63F08
CgsSound::Playback::Name gaSplicerVoiceSpecParameterNames[3] =
{
    CgsSound::Playback::Name("~SplicerPlayerVoice::Pitch~"),       // [0]
    CgsSound::Playback::Name("~SplicerPlayerVoice::Azimuth~"),     // [1]
    CgsSound::Playback::Name("~SplicerPlayerVoice::Spread~"),      // [2]
};

}

}
}
