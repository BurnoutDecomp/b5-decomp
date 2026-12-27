// ============================================================================
// CgsMicrophone.cpp -- CgsSound::Logic::MicrophoneSystem runtime bodies.
//
// Bodied from BURNOUT_X360_ARTIST.XEX:
//   MicrophoneSystem::MicrophoneSystem()                         (ctor)
//   MicrophoneSystem::UpdateMicrophones(f32)
//   MicrophoneSystem::Microphone::SetMicrophoneMatrix(...)   @ 0x826AB8A8
//
// Class layout + the two-frame DataPoint/Microphone vocabulary live in the shared
// home header CgsMicrophone.h. The rw::math::vpu Vector3/Matrix44Affine TYPES and
// the canonical Vector3 operation vocabulary (operator- / operator/(scalar) /
// Normalize / IsValid) live in the RenderWare SDK home (pulled by the header), so
// there is exactly ONE program-wide definition of those types (ODR-clean).
// ============================================================================

#include "GameShared/GameClasses/Sound/Logic/CgsMicrophone.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT (GetMicrophone)
#include "rw/math/vpu/vector2_operation.h"                    // MagnitudeSquared (GetDistanceSqrdFromPoint)
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/matrix44affine_operation.h"             // rw::math::vpu::IsValid(Matrix44Affine) (SetMicrophoneMatrix)
namespace CgsSound
{
namespace Logic
{

// DWARF CgsMicrophone.cpp:45 lists ONE local, `lCnt` (:48), and the calls Microphone::Microphone (the member array's
// default construction) and Microphone::Reset. ARTIST 0x826C3A60 runs the array construction as a four-pass loop
// (0x826C3AC0..0x826C3B3C) and the explicit resets as a two-pass loop of two microphones each (0x826C3B70..0x826C3C60).
MicrophoneSystem::MicrophoneSystem()
{
    for (s32 lCnt = 0; lCnt < E_MAX_NUM_PLAYERS; ++lCnt)
    {
        maMicrophones[E_MIC_CAMERA][lCnt].Reset();
        maMicrophones[E_MIC_PLAYER][lCnt].Reset();
    }

    miNumPlayers = 0;
}

void MicrophoneSystem::UpdateMicrophones(f32 lfTimeStep)
{
    for (s32 liCount = 0; liCount < miNumPlayers; ++liCount)
    {
        maMicrophones[E_MIC_CAMERA][liCount].Update(lfTimeStep);
        maMicrophones[E_MIC_PLAYER][liCount].Update(lfTimeStep);
    }
}

// ---------------------------------------------------------------------------
// MicrophoneSystem::Microphone::SetMicrophoneMatrix(lrMatrix)  @ 0x826AB8A8
//   Validate the incoming microphone matrix is finite (per-row IsValid: each of the
//   four rows' x/y/z lanes self-compare equal -- the vcmpeqfp NaN test), asserting
//   rw::math::IsValid( lMicrophoneMatrix ) (DWARF cites CgsMicrophone.h:146). Then
//   PUSH the matrix into the two-frame buffer: the asm loads the OLD current rows
//   (this+0x00..0x3F) and writes them to the previous half (this+0x40..0x7F) FIRST,
//   then writes the source into the current half -- i.e. mMicrophoneMatrix.Update(lrMatrix)
//   (previous <- old current, current <- source), NOT Flush (which seeds both halves).
// ---------------------------------------------------------------------------
// MicrophoneSystem::Microphone::GetMicrophoneMatrix()  @ 0x826ABAE8
//   Validate that the CURRENT microphone matrix is finite, then return it by const
//   reference. The asm loads the four rows of the current matrix (this+0x00, +0x10,
//   +0x20, +0x30) and, per row, splats the x/y/z lanes and self-compares them
//   (vspltw + vcmpeqfp.) -- the per-lane NaN test that is rw::math::vpu::IsValid.
//   The four row-validity flags are AND'd; when the product is 0 it fires the assert
//   "rw::math::IsValid( mMicrophoneMatrix )" (DWARF CgsMicrophone.h:155). It then
//   returns r3 == this unchanged: the current matrix half lives at this+0x00, so the
//   returned reference is &mMicrophoneMatrix.GetCurrent().

// PS3 0x82D3FC, CgsMicrophone.cpp:161: the current position less the point, squared.
rw::math::vpu::VecFloat MicrophoneSystem::Microphone::GetDistanceSqrdFromPoint(rw::math::vpu::Vector3 lInputVector)
{
    return rw::math::vpu::MagnitudeSquared(GetCurPosition() - lInputVector);
}

// PS3 0x8326B0, CgsMicrophone.cpp:182: the same on the ground plane.
rw::math::vpu::VecFloat MicrophoneSystem::Microphone::GetDistanceSqrdFromPoint(rw::math::vpu::Vector2 lInputVector)
{
    return rw::math::vpu::MagnitudeSquared(Get2dCurPosition() - lInputVector);
}
} // namespace Logic
} // namespace CgsSound
