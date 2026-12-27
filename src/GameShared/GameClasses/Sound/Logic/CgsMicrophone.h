#ifndef CGS_SOUND_LOGIC_CGSMICROPHONE_H
#define CGS_SOUND_LOGIC_CGSMICROPHONE_H

#include "types.hpp"
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"  // CgsSound::Utils::DataPoint (canonical)

// rw::math::vpu Vector3/Matrix44Affine TYPES and the canonical Vector3 operation
// vocabulary (operator- / operator/(scalar) / Normalize / IsValid) live in the
// RenderWare SDK home; pulled in by name so there is exactly ONE program-wide
// definition of those types (ODR-clean).
#include "rw/math/vpu/types.h"               // rw::math::vpu::Vector3, Matrix44Affine
#include "rw/math/vpu/vector3_operation.h"   // rw::math::vpu::operator- / operator/ / Normalize / IsValid
#include "rw/math/vpu/matrix44affine_operation.h"   // rw::math::vpu::GetMatrix44Affine_Identity (Microphone::Reset)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT

#define CGS_ARTIST_CGSMICROPHONE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Logic/CgsMicrophone.h"

// =============================================================================
// CgsSound::Logic::MicrophoneSystem family
//   GameShared/GameClasses/Sound/Logic/CgsMicrophone.h (DWARF home) +
//   GameShared/GameClasses/Sound/Logic/CgsMicrophone.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The sound-logic microphone system:
// a 2x2 grid of Microphone instances (mic-position x player) that the sound logic
// module updates each frame to derive a listening direction and velocity, used by
// the 3D effect-control panning/doppler path.
//
// X360 offset map proven by this TU's functions (over the 32-bit layout):
//   MicrophoneSystem:
//     +0x00 -> miNumPlayers       (s32)
//     +0x10 -> maMicrophones[2][2]  (GetMicrophone @0x826804E0 returns
//                                     this + 0x10 + 0xA0*(2*aePos + aePlayer))
//   Microphone (sizeof 0xA0):
//     +0x00 -> mMicrophoneMatrix.GetCurrent()   (Matrix44Affine, 0x40 bytes)
//     +0x40 -> mMicrophoneMatrix.GetPrevious()  (Matrix44Affine, 0x40 bytes)
//     +0x80 -> mDirection         (Vector3)
//     +0x90 -> mVelocity          (Vector3)
//
// LAYOUT NOTE (X360 32-bit vs host 64-bit): these structs contain no pointer/vptr
// members (POD over rw::math types), so the X360 absolute offsets DO hold on a
// 64-bit host and are static_asserted below.
// =============================================================================

// The microphone matrix is a two-frame value holder (current + previous):
// CgsSound::Utils::DataPoint<Matrix44Affine> -- the DWARF-homed generic
// (CgsSoundUtils.h:31; Flush seeds both halves, Update shifts current->previous
// exactly as the X360 SetMicrophoneMatrix store sequence does). An earlier
// revision fabricated a rival global-namespace `::Utils::DataPoint` here
// (mCurrent/mPrevious, Set/Reset API) shadowing that home -- retired 2026-08-25
// (audio-faithfulness wave 1).

namespace CgsSound
{
namespace Logic
{

class MicrophoneSystem
{
public:
    enum EMicPositions
    {
        E_MIC_CAMERA = 0,
        E_MIC_PLAYER = 1,
        E_MIC_MAX_NUM_POSITIONS = 2
    };

    enum EPlayer
    {
        E_PLAYER_1 = 0,
        E_PLAYER_2 = 1,
        E_MAX_NUM_PLAYERS = 2
    };

    struct Microphone
    {
        Microphone()
        {
            Reset();
        }

        // DWARF CgsMicrophone.h:69 / _compile/BrnSoundUnity.cpp:10298: the calls are DataPoint<Matrix44Affine>::Flush over
        // rw::math::vpu::GetMatrix44Affine_Identity() (ARTIST 0x826C3A78 / 0x826C3A84 / 0x826C3A94 load its three axis
        // rows from 0x82181500 / 0x82181510 / 0x82181520), and the float constructor of Vector3 for both vectors
        // (ARTIST builds each through three `stfs` of 0.0f and an `lvx128` from the stack, 0x826C3AC4..0x826C3B18).
        void Reset()
        {
            mMicrophoneMatrix.Flush(rw::math::vpu::GetMatrix44Affine_Identity());
            mDirection = rw::math::vpu::Vector3(0.0f, 0.0f, 0.0f);
            mVelocity = rw::math::vpu::Vector3(0.0f, 0.0f, 0.0f);
        }

