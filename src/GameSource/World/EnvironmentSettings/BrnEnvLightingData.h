#ifndef BRN_ENV_LIGHTING_DATA_H
#define BRN_ENV_LIGHTING_DATA_H

#include "types.hpp"
#include "rw/math/vpu/types.h"
#include "SharedClasses/Graphics/BrnEffectsData.h"   // NamedField

namespace BrnWorld
{
namespace EnvironmentSettings
{
// Reconstructed from BURNOUT_X360_ARTIST.XEX.
// Default lighting keyframe: eight colour vectors copied from the module's
// static default template, plus one scalar override. Field names/types per
// burnout.wiki (Environment Keyframe ->
// BrnWorld::EnvironmentSettings::LightingData); offsets verified against the
// X360 pseudocode.
class LightingData
{
public:
    // DecFIGS BrnEnvironmentData.h:127-135: the default keyframe.
    static const rw::math::vpu::Vector3 kv3DefKeyLightColour;
    static const rw::math::vpu::Vector3 kv3DefSpecularColour;
    static const rw::math::vpu::Vector3 kv3DefKeyFillColour;
    static const rw::math::vpu::Vector3 kv3DefShadowFillColour;
    static const rw::math::vpu::Vector3 kv3DefRightFillColour;
    static const rw::math::vpu::Vector3 kv3DefLeftFillColour;
    static const rw::math::vpu::Vector3 kv3DefUpFillColour;
    static const rw::math::vpu::Vector3 kv3DefDownFillColour;
    static const float kfDefAmbientIrradianceScale;

    void Construct();

    // 4-way per-member weighted blend @ 0x827AFAA8 (body beside Construct in
    // BrnEnvLightingData.cpp since the envfix round, 2026-08-16 -- the address in
    // the previous comment was a placeholder). Sets this keyframe to the
    // element-wise weighted sum
    //   *this = A0*wA0 + A1*wA1 + B0*wB0 + B1*wB1
    // over ALL 33 floats of the layout (no holes here). Matches the CloudsData
    // 4-way form. There is NO 2-way overload in BURNOUT_X360_ARTIST.XEX.
    void SetToBlend( const LightingData& lValueA0, float lfWeightA0,
                     const LightingData& lValueA1, float lfWeightA1,
                     const LightingData& lValueB0, float lfWeightB0,
                     const LightingData& lValueB1, float lfWeightB1 );

    // PUBLIC per the DWARF (BrnEnvironmentData.h:137-146 are struct members with no access
    // specifier); EnvironmentManager::GenerateShaderConstants @0x827D0098 reads them by name.
public:
    static const NamedField kaNamedFields[9];   // ARTIST 0x820A5D40 (DecFIGS BrnEnvironmentData.h:150)

    rw::math::vpu::Vector3 mv3KeyLightColour;      // 0x00
    rw::math::vpu::Vector3 mv3SpecularColour;      // 0x10
    rw::math::vpu::Vector3 mv3KeyFillColour;       // 0x20
    rw::math::vpu::Vector3 mv3ShadowFillColour;    // 0x30
    rw::math::vpu::Vector3 mv3RightFillColour;     // 0x40
    rw::math::vpu::Vector3 mv3LeftFillColour;      // 0x50
    rw::math::vpu::Vector3 mv3UpFillColour;        // 0x60
    rw::math::vpu::Vector3 mv3DownFillColour;      // 0x70
    float mfAmbientIrradianceScale;  // 0x80
};
}
}

#endif
