#include "BrnEnvCloudsData.h"
#include "rw/math/vpu/vector3_operation.h"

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

// @ 0x82675FC0 (DWARF BrnEnvironmentData.cpp:1042, local i :1045): every per-layer member of the two layers, then the
// direction angle.
void CloudsData::SetToBlend( const CloudsData& lValueA0, float lfWeightA0,
                            const CloudsData& lValueA1, float lfWeightA1,
                            const CloudsData& lValueB0, float lfWeightB0,
                            const CloudsData& lValueB1, float lfWeightB1 )
{
    for ( int i = 0; i < 2; ++i )
    {
        mav3LayerLiteColour[i] = lValueA0.mav3LayerLiteColour[i] * lfWeightA0
            + lValueA1.mav3LayerLiteColour[i] * lfWeightA1
            + lValueB0.mav3LayerLiteColour[i] * lfWeightB0
            + lValueB1.mav3LayerLiteColour[i] * lfWeightB1;

        mav3LayerDarkColour[i] = lValueA0.mav3LayerDarkColour[i] * lfWeightA0
            + lValueA1.mav3LayerDarkColour[i] * lfWeightA1
            + lValueB0.mav3LayerDarkColour[i] * lfWeightB0
            + lValueB1.mav3LayerDarkColour[i] * lfWeightB1;

        mafLayerDensity[i] = lValueA0.mafLayerDensity[i] * lfWeightA0
            + lValueA1.mafLayerDensity[i] * lfWeightA1
            + lValueB0.mafLayerDensity[i] * lfWeightB0
            + lValueB1.mafLayerDensity[i] * lfWeightB1;

        mafLayerFeathering[i] = lValueA0.mafLayerFeathering[i] * lfWeightA0
            + lValueA1.mafLayerFeathering[i] * lfWeightA1
            + lValueB0.mafLayerFeathering[i] * lfWeightB0
            + lValueB1.mafLayerFeathering[i] * lfWeightB1;

        mafLayerOpacity[i] = lValueA0.mafLayerOpacity[i] * lfWeightA0
            + lValueA1.mafLayerOpacity[i] * lfWeightA1
            + lValueB0.mafLayerOpacity[i] * lfWeightB0
            + lValueB1.mafLayerOpacity[i] * lfWeightB1;

        mafLayerSpeed[i] = lValueA0.mafLayerSpeed[i] * lfWeightA0
            + lValueA1.mafLayerSpeed[i] * lfWeightA1
            + lValueB0.mafLayerSpeed[i] * lfWeightB0
            + lValueB1.mafLayerSpeed[i] * lfWeightB1;

        mafLayerScale[i] = lValueA0.mafLayerScale[i] * lfWeightA0
            + lValueA1.mafLayerScale[i] * lfWeightA1
            + lValueB0.mafLayerScale[i] * lfWeightB0
            + lValueB1.mafLayerScale[i] * lfWeightB1;
    }

    mfDirectionAngle = lValueA0.mfDirectionAngle * lfWeightA0
        + lValueA1.mfDirectionAngle * lfWeightA1
        + lValueB0.mfDirectionAngle * lfWeightB0
        + lValueB1.mfDirectionAngle * lfWeightB1;
}
}
}
