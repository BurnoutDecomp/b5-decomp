#pragma once

#include "BrnCommonTypes.h"                                       // Matrix44, Matrix44Affine, Vector3, Vector4
#include "GameSource/World/EnvironmentMap/BrnEnvironmentMap.h"    // BrnGraphics::EEnvironmentMapFace

// BrnShaderConstantsFrame - the renderer's per-frame shader constant buffer: camera /
// view-projection, the six env-map face view-projections, key light, and the sky / cloud /
// fog parameters the world + sky shaders read. BrnRendererModule double-buffers a pair of
// these (maShaderConstantsFrames[2]). Reconstructed from the DecFIGS DWARF
// (BrnShaderConstantsFrame.{h,cpp}); layout is console-faithful.
//
// Lock discipline: the frame is filled while write-locked (mbLockedForWriting, this+0x31C)
// and read only once finalized. The X360 guards each accessor it emitted OUT-OF-LINE with a
// lock assert -- getters assert the frame is NOT write-locked ("false == mbLockedForWriting");
// setters assert it IS ("true == mbLockedForWriting"). Those accessors are declared here and
// bodied in BrnShaderConstantsFrame.cpp. The remaining accessors were fully inlined at their
// call sites (no standalone symbol) and are kept as trivial inline members below.
struct BrnShaderConstantsFrame
{
    // ARTIST 0x823FC338 is the compiler-generated memberwise copy.
    // Leave the copy constructor implicit for the original C++03 compiler.

    void Construct();

    // ---- accessors the console emitted out-of-line (lock-asserted; bodies in .cpp) --------
    void           SetViewProjectionMatrix(Matrix44 lMatrix);                                              // X360 0x827B0018
    Matrix44       GetViewProjectionMatrix() const;                                                        // X360 0x823F4980
    // The matrix is Matrix44::InParam (DWARF prints the typedef's target): WorldModule::GenerateDispatchLists
    // passes the address of its face camera's view-projection rows (0x827D2C9C `addi r5, r1, 0x360`).
    void           SetEnvMapViewProjectionMatrix(BrnGraphics::EEnvironmentMapFace leFace, Matrix44::InParam lMatrix); // X360 0x827B00A8
    Matrix44       GetEnvMapViewProjectionMatrix(BrnGraphics::EEnvironmentMapFace leFace) const;            // X360 0x823F4A10
    void           SetCameraTransform(Matrix44Affine lM);                                                  // X360 0x827B0158
    void           SetEnvMapViewPosition(Vector3 lV);                                                      // X360 0x827B01E8
    Vector3        GetEnvMapViewPosition() const;                                                          // X360 0x823F4B30
    Vector3        GetViewPosition() const;                                                                // X360 0x823F4AC0
    Vector3        GetKeyLightDirection() const;                                                           // X360 0x823F4BA0
    Vector3        GetKeyLightColour() const;                                                              // X360 0x823F4C10
    Vector4        GetTopColourDrk() const;                                                                // X360 0x823F4FE8
    Vector4        GetHorColourPow() const;                                                                // X360 0x823F5058
    Vector4        GetSunColourPow() const;                                                                // X360 0x823F50C8
    Vector3        GetHorBleedSclPow() const;                                                              // X360 0x823F5138
    Vector4        GetFogScattering() const;                                                               // X360 0x823F4F20
    Vector4        GetCloudDarkColour0() const;                                                            // X360 0x823F4C80
    Vector4        GetCloudLiteColour0() const;                                                            // X360 0x823F4CF0
    Vector4        GetCloudTextureScaleAndOffsets0() const;                                                // X360 0x823F4D60
    Vector4        GetCloudLayerDensity() const;                                                           // X360 0x823F4DD0
    Vector4        GetCloudLayerInvFeather() const;                                                        // X360 0x823F4E40
    Vector4        GetCloudLayerOpacity() const;                                                           // X360 0x823F4EB0
    f32            GetCloudDistanceCurve() const;                                                          // X360 0x823F4F90