        // @ 0x826C3C70 (inlined into MicrophoneSystem::UpdateMicrophones). The asm computes
        // the velocity division unconditionally via a reciprocal-estimate/Newton-Raphson
        // refine of lfFrameTime -- there is no lfFrameTime != 0.0f branch and no zero-vector
        // fallback path in the binary.
        void Update(f32 lfFrameTime)
        {
            mDirection = rw::math::vpu::Normalize(mMicrophoneMatrix.GetCurrent().At());
            mVelocity = (mMicrophoneMatrix.GetCurrent().Pos() - mMicrophoneMatrix.GetPrevious().Pos()) / lfFrameTime;
        }

        // DWARF CgsMicrophone.h:83 / :87; bodies in CgsMicrophone.cpp (PS3 0x82D3FC, 0x8326B0). ARTIST expands the first in
        // AIVehicleStateManager::UpdateParams (0x826CA76C).
        rw::math::vpu::VecFloat GetDistanceSqrdFromPoint(rw::math::vpu::Vector3 lInputVector);
        rw::math::vpu::VecFloat GetDistanceSqrdFromPoint(rw::math::vpu::Vector2 lInputVector);

        // @ 0x826AB8A8. Validate the incoming microphone matrix is finite, then PUSH
        // it into the two-frame buffer (previous <- old current, current <- source;
        // the asm copies the old current rows into the previous half FIRST -- i.e.
        // DataPoint::Update, NOT Flush).
        void SetMicrophoneMatrix(const rw::math::vpu::Matrix44Affine& lrMatrix);

        // @ 0x826ABAE8. Read accessor for the current microphone matrix. Validates that
        // every row of the current matrix is finite (per-row rw::math::vpu::IsValid: each
        // row's x/y/z lanes self-compare equal -- the vcmpeqfp NaN test), asserting
        // rw::math::IsValid( mMicrophoneMatrix ) (DWARF cites CgsMicrophone.h:155), then
        // returns the two-frame DataPoint by const reference (DWARF CgsMicrophone.h:153
        // `const DataPoint<Matrix44Affine>& GetMicrophoneMatrix() const`). The X360 body returns
        // `this` unchanged (mMicrophoneMatrix is the first member).
        const CgsSound::Utils::DataPoint<rw::math::vpu::Matrix44Affine>& GetMicrophoneMatrix() const;

        // Inlined native accessors used by GetPanningAngle (CgsMicrophone.h:94/108).
        rw::math::vpu::Vector3 GetCurPosition() const { return mMicrophoneMatrix.GetCurrent().Pos(); }
        rw::math::vpu::Vector3 GetDirection() const { return mDirection; }

        // DWARF CgsMicrophone.h `Vector2 Get2dCurPosition() const`, `const Vector2 Get2dDirection() const` (:135) and
        // `Vector2 Flatten(Vector3) const`: the X and Z lanes (ARTIST GetPanningAngle 0x826DBEFC, 0x826DBFAC).
        rw::math::vpu::Vector2 Get2dCurPosition() const { return Flatten(GetCurPosition()); }
        const rw::math::vpu::Vector2 Get2dDirection() const { return Flatten(mDirection); }
        rw::math::vpu::Vector2 Flatten(const rw::math::vpu::Vector3 lInput) const
        {
            return rw::math::vpu::Vector2(lInput.X(), lInput.Z());
        }

        // the environment (`lvx128 v10, module+0x2AF0, 0x90` in AIPhysicsControl::
        // UpdateAIPassbys @0x826B4A98 == mic[E_MIC_PLAYER][E_PLAYER_1].mVelocity, env
        // +0x230). Exposed by name so that read stays on the named member.
        const rw::math::vpu::Vector3& GetVelocity() const { return mVelocity; }

