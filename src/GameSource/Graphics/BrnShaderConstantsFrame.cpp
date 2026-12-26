#include "GameSource/Graphics/BrnShaderConstantsFrame.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT

// ARTIST's baked __FILE__ is a string literal; the `static const char[]` array form changes the order in which
// the XDK hoists the assert literals.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Graphics/BrnShaderConstantsFrame.h"


// @ PS3 0x352004 - reset the frame to a neutral state: identity transforms, everything
// else zeroed, and unlocked for writing. Reconstructed from the DecFIGS DWARF
// (BrnShaderConstantsFrame.cpp:36).
void BrnShaderConstantsFrame::Construct()
{
    mViewProjection.SetIdentity();
    mViewPosition.SetZero();
    mEnvMapViewPosition.SetZero();
    mKeyLightDirection.SetZero();
    mKeyLightColour.SetZero();
    mCloudLayerRadii.SetZero();
    mCloudDarkColour0.SetZero();
    mCloudLiteColour0.SetZero();
    mCloudTextureScaleAndOffsets0.SetZero();
    mCloudLayerDensity.SetZero();
    mCloudLayerInvFeather.SetZero();
    mCloudLayerOpacity.SetZero();

    // DecFIGS :52 and ARTIST 0x823F7544–0x823F7618 initialise the six environment matrices.
    for (s32 liCount = 0; liCount < BrnGraphics::E_FACE_NUM; ++liCount)
    {
        maEnvMapViewProjectionMatrices[liCount].SetIdentity();
    }

    mTopColourDrk.SetZero();
    mHorColourPow.SetZero();
    mSunColourPow.SetZero();
    mHorBleedSclPow.SetZero();
    mfWhiteLevel = 1.0f;
    mbLockedForWriting = false;
}

// ============================================================================
// Lock-checked accessors the console emitted out-of-line. Reconstructed from
// BURNOUT_X360_ARTIST.XEX + the DecFIGS DWARF. Every getter asserts the frame is finalized
// (NOT still write-locked, mbLockedForWriting @this+0x31C == 0); every setter asserts it IS
// write-locked. Matching builds preserve the original assertion locations. Each body is a single member load/store
// (the SIMD lvx/stvx copy of a Matrix44/Vector4/Vector3, or an lfs/stfs of an f32).
// ---- write-lock setters ("true == mbLockedForWriting") ---------------------
// SetViewProjectionMatrix 0x827B0018, SetEnvMapViewProjectionMatrix 0x827B00A8, SetCameraTransform 0x827B0158 and
// SetEnvMapViewPosition 0x827B01E8 are defined in BrnShaderConstantsFrame.h (see there).

// ---- read-lock getters ("false == mbLockedForWriting") ---------------------

#undef CGS_ARTIST_FILE
