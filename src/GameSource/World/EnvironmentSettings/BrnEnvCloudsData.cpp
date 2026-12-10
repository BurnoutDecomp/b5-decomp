#include "BrnEnvCloudsData.h"

#include <string.h>

namespace BrnWorld
{
namespace EnvironmentSettings
{
// DecFIGS BrnEnvironmentData.h:178-179 declares the two Vector3 arrays.
// ARTIST initializes the arrays at 0x82FFADF0 and 0x82FFB060 in 0x82C610E4-0x82C6115C.
rw::math::vpu::Vector3 CloudsData::kav3DefLayerLiteColour[2] =
{
    // ARTIST initializer 0x82C610B4 reads 0.8f from 0x820054C8.
    rw::math::vpu::Vector3(0.8f, 0.8f, 0.8f),
    rw::math::vpu::Vector3(0.8f, 0.8f, 0.8f),
};
rw::math::vpu::Vector3 CloudsData::kav3DefLayerDarkColour[2] =
{
    // ARTIST initializer 0x82C61114 reads 0.6f from 0x82004D00.
    rw::math::vpu::Vector3(0.6f, 0.6f, 0.6f),
    rw::math::vpu::Vector3(0.6f, 0.6f, 0.6f),
};

// DecFIGS BrnEnvironmentData.h:180-185. ARTIST uses two-float copies.
const float CloudsData::kafDefLayerDensity[2] = { 0.6f, 0.6f }; // 0x820A4664
const float CloudsData::kafDefLayerFeathering[2] = { 0.2f, 0.2f }; // 0x820A466C
const float CloudsData::kafDefLayerOpacity[2] = { 1.0f, 1.0f }; // 0x820A4674
const float CloudsData::kafDefLayerSpeed[2] = { 30.0f, 30.0f }; // 0x820A467C
const float CloudsData::kafDefLayerScale[2] = { 7000.0f, 7000.0f }; // 0x820A4684
const float CloudsData::kfDefDirectionAngle = 0.0f; // 0x82001CC0

void CloudsData::Construct()
{
    // ARTIST 0x826751AC-0x82675224 copies complete colour and parameter pairs.
    memcpy(mav3LayerLiteColour, kav3DefLayerLiteColour, sizeof(mav3LayerLiteColour));
    memcpy(mav3LayerDarkColour, kav3DefLayerDarkColour, sizeof(mav3LayerDarkColour));
    memcpy(mafLayerDensity, kafDefLayerDensity, sizeof(mafLayerDensity));
    memcpy(mafLayerFeathering, kafDefLayerFeathering, sizeof(mafLayerFeathering));
    memcpy(mafLayerOpacity, kafDefLayerOpacity, sizeof(mafLayerOpacity));
    memcpy(mafLayerSpeed, kafDefLayerSpeed, sizeof(mafLayerSpeed));
    memcpy(mafLayerScale, kafDefLayerScale, sizeof(mafLayerScale));
    mfDirectionAngle = kfDefDirectionAngle;
}

// ---------------------------------------------------------------------------
// SetToBlend (4-way) @ 0x82675FC0
//
// Sets this keyframe to the weighted sum of four source keyframes:
//     *this = lValueA0 * lfWeightA0 + lValueA1 * lfWeightA1
//           + lValueB0 * lfWeightB0 + lValueB1 * lfWeightB1
// applied element-wise across every float field of CloudsData (the two colour
// arrays and every per-layer parameter, including mfDirectionAngle). The guest
// blends the 0x40-byte colour block with a two-iteration SIMD unroll and the
// trailing scalar pairs with paired FPU multiply-adds; the net effect is this
// uniform element-wise weighted sum over the 0x00..0x68 float layout.
void CloudsData::SetToBlend( const CloudsData& lValueA0, float lfWeightA0,
                            const CloudsData& lValueA1, float lfWeightA1,
                            const CloudsData& lValueB0, float lfWeightB0,
                            const CloudsData& lValueB1, float lfWeightB1 )
{
    float*       lpfDst = reinterpret_cast<float*>( this );
    const float* lpfA0  = reinterpret_cast<const float*>( &lValueA0 );
    const float* lpfA1  = reinterpret_cast<const float*>( &lValueA1 );
    const float* lpfB0  = reinterpret_cast<const float*>( &lValueB0 );
    const float* lpfB1  = reinterpret_cast<const float*>( &lValueB1 );

    // 0x6C bytes / 4 == 27 floats: colour arrays (0x00..0x3F) + parameter
    // pairs (0x40..0x67) + mfDirectionAngle (0x68).
    for ( int i = 0; i < 27; ++i )
    {
        lpfDst[i] = lpfA0[i] * lfWeightA0 + lpfA1[i] * lfWeightA1
                  + lpfB0[i] * lfWeightB0 + lpfB1[i] * lfWeightB1;
    }
}
}
}
