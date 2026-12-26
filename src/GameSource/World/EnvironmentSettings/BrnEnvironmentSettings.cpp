#include "GameSource/World/EnvironmentSettings/BrnEnvironmentSettings.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf
#include "SharedClasses/Graphics/BrnEffectsData.h"          // BrnEffects::BloomData / VignetteData (complete layout)

// ============================================================================
// BrnWorld::EnvironmentSettings::FindKeyframeInds @ 0x827B0418
// BrnWorld::EnvironmentSettings::HH_MM_SS         @ 0x827B0580
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX. The two rodata
// single-precision constants the X360 stores are flt_82001C98 == 1.0f and
// flt_82001CC0 == 0.0f (verified in the disassembly); both literals below come
// from those slots.
// ============================================================================

namespace BrnWorld
{
namespace EnvironmentSettings
{
// ---------------------------------------------------------------------------
// FindKeyframeInds @ 0x827B0418
//
//   *lruIndex0 = 0;
//   for ( ; index < count && time >= times[index]; ++index ) ;   // advance
//   if ( index == count ) {            // clamped past the last keyframe
//       *lruIndex0  = count - 1;
//       *lpfWeight1 = 1.0f;
//       *lruIndex1  = *lruIndex0;
//       *lpfWeight0 = 0.0f;
//   } else if ( index ) {              // bracketing pair found
//       *lruIndex1  = index - 1;
//       w = (times[index] - time) / (times[index] - times[index - 1]);
//       *lpfWeight0 = w;
//       *lpfWeight1 = 1.0f - w;
//   } else {                           // clamped before the first keyframe
//       *lruIndex1  = 0;
//       *lpfWeight0 = 1.0f;
//       *lruIndex0  = 0;
//       *lpfWeight1 = 0.0f;
//   }
//
// Note the X360 keeps the running search index in *lruIndex0 (the r5 out slot)
// while walking, then re-reads it for the branch decisions; this reproduces
// that exact aliasing. DecFIGS declares no locals for this function (the PS3
// copy is the header inline BrnEnvironmentTimeLine.h:138-174 with the clamp-high,
// then index == 0, then interpolation order). The weights are single precision
// (ARTIST 0x827B04D8-0x827B04F0: fsubs, fsubs, fdivs, then 1.0f - w).
// ---------------------------------------------------------------------------
unsigned int* FindKeyframeInds( unsigned int* lruIndex1,
                                float*        lpfWeight0,
                                unsigned int* lruIndex0,
                                float*        lpfWeight1,
                                const float*  lafTimes,
                                unsigned int  luCount,
                                float         lfTime )
{
    for ( *lruIndex0 = 0; *lruIndex0 < luCount; ++*lruIndex0 )
    {
        if ( lfTime < lafTimes[*lruIndex0] )
            break;
    }

    if ( *lruIndex0 == luCount )
    {
        *lruIndex0  = luCount - 1;
        *lpfWeight1 = 1.0f;
        *lruIndex1  = *lruIndex0;
        *lpfWeight0 = 0.0f;
    }
    else if ( *lruIndex0 == 0 )
    {
        *lruIndex1  = 0;
        *lpfWeight0 = 1.0f;
        *lruIndex0  = *lruIndex1;
        *lpfWeight1 = 0.0f;
    }
    else
    {
        *lruIndex1 = *lruIndex0 - 1;

        *lpfWeight0 = ( lafTimes[*lruIndex0] - lfTime ) /
                      ( lafTimes[*lruIndex0] - lafTimes[*lruIndex1] );
        *lpfWeight1 = 1.0f - *lpfWeight0;
    }

    return lruIndex1;
}

// ---------------------------------------------------------------------------
// HH_MM_SS @ 0x827B0580
//
//   if ( time < 0.0 ) time += 86400.0;
//   total = (unsigned int)time;        // truncate to whole seconds
//   *lpuSeconds = total;
//   *lruMinutes = total / 60;
//   *lpuSeconds %= 60;                  // seconds  := total % 60
//   *lruHours   = *lruMinutes / 60;
//   *lruMinutes %= 60;                  // minutes  := (total / 60) % 60
//   *lruHours   %= 24;                  // hours    := (total / 3600) % 24
//
// The X360 reuses the seconds out slot (r5) as the running total before peeling
// it down; reproduced exactly.
// ---------------------------------------------------------------------------
void HH_MM_SS( u32& luHH, u32& luMM, u32& luSS, f32 lfSeconds )
{
    if ( lfSeconds < 0.0f )
    {
        lfSeconds += 86400.0f;   // 0x820CAA74
    }

    luSS = static_cast<u32>( lfSeconds );
    luMM = luSS / 60;
    luSS %= 60;
    luHH = luMM / 60;
    luMM %= 60;
    luHH %= 24;
}

// ---------------------------------------------------------------------------
// BuildTimeOfDay @ 0x826759C8
//
// Formats a time-of-day (in seconds) into a fixed 4-digit "HHMM" field with a
// trailing NUL at lpcOut[4]. The seconds value is scaled to whole minutes
// (x 1/60, truncated toward zero), split into hours (minutes / 60) and minutes
// (minutes % 60), each rendered with "%u" into a scratch buffer and then
// right-justified (zero-padded) into the output field: hours occupy [0..1],
// minutes occupy [2..3]. The two decimal scratch buffers, the '0' pre-fill and the
// strlen-driven memcpy destinations are the guest's own (inlined strlen loops).
void BuildTimeOfDay( char* lpcOut, float lfTimeSeconds )
{
    char lacHours[4];
    char lacMinutes[4];

    const unsigned int luMinutes =
        static_cast<unsigned int>( lfTimeSeconds * 0.016666668f );

    CgsCore::SPrintf( lacHours, 4, "%u", luMinutes / 0x3Cu );
    CgsCore::SPrintf( lacMinutes, 4, "%u", luMinutes % 0x3Cu );

    lpcOut[0] = '0';
    lpcOut[1] = '0';
    lpcOut[2] = '0';
    lpcOut[3] = '0';

    // Right-justify the hours string so it ends at lpcOut[2] (fills [0..1]), the minutes string at
    // lpcOut[4] (fills [2..3]). ARTIST 0x82675A58..0x82675AF4 runs the inlined strlen twice per copy: the
    // length argument first (evaluated right to left), then the destination offset.
    memcpy( &lpcOut[2 - strlen( lacHours )], lacHours, strlen( lacHours ) );
    memcpy( &lpcOut[4 - strlen( lacMinutes )], lacMinutes, strlen( lacMinutes ) );

    lpcOut[4] = 0;
}

// ---------------------------------------------------------------------------
// ConsumeBlanks @ 0x82675BC8
//
// Skips a run of space (' ') characters. Returns false (0) if EOF is hit while
// consuming; otherwise pushes the first non-space character back and returns
// true. Reads are taken as signed char (matching the guest's extsb before both
// the space compare and the ungetc).
bool ConsumeBlanks( FILE* lpFile )
{
    if ( feof( lpFile ) )
        return false;

    char lcCh = static_cast<char>( fgetc( lpFile ) );
    while ( lcCh == ' ' )
    {
        if ( feof( lpFile ) )
            return false;
        lcCh = static_cast<char>( fgetc( lpFile ) );
    }

    ungetc( lcCh, lpFile );
    return true;
}

// ---------------------------------------------------------------------------
// IsFieldEmpty (DWARF :493, local lcNext :495): is the next character the end of the line? It is pushed back. ARTIST
// expands it in every ConsumeFieldValue (0x82675D80..0x82675D9C).
inline bool IsFieldEmpty( FILE* lpFile )
{
    char lcNext = static_cast<char>( fgetc( lpFile ) );
    ungetc( lcNext, lpFile );
    return lcNext == '\n';
}

// ---------------------------------------------------------------------------
// ConsumeFieldName (DWARF :527, local liRes :531). Reads "<name> =" and the blanks after it; an unreadable name is left
// empty. ARTIST expands it at the head of ParseEnvironmentFile's loop (0x8267CE24..0x8267CE60).
bool ConsumeFieldName( char* lacName, FILE* lpFile )
{
    if ( feof( lpFile ) )
        return false;

    int liRes = fscanf( lpFile, "%s =", lacName );

    if ( liRes <= 0 )
        lacName[0] = 0;

    return ConsumeBlanks( lpFile );
}

// ---------------------------------------------------------------------------
// ConsumeEOL @ 0x82675F58
//
// Consumes characters until a newline ('\n') is read; returns true when the
// newline is found, or false if EOF is reached first. The read value is
// compared to 0x0A as a full int (no sign extension), matching the guest.
// Layout: ARTIST keeps the feof test at the loop head and branches back from the fgetc compare
// (0x82675F88 bne 0x82675F6C), where a `while (!feof(...))` is rotated by the XDK into a second feof
// test at the bottom; the do / while below is the shape that reproduces it.
bool ConsumeEOL( FILE* lpFile )
{
    do
    {
        if ( feof( lpFile ) )
            return false;
    } while ( fgetc( lpFile ) != '\n' );
    return true;
}

// ---------------------------------------------------------------------------
// ConsumeFieldValue(float&, FILE*) @ 0x82675C60
//
// Reads one whitespace-delimited float field value from the environment file.
// End-of-file, or an immediate end-of-line (peeked, then pushed back), means
// there is no value to read: returns false without touching lrfValue. Otherwise
// scans a single "%f" into lrfValue and returns true. The peeked byte is
// sign-extended (extsb) before both the ungetc and the newline compare.
bool ConsumeFieldValue( float& lrfValue, FILE* lpFile )
{
    if ( feof( lpFile ) )
        return false;

    if ( IsFieldEmpty( lpFile ) )
        return false;

    fscanf( lpFile, "%f", &lrfValue );
    return true;
}

// ---------------------------------------------------------------------------
// The rest of the ConsumeFieldValue family (envfix round, 2026-08-16).
//
// All five share ONE guard, byte-identical to the float& form above and to
// ConsumeBlanks: `if (feof) return false; peek = (signed char)fgetc; ungetc(peek);
// if (peek == '\n') return false;` -- then one fscanf and `return true`. The
// per-arity difference is only the format string, which is why the guest emitted
// five near-clones (0x82675C60 / CD0 / D48 / DC8 / E50 / EE8).
//
// DWARF (SharedClasses/World/BrnEnvironmentData.cpp) names the whole family and
// its declaration shapes: :544 (float32_t&), :557 (float32_t&, float32_t&),
// :570 (three float32_t&), :583 (Vector2&), :597 (Vector3&), :611 (char*).
// ---------------------------------------------------------------------------

// @ 0x82675CD0 -- two semicolon-separated floats, "%f;%f" (DWARF :557).
bool ConsumeFieldValue( float& lrfValue0, float& lrfValue1, FILE* lpFile )
{
    if ( feof( lpFile ) )
        return false;

    if ( IsFieldEmpty( lpFile ) )
        return false;

    fscanf( lpFile, "%f;%f", &lrfValue0, &lrfValue1 );
    return true;
}

// @ 0x82675D48 -- three semicolon-separated floats, "%f;%f;%f" (DWARF :570).
bool ConsumeFieldValue( float& lrfValue0, float& lrfValue1, float& lrfValue2, FILE* lpFile )
{
    if ( feof( lpFile ) )
        return false;

    if ( IsFieldEmpty( lpFile ) )
        return false;

    fscanf( lpFile, "%f;%f;%f", &lrfValue0, &lrfValue1, &lrfValue2 );
    return true;
}

// @ 0x82675DC8 -- Vector2 (DWARF :583, locals lfX / lfY). The upper lanes are cleared (0x82675E18..0x82675E2C).
bool ConsumeFieldValue( Vector2& lValue, FILE* lpFile )
{
    float lfX, lfY;

    if ( !ConsumeFieldValue( lfX, lfY, lpFile ) )
        return false;

    lValue.Set( lfX, lfY );
    return true;
}

// @ 0x82675E50 -- Vector3 (DWARF :597, locals lfX / lfY / lfZ), the colour reader. The fourth lane is cleared
// (0x82675EA4..0x82675EC0).
bool ConsumeFieldValue( Vector3& lValue, FILE* lpFile )
{
    float lfX, lfY, lfZ;

    if ( !ConsumeFieldValue( lfX, lfY, lfZ, lpFile ) )
        return false;

    lValue.Set( lfX, lfY, lfZ );
    return true;
}

// @ 0x82675EE8 -- one whitespace-delimited string token, "%s" (DWARF :611).
// Declared in BrnEnvironmentSettings.h; ParseEnvironmentFile calls it for the
// time-of-day field, the keyframe name and the four colour-cube URIs.
bool ConsumeFieldValue( char* lpBuffer, FILE* lpFile )
{
    if ( feof( lpFile ) )
        return false;

    if ( IsFieldEmpty( lpFile ) )
        return false;

    fscanf( lpFile, "%s", lpBuffer );
    return true;
}

// ---- The text-field tables (DecFIGS BrnEnvironmentData.h:100 / :150 / :198).
// ARTIST 0x820A4690.
const NamedField ScatteringData::kaNamedFields[22] =
{
    { "SkyTopColour",          E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x00 },
    { "SkyHorColour",          E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x10 },
    { "SkySunColour",          E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x20 },
    { "SkyHorShape",           E_NAMEDFIELDTYPE_FLOAT,         0x30 },
    { "SkySunShape",           E_NAMEDFIELDTYPE_FLOAT,         0x34 },
    { "SkyDarkness",           E_NAMEDFIELDTYPE_FLOAT,         0x38 },
    { "SkyHorBleedHeight",     E_NAMEDFIELDTYPE_FLOAT,         0x3C },
    { "SkyHorBleedWidth",      E_NAMEDFIELDTYPE_FLOAT,         0x40 },
    { "SkySunHorBleedBal",     E_NAMEDFIELDTYPE_FLOAT,         0x44 },
    { "ScattTopColour",        E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x50 },
    { "ScattHorColour",        E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x60 },
    { "ScattSunColour",        E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x70 },
    { "ScattHorShape",         E_NAMEDFIELDTYPE_FLOAT,         0x80 },
    { "ScattSunShape",         E_NAMEDFIELDTYPE_FLOAT,         0x84 },
    { "ScattDarkness",         E_NAMEDFIELDTYPE_FLOAT,         0x88 },
    { "ScattHorBleedHeight",   E_NAMEDFIELDTYPE_FLOAT,         0x8C },
    { "ScattHorBleedWidth",    E_NAMEDFIELDTYPE_FLOAT,         0x90 },
    { "ScattSunHorBleedBal",   E_NAMEDFIELDTYPE_FLOAT,         0x94 },
    { "ScattDist0",            E_NAMEDFIELDTYPE_FLOAT,         0x98 },
    { "ScattDist1",            E_NAMEDFIELDTYPE_FLOAT,         0x9C },
    { "ScattPower",            E_NAMEDFIELDTYPE_FLOAT,         0xA0 },
    { "ScattCap",              E_NAMEDFIELDTYPE_FLOAT,         0xA4 },
};

// ARTIST 0x820A5D40.
const NamedField LightingData::kaNamedFields[9] =
{
    { "KeyLightColour",        E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x00 },
    { "SpecularColour",        E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x10 },
    { "KeyFillColour",         E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x20 },
    { "ShadowFillColour",      E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x30 },
    { "RightFillColour",       E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x40 },
    { "LeftFillColour",        E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x50 },
    { "UpFillColour",          E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x60 },
    { "DownFillColour",        E_NAMEDFIELDTYPE_VECTOR3_SCL,   0x70 },
    { "AmbientIrradianceScale", E_NAMEDFIELDTYPE_FLOAT,         0x80 },
};

// ARTIST 0x820A6688.
const NamedField CloudsData::kaNamedFields[15] =
{
    { "CloudLayer0Density",    E_NAMEDFIELDTYPE_FLOAT,         0x40 },
    { "CloudLayer1Density",    E_NAMEDFIELDTYPE_FLOAT,         0x44 },
    { "CloudLayer0Feathering", E_NAMEDFIELDTYPE_FLOAT,         0x48 },
    { "CloudLayer1Feathering", E_NAMEDFIELDTYPE_FLOAT,         0x4C },
    { "CloudLayer0LiteColour", E_NAMEDFIELDTYPE_VECTOR3,       0x00 },
    { "CloudLayer1LiteColour", E_NAMEDFIELDTYPE_VECTOR3,       0x10 },
    { "CloudLayer0DarkColour", E_NAMEDFIELDTYPE_VECTOR3,       0x20 },
    { "CloudLayer1DarkColour", E_NAMEDFIELDTYPE_VECTOR3,       0x30 },
    { "CloudLayer0Opacity",    E_NAMEDFIELDTYPE_FLOAT,         0x50 },
    { "CloudLayer1Opacity",    E_NAMEDFIELDTYPE_FLOAT,         0x54 },
    { "CloudLayer0Speed",      E_NAMEDFIELDTYPE_FLOAT,         0x58 },
    { "CloudLayer1Speed",      E_NAMEDFIELDTYPE_FLOAT,         0x5C },
    { "CloudLayer0Scale",      E_NAMEDFIELDTYPE_FLOAT,         0x60 },
    { "CloudLayer1Scale",      E_NAMEDFIELDTYPE_FLOAT,         0x64 },
    { "CloudDirectionAngle",   E_NAMEDFIELDTYPE_FLOAT,         0x68 },
};

// ---------------------------------------------------------------------------
// ConsumeFieldValue<T> -- DWARF BrnEnvironmentData.cpp:641-804 (declared at :189).
//   @ 0x82679160 <BloomData>   @ 0x82679528 <VignetteData>   @ 0x826798F0 <ScatteringData>
//   @ 0x82679CB8 <LightingData>   @ 0x8267A080 <CloudsData>
//
// Finds the record named lacName in T's table and reads the value the way the record's type says. A read that finds no
// value goes on to the next record for every type but the float, Vector2 and Vector3 ones, which return the reader's
// result. A VECTOR3_SCL field also answers to "<name>Power", a scale for the colour already read. The VECTOR3_Z arm writes
// the Y lane (ARTIST 0x82679374 `stfs f0, 0x74(r1)`; the PS3 build folds it with the VECTOR3_Y arm): the original's slip.
// ---------------------------------------------------------------------------
template< typename T >
bool ConsumeFieldValue( T& lContainer, const char* lacName, FILE* lpFile )
{
    int32_t liField;

    for ( liField = 0; liField < static_cast<int32_t>( sizeof( T::kaNamedFields ) / sizeof( NamedField ) ); ++liField )
    {
        const NamedField& lField = T::kaNamedFields[liField];

        if ( strcmp( lField.macName, lacName ) == 0 )
        {
            switch ( lField.meType )
            {
            case E_NAMEDFIELDTYPE_FLOAT:
            {
                float& lfValue = *reinterpret_cast<float*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                return ConsumeFieldValue( lfValue, lpFile );
            }
            case E_NAMEDFIELDTYPE_VECTOR2:
            {
                Vector2& lv2Value = *reinterpret_cast<Vector2*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                return ConsumeFieldValue( lv2Value, lpFile );
            }
            case E_NAMEDFIELDTYPE_VECTOR2_X:
            {
                float lfX;
                Vector2& lv2Value = *reinterpret_cast<Vector2*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                if ( ConsumeFieldValue( lfX, lpFile ) )
                {
                    lv2Value.SetX( lfX );
                    return true;
                }
                break;
            }
            case E_NAMEDFIELDTYPE_VECTOR2_Y:
            {
                float lfY;
                Vector2& lv2Value = *reinterpret_cast<Vector2*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                if ( ConsumeFieldValue( lfY, lpFile ) )
                {
                    lv2Value.SetY( lfY );
                    return true;
                }
                break;
            }
            case E_NAMEDFIELDTYPE_VECTOR3:
            case E_NAMEDFIELDTYPE_VECTOR3_SCL:
            {
                Vector3& lv3Value = *reinterpret_cast<Vector3*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                return ConsumeFieldValue( lv3Value, lpFile );
            }
            case E_NAMEDFIELDTYPE_VECTOR3_X:
            {
                float lfX;
                Vector3& lv3Value = *reinterpret_cast<Vector3*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                if ( ConsumeFieldValue( lfX, lpFile ) )
                {
                    lv3Value.SetX( lfX );
                    return true;
                }
                break;
            }
            case E_NAMEDFIELDTYPE_VECTOR3_Y:
            {
                float lfY;
                Vector3& lv3Value = *reinterpret_cast<Vector3*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                if ( ConsumeFieldValue( lfY, lpFile ) )
                {
                    lv3Value.SetY( lfY );
                    return true;
                }
                break;
            }
            case E_NAMEDFIELDTYPE_VECTOR3_Z:
            {
                float lfZ;
                Vector3& lv3Value = *reinterpret_cast<Vector3*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                if ( ConsumeFieldValue( lfZ, lpFile ) )
                {
                    lv3Value.SetY( lfZ );
                    return true;
                }
                break;
            }
            case E_NAMEDFIELDTYPE_COLOUR:
            {
                Vector3 lv3Aux;
                Vector4& lv4Value = *reinterpret_cast<Vector4*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                if ( ConsumeFieldValue( lv3Aux, lpFile ) )
                {
                    lv4Value = Vector4( lv3Aux, lv4Value.GetW() );
                    return true;
                }
                break;
            }
            }
        }
        else if ( lField.meType == E_NAMEDFIELDTYPE_VECTOR3_SCL )
        {
            if ( strncmp( lacName, lField.macName, strlen( lField.macName ) ) == 0 )
            {
                if ( strcmp( lacName + strlen( lField.macName ), "Power" ) == 0 )
                {
                    float lfScl;
                    Vector3& lv3Value = *reinterpret_cast<Vector3*>( reinterpret_cast<u8*>( &lContainer ) + lField.muOffset );
                    if ( ConsumeFieldValue( lfScl, lpFile ) )
                    {
                        lv3Value *= lfScl;
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

// ---------------------------------------------------------------------------
// ParseTimeOfDay @ 0x82675B10
//
// Parses an "HHMM" clock integer (e.g. 1430 -> 14:30) from lpTimeStr via atoi.
// The hundreds are hours, the last two digits are minutes. If the value is a
// valid wall-clock time (hours < 24, minutes < 60) it is written to *lpfSeconds
// as seconds-of-day: (hours * 60 + minutes) * 60, and returns true (ARTIST li r3,1 at
// 0x82675B68). Out-of-range input leaves lfSeconds untouched and returns false. DWARF
// (BrnEnvironmentData.cpp:282..287): `bool (float&, const char*)`, locals luTimeOfDay,
// luHours, luMinutes.
bool ParseTimeOfDay( float& lfSeconds, const char* lpcTimeOfDay )
{
    const uint32_t luTimeOfDay = static_cast<uint32_t>( atoi( lpcTimeOfDay ) );
    const uint32_t luHours     = luTimeOfDay / 100u;
    const uint32_t luMinutes   = luTimeOfDay % 100u;

    if ( luHours < 24u && luMinutes < 60u )
    {
        lfSeconds = ( static_cast<float>( luHours ) * 60.0f
                      + static_cast<float>( luMinutes ) ) * 60.0f;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// ParseEnvironmentFile @ 0x8267CD70
//
// Parses a text environment description file. Each line is "<FieldName> = <...>".
// The field name is scanned with "%s ="; the value(s) are dispatched to the
// matching consumer. Recognised fields fall into three groups:
//   * keyframe sub-blocks (Bloom / Vignette / Scattering / Lighting / Clouds),
//     handled by the templated ConsumeFieldValue<T> overloads;
//   * "TimeOfDay"  -> a time string parsed by ParseTimeOfDay into lrfTimeOfDay;
//   * the colour-cube name fields ("ColourCube" -> lpName buffer, "ColourCube0"
//     .. "ColourCube3" -> the four 256-byte lacColourCubes rows) and the four
//     "ColourCubeWeight0" .. "ColourCubeWeight3" floats -> lafColourCubeWeights.
// Returns true once the file is fully consumed; if the file cannot be opened the
// X360 returns the null FILE* (i.e. false).
bool ParseEnvironmentFile( float&                     lfTimeOfDay,
                           char                       (&laacColourCubeURIs)[4][256],
                           float                      (&lafColourCubeWeights)[4],
                           BrnEffects::BloomData&     lBloomData,
                           BrnEffects::VignetteData&  lVignetteData,
                           char*                      lpcColourCubeURI,
                           ScatteringData&            lScatteringData,
                           LightingData&              lLightingData,
                           CloudsData&                lCloudsData,
                           const char*                lpcFilename )
{
    FILE* lpFile = fopen( lpcFilename, "r" );

    if ( !lpFile )
        return false;

    lpcColourCubeURI[0] = 0;

    char lacFieldName[256];

    while ( ConsumeFieldName( lacFieldName, lpFile ) )
    {
        if ( !ConsumeFieldValue( lBloomData, lacFieldName, lpFile )
          && !ConsumeFieldValue( lVignetteData, lacFieldName, lpFile )
          && !ConsumeFieldValue( lScatteringData, lacFieldName, lpFile )
          && !ConsumeFieldValue( lLightingData, lacFieldName, lpFile )
          && !ConsumeFieldValue( lCloudsData, lacFieldName, lpFile ) )
        {
            if ( strcmp( lacFieldName, "TimeOfDay" ) == 0 )
            {
                char lacTimeOfDay[32];

                ConsumeFieldValue( lacTimeOfDay, lpFile );
                ParseTimeOfDay( lfTimeOfDay, lacTimeOfDay );
            }
            else if ( strcmp( lacFieldName, "ColourCube" ) == 0 )
            {
                if ( !ConsumeFieldValue( lpcColourCubeURI, lpFile ) )
                {
                    lpcColourCubeURI[0] = 0;
                }
            }
            else if ( strcmp( lacFieldName, "ColourCube0" ) == 0 )
            {
                ConsumeFieldValue( laacColourCubeURIs[0], lpFile );
            }
            else if ( strcmp( lacFieldName, "ColourCube1" ) == 0 )
            {
                ConsumeFieldValue( laacColourCubeURIs[1], lpFile );
            }
            else if ( strcmp( lacFieldName, "ColourCube2" ) == 0 )
            {
                ConsumeFieldValue( laacColourCubeURIs[2], lpFile );
            }
            else if ( strcmp( lacFieldName, "ColourCube3" ) == 0 )
            {
                ConsumeFieldValue( laacColourCubeURIs[3], lpFile );
            }
            else if ( strcmp( lacFieldName, "ColourCubeWeight0" ) == 0 )
            {
                ConsumeFieldValue( lafColourCubeWeights[0], lpFile );
            }
            else if ( strcmp( lacFieldName, "ColourCubeWeight1" ) == 0 )
            {
                ConsumeFieldValue( lafColourCubeWeights[1], lpFile );
            }
            else if ( strcmp( lacFieldName, "ColourCubeWeight2" ) == 0 )
            {
                ConsumeFieldValue( lafColourCubeWeights[2], lpFile );
            }
            else if ( strcmp( lacFieldName, "ColourCubeWeight3" ) == 0 )
            {
                ConsumeFieldValue( lafColourCubeWeights[3], lpFile );
            }
        }

        ConsumeEOL( lpFile );
    }

    fclose( lpFile );
    return true;
}

// ---------------------------------------------------------------------------
// Explicit instantiations of the shared ConsumeFieldValue<T> body -- one per
// recovered field table.
//   @ 0x82679160 / 0x82679528 / 0x82679CB8 / 0x8267A080
// ---------------------------------------------------------------------------
template bool ConsumeFieldValue< BrnEffects::BloomData >(
    BrnEffects::BloomData& lrData, const char* lpFieldName, FILE* lpFile );
template bool ConsumeFieldValue< BrnEffects::VignetteData >(
    BrnEffects::VignetteData& lrData, const char* lpFieldName, FILE* lpFile );
template bool ConsumeFieldValue< LightingData >(
    LightingData& lrData, const char* lpFieldName, FILE* lpFile );
template bool ConsumeFieldValue< CloudsData >(
    CloudsData& lrData, const char* lpFieldName, FILE* lpFile );
}
}