    // ---- accessors fully inlined on the console (trivial; no lock symbol survives) ---------
    void           SetViewPosition(Vector3 lV)                          { mViewPosition = lV; }
    Matrix44Affine GetCameraTransform() const                         { return mCameraTransform; }
    void           SetKeyLightDirection(Vector3 lV)                    { mKeyLightDirection = lV; }
    void           SetKeyLightColour(Vector3 lV)                       { mKeyLightColour = lV; }
    void           SetTopColourDrk(Vector4 lV)                         { mTopColourDrk = lV; }
    void           SetHorColourPow(Vector4 lV)                         { mHorColourPow = lV; }
    void           SetSunColourPow(Vector4 lV)                         { mSunColourPow = lV; }
    void           SetHorBleedSclPow(Vector3 lV)                       { mHorBleedSclPow = lV; }
    void           SetFogScattering(Vector4 lV)                        { mFogScattering = lV; }
    void           SetCloudDarkColour0(Vector4 lV)                    { mCloudDarkColour0 = lV; }
    void           SetCloudLiteColour0(Vector4 lV)                    { mCloudLiteColour0 = lV; }
    void           SetCloudTextureScaleAndOffsets0(Vector4 lV)        { mCloudTextureScaleAndOffsets0 = lV; }
    void           SetCloudLayerDensity(Vector4 lV)                   { mCloudLayerDensity = lV; }
    void           SetCloudLayerInvFeather(Vector4 lV)               { mCloudLayerInvFeather = lV; }
    void           SetCloudLayerOpacity(Vector4 lV)                   { mCloudLayerOpacity = lV; }
    void           SetCloudDistanceCurve(f32 lf)                      { mfCloudDistanceCurve = lf; }
    void           SetGameTime(f32 lf)                                { mGameTime = lf; }
    f32            GetGameTime() const                                { return mGameTime; }
    void           SetWhiteLevel(f32 lf)                              { mfWhiteLevel = lf; }
    f32            GetWhiteLevel() const                              { return mfWhiteLevel; }
    Vector3        GetUnbiasedKeyLightDirection() const               { return mUnbiasedKeyLightDirection; }
    void           SetUnbiasedKeyLightDirection(Vector3 lV)           { mUnbiasedKeyLightDirection = lV; }

private:
    Matrix44       mViewProjection;                        // @0x000
    Vector3        mViewPosition;                          // @0x040
    Matrix44Affine mCameraTransform;                       // @0x050 (4x16 = 64 bytes)
    Matrix44       maEnvMapViewProjectionMatrices[6];      // @0x090 (stride 64)
    Vector3        mEnvMapViewPosition;                    // @0x210
    Vector3        mKeyLightDirection;                     // @0x220
    Vector3        mKeyLightColour;                        // @0x230
    Vector4        mCloudLayerRadii;                       // @0x240
    Vector4        mCloudDarkColour0;                      // @0x250
    Vector4        mCloudLiteColour0;                      // @0x260
    Vector4        mCloudTextureScaleAndOffsets0;          // @0x270
    Vector4        mCloudLayerDensity;                     // @0x280
    Vector4        mCloudLayerInvFeather;                  // @0x290
    Vector4        mCloudLayerOpacity;                     // @0x2A0
    Vector4        mTopColourDrk;                          // @0x2B0
    Vector4        mHorColourPow;                          // @0x2C0
    Vector4        mSunColourPow;                          // @0x2D0
    Vector3        mHorBleedSclPow;                        // @0x2E0
    Vector4        mFogScattering;                         // @0x2F0
    Vector3        mUnbiasedKeyLightDirection;             // @0x300
    f32            mfCloudDistanceCurve;                   // @0x310
    f32            mGameTime;                              // @0x314
    f32            mfWhiteLevel;                           // @0x318
    bool volatile  mbLockedForWriting;                     // @0x31C

public:
    // Named access to the original write flag: renderer Construct opens the
    // external bank; SwapBuffers opens the new external bank and closes the
    // published internal bank. The world writes the frame lent through RendererIO.
    void LockForWriting()   { mbLockedForWriting = true; }
    void UnlockForWriting() { mbLockedForWriting = false; }
};

// ⭐ THE CONSOLE NAMES THIS STRIDE FIVE TIMES; NOTHING WAS CHECKING IT (effects-path 1:1 audit,
// 2026-09-06, class 3). maShaderConstantsFrames[2] is indexed by a byte the renderer keeps beside
// it, and every one of those index expressions is a literal `mulli ..., 0x320`:
//     BrnRendererModule::Construct   0x8240A778     SwapBuffers  0x823FC678 (@0x823FC6D4)
//     BrnRendererModule::Update      0x82405E28 (@0x824060C8, the SetShaderConstantsFrame publish)
//     BrnRendererModule::Render      0x8240BFA8     ComputeSunCoronaVisibility
// with `0x490 + 2 * 0x320 == 0xAD0`, exactly where the two index bytes begin -- so the array ends
// where the console says it ends. This type is pointer-free, so unlike the widened records around
// it the host size must be the console's to the byte. Its five sibling console-attested strides
// (BrnEffectsFrame 0x1F0, BrnBlobbyShadowBuffer 0x1010, sParticleNucleus 0xE0, SparkFrameData 0xD0,
// ShadowStruct 0x40) all carry a pin like this one; this one did not.
CGS_STATIC_ASSERT((sizeof(BrnShaderConstantsFrame) == 0x320),
              "BrnShaderConstantsFrame stride drift (X360 0x320 == 800; see the mulli sites above)");
