#ifndef BRN_ENV_SCATTERING_DATA_H
#define BRN_ENV_SCATTERING_DATA_H

#include "types.hpp"
#include "rw/math/vpu/types.h"
#include "SharedClasses/Graphics/BrnEffectsData.h"   // NamedField

namespace BrnWorld
{
namespace EnvironmentSettings
{
// Reconstructed from BURNOUT_X360_ARTIST.XEX.
// Default atmospheric-scattering keyframe: six colour vectors copied from the
// module's static default template, interleaved with explicit scalar fields.
// Field names/types per burnout.wiki (Environment Keyframe ->
// BrnWorld::EnvironmentSettings::ScatteringData); offsets verified against the
// X360 pseudocode.
class ScatteringData
{
public:
    // DecFIGS BrnEnvironmentData.h:47-69: the default keyframe.
    static const rw::math::vpu::Vector3 kv3DefSkyTopColour;
    static const rw::math::vpu::Vector3 kv3DefSkyHorColour;
    static const rw::math::vpu::Vector3 kv3DefSkySunColour;
    static const float kfDefSkyHorPow;
    static const float kfDefSkySunPow;
    static const float kfDefSkyDrk;
    static const float kfDefSkyHorBleedScl;
    static const float kfDefSkyHorBleedPow;
    static const float kfDefSkySunBleedPow;
    static const rw::math::vpu::Vector3 kv3DefScattTopColour;
    static const rw::math::vpu::Vector3 kv3DefScattHorColour;
    static const rw::math::vpu::Vector3 kv3DefScattSunColour;
    static const float kfDefScattHorPow;
    static const float kfDefScattSunPow;
    static const float kfDefScattDrk;
    static const float kfDefScattHorBleedScl;
    static const float kfDefScattHorBleedPow;
    static const float kfDefScattSunBleedPow;
    static const float kafDefScattDist[2];
    static const float kfDefScattPow;
    static const float kfDefScattCap;

    void Construct();

    // 4-way per-member weighted blend @ 0x827AF468 (body beside Construct in
    // BrnEnvScatteringData.cpp since the envfix round, 2026-08-16 -- the address
    // in the previous comment was a placeholder). Sets this keyframe to the
    // element-wise weighted sum
    //   *this = A0*wA0 + A1*wA1 + B0*wB0 + B1*wB1
    // over every float of the layout EXCEPT the +0x48 alignment pad, which the
    // guest never writes (see the body's banner). Matches the CloudsData 4-way form.
    // There is NO 2-way overload in BURNOUT_X360_ARTIST.XEX -- the only
    // ScatteringData::SetToBlend symbol in the image is this one; the LegacySrc
    // header's 2-way was inlined away or dropped, and nothing in the tree calls it.
    void SetToBlend( const ScatteringData& lValueA0, float lfWeightA0,
                     const ScatteringData& lValueA1, float lfWeightA1,
                     const ScatteringData& lValueB0, float lfWeightB0,
                     const ScatteringData& lValueB1, float lfWeightB1 );

    // PUBLIC per the DWARF (BrnEnvironmentData.h:71-93 are struct members with no access specifier);
    // EnvironmentManager::GenerateShaderConstants @0x827D0098 reads them by name.
public:
    static const NamedField kaNamedFields[22];   // ARTIST 0x820A4690 (DecFIGS BrnEnvironmentData.h:100)

    float mv3SkyTopColour[4];     // 0x00 (Vector3)
    float mv3SkyHorColour[4];     // 0x10 (Vector3)
    float mv3SkySunColour[4];     // 0x20 (Vector3)
    float mfSkyHorPow;            // 0x30
    float mfSkySunPow;            // 0x34
    float mfSkyDrk;               // 0x38
    float mfSkyHorBleedScl;       // 0x3C
    float mfSkyHorBleedPow;       // 0x40
    float mfSkySunBleedPow;       // 0x44
    u8    mPad48[8];              // 0x48 padding
    float mv3ScattTopColour[4];   // 0x50 (Vector3)
    float mv3ScattHorColour[4];   // 0x60 (Vector3)
    float mv3ScattSunColour[4];   // 0x70 (Vector3)
    float mfScattHorPow;          // 0x80
    float mfScattSunPow;          // 0x84
    float mfScattDrk;             // 0x88
    float mfScattHorBleedScl;     // 0x8C
    float mfScattHorBleedPow;     // 0x90
    float mfScattSunBleedPow;     // 0x94
    float mafScattDist[2];        // 0x98
    float mfScattPow;             // 0xA0
    float mfScattCap;             // 0xA4
};
}
}

#endif
