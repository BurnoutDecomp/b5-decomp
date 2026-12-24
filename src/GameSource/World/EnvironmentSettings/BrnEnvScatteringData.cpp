#include "BrnEnvScatteringData.h"

#include <string.h>

// Holds functions of SharedClasses/World/BrnEnvironmentData.cpp.

namespace BrnWorld
{
namespace EnvironmentSettings
{
// DecFIGS BrnEnvironmentData.h:47-69. ARTIST fills the six vectors at start-up (initializers 0x82C60D00..0x82C60E50, from the
// .rdata words cited here) and keeps the scalars in .rdata from 0x820A4620.
const rw::math::vpu::Vector3 ScatteringData::kv3DefSkyTopColour(0.0f, 0.3f, 0.9f);     // 0x82FFB170: 0x82001CC0, 0x82004740, 0x820A465C
const rw::math::vpu::Vector3 ScatteringData::kv3DefSkyHorColour(0.9f, 1.0f, 1.0f);     // 0x82FFB000: 0x820A465C, 0x82001C98
const rw::math::vpu::Vector3 ScatteringData::kv3DefSkySunColour(1.0f, 1.0f, 1.0f);     // 0x82FFB080: 0x82001C98
const float ScatteringData::kfDefSkyHorPow = 0.5f;          // 0x820A4620
const float ScatteringData::kfDefSkySunPow = 9.0f;          // 0x820A4624
const float ScatteringData::kfDefSkyDrk = 0.0f;             // 0x82001CC0
const float ScatteringData::kfDefSkyHorBleedScl = 13.0f;    // 0x820A462C
const float ScatteringData::kfDefSkyHorBleedPow = 9.0f;     // 0x820A4624
const float ScatteringData::kfDefSkySunBleedPow = 7.0f;     // 0x820A4634

const rw::math::vpu::Vector3 ScatteringData::kv3DefScattTopColour(0.0f, 0.1f, 0.3f);   // 0x82FFB020: 0x82001CC0, 0x82004014, 0x82004740
const rw::math::vpu::Vector3 ScatteringData::kv3DefScattHorColour(0.7f, 0.8f, 0.9f);   // 0x82FFB200: 0x82004C68, 0x820054C8, 0x820A465C
const rw::math::vpu::Vector3 ScatteringData::kv3DefScattSunColour(1.0f, 1.0f, 1.0f);   // 0x82FFAE30: 0x82001C98
const float ScatteringData::kfDefScattHorPow = 0.5f;        // 0x820A4620
const float ScatteringData::kfDefScattSunPow = 9.0f;        // 0x820A4624
const float ScatteringData::kfDefScattDrk = 0.0f;           // 0x82001CC0
const float ScatteringData::kfDefScattHorBleedScl = 13.0f;  // 0x820A462C
const float ScatteringData::kfDefScattHorBleedPow = 9.0f;   // 0x820A4624
const float ScatteringData::kfDefScattSunBleedPow = 14.0f;  // 0x820A464C

const float ScatteringData::kafDefScattDist[2] = { 100.0f, 6000.0f };   // 0x820A4650
const float ScatteringData::kfDefScattPow = 0.31f;          // 0x820A4658
const float ScatteringData::kfDefScattCap = 0.9f;           // 0x820A465C

namespace
{
    // The 4-lane weighted sum SetToBlend runs on every colour member. The guest
    // emits it as vmulfp128 + three vmaddfp on a 16-byte register; the original
    // source wrote it with rw::math Vector3 operator* / operator+ (LegacySrc
    // SharedClasses/World/BrnEnvironmentData.h). All four lanes are written --
    // the guest's stvx128 stores the whole register, w lane included.
    void BlendVec4(float* lpfDst,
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

// ARTIST 0x82674FD0 copies the six vectors whole and the distance pair as one doubleword.
void ScatteringData::Construct()
{
    memcpy(mv3SkyTopColour, &kv3DefSkyTopColour, sizeof(mv3SkyTopColour));
    memcpy(mv3SkyHorColour, &kv3DefSkyHorColour, sizeof(mv3SkyHorColour));
    memcpy(mv3SkySunColour, &kv3DefSkySunColour, sizeof(mv3SkySunColour));
    mfSkyHorPow      = kfDefSkyHorPow;
    mfSkySunPow      = kfDefSkySunPow;
    mfSkyDrk         = kfDefSkyDrk;
    mfSkyHorBleedScl = kfDefSkyHorBleedScl;
    mfSkyHorBleedPow = kfDefSkyHorBleedPow;
    mfSkySunBleedPow = kfDefSkySunBleedPow;

    memcpy(mv3ScattTopColour, &kv3DefScattTopColour, sizeof(mv3ScattTopColour));
    memcpy(mv3ScattHorColour, &kv3DefScattHorColour, sizeof(mv3ScattHorColour));
    memcpy(mv3ScattSunColour, &kv3DefScattSunColour, sizeof(mv3ScattSunColour));
    mfScattHorPow      = kfDefScattHorPow;
    mfScattSunPow      = kfDefScattSunPow;
    mfScattDrk         = kfDefScattDrk;
    mfScattHorBleedScl = kfDefScattHorBleedScl;
    mfScattHorBleedPow = kfDefScattHorBleedPow;
    mfScattSunBleedPow = kfDefScattSunBleedPow;

    memcpy(mafScattDist, kafDefScattDist, sizeof(mafScattDist));
    mfScattPow = kfDefScattPow;
    mfScattCap = kfDefScattCap;
}

// ---------------------------------------------------------------------------
// SetToBlend (4-way) @ 0x827AF468
//
// *this = A0*wA0 + A1*wA1 + B0*wB0 + B1*wB1, applied ELEMENT-WISE over the whole
// ScatteringData layout EXCEPT the 8-byte alignment gap at +0x48 (mPad48).
//
// The guest's stores, read off the disassembly, are exactly:
//   stvx128 +0x00 / +0x10 / +0x20            (mv3Sky{Top,Hor,Sun}Colour, 4 lanes each)
//   stfs    +0x30 +0x34 +0x38 +0x3C +0x40 +0x44
//   stvx128 +0x50 / +0x60 / +0x70            (mv3Scatt{Top,Hor,Sun}Colour)
//   stfs    +0x80 +0x84 +0x88 +0x8C +0x90 +0x94 +0x98 +0x9C +0xA0 +0xA4
// -- +0x48 and +0x4C are NEVER written: 0x827AF670 goes straight from the +0x44
// scalar group to the +0x50 vector. That hole is the Vector3 alignment pad
// between mfSkySunBleedPow and mv3ScattTopColour; the parser's field-descriptor
// table at 0x820A4690 (22 records, offsets 0x00..0xA4) has no record there
// either, so it is genuinely not a field. DO NOT "helpfully" blend it.
//
// Every arithmetic step has the same shape. The guest broadcasts each weight into
// a VMX lane (stfs -> lvx128 -> vspltw) and runs vmulfp128 + three vmaddfp for the
// vector members, and fmuls + three fmadds for the scalars, e.g. @0x827AF670:
//   f0 = A1.f*wA1 ; f0 = A0.f*wA0 + f0 ; f0 = B0.f*wB0 + f0 ; f0 = B1.f*wB1 + f0
// == A0*wA0 + A1*wA1 + B0*wB0 + B1*wB1 (only the first addition's operand order is
// reassociated, and IEEE addition is commutative, so the result is bit-identical).
//
// PARAMETER ORDER COMES FROM THE ASM, not the pseudocode: a float argument skips
// its GPR slot on PPC, so r3=this, r4=A0 with f1=wA0, r6=A1/f2, r8=B0/f3,
// r10=B1/f4 -- the interleaved (value, weight) list that the DWARF
// (SharedClasses/World/BrnEnvironmentData.h, ScatteringData::SetToBlend 4-way),
// the LegacySrc header and the committed CloudsData 4-way all declare.
// ---------------------------------------------------------------------------
void ScatteringData::SetToBlend( const ScatteringData& lValueA0, float lfWeightA0,
                                 const ScatteringData& lValueA1, float lfWeightA1,
                                 const ScatteringData& lValueB0, float lfWeightB0,
                                 const ScatteringData& lValueB1, float lfWeightB1 )
{
    // +0x00 / +0x10 / +0x20 -- the three sky colours (stvx128, all four lanes).
    BlendVec4( mv3SkyTopColour,
               lValueA0.mv3SkyTopColour, lfWeightA0, lValueA1.mv3SkyTopColour, lfWeightA1,
               lValueB0.mv3SkyTopColour, lfWeightB0, lValueB1.mv3SkyTopColour, lfWeightB1 );
    BlendVec4( mv3SkyHorColour,
               lValueA0.mv3SkyHorColour, lfWeightA0, lValueA1.mv3SkyHorColour, lfWeightA1,
               lValueB0.mv3SkyHorColour, lfWeightB0, lValueB1.mv3SkyHorColour, lfWeightB1 );
    BlendVec4( mv3SkySunColour,
               lValueA0.mv3SkySunColour, lfWeightA0, lValueA1.mv3SkySunColour, lfWeightA1,
               lValueB0.mv3SkySunColour, lfWeightB0, lValueB1.mv3SkySunColour, lfWeightB1 );

    // +0x30 .. +0x44 -- the six sky shape scalars.
    mfSkyHorPow      = lValueA0.mfSkyHorPow * lfWeightA0 + lValueA1.mfSkyHorPow * lfWeightA1
                     + lValueB0.mfSkyHorPow * lfWeightB0 + lValueB1.mfSkyHorPow * lfWeightB1;
    mfSkySunPow      = lValueA0.mfSkySunPow * lfWeightA0 + lValueA1.mfSkySunPow * lfWeightA1
                     + lValueB0.mfSkySunPow * lfWeightB0 + lValueB1.mfSkySunPow * lfWeightB1;
    mfSkyDrk         = lValueA0.mfSkyDrk * lfWeightA0 + lValueA1.mfSkyDrk * lfWeightA1
                     + lValueB0.mfSkyDrk * lfWeightB0 + lValueB1.mfSkyDrk * lfWeightB1;
    mfSkyHorBleedScl = lValueA0.mfSkyHorBleedScl * lfWeightA0 + lValueA1.mfSkyHorBleedScl * lfWeightA1
                     + lValueB0.mfSkyHorBleedScl * lfWeightB0 + lValueB1.mfSkyHorBleedScl * lfWeightB1;
    mfSkyHorBleedPow = lValueA0.mfSkyHorBleedPow * lfWeightA0 + lValueA1.mfSkyHorBleedPow * lfWeightA1
                     + lValueB0.mfSkyHorBleedPow * lfWeightB0 + lValueB1.mfSkyHorBleedPow * lfWeightB1;
    mfSkySunBleedPow = lValueA0.mfSkySunBleedPow * lfWeightA0 + lValueA1.mfSkySunBleedPow * lfWeightA1
                     + lValueB0.mfSkySunBleedPow * lfWeightB0 + lValueB1.mfSkySunBleedPow * lfWeightB1;

    // mPad48 (+0x48..+0x4F) is deliberately left alone -- the guest never writes it.

    // +0x50 / +0x60 / +0x70 -- the three scattering colours.
    BlendVec4( mv3ScattTopColour,
               lValueA0.mv3ScattTopColour, lfWeightA0, lValueA1.mv3ScattTopColour, lfWeightA1,
               lValueB0.mv3ScattTopColour, lfWeightB0, lValueB1.mv3ScattTopColour, lfWeightB1 );
    BlendVec4( mv3ScattHorColour,
               lValueA0.mv3ScattHorColour, lfWeightA0, lValueA1.mv3ScattHorColour, lfWeightA1,
               lValueB0.mv3ScattHorColour, lfWeightB0, lValueB1.mv3ScattHorColour, lfWeightB1 );
    BlendVec4( mv3ScattSunColour,
               lValueA0.mv3ScattSunColour, lfWeightA0, lValueA1.mv3ScattSunColour, lfWeightA1,
               lValueB0.mv3ScattSunColour, lfWeightB0, lValueB1.mv3ScattSunColour, lfWeightB1 );

    // +0x80 .. +0xA4 -- the ten scattering scalars.
    mfScattHorPow      = lValueA0.mfScattHorPow * lfWeightA0 + lValueA1.mfScattHorPow * lfWeightA1
                       + lValueB0.mfScattHorPow * lfWeightB0 + lValueB1.mfScattHorPow * lfWeightB1;
    mfScattSunPow      = lValueA0.mfScattSunPow * lfWeightA0 + lValueA1.mfScattSunPow * lfWeightA1
                       + lValueB0.mfScattSunPow * lfWeightB0 + lValueB1.mfScattSunPow * lfWeightB1;
    mfScattDrk         = lValueA0.mfScattDrk * lfWeightA0 + lValueA1.mfScattDrk * lfWeightA1
                       + lValueB0.mfScattDrk * lfWeightB0 + lValueB1.mfScattDrk * lfWeightB1;
    mfScattHorBleedScl = lValueA0.mfScattHorBleedScl * lfWeightA0 + lValueA1.mfScattHorBleedScl * lfWeightA1
                       + lValueB0.mfScattHorBleedScl * lfWeightB0 + lValueB1.mfScattHorBleedScl * lfWeightB1;
    mfScattHorBleedPow = lValueA0.mfScattHorBleedPow * lfWeightA0 + lValueA1.mfScattHorBleedPow * lfWeightA1
                       + lValueB0.mfScattHorBleedPow * lfWeightB0 + lValueB1.mfScattHorBleedPow * lfWeightB1;
    mfScattSunBleedPow = lValueA0.mfScattSunBleedPow * lfWeightA0 + lValueA1.mfScattSunBleedPow * lfWeightA1
                       + lValueB0.mfScattSunBleedPow * lfWeightB0 + lValueB1.mfScattSunBleedPow * lfWeightB1;
    mafScattDist[0]    = lValueA0.mafScattDist[0] * lfWeightA0 + lValueA1.mafScattDist[0] * lfWeightA1
                       + lValueB0.mafScattDist[0] * lfWeightB0 + lValueB1.mafScattDist[0] * lfWeightB1;
    mafScattDist[1]    = lValueA0.mafScattDist[1] * lfWeightA0 + lValueA1.mafScattDist[1] * lfWeightA1
                       + lValueB0.mafScattDist[1] * lfWeightB0 + lValueB1.mafScattDist[1] * lfWeightB1;
    mfScattPow         = lValueA0.mfScattPow * lfWeightA0 + lValueA1.mfScattPow * lfWeightA1
                       + lValueB0.mfScattPow * lfWeightB0 + lValueB1.mfScattPow * lfWeightB1;
    mfScattCap         = lValueA0.mfScattCap * lfWeightA0 + lValueA1.mfScattCap * lfWeightA1
                       + lValueB0.mfScattCap * lfWeightB0 + lValueB1.mfScattCap * lfWeightB1;
}
}
}
