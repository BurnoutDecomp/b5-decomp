#ifndef BRN_ENVIRONMENT_SETTINGS_H
#define BRN_ENVIRONMENT_SETTINGS_H

#include "types.hpp"
#include <cstdio>

#include "GameSource/World/EnvironmentSettings/BrnEnvScatteringData.h"
#include "GameSource/World/EnvironmentSettings/BrnEnvLightingData.h"
#include "GameSource/World/EnvironmentSettings/BrnEnvCloudsData.h"

// BrnEffects::BloomData / VignetteData are defined in SharedClasses/Graphics/BrnEffectsData.h;
// only references are needed here for ParseEnvironmentFile's signature.
namespace BrnEffects
{
struct BloomData;
struct VignetteData;
}

// ============================================================================
// GameSource/World/EnvironmentSettings/BrnEnvironmentSettings.h
//
// Two BrnWorld::EnvironmentSettings namespace-scope helpers reconstructed from
// BURNOUT_X360_ARTIST.XEX. There is no DecFIGS dwarfdump for these, so the shape is taken from the
// X360 pseudocode + disassembly.
//
//   HH_MM_SS         @ 0x827B0580 -- split a (possibly negative) seconds-of-day
//       value into hours / minutes / seconds, wrapping the day at 86400s. Used
//       by the EnvironmentSettings DebugComponent.
//
// These live in the BrnWorld::EnvironmentSettings namespace alongside the
// existing keyframe data structs (BrnEnvCloudsData / BrnEnvLightingData / ...).
// ============================================================================

namespace BrnWorld
{
namespace EnvironmentSettings
{
// @ 0x827B0580.
//
// Splits a seconds-of-day value into clock fields. A negative time is first
// wrapped forward by one day (+86400s). The integer second count is then peeled
// into seconds (% 60), minutes (% 60), and hours (% 24):
//   *lruHours   -- hours   (0..23)
//   *lruMinutes -- minutes (0..59)
//   *lpuSeconds -- seconds (0..59)
// Returns lruHours (the X360 returns its result pointer).
//
// Register parameter order matches the X360 ABI (r3..r5 + f1):
//   r3 lruHours, r4 lruMinutes, r5 lpuSeconds, f1 lfTimeSeconds.
// DWARF BrnEnvironmentManager.h:158 / _compile/BrnWorldUnity.cpp:3570:
// `void HH_MM_SS(uint32_t& luHH, uint32_t& luMM, uint32_t& luSS, float32_t lfSeconds)`
// (ARTIST 0x827B0584/0x827B0594 compare and add in single precision: lfs + fadds).
void HH_MM_SS( u32& luHH, u32& luMM, u32& luSS, f32 lfSeconds );

// ---------------------------------------------------------------------------
// Text-file environment-description parser helpers (BrnEnvironmentData.cpp in the
// original tree; folded into this TU's home here).
// ---------------------------------------------------------------------------

// @ 0x826759C8 -- format seconds-of-day into a 4-digit zero-padded "HHMM" field,
//   NUL at lpcOut[4].
void BuildTimeOfDay( char* lpcOut, float lfTimeSeconds );

// Sibling token consumers -- ConsumeBlanks / ConsumeEOL and the float-value
// ConsumeFieldValue are reconstructed in this batch; the char* string-token
// overload is a sibling wave (declared here so ParseEnvironmentFile compiles).
//   @ 0x82675BC8 ConsumeBlanks  -- skip runs of spaces; false at EOF.
//   @ 0x82675F58 ConsumeEOL     -- consume up to and including next newline.
//   @ 0x82675EE8 ConsumeFieldValue(char*, FILE*) -- read one string token (sibling).
bool ConsumeBlanks( FILE* lpFile );
bool ConsumeEOL( FILE* lpFile );
bool ConsumeFieldName( char* lacName, FILE* lpFile );   // DWARF BrnEnvironmentData.cpp:527
bool ConsumeFieldValue( char* lpBuffer, FILE* lpFile );

// @ 0x82675C60 -- read one float field value; false at EOF / immediate EOL.
bool ConsumeFieldValue( float& lrfValue, FILE* lpFile );

// Templated keyframe sub-block consumers (explicit specialisations exist for
// BloomData, VignetteData, ScatteringData, LightingData, CloudsData in sibling
// waves). NOT reconstructed in this batch.
template< typename T >
bool ConsumeFieldValue( T& lrData, const char* lpFieldName, FILE* lpFile );

// @ 0x82675B10 -- parse an "HHMM" integer time string into seconds-of-day
// (DWARF SharedClasses/World/BrnEnvironmentData.cpp:282 `bool ParseTimeOfDay(float&, const char*)`).
bool ParseTimeOfDay( float& lfSeconds, const char* lpcTimeOfDay );

// @ 0x8267CD70 -- parse a whole environment file (10-arg inlined form; the
//   colour-cube name array + weight array are separate register args in the X360,
//   hence the reference-to-array parameters).
bool ParseEnvironmentFile( float&                     lrfTimeOfDay,
                           char                       (&lacColourCubes)[4][256],
                           float                      (&lafColourCubeWeights)[4],
                           BrnEffects::BloomData&     lrBloom,
                           BrnEffects::VignetteData&  lrVignette,
                           char*                      lpName,
                           ScatteringData&            lrScattering,
                           LightingData&              lrLighting,
                           CloudsData&                lrClouds,
                           const char*                lpFilename );
}
}

#endif // BRN_ENVIRONMENT_SETTINGS_H