    private:
        CgsSound::Utils::DataPoint<rw::math::vpu::Matrix44Affine> mMicrophoneMatrix;
        rw::math::vpu::Vector3 mDirection;
        rw::math::vpu::Vector3 mVelocity;
    };

    MicrophoneSystem();
    void UpdateMicrophones(f32 lfTimeStep);

    // DWARF CgsMicrophone.h:117. Inlined to the single miNumPlayers store in
    // SoundLogicModule::UpdateMicrophones (ARTIST 0x826C9A00).
    void SetNumberOfPlayers(s32 liNumberOfPlayers) { miNumPlayers = liNumberOfPlayers; }
    // ARTIST Generate3DParams @ 0x826EA7D8 reads this member inline.
    s32 GetNumberOfPlayers() const { return miNumPlayers; }

    // DWARF CgsMicrophone.h:191, header-inline: ARTIST expands it in PassbyStateManager::UpdateDynamicPropBys (0x826A0E04) and
    // keeps the copy at 0x826804E0. DWARF returns a Microphone&; the pointer compiles to the same address.
    Microphone* GetMicrophone(EMicPositions leMicpos, s32 liPlayerID)
    {
        CGS_ASSERT_STREAM_AT(leMicpos < E_MIC_MAX_NUM_POSITIONS, leMicpos, CGS_ARTIST_CGSMICROPHONE_H_FILE, 237);
        CGS_ASSERT_STREAM_AT(liPlayerID < E_MAX_NUM_PLAYERS, liPlayerID, CGS_ARTIST_CGSMICROPHONE_H_FILE, 238);

        return &maMicrophones[leMicpos][liPlayerID];
    }

private:
    s32        miNumPlayers;
    u8         mPad4[12];
    Microphone maMicrophones[E_MIC_MAX_NUM_POSITIONS][E_MAX_NUM_PLAYERS];
};

CGS_STATIC_ASSERT((sizeof(rw::math::vpu::Vector3) == 16), "Vector3 layout drift");
CGS_STATIC_ASSERT((sizeof(rw::math::vpu::Matrix44Affine) == 64), "Matrix44Affine layout drift");
CGS_STATIC_ASSERT((sizeof(CgsSound::Utils::DataPoint<rw::math::vpu::Matrix44Affine>) == 128), "DataPoint<Matrix44Affine> layout drift");
CGS_STATIC_ASSERT((sizeof(MicrophoneSystem::Microphone) == 0xA0), "Microphone layout drift");
CGS_STATIC_ASSERT((sizeof(MicrophoneSystem) == 0x290), "MicrophoneSystem layout drift");

} // namespace Logic
} // namespace CgsSound

namespace CgsSound { namespace Logic {
inline void MicrophoneSystem::Microphone::SetMicrophoneMatrix(const rw::math::vpu::Matrix44Affine& lMicrophoneMatrix)
{
    // rw::math::vpu::IsValid(Matrix44Affine) is the SDK's own four-row test (matrix44affine_operation.h), which ARTIST
    // expands here (0x826AB8C0..0x826ABA60: lvx128 per row, vspltw + vcmpeqfp. per lane).
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lMicrophoneMatrix), "rw::math::IsValid( lMicrophoneMatrix )", CGS_ARTIST_CGSMICROPHONE_H_FILE, 146);

    // Double-buffer push, NOT Reset: the asm stores the OLD current rows into the
    // previous half (this+0x40..0x7F) before overwriting the current half with the
    // source (this+0x00..0x3F).
    mMicrophoneMatrix.Update(lMicrophoneMatrix);   // shift current->previous, store new current (canonical DataPoint::Update)
}

inline const CgsSound::Utils::DataPoint<rw::math::vpu::Matrix44Affine>& MicrophoneSystem::Microphone::GetMicrophoneMatrix() const
{
    CGS_ASSERT_AT(rw::math::vpu::IsValid(rw::math::vpu::Matrix44Affine(mMicrophoneMatrix.GetCurrent())), "rw::math::IsValid( mMicrophoneMatrix )", CGS_ARTIST_CGSMICROPHONE_H_FILE, 155);

    return mMicrophoneMatrix;
}
}}

#endif // CGS_SOUND_LOGIC_CGSMICROPHONE_H
