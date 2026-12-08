#ifndef GAMESOURCE_SOUND_BRNAUTOGENAEMSSENDINDEXES_H
#define GAMESOURCE_SOUND_BRNAUTOGENAEMSSENDINDEXES_H

#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"

// BrnSound::SendIndexes::AEMS_<class> send-name arrays of the AEMS classes (DWARF GameSource/Sound/BrnAutoGenAemsSendIndexes.h:
// :23..:179, the arrays in the .cpp at :24..:154), the send counterpart of BrnAutoGenAemsParameterIndexes.h. Every array
// holds the Send01 and ReverbSend names (ARTIST .bss objects written by the dynamic initializers listed in the .cpp).

namespace BrnSound
{
namespace SendIndexes
{

namespace AEMS_Class
{
    extern CgsSound::Playback::Name gaAEMS_ClassSendNames[2];
}

namespace AEMS_TrafficEngineClass
{
    extern CgsSound::Playback::Name gaAEMS_TrafficEngineClassSendNames[2];
}

namespace AEMS_Skids
{
    extern CgsSound::Playback::Name gaAEMS_SkidsSendNames[2];
}

namespace AEMS_Skids_Traffic
{
    extern CgsSound::Playback::Name gaAEMS_Skids_TrafficSendNames[2];
}

namespace AEMS_class_horns
{
    extern CgsSound::Playback::Name gaAEMS_class_hornsSendNames[2];
}

namespace AEMS_ScrapeGranulator
{
    extern CgsSound::Playback::Name gaAEMS_ScrapeGranulatorSendNames[2];
}

namespace AEMS_PlayInAir
{
    extern CgsSound::Playback::Name gaAEMS_PlayInAirSendNames[2];
}

namespace AEMS_PlayTakeOff
{
    extern CgsSound::Playback::Name gaAEMS_PlayTakeOffSendNames[2];
}

namespace AEMS_surface_class
{
    extern CgsSound::Playback::Name gaAEMS_surface_classSendNames[2];
}

namespace AEMS_TurboClass
{
    extern CgsSound::Playback::Name gaAEMS_TurboClassSendNames[2];
}

namespace AEMS_GearWhineClass
{
    extern CgsSound::Playback::Name gaAEMS_GearWhineClassSendNames[2];
}

namespace AEMS_detonation
{
    extern CgsSound::Playback::Name gaAEMS_detonationSendNames[2];
}

namespace AEMS_tendril
{
    extern CgsSound::Playback::Name gaAEMS_tendrilSendNames[2];
}

namespace AEMS_crumple
{
    extern CgsSound::Playback::Name gaAEMS_crumpleSendNames[2];
}

}
}

#endif // GAMESOURCE_SOUND_BRNAUTOGENAEMSSENDINDEXES_H
