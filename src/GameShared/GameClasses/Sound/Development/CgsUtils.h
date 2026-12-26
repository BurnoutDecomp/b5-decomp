#ifndef CGS_SOUND_DEVELOPMENT_UTILS_H
#define CGS_SOUND_DEVELOPMENT_UTILS_H

#include "BrnCommonTypes.h"

// DWARF GameShared/GameClasses/Sound/Development/CgsUtils.h:28..:132.
namespace Sound
{
namespace Development
{

// CgsUtils.h:42..:45; ARTIST holds the four in BrnSoundUnity's constant block at 0x820AA500..0x820AA50C.
static const f32 KF_DRAW_FREQ_CONTENT_Y_BASE = 400.0f;
static const f32 KF_DRAW_FREQ_CONTENT_X_BASE = 50.0f;
static const f32 KF_DRAW_FREQ_CONTENT_TOTAL_WIDTH = 500.0f;
static const f32 KF_DRAW_FREQ_CONTENT_TOTAL_HEIGHT = 200.0f;

struct PointLabel
{
    const char* mpcString;   // :132
};

struct Utils
{
    static void DrawFreqContent(const f32* lpfBins, s32 liNumBins, f32 lfSampleRate, const PointLabel* lpLabels, s32 liNumLabels);   // :109
};

} // namespace Development
} // namespace Sound

#endif // CGS_SOUND_DEVELOPMENT_UTILS_H
