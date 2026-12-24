#define CGS_ARTIST_BRNGLOBALIRRADIANCEMANAGER_H_FILE "..\\..\\..\\GameSource\\World/EnvironmentManager/BrnGlobalIrradianceManager.h"
#define CGS_ARTIST_UNITY_BRNGLOBALIRRADIANCEMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EnvironmentManager/BrnGlobalIrradianceManager.cpp"
#include "GameSource/World/EnvironmentManager/BrnGlobalIrradianceManager.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

#include <string.h>                                  // memset (ComputeFrameCoeffs 0x827C5378)

// =============================================================================================
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte-matching):
//
//   BrnWorld::GlobalIrradianceManager::ComputeIrradiance        @0x827CA978  DWARF h:54
//   BrnWorld::GlobalIrradianceManager::ComputeFrameCoeffs       @0x827C5188  DWARF h:87 / cpp:211
//   BrnWorld::GlobalIrradianceManager::UpdateCoefficients       @0x827BEF70  DWARF h:71 / cpp:304
//   BrnWorld::GlobalIrradianceManager::ComputeIrradianceMatrix  @0x827B1160  DWARF h:77 / cpp:266
//   BrnWorld::GlobalIrradianceManager::GetIrradianceMatrix      @0x827B0500  DWARF h:57
//
// WHAT THE CHAIN IS. EnvironmentManager::GenerateShaderConstants @0x827D0098 is the ONLY caller
// of ComputeIrradiance (grep proof in the group report). It hands over the key-light direction
// and the blended keyframe's six fill colours, each pre-multiplied by
// LightingData::mfAmbientIrradianceScale (`lfs f0, 0x670(r31)` splatted and vmulfp'd into every
// colour at 0x827D05C0..0x827D061C). ComputeIrradiance then:
//   1. ComputeFrameCoeffs -- build the fill rig (three orthogonal axes derived from the key
//      light) and project the six colours onto the nine order-2 SH basis functions;
//   2. ComputeIrradianceMatrix x3 -- fold the nine coefficients into one 4x4 quadric per colour
//      channel, so that E(n) = n^T M n with n = (nx, ny, nz, 1);
//   3. cache M[3][3] of each channel as mAverageIrradianceColour (the n-independent term).
// WorldModule::SetupShaderConstantsBeforeRendering then repacks the three matrices into the two
// shader quadrics c18/c19 (sub_827B0790, the `worldconst` group).
//
// ---------------------------------------------------------------------------------------------
// THE TWELVE CONSTANTS -- WHERE THEY COME FROM (the load-bearing find of this TU)
// ---------------------------------------------------------------------------------------------
// The console keeps them as twelve `const VecFloat` file-scope globals -- DWARF
// references/DecFIGS/dwarfdump/.../BrnGlobalIrradianceManager.cpp lines 37-51 names every one:
//   KF_UPDATE_COEFF_C1..C5 (:37-41), KF_ONE (:43), KF_THREE (:44),
//   KF_COMPUTE_MATRIX_C1..C5 (:47-51).
// A VecFloat is a broadcast 16-byte lane register, so each one lives in .data and is filled by a
// CRT dynamic initialiser; the twelve 40-byte initialiser blocks sit back to back at
// 0x82C6AA60, AA88, AAB0, AAD8, AB00, AB28, AB50, AB78, ABA0, ABC8, ABF0, AC18 (exactly 0x28
// apart, in source order), and the twelve .data slots they write are, in that same order:
//   0x8300F600 0x8300F3A0 0x8300F4C0 0x8300FA60 0x8300F650 0x8300F420
//   0x8300E9E0 0x8300E210 0x8300EA60 0x8300FB10 0x8300F5F0 0x8300FAB0
// (from the DATA_DUMP xrefs_to of each slot). Their IMAGE BYTES ARE ZERO -- they are runtime
// tables -- so the values below are NOT read out of the image. They are recovered three ways
// that all agree:
//
//   (a) ALGEBRAIC FORM. UpdateCoefficients' seventh basis term is literally
//       `unk_8300FA60 * (unk_8300E9E0 * z*z - unk_8300F420)` (0x827BF05C-0x827BF098) and its
//       ninth is `unk_8300F650 * (x*x - y*y)` (0x827BF09C-0x827BF0B0); ComputeIrradianceMatrix's
//       last element is `unk_8300F5F0 * c[0] - unk_8300FAB0 * c[6]` (0x827B1458-0x827B1494).
//       Those are Y20 = C4*(3z^2 - 1), Y22 = C5*(x^2 - y^2) and M[3][3] = c4*L00 - c5*L20.
//   (b) THE DWARF NAMES. KF_ONE and KF_THREE are *named* 1 and 3, and the source-order mapping
//       above independently lands KF_ONE on 0x8300F420 and KF_THREE on 0x8300E9E0 -- which is
//       exactly the pair (a) requires. Two independent derivations agreeing pins the whole
//       name<->address table.
//   (c) NUMERIC ORACLE. Feeding the shipped noon keyframe ENV_KF_Paradise_ingame_junk_city_1200
//       (build/game/ENVIRONMENTSETTINGS/PARADISE_INGAME_JUNK.BUNDLE, embedded verbatim in
//       BrnEnvironmentKeyframeBringUp.cpp) -- its six LightingData fills at keyframe
//       +0x1A0/+0x1B0/+0x180/+0x190/+0x160/+0x170, x mfAmbientIrradianceScale = 0.4 (+0x1C0) --
//       and the bring-up key-light direction (0.406, -0.812, 0.419) through these four bodies
//       reproduces ALL 21 numbers WorldModule::PublishWorldShadingConstantsBringUp hard-codes
//       for IrradianceQuadricA/B (BrnWorldModule.cpp:4317-4325) to the last printed digit,
//       including the two ~1e-4 terms 0.000131 and -0.000384 that no wrong constant survives.
//       The harness + its output are in the group report.
//
// They are the published Ramamoorthi & Hanrahan (SIGGRAPH 2001) constants:
//   UPDATE_COEFF   = the real SH basis normalisers  0.282095 / 0.488603 / 1.092548 /
//                    0.315392 / 0.546274
//   COMPUTE_MATRIX = the irradiance-matrix coefficients c1..c5
//                    0.429043 / 0.511664 / 0.743125 / 0.886227 / 0.247708
// The twelve initialiser blocks (0x82C6AA48..0x82C6AC48, no exported function) each lfs one
// literal from 0x820CD6FC..0x820CD720 (KF_ONE the global 1.0 0x82001C98, KF_THREE a 3.0 at
// 0x820CA5B0), splat it with lvlx + vspltw 0 and stvx it into the slot: VecFloat(const float&).
//
// The bodies are the SDK's VMX forms the DWARF names: Vector3::operator[] / Matrix44::GetElem
// (VecFloatRefIndex reads and swizzle-table stores), VecFloat and Vector3 operators, Normalize,
// Cross, Vector3::Set.
// =============================================================================================

