#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"

// AUTO-GENERATED. BrnAutoGenAemsParameterIndexes.cpp - startup-initialized AEMS
// parameter-name index arrays (DWARF BrnAutoGenAemsParameterIndexes.cpp). The compiler emits one dynamic (static)
// initializer per array; each element is constructed from a string literal via the
// CgsSound::Playback::Name(const char*) ctor, which hashes and interns the name
// (MakeHash -> HashTable::Store). Every value is read from ARTIST's initializers 0x82C643D0..0x82C64EA4.
//
// STATIC-INIT-ORDER SAFETY: the Name ctor reaches into the CgsCommon HashTable pool
// (sapHashNode/saNodes/su32CurrentNode). That pool is statically (zero/constant-)
// initialized before any dynamic initializer runs, so the intern done here during
// an array's dynamic init is safe regardless of TU init order.

namespace BrnSound
{
namespace ParameterIndexes
{

namespace AEMS_Class
{

// ARTIST .bss 0x83005F80, initializer 0x82C643D0
CgsSound::Playback::Name gaAEMS_ClassParameterNames[12] =
{
    CgsSound::Playback::Name("AEMS_velocity"),                     // [0]
    CgsSound::Playback::Name("AEMS_start_stage_2"),                // [1]
    CgsSound::Playback::Name("AEMS_control"),                      // [2]
    CgsSound::Playback::Name("AEMS_stop_boost"),                   // [3]
    CgsSound::Playback::Name("AEMS_boost_remaining"),              // [4]
    CgsSound::Playback::Name("AEMS_car_speed"),                    // [5]
    CgsSound::Playback::Name("AEMS_volume"),                       // [6]
    CgsSound::Playback::Name("AEMS_time_since_last_boostin"),      // [7]
    CgsSound::Playback::Name("AEMS_time_since_last_boostout"),     // [8]
    CgsSound::Playback::Name("AEMS_time_boosting"),                // [9]
    CgsSound::Playback::Name("AEMS_is_boost_blue"),                // [10]
    CgsSound::Playback::Name("AEMS_skid_intensity"),               // [11]
};

}

namespace AEMS_TrafficEngineClass
{

// ARTIST .bss 0x830083B4, initializer 0x82C644E8
CgsSound::Playback::Name gaAEMS_TrafficEngineClassParameterNames[7] =
{
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [0]
    CgsSound::Playback::Name("AEMS_velocity"),                     // [1]
    CgsSound::Playback::Name("AEMS_surface_Type"),                 // [2]
    CgsSound::Playback::Name("AEMS_car_Type"),                     // [3]
    CgsSound::Playback::Name("AEMS_pitch"),                        // [4]
    CgsSound::Playback::Name("AEMS_volume_Engine"),                // [5]
    CgsSound::Playback::Name("AEMS_volume_RoadNoise"),             // [6]
};

}

namespace AEMS_Skids
{

// ARTIST .bss 0x83008458, initializer 0x82C6459C
CgsSound::Playback::Name gaAEMS_SkidsParameterNames[26] =
{
    CgsSound::Playback::Name("AEMS_pitch"),                        // [0]
    CgsSound::Playback::Name("AEMS_vol_overall"),                  // [1]
    CgsSound::Playback::Name("AEMS_vol_break"),                    // [2]
    CgsSound::Playback::Name("AEMS_vol_peel"),                     // [3]
    CgsSound::Playback::Name("AEMS_vol_lat"),                      // [4]
    CgsSound::Playback::Name("AEMS_stereo_sep"),                   // [5]
    CgsSound::Playback::Name("AEMS_surface_type_l"),               // [6]
    CgsSound::Playback::Name("AEMS_break_l"),                      // [7]
    CgsSound::Playback::Name("AEMS_peel_l"),                       // [8]
    CgsSound::Playback::Name("AEMS_lat_l"),                        // [9]
    CgsSound::Playback::Name("AEMS_squall_l"),                     // [10]
    CgsSound::Playback::Name("AEMS_surface_type_r"),               // [11]
    CgsSound::Playback::Name("AEMS_break_r"),                      // [12]
    CgsSound::Playback::Name("AEMS_peel_r"),                       // [13]
    CgsSound::Playback::Name("AEMS_lat_r"),                        // [14]
    CgsSound::Playback::Name("AEMS_squall_r"),                     // [15]
    CgsSound::Playback::Name("AEMS_speed"),                        // [16]
    CgsSound::Playback::Name("AEMS_yaw"),                          // [17]
    CgsSound::Playback::Name("AEMS_drift"),                        // [18]
    CgsSound::Playback::Name("AEMS_reverse"),                      // [19]
    CgsSound::Playback::Name("AEMS_filter_fx_lopass"),             // [20]
    CgsSound::Playback::Name("AEMS_filter_fx_hipass"),             // [21]
    CgsSound::Playback::Name("AEMS_filter_fx_dry"),                // [22]
    CgsSound::Playback::Name("AEMS_filter_fx_wet"),                // [23]
    CgsSound::Playback::Name("AEMS_car_type"),                     // [24]
    CgsSound::Playback::Name("AEMS_lat_azimuth"),                  // [25]
};

}

namespace AEMS_Skids_Traffic
{

// ARTIST .bss 0x8300A694, initializer 0x82C647CC
CgsSound::Playback::Name gaAEMS_Skids_TrafficParameterNames[5] =
{
    CgsSound::Playback::Name("AEMS_pitch"),                        // [0]
    CgsSound::Playback::Name("AEMS_volume"),                       // [1]
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [2]
    CgsSound::Playback::Name("AEMS_drift"),                        // [3]
    CgsSound::Playback::Name("AEMS_size"),                         // [4]
};

}

namespace AEMS_class_horns
{

// ARTIST .bss 0x83008390, initializer 0x82C6485C
CgsSound::Playback::Name gaAEMS_class_hornsParameterNames[7] =
{
    CgsSound::Playback::Name("AEMS_type"),                         // [0]
    CgsSound::Playback::Name("AEMS_horn_pitch"),                   // [1]
    CgsSound::Playback::Name("AEMS_horn_volume"),                  // [2]
    CgsSound::Playback::Name("AEMS_horn_azimuth"),                 // [3]
    CgsSound::Playback::Name("AEMS_alarm_volume"),                 // [4]
    CgsSound::Playback::Name("AEMS_beep_on_off"),                  // [5]
    CgsSound::Playback::Name("AEMS_mode"),                         // [6]
};

}

namespace AEMS_ScrapeGranulator
{

// ARTIST .bss 0x8300818C, initializer 0x82C64914
CgsSound::Playback::Name gaAEMS_ScrapeGranulatorParameterNames[9] =
{
    CgsSound::Playback::Name("AEMS_pitch"),                        // [0]
    CgsSound::Playback::Name("AEMS_volume"),                       // [1]
    CgsSound::Playback::Name("AEMS_friction_stress"),              // [2]
    CgsSound::Playback::Name("AEMS_normal_stress"),                // [3]
    CgsSound::Playback::Name("AEMS_time_scraping"),                // [4]
    CgsSound::Playback::Name("AEMS_material_a"),                   // [5]
    CgsSound::Playback::Name("AEMS_material_b"),                   // [6]
    CgsSound::Playback::Name("AEMS_is_Crashing"),                  // [7]
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [8]
};

}

namespace AEMS_PlayInAir
{

// ARTIST .bss 0x8300836C, initializer 0x82C649F4
CgsSound::Playback::Name gaAEMS_PlayInAirParameterNames[6] =
{
    CgsSound::Playback::Name("AEMS_volume"),                       // [0]
    CgsSound::Playback::Name("AEMS_pitch"),                        // [1]
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [2]
    CgsSound::Playback::Name("AEMS_timeinair"),                    // [3]
    CgsSound::Playback::Name("AEMS_speed"),                        // [4]
    CgsSound::Playback::Name("AEMS_height"),                       // [5]
};

}

namespace AEMS_PlayTakeOff
{

// ARTIST .bss 0x83008438, initializer 0x82C64A98
CgsSound::Playback::Name gaAEMS_PlayTakeOffParameterNames[6] =
{
    CgsSound::Playback::Name("AEMS_ramp_time"),                    // [0]
    CgsSound::Playback::Name("AEMS_premonition_pitch"),            // [1]
    CgsSound::Playback::Name("AEMS_premonition_volume"),           // [2]
    CgsSound::Playback::Name("AEMS_start_launch"),                 // [3]
    CgsSound::Playback::Name("AEMS_launch_pitch"),                 // [4]
    CgsSound::Playback::Name("AEMS_launch_volume"),                // [5]
};

}

namespace AEMS_surface_class
{

// ARTIST .bss 0x8300606C, initializer 0x82C64B38
CgsSound::Playback::Name gaAEMS_surface_classParameterNames[9] =
{
    CgsSound::Playback::Name("AEMS_pitch"),                        // [0]
    CgsSound::Playback::Name("AEMS_volume"),                       // [1]
    CgsSound::Playback::Name("AEMS_volume_railtrack"),             // [2]
    CgsSound::Playback::Name("AEMS_car_speed"),                    // [3]
    CgsSound::Playback::Name("AEMS_surface_type_front"),           // [4]
    CgsSound::Playback::Name("AEMS_surface_type_back"),            // [5]
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [6]
    CgsSound::Playback::Name("AEMS_surface_type_previous"),        // [7]
    CgsSound::Playback::Name("AEMS_volume_transition"),            // [8]
};

}

namespace AEMS_TurboClass
{

// ARTIST .bss 0x82FFBF00, initializer 0x82C64C14
CgsSound::Playback::Name gaAEMS_TurboClassParameterNames[9] =
{
    CgsSound::Playback::Name("AEMS_spoolFrequency"),               // [0]
    CgsSound::Playback::Name("AEMS_pitch"),                        // [1]
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [2]
    CgsSound::Playback::Name("AEMS_spoolVolume"),                  // [3]
    CgsSound::Playback::Name("AEMS_startSpool"),                   // [4]
    CgsSound::Playback::Name("AEMS_blowOffHeavyVolume"),           // [5]
    CgsSound::Playback::Name("AEMS_startBlowOffHeavy"),            // [6]
    CgsSound::Playback::Name("AEMS_blowOffLightVolume"),           // [7]
    CgsSound::Playback::Name("AEMS_startBlowOffLight"),            // [8]
};

}

namespace AEMS_GearWhineClass
{

// ARTIST .bss 0x83008108, initializer 0x82C64CF4
CgsSound::Playback::Name gaAEMS_GearWhineClassParameterNames[5] =
{
    CgsSound::Playback::Name("AEMS_spoolFrequency"),               // [0]
    CgsSound::Playback::Name("AEMS_pitch"),                        // [1]
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [2]
    CgsSound::Playback::Name("AEMS_spoolVolume"),                  // [3]
    CgsSound::Playback::Name("AEMS_startSpool"),                   // [4]
};

}

namespace AEMS_detonation
{

// ARTIST .bss 0x83006050, initializer 0x82C64D84
CgsSound::Playback::Name gaAEMS_detonationParameterNames[5] =
{
    CgsSound::Playback::Name("AEMS_pitch"),                        // [0]
    CgsSound::Playback::Name("AEMS_volume"),                       // [1]
    CgsSound::Playback::Name("AEMS_size"),                         // [2]
    CgsSound::Playback::Name("AEMS_velocity"),                     // [3]
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [4]
};

}

namespace AEMS_tendril
{

// ARTIST .bss 0x82FFBECC, initializer 0x82C64E14
CgsSound::Playback::Name gaAEMS_tendrilParameterNames[5] =
{
    CgsSound::Playback::Name("AEMS_pitch"),                        // [0]
    CgsSound::Playback::Name("AEMS_volume"),                       // [1]
    CgsSound::Playback::Name("AEMS_size"),                         // [2]
    CgsSound::Playback::Name("AEMS_velocity"),                     // [3]
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [4]
};

}

namespace AEMS_crumple
{

// ARTIST .bss 0x8300867C, initializer 0x82C64EA4
CgsSound::Playback::Name gaAEMS_crumpleParameterNames[4] =
{
    CgsSound::Playback::Name("AEMS_volume"),                       // [0]
    CgsSound::Playback::Name("AEMS_pitch"),                        // [1]
    CgsSound::Playback::Name("AEMS_intensity"),                    // [2]
    CgsSound::Playback::Name("AEMS_azimuth"),                      // [3]
};

}

}
}
