#include "SharedClasses/World/BrnEnvironmentUtil.h"
#include "rw/math/vpu/vector2_operation.h"
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix33_operation_platform_inline.h"   // Matrix33FromXRotationAngle / Matrix33FromYRotationAngle
#include "rw/math/fpu/constants.h"
#include "rw/math/fpu/scalar_operation.h"

#include <cmath>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnWorld::EnvironmentSettings::ComputeSkyColour             @ 0x8267C5C0 (DWARF BrnEnvironmentUtil.cpp:50)
//   BrnWorld::EnvironmentSettings::ComputeIrradianceRigFromSky  @ 0x8267C948 (:100)
//   BrnWorld::EnvironmentSettings::ComputeKeyLightDirection     @ 0x82678AB0 (:156)
// Locals, callees and statement lines: DecFIGS _compile/BrnSharedClassesUnity.cpp and the PS3 line table.

namespace BrnWorld
{
namespace EnvironmentSettings
{

// The analytic sky model: a horizon colour that turns into the sun colour towards the sun, into the top colour with height
// and into the sun itself, darkened by the angle to the sun.
Vector3 ComputeSkyColour( Vector4::InParam lTopColourDrk,
                          Vector4::InParam lHorColourPow,
                          Vector4::InParam lSunColourPow,
                          Vector3::InParam lHorBleedSclPow,
                          Vector3::InParam lSunDir,
                          Vector3::InParam lDir )
{
    const Vector2 lDirXZ( lDir.GetX(), lDir.GetZ() );
    const Vector2 lSunXZ( lSunDir.GetX(), lSunDir.GetZ() );

    const float lfDirXZ = rw::math::vpu::Magnitude( lDirXZ );
    const float lfSunXZ = rw::math::vpu::Magnitude( lSunXZ );
    const float lfDen   = lfDirXZ * lfSunXZ;

    const float lfCT = ( lfDen < 0.001f /* 0x82013F90 */ ) ? 0.0f : static_cast<float>( rw::math::vpu::Dot( lDirXZ, lSunXZ ) ) / lfDen;
    const float lfTb = std::pow( ( lfCT + 1.0f ) * 0.5f, static_cast<float>( lHorBleedSclPow.GetY() ) ) * ( 1.0f - lSunDir.GetY() );

    const float lfDp = rw::math::vpu::Dot( lSunDir, lDir );
    const float lfCs = rw::math::fpu::Max( 0.0f, lfDp );
    const float lfTh = std::pow( rw::math::fpu::Max( 0.0f, static_cast<float>( lDir.GetY() ) ),
                                 static_cast<float>( lHorColourPow.GetW() * ( 1.0f + lHorBleedSclPow.GetX() * lfTb ) ) );
    const float lfTs = std::pow( lfCs, static_cast<float>( lSunColourPow.GetW() ) );
    const float lfTf = std::pow( lfCs, static_cast<float>( lHorBleedSclPow.GetZ() ) );

    const Vector3 lHorColour       = rw::math::vpu::Lerp( Vector3( lHorColourPow ), Vector3( lSunColourPow ), VecFloat( lfTf ) );
    const Vector3 lHorTopColour    = rw::math::vpu::Lerp( lHorColour, Vector3( lTopColourDrk ), VecFloat( lfTh ) );
    const Vector3 lHorTopSunColour = rw::math::vpu::Lerp( lHorTopColour, Vector3( lSunColourPow ), VecFloat( lfTs ) );

    const float lfDrk = lTopColourDrk.GetW() * ( ( lfDp + 1.0f ) * 0.5f ) + ( 1.0f - lTopColourDrk.GetW() );

    return lHorTopSunColour * lfDrk;
}

// One sky sample per face of the ambient rig: towards the sun, away from it, to its two sides, up and down.
void ComputeIrradianceRigFromSky( Vector3& lKeyFillColour,
                                  Vector3& lShadowFillColour,
                                  Vector3& lLeftFillColour,
                                  Vector3& lRightFillColour,
                                  Vector3& lUpFillColour,
                                  Vector3& lDownFillColour,
                                  Vector4::InParam lTopColourDrk,
                                  Vector4::InParam lHorColourPow,
                                  Vector4::InParam lSunColourPow,
                                  Vector3::InParam lHorBleedSclPow,
                                  Vector3::InParam lKeyLightDir )
{
    Vector3 lSampleScatteringVector;
    Vector3 lTemporaryNotUsed;
    float   lfDistanceScale = 1.0f;

    lSampleScatteringVector.Set( -lKeyLightDir.GetX(), VecFloat( 0.0f ), -lKeyLightDir.GetZ() );
    lSampleScatteringVector = rw::math::vpu::Normalize( lSampleScatteringVector ) * lfDistanceScale;
    lKeyFillColour = ComputeSkyColour( lTopColourDrk, lHorColourPow, lSunColourPow, lHorBleedSclPow, -lKeyLightDir, lSampleScatteringVector );

    lSampleScatteringVector.Set( lKeyLightDir.GetX(), VecFloat( 0.0f ), lKeyLightDir.GetZ() );
    lSampleScatteringVector = rw::math::vpu::Normalize( lSampleScatteringVector ) * lfDistanceScale;
    lShadowFillColour = ComputeSkyColour( lTopColourDrk, lHorColourPow, lSunColourPow, lHorBleedSclPow, -lKeyLightDir, lSampleScatteringVector );

    const Vector3 kUp( 0.0f, 1.0f, 0.0f );

    lSampleScatteringVector.Set( -lKeyLightDir.GetX(), VecFloat( 0.0f ), -lKeyLightDir.GetZ() );
    lSampleScatteringVector = rw::math::vpu::Normalize( rw::math::vpu::Cross( rw::math::vpu::Normalize( lSampleScatteringVector ), kUp ) ) * lfDistanceScale;
    lRightFillColour = ComputeSkyColour( lTopColourDrk, lHorColourPow, lSunColourPow, lHorBleedSclPow, -lKeyLightDir, lSampleScatteringVector );

    lSampleScatteringVector = -lSampleScatteringVector;
    lSampleScatteringVector.SetY( -lSampleScatteringVector.GetY() );
    lLeftFillColour = ComputeSkyColour( lTopColourDrk, lHorColourPow, lSunColourPow, lHorBleedSclPow, -lKeyLightDir, lSampleScatteringVector );

    lSampleScatteringVector.Set( 0.0f, lfDistanceScale, 0.0f );
    lUpFillColour = ComputeSkyColour( lTopColourDrk, lHorColourPow, lSunColourPow, lHorBleedSclPow, -lKeyLightDir, lSampleScatteringVector );

    lSampleScatteringVector.Set( 0.0f, -lfDistanceScale, 0.0f );
    lDownFillColour = ComputeSkyColour( lTopColourDrk, lHorColourPow, lSunColourPow, lHorBleedSclPow, -lKeyLightDir, lSampleScatteringVector );
}

// The direction the key light travels: the sun's elevation, tilted about X by an angle that runs from the horizon value to
// the midday one, then turned about Y with the rig.
Vector3 ComputeKeyLightDirection( f32 lfElevation,
                                  f32 lfRigRotation,
                                  f32 lfTiltInDegreesHorizon,
                                  f32 lfTiltInDegreesMidday )
{
    Vector3 lKeyLightDir;

    const float lfRangeCorrection    = ( lfElevation - rw::math::fpu::HALF_PI ) * 0.63661975f /* 0x820A82C4 */;
    const float lfAbsRangeCorrection = rw::math::fpu::Abs( lfRangeCorrection );
    const float lfInterpolator       = 1.0f - lfAbsRangeCorrection;

    const float lfAngleInRadiansHorizon = lfTiltInDegreesHorizon * rw::math::fpu::DEGREES_TO_RADIANS;
    const float lfAngleInRadiansMidday  = lfTiltInDegreesMidday * rw::math::fpu::DEGREES_TO_RADIANS;
    const float lfAngleInRadians        = lfInterpolator * ( lfAngleInRadiansMidday - lfAngleInRadiansHorizon ) + lfAngleInRadiansHorizon;

    const float lfRigRotationInRadians = lfRigRotation * rw::math::fpu::DEGREES_TO_RADIANS;

    lKeyLightDir = Vector3( -std::cos( lfElevation ), -std::sin( lfElevation ), 0.0f ) * rw::math::vpu::Matrix33FromXRotationAngle( lfAngleInRadians );
    lKeyLightDir = lKeyLightDir * rw::math::vpu::Matrix33FromYRotationAngle( lfRigRotationInRadians );

    return lKeyLightDir;
}

}
}