namespace BrnWorld
{

// --- DWARF BrnGlobalIrradianceManager.cpp:37-51: twelve namespace-scope `const VecFloat`s, each
// built by its own CRT dynamic initialiser (0x82C6AA48.., 0x28 apart, source order): lfs the
// literal, lvlx + vspltw 0 (VecFloat(const float&)), stvx into the .bss slot. The literals are the
// image words at 0x820CD6FC..0x820CD720 (KF_ONE reads the global 1.0 0x82001C98, KF_THREE a 3.0
// at 0x820CA5B0).
const VecFloat KF_UPDATE_COEFF_C1 = 0.282095f;  // 3E906EC1 @0x820CD6FC -> .bss 0x8300F600
const VecFloat KF_UPDATE_COEFF_C2 = 0.488603f;  // 3EFA2A2C @0x820CD700 -> 0x8300F3A0
const VecFloat KF_UPDATE_COEFF_C3 = 1.092548f;  // 3F8BD89D @0x820CD704 -> 0x8300F4C0
const VecFloat KF_UPDATE_COEFF_C4 = 0.315392f;  // 3EA17B0F @0x820CD708 -> 0x8300FA60
const VecFloat KF_UPDATE_COEFF_C5 = 0.546274f;  // 3F0BD89D @0x820CD70C -> 0x8300F650

const VecFloat KF_ONE   = 1.0f;                 // -> 0x8300F420
const VecFloat KF_THREE = 3.0f;                 // -> 0x8300E9E0

const VecFloat KF_COMPUTE_MATRIX_C1 = 0.429043f;  // 3EDBAB86 @0x820CD710 -> 0x8300E210
const VecFloat KF_COMPUTE_MATRIX_C2 = 0.511664f;  // 3F02FC69 @0x820CD714 -> 0x8300EA60
const VecFloat KF_COMPUTE_MATRIX_C3 = 0.743125f;  // 3F3E3D71 @0x820CD718 -> 0x8300FB10
const VecFloat KF_COMPUTE_MATRIX_C4 = 0.886227f;  // 3F62DFC6 @0x820CD71C -> 0x8300F5F0
const VecFloat KF_COMPUTE_MATRIX_C5 = 0.247708f;  // 3E7DA72A @0x820CD720 -> 0x8300FAB0

// ---------------------------------------------------------------------------------------------
// Prepare (DWARF cpp:87). ARTIST inlines it into EnvironmentManager::Prepare (0x827D4FCC).
// ---------------------------------------------------------------------------------------------
bool
GlobalIrradianceManager::Prepare()
{
    memset( maIrradianceMatrix, 0, sizeof( maIrradianceMatrix ) );
    return true;
}

// ---------------------------------------------------------------------------------------------
// ComputeIrradiance @0x827CA978 (DWARF cpp:113)
//
// The coefficient pointer is set once (0x827CA990): the XDK knows ComputeIrradianceMatrix, compiled
// earlier in this TU, leaves r5 alone. The tail is Vector3::Set(VecFloatRefIndex x3) of the three
// matrices' GetElem(3, 3) (lvsl 12 splats, vperm 0x82CDA350, vrlimi128 2) into
// mAverageIrradianceColour.
// ---------------------------------------------------------------------------------------------
void
GlobalIrradianceManager::ComputeIrradiance( const Vector3 lKeyLightDirection,
                                            const Vector3 lSunFillColour,
                                            const Vector3 lShadowFillColour,
                                            const Vector3 lRightFillColour,
                                            const Vector3 lLeftFillColour,
                                            const Vector3 lTopFillColour,
                                            const Vector3 lBottomFillColour )
{
    ComputeFrameCoeffs( lKeyLightDirection, lSunFillColour, lShadowFillColour,
                        lRightFillColour, lLeftFillColour, lTopFillColour, lBottomFillColour );

    ComputeIrradianceMatrix( 0, maFrameIrradianceCoeffs, maIrradianceMatrix[0] );
    ComputeIrradianceMatrix( 1, maFrameIrradianceCoeffs, maIrradianceMatrix[1] );
    ComputeIrradianceMatrix( 2, maFrameIrradianceCoeffs, maIrradianceMatrix[2] );

    mAverageIrradianceColour.Set( maIrradianceMatrix[0].GetElem(3, 3),
                                  maIrradianceMatrix[1].GetElem(3, 3),
                                  maIrradianceMatrix[2].GetElem(3, 3) );
}

// ---------------------------------------------------------------------------------------------
// GetIrradianceMatrix @0x827B0500 (DWARF h:57)
// ---------------------------------------------------------------------------------------------
Matrix44
GlobalIrradianceManager::GetIrradianceMatrix( u8 lu8Colour ) const
{
    CGS_ASSERT_AT( lu8Colour < E_NUM_COLOURS, "lu8Colour < 3" , CGS_ARTIST_BRNGLOBALIRRADIANCEMANAGER_H_FILE, 100);

    return maIrradianceMatrix[lu8Colour];
}

// ---------------------------------------------------------------------------------------------
// ComputeFrameCoeffs @0x827C5188 (DWARF cpp:211; locals lUpDirection :215, lSunFillDirection :220,
// lRightDirection :225)
//
// Builds the fill rig and projects the six authored fill colours onto the SH basis, each axis
// once negated (the sign-mask vxor128 at 0x827C538C) and once as is. The two asserts guard the
// horizontal projection against a key light within 0.99 of straight up or down (-0.99 is the
// unity's literal 0x820CC338). The coefficients are cleared with memset(this+0xD0, 0, 0x90)
// (0x827C5378).
// ---------------------------------------------------------------------------------------------
void
GlobalIrradianceManager::ComputeFrameCoeffs( const Vector3 lKeyLightDirection,
                                             const Vector3 lSunFillColour,
                                             const Vector3 lShadowFillColour,
                                             const Vector3 lRightFillColour,
                                             const Vector3 lLeftFillColour,
                                             const Vector3 lUpFillColour,
                                             const Vector3 lDownFillColour )
{
    const Vector3 lUpDirection( 0.0f, 1.0f, 0.0f );

    CGS_ASSERT_AT( lKeyLightDirection.Y() <  0.99f, "lKeyLightDirection.Y() < 0.99f" , CGS_ARTIST_UNITY_BRNGLOBALIRRADIANCEMANAGER_CPP_FILE, 218);
    CGS_ASSERT_AT( lKeyLightDirection.Y() > -0.99f, "lKeyLightDirection.Y() > -0.99f" , CGS_ARTIST_UNITY_BRNGLOBALIRRADIANCEMANAGER_CPP_FILE, 219);

    Vector3 lSunFillDirection;
    lSunFillDirection.Set( lKeyLightDirection.X(), 0.0f, lKeyLightDirection.Z() );
    lSunFillDirection = Normalize( lSunFillDirection );

    const Vector3 lRightDirection = Normalize( Cross( lUpDirection, lSunFillDirection ) );

    memset( maFrameIrradianceCoeffs, 0, sizeof(maFrameIrradianceCoeffs) );

    UpdateCoefficients( lSunFillColour,    -lSunFillDirection );
    UpdateCoefficients( lShadowFillColour,  lSunFillDirection );
    UpdateCoefficients( lUpFillColour,     -lUpDirection );
    UpdateCoefficients( lDownFillColour,    lUpDirection );
    UpdateCoefficients( lRightFillColour,  -lRightDirection );
    UpdateCoefficients( lLeftFillColour,    lRightDirection );
}

// ---------------------------------------------------------------------------------------------
// ComputeIrradianceMatrix @0x827B1160 (DWARF cpp:266)
//
// The Ramamoorthi & Hanrahan irradiance quadric for one colour channel, so that
// E(n) = [n 1] * M * [n 1]^T. Each element is Matrix44::GetElem(row, column) =
// KF_COMPUTE_MATRIX_Cn * lpIrradianceCoeffs[k][liChannel] (VecFloat * VecFloatRefIndex, the
// swizzle-table store 0x8327F140 + 64 * column), row by row as ARTIST writes them; M[1][1] negates
// C1 with the sign mask (0x827B126C..0x827B12BC). `this` is unused.
// ---------------------------------------------------------------------------------------------
void
GlobalIrradianceManager::ComputeIrradianceMatrix( s32 liChannel,
                                                  Vector3* lpIrradianceCoeffs,
                                                  Matrix44& lMatrixOut )
{
    lMatrixOut.GetElem(0, 0) =  KF_COMPUTE_MATRIX_C1 * lpIrradianceCoeffs[8][liChannel];
    lMatrixOut.GetElem(0, 1) =  KF_COMPUTE_MATRIX_C1 * lpIrradianceCoeffs[4][liChannel];
    lMatrixOut.GetElem(0, 2) =  KF_COMPUTE_MATRIX_C1 * lpIrradianceCoeffs[7][liChannel];
    lMatrixOut.GetElem(0, 3) =  KF_COMPUTE_MATRIX_C2 * lpIrradianceCoeffs[3][liChannel];

    lMatrixOut.GetElem(1, 0) =  KF_COMPUTE_MATRIX_C1 * lpIrradianceCoeffs[4][liChannel];
    lMatrixOut.GetElem(1, 1) = -KF_COMPUTE_MATRIX_C1 * lpIrradianceCoeffs[8][liChannel];
    lMatrixOut.GetElem(1, 2) =  KF_COMPUTE_MATRIX_C1 * lpIrradianceCoeffs[5][liChannel];
    lMatrixOut.GetElem(1, 3) =  KF_COMPUTE_MATRIX_C2 * lpIrradianceCoeffs[1][liChannel];

    lMatrixOut.GetElem(2, 0) =  KF_COMPUTE_MATRIX_C1 * lpIrradianceCoeffs[7][liChannel];
    lMatrixOut.GetElem(2, 1) =  KF_COMPUTE_MATRIX_C1 * lpIrradianceCoeffs[5][liChannel];
    lMatrixOut.GetElem(2, 2) =  KF_COMPUTE_MATRIX_C3 * lpIrradianceCoeffs[6][liChannel];
    lMatrixOut.GetElem(2, 3) =  KF_COMPUTE_MATRIX_C2 * lpIrradianceCoeffs[2][liChannel];

    lMatrixOut.GetElem(3, 0) =  KF_COMPUTE_MATRIX_C2 * lpIrradianceCoeffs[3][liChannel];
    lMatrixOut.GetElem(3, 1) =  KF_COMPUTE_MATRIX_C2 * lpIrradianceCoeffs[1][liChannel];
    lMatrixOut.GetElem(3, 2) =  KF_COMPUTE_MATRIX_C2 * lpIrradianceCoeffs[2][liChannel];
    lMatrixOut.GetElem(3, 3) =  KF_COMPUTE_MATRIX_C4 * lpIrradianceCoeffs[0][liChannel]
                             -  KF_COMPUTE_MATRIX_C5 * lpIrradianceCoeffs[6][liChannel];
}

// ---------------------------------------------------------------------------------------------
// UpdateCoefficients @0x827BEF70 (DWARF cpp:304; locals lX :306, lY :307, lZ :308)
//
// One directional radiance sample folded into the nine coefficients (L00, L1-1, L10, L11, L2-2,
// L2-1, L20, L21, L22 at this+0xD0..+0x150): coeff += colour * basis, one vmaddfp each. lVector
// is the direction the light arrives FROM.
// ---------------------------------------------------------------------------------------------
void
GlobalIrradianceManager::UpdateCoefficients( const Vector3 lColour, const Vector3 lVector )
{
    const VecFloat lX = lVector.X();
    const VecFloat lY = lVector.Y();
    const VecFloat lZ = lVector.Z();

    maFrameIrradianceCoeffs[0] += lColour * KF_UPDATE_COEFF_C1;
    maFrameIrradianceCoeffs[1] += lColour * ( KF_UPDATE_COEFF_C2 * lY );
    maFrameIrradianceCoeffs[2] += lColour * ( KF_UPDATE_COEFF_C2 * lZ );
    maFrameIrradianceCoeffs[3] += lColour * ( KF_UPDATE_COEFF_C2 * lX );
    maFrameIrradianceCoeffs[4] += lColour * ( KF_UPDATE_COEFF_C3 * lX * lY );
    maFrameIrradianceCoeffs[5] += lColour * ( KF_UPDATE_COEFF_C3 * lY * lZ );
    maFrameIrradianceCoeffs[7] += lColour * ( KF_UPDATE_COEFF_C3 * lX * lZ );
    maFrameIrradianceCoeffs[6] += lColour * ( KF_UPDATE_COEFF_C4 * ( KF_THREE * lZ * lZ - KF_ONE ) );
    maFrameIrradianceCoeffs[8] += lColour * ( KF_UPDATE_COEFF_C5 * ( lX * lX - lY * lY ) );
}

}
