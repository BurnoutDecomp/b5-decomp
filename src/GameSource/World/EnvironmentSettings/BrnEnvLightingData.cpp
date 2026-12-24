#include "BrnEnvLightingData.h"

#include <string.h>

// Holds functions of SharedClasses/World/BrnEnvironmentData.cpp.

namespace BrnWorld
{
namespace EnvironmentSettings
{
// DecFIGS BrnEnvironmentData.h:127-135. ARTIST fills the eight vectors at start-up (initializers 0x82C60E88..0x82C61068, from the
// .rdata words cited here).
const rw::math::vpu::Vector3 LightingData::kv3DefKeyLightColour(1.0f, 0.9f, 0.95f);       // 0x82FFAEE0: 0x82001C98, 0x820A465C, 0x82004FDC
const rw::math::vpu::Vector3 LightingData::kv3DefSpecularColour(1.0f, 0.95f, 0.9f);       // 0x82FFB090: 0x82001C98, 0x82004FDC, 0x820A465C
const rw::math::vpu::Vector3 LightingData::kv3DefKeyFillColour(1.2f, 1.2f, 1.2f);         // 0x82FFB1F0: 0x82009B84
const rw::math::vpu::Vector3 LightingData::kv3DefShadowFillColour(0.5f, 0.5f, 0.55f);     // 0x82FFB040: 0x820A4620, 0x8204E448
const rw::math::vpu::Vector3 LightingData::kv3DefRightFillColour(0.96f, 1.0f, 0.9f);      // 0x82FFB050: 0x82097A30, 0x82001C98, 0x820A465C
const rw::math::vpu::Vector3 LightingData::kv3DefLeftFillColour(0.96f, 1.0f, 0.9f);       // 0x82FFB010: the same three words
const rw::math::vpu::Vector3 LightingData::kv3DefUpFillColour(0.3f, 0.4f, 0.48f);         // 0x82FFAE10
const rw::math::vpu::Vector3 LightingData::kv3DefDownFillColour(0.95f, 0.97f, 0.97f);     // 0x82FFAE40: 0x82004FDC, 0x82094B68
const float LightingData::kfDefAmbientIrradianceScale = 0.2f;                              // ARTIST LightingData::Construct 0x826750E0

namespace
{
    // See the twin helper in BrnEnvScatteringData.cpp: the de-inlined 4-lane
    // weighted sum the guest emits as vmulfp128 + three vmaddfp. It has its own name because the
    // shared classes unity includes both files.
    void BlendLightingVec4(float* lpfDst,
                   const float* lpfA0, float lfWeightA0,
                   const float* lpfA1, float lfWeightA1,
                   const float* lpfB0, float lfWeightB0,
                   const float* lpfB1, float lfWeightB1)
    {
        for (int i = 0; i < 4; ++i)
        {
            lpfDst[i] = lpfA0[i] * lfWeightA0 + lpfA1[i] * lfWeightA1
                      + lpfB0[i] * lfWeightB0 + lpfB1[i] * lfWeightB1;
        }
    }
}

void LightingData::Construct()
{
    memcpy(mv3KeyLightColour, &kv3DefKeyLightColour, sizeof(mv3KeyLightColour));
    memcpy(mv3SpecularColour, &kv3DefSpecularColour, sizeof(mv3SpecularColour));
    memcpy(mv3KeyFillColour, &kv3DefKeyFillColour, sizeof(mv3KeyFillColour));
    memcpy(mv3ShadowFillColour, &kv3DefShadowFillColour, sizeof(mv3ShadowFillColour));
    memcpy(mv3RightFillColour, &kv3DefRightFillColour, sizeof(mv3RightFillColour));
    memcpy(mv3LeftFillColour, &kv3DefLeftFillColour, sizeof(mv3LeftFillColour));
    memcpy(mv3UpFillColour, &kv3DefUpFillColour, sizeof(mv3UpFillColour));
    memcpy(mv3DownFillColour, &kv3DefDownFillColour, sizeof(mv3DownFillColour));
    mfAmbientIrradianceScale = kfDefAmbientIrradianceScale;
}

// ---------------------------------------------------------------------------
// SetToBlend (4-way) @ 0x827AFAA8
//
// *this = A0*wA0 + A1*wA1 + B0*wB0 + B1*wB1, element-wise over the WHOLE
// LightingData layout -- unlike ScatteringData there is no hole here: the guest
// writes eight 16-byte vector stores (+0x00 +0x10 +0x20 +0x30 +0x40 +0x50 +0x60
// +0x70) and one scalar store (+0x80), i.e. all 33 floats of the 0x84-byte class.
// Store list read off the disassembly:
//   0x827AFBB8 stvx128 v0, r0, r3      -> +0x00 mv3KeyLightColour
//   0x827AFCC0 stvx128 v0, r3, r9(=0x10) -> +0x10 mv3SpecularColour
//   0x827AFCE8 stvx128 v0, r3, r7(=0x20) -> +0x20 mv3KeyFillColour
//   0x827AFDE8 stvx128 v0, r3, r9(=0x30) -> +0x30 mv3ShadowFillColour
//   0x827AFE9C stvx128 v0, r3, r9(=0x40) -> +0x40 mv3RightFillColour
//   0x827AFF08 stvx128 v0, r3, r7(=0x50) -> +0x50 mv3LeftFillColour
//   0x827AFF5C stvx128 v0, r3, r9(=0x60) -> +0x60 mv3UpFillColour
//   0x827AFFEC stvx128 v0, r3, r9(=0x70) -> +0x70 mv3DownFillColour
//   0x827B0010 stfs    f0, 0x80(r3)      -> +0x80 mfAmbientIrradianceScale
//     (0x827AFFF0-0x827B000C: f0 = A1*f2; f0 = A0*f1 + f0; f0 = B0*f3 + f0;
//      f0 = B1*f4 + f0 -- the same fmuls/3x fmadds chain as ScatteringData.)
//
// PARAMETER ORDER FROM THE ASM (a float argument skips its GPR slot on PPC):
// r3=this, r4=A0/f1=wA0, r6=A1/f2=wA1, r8=B0/f3=wB0, r10=B1/f4=wB1 -- the
// interleaved (value, weight) list the DWARF and the LegacySrc header declare.
// ---------------------------------------------------------------------------
void LightingData::SetToBlend( const LightingData& lValueA0, float lfWeightA0,
                               const LightingData& lValueA1, float lfWeightA1,
                               const LightingData& lValueB0, float lfWeightB0,
                               const LightingData& lValueB1, float lfWeightB1 )
{
    BlendLightingVec4( mv3KeyLightColour,
               lValueA0.mv3KeyLightColour, lfWeightA0, lValueA1.mv3KeyLightColour, lfWeightA1,
               lValueB0.mv3KeyLightColour, lfWeightB0, lValueB1.mv3KeyLightColour, lfWeightB1 );
    BlendLightingVec4( mv3SpecularColour,
               lValueA0.mv3SpecularColour, lfWeightA0, lValueA1.mv3SpecularColour, lfWeightA1,
               lValueB0.mv3SpecularColour, lfWeightB0, lValueB1.mv3SpecularColour, lfWeightB1 );
    BlendLightingVec4( mv3KeyFillColour,
               lValueA0.mv3KeyFillColour, lfWeightA0, lValueA1.mv3KeyFillColour, lfWeightA1,
               lValueB0.mv3KeyFillColour, lfWeightB0, lValueB1.mv3KeyFillColour, lfWeightB1 );
    BlendLightingVec4( mv3ShadowFillColour,
               lValueA0.mv3ShadowFillColour, lfWeightA0, lValueA1.mv3ShadowFillColour, lfWeightA1,
               lValueB0.mv3ShadowFillColour, lfWeightB0, lValueB1.mv3ShadowFillColour, lfWeightB1 );
    BlendLightingVec4( mv3RightFillColour,
               lValueA0.mv3RightFillColour, lfWeightA0, lValueA1.mv3RightFillColour, lfWeightA1,
               lValueB0.mv3RightFillColour, lfWeightB0, lValueB1.mv3RightFillColour, lfWeightB1 );
    BlendLightingVec4( mv3LeftFillColour,
               lValueA0.mv3LeftFillColour, lfWeightA0, lValueA1.mv3LeftFillColour, lfWeightA1,
               lValueB0.mv3LeftFillColour, lfWeightB0, lValueB1.mv3LeftFillColour, lfWeightB1 );
    BlendLightingVec4( mv3UpFillColour,
               lValueA0.mv3UpFillColour, lfWeightA0, lValueA1.mv3UpFillColour, lfWeightA1,
               lValueB0.mv3UpFillColour, lfWeightB0, lValueB1.mv3UpFillColour, lfWeightB1 );
    BlendLightingVec4( mv3DownFillColour,
               lValueA0.mv3DownFillColour, lfWeightA0, lValueA1.mv3DownFillColour, lfWeightA1,
               lValueB0.mv3DownFillColour, lfWeightB0, lValueB1.mv3DownFillColour, lfWeightB1 );

    mfAmbientIrradianceScale =
          lValueA0.mfAmbientIrradianceScale * lfWeightA0
        + lValueA1.mfAmbientIrradianceScale * lfWeightA1
        + lValueB0.mfAmbientIrradianceScale * lfWeightB0
        + lValueB1.mfAmbientIrradianceScale * lfWeightB1;
}
}
}
