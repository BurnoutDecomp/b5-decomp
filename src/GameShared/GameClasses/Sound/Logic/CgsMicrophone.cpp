// ============================================================================
// CgsMicrophone.cpp -- CgsSound::Logic::MicrophoneSystem runtime bodies.
//
// Bodied from BURNOUT_X360_ARTIST.XEX:
//   MicrophoneSystem::MicrophoneSystem()                         (ctor)
//   MicrophoneSystem::UpdateMicrophones(f32)
//   MicrophoneSystem::GetMicrophone(EMicPositions, EPlayer)  @ 0x826804E0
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
#include "rw/math/vpu/matrix44affine_operation.h"             // rw::math::vpu::IsValid(Matrix44Affine) (SetMicrophoneMatrix)
#define CGS_ARTIST_CGSMICROPHONE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/CgsMicrophone.h"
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
// MicrophoneSystem::GetMicrophone(aePosition, aePlayer)  @ 0x826804E0
//   Asserts the position/player indices are in range, then returns the address
//   of the requested microphone in the 2x2 grid.
//   (asm tail: r11 = 2*aePosition + aePlayer; r11 = 5*r11; r11 <<= 5  -> 0xA0*idx;
//    r3 = this + r11 + 0x10  == &maMicrophones[aePosition][aePlayer])
//   The X360 asserts cite CgsMicrophone.h:237 (position) / :238 (player); the
//   asserted bound is E_MIC_MAX_NUM_POSITIONS == E_MAX_NUM_PLAYERS == 2.
// ---------------------------------------------------------------------------
// DWARF CgsMicrophone.h:191 takes (EMicPositions leMicpos, int32_t liPlayerID) and has two streamed asserts, h:237 / h:238
// (ARTIST 0x82680524 / 0x82680574: the argument streamed through operator<<, FireAssert lines 0xed / 0xee). DWARF returns a
// Microphone&; the pointer return compiles to the same `addi r3,r11,0x10`, and its callers still dereference it.
MicrophoneSystem::Microphone* MicrophoneSystem::GetMicrophone(EMicPositions leMicpos, s32 liPlayerID)
{
    CGS_ASSERT_STREAM_AT(leMicpos < E_MIC_MAX_NUM_POSITIONS, leMicpos, CGS_ARTIST_CGSMICROPHONE_H_FILE, 237);
    CGS_ASSERT_STREAM_AT(liPlayerID < E_MAX_NUM_PLAYERS, liPlayerID, CGS_ARTIST_CGSMICROPHONE_H_FILE, 238);

    return &maMicrophones[leMicpos][liPlayerID];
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
void MicrophoneSystem::Microphone::SetMicrophoneMatrix(const rw::math::vpu::Matrix44Affine& lMicrophoneMatrix)
{
    // rw::math::vpu::IsValid(Matrix44Affine) is the SDK's own four-row test (matrix44affine_operation.h), which ARTIST
    // expands here (0x826AB8C0..0x826ABA60: lvx128 per row, vspltw + vcmpeqfp. per lane).
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lMicrophoneMatrix), "rw::math::IsValid( lMicrophoneMatrix )", CGS_ARTIST_CGSMICROPHONE_H_FILE, 146);

    // Double-buffer push, NOT Reset: the asm stores the OLD current rows into the
    // previous half (this+0x40..0x7F) before overwriting the current half with the
    // source (this+0x00..0x3F).
    mMicrophoneMatrix.Update(lMicrophoneMatrix);   // shift current->previous, store new current (canonical DataPoint::Update)
}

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
// ---------------------------------------------------------------------------
const CgsSound::Utils::DataPoint<rw::math::vpu::Matrix44Affine>& MicrophoneSystem::Microphone::GetMicrophoneMatrix() const
{
    const rw::math::vpu::Matrix44Affine& lrCurrent = mMicrophoneMatrix.GetCurrent();

    const bool lbValid = rw::math::vpu::IsValid(lrCurrent.xAxis)
                      && rw::math::vpu::IsValid(lrCurrent.yAxis)
                      && rw::math::vpu::IsValid(lrCurrent.zAxis)
                      && rw::math::vpu::IsValid(lrCurrent.wAxis);
    CGS_ASSERT(lbValid, "rw::math::IsValid( mMicrophoneMatrix )");

    return mMicrophoneMatrix;
}

} // namespace Logic
} // namespace CgsSound
