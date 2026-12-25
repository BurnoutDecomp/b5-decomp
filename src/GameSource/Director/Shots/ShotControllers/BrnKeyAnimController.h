#ifndef GAMESOURCE_DIRECTOR_SHOTS_SHOTCONTROLLERS_BRN_KEY_ANIM_CONTROLLER_H
#define GAMESOURCE_DIRECTOR_SHOTS_SHOTCONTROLLERS_BRN_KEY_ANIM_CONTROLLER_H

#include "types.hpp"
#include "rw/math/vpu/types.h"                              // rw::math::vpu::Vector3 (mLookPos)
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT (the mbPrepared guards)
#include "SDKs/Packages/ICE/ICEData.hpp"                    // ICE::ICETake / ICETakeData
#include "SDKs/Packages/ICE/ICEDataEnums.hpp"               // ICE::eICESpace
#include "GameSource/Director/Shots/BrnShotController.h"    // BrnDirector::ShotController / ShotContext

// ============================================================================
// GameSource/Director/Shots/ShotControllers/BrnKeyAnimController.h
//
// BrnDirector::KeyAnimController -- THE ICE take evaluator. It is the shot controller that
// plays one recorded ICE ("In-game Camera Editor") camera take: it owns the live
// ICE::ICETake, advances a playback timer each frame, samples the take's 48 authored
// elements at the resulting parameter, and writes the whole camera out of them -- transform
// (eye/look points projected through the reference spaces, plus the dutch roll), lens (FOV
// from the authored lens length), focus (the depth-of-field band), and the effects block
// (time scale, shake, letterbox, blend/lag, post-FX hook).
//
// This is the code that turns an authored ICE take into a camera picture. The retail game
// intro's fly-by (BrnArbStateCarSelect -> BehaviourIceAnim -> this) runs entirely through it.
//
// ----------------------------------------------------------------------------
// LAYOUT (DecFIGS DWARF BrnKeyAnimController.h:45, member-for-member; the offsets are
// X360-attested by every body in BrnKeyAnimController.cpp):
//
//   +0x000  ShotController                  (base: vptr, 16-byte aligned for the Vector3)
//   +0x010  rw::math::vpu::Vector3 mLookPos
//   +0x020  ICE::ICETake           mPlaybackTake       (mpTakeData at +0x024 == take +0x04)
//   +0x758  ICE::eICESpace         mEyeSpace
//   +0x75C  ICE::eICESpace         mLookSpace
//   +0x760  f32                    mfPlaybackTimer
//   +0x764  bool                   mbIsLooping
//   +0x765  bool                   mbPrepared
//   +0x766  bool                   mbPaused
//   +0x767  bool                   mbReversed
//
// (The previous slice in this file modelled +0x024 as a "clip pointer" into an invented
// `KeyAnimClip` with a duration at +0x2C, and typed the two space selectors as opaque
// `Space*`. Both readings are retired: +0x024 is the embedded ICETake's own mpTakeData and
// +0x2C of THAT is ICETakeData::mfLength, which is exactly what GetLength() returns; the
// selectors are ICE::eICESpace enums, which is why BehaviourIceAnim switches on them by
// integer value.)
//
// x64 note: the console is a 4-byte-pointer build, so mEyeSpace lands at exactly +0x758.
// Here sizeof(ICETake) differs (its interior pointers widen), so the byte offsets are NOT
// reproduced -- parity is BY NAMED MEMBER, per the project's x64 gate. Declaration ORDER is
// the DWARF's.
// ============================================================================

namespace BrnDirector
{

// The director resource manager Prepare resolves takes through (its ICE resource manager,
// its editor author and its on-disk ICE dictionary list). Declared by name only -- the full
// home is GameSource/Director/BrnDirectorResourceManager.h, which this header deliberately
// does NOT pull in (the manager includes the whole attrib-vault vocabulary).
class DirectorResourceManager;

// DWARF BrnKeyAnimController.h:45.
class KeyAnimController : public ShotController
{
public:
    // ------------------------------------------------------------------------
    // Lifecycle
    // ------------------------------------------------------------------------

    // Bring the controller up empty (BrnKeyAnimController.cpp:38). Declaration-only: it is
    // its own X360 function and lands with the controller-construct slice.
    void Construct();

    // Bind the controller to the take named by liAnimGuid, resolved through the director
    // resource manager: the ICE editor's edited copy first, then the on-disk ICE dictionary.
    // Seeds the playback take, rewinds it to parameter 0, caches the eye/look reference
    // spaces and the authored look position. Always returns true. @0x821F7E10 (cpp:62).
    bool Prepare(const DirectorResourceManager& lrResourceManager, s32 liAnimGuid);

    // ------------------------------------------------------------------------
    // The per-frame entry point (ShotController's virtual)
    // ------------------------------------------------------------------------

    // Advance the playback timer by the context's GAME timestep (honouring pause / reverse /
    // looping), clamp it into the take, publish it as the camera's running time, seek the
    // take, then write the whole camera out of the take. @0x8223D020 (cpp:224).
    virtual void Update(const ShotContext& lrContext, Camera::Camera* lpCamera);

    // ------------------------------------------------------------------------
    // Playback state
    // ------------------------------------------------------------------------

    // The bound take's authored length in seconds (0 when nothing is bound). Header-inline
    // in the original (h:69) -- every caller has it folded in.
    f32 GetLength() const
    {
        // DWARF's call list: ICETake::GetLength (ICEData.hpp:276 on x360), which reads the take data.
        return mPlaybackTake.GetLength();
    }

    // Seek to lfParametricTime0To1 (0..1) of the take. @0x821F80F8 (cpp:331).
    void SetParametricTime0To1(f32 lfParametricTime0To1);

    // The normalised playback parameter, clamped to [0,1]. @0x8220AD50 (cpp:357).
    f32 GetParametricTime0To1() const;

    // h:85 / h:88 / h:91 -- header-inline playback controls.
    void Reverse() { mbReversed = !mbReversed; }
    void Pause()   { mbPaused = true; }
    void Resume()  { mbPaused = false; }

    // Set (not toggle) the reversed-playback flag. FLAG: the setter NAME is inferred -- the
    // DWARF lists only the Reverse() toggle -- but the absolute store is attested:
    // BrnArbStateOnlineRaceIntro writes its cntlzw-derived 0/1 straight into this flag
    // (behaviour +0xDE7 == this controller's +0x767) for the reversed "show" take.
    void SetReversed(bool lbReversed) { mbReversed = lbReversed; }

    // Reset the playback state for a NEW take: rewind the timer and clear all four playback
    // flags. This IS the five-store block the X360 inlines into both
    // BehaviourIceAnim::Construct (@0x82256190..0x822561A0) and
    // BehaviourIceAnim::ChangeMovie (@0x8220F698..0x8220F6AC): the stores are
    // CONTROLLER-relative (`addi r3, this, 0x680` re-bases onto the embedded controller
    // first) -- 0.0f -> +0x760 mfPlaybackTimer, then 0 -> the four flag bytes
    // +0x766/+0x767/+0x764/+0x765 in that store order. FLAG: the METHOD NAME is inferred
    // (the console only ever emits this block inlined, and the DWARF lists no member for
    // it); the member set and stored values are attested at both sites.
    //
    // ⭐ THE RESET IS LOAD-BEARING (2026-08-05, the junkyard-reveal wave). A previous
    // reconstruction mis-homed these stores on the BEHAVIOUR as a fabricated
    // "per-take reset block" (`mfReset0DE0`/`maReset0DE4`) -- Hex-Rays had flattened the
    // re-basing `addi` into `*(this+0xDE0)`, and the controller in fact spans
    // +0x680..+0xDE8, so the block sits inside ITS tail. Without the timer rewind, a take
    // changed after a long-held one inherits a SATURATED timer, clamps to the new length on
    // the first Update, reports HasFinished() immediately, and the whole authored game-intro
    // reveal collapses to one frozen frame.
    void ResetPlayback()
    {
        mfPlaybackTimer = 0.0f;
        mbPaused        = false;
        mbReversed      = false;
        mbIsLooping     = false;
        mbPrepared      = false;
    }

    // True once the take has run off its end (forward: timer >= length; reverse: timer <= 0).
    // @0x821F4258 (h:155).
    bool HasFinished() const;

    // h:97 / h:101 / h:104 -- header-inline state accessors.
    bool IsPrepared() const           { return mbPrepared; }
    void SetLooping(bool lbLooping)   { mbIsLooping = lbLooping; }
    bool IsLooping() const            { return mbIsLooping; }

    // The take's current eye / look reference-space selectors. @0x821F4138 / @0x821F4190
    // (h:107 / h:110). BehaviourIceAnim::Update switches on these to decide which vehicle
    // the produced camera anchors to.
    ICE::eICESpace GetEyeSpace() const;
    ICE::eICESpace GetLookSpace() const;

    // The take's current authored look-at point. @0x821F41E8 (h:113). Returned BY VALUE --
    // the X360 copies the 16-byte lane out of +0x10 into the caller's sret slot.
    rw::math::vpu::Vector3 GetLookPos() const;

    // The live take itself (BehaviourIceAnim::GetTimeRemaining reads its bound take data).
    const ICE::ICETake& GetTake() const { return mPlaybackTake; }

    // [DIAG BRN_ICE_TRACE] BRING-UP SCAFFOLDING, NOT CONSOLE CODE. Raised for the frames
    // Update decides to sample, so the static take->camera writers can add their own line to
    // the same record. Remove with the bring-up path.
    static bool sbIceTrace;

private:
    // ------------------------------------------------------------------------
    // The four take->camera writers. All FOUR ARE STATIC: the X360 passes the ICETake in r3
    // with no instance register left over (UpdateCameraFromICE is called as
    // `UpdateCameraFromICE(this+0x20, ctx->mpCameraSpaceHandler, camera)`), and they touch no
    // controller member. Same precedent as PerlinShakeController::Update
    // (BrnPerlinShakeController.h) -- the asm arbitrates the calling convention.
    // ------------------------------------------------------------------------

    // Sample every camera-facing element of the take into the camera. @0x8221E630 (cpp:288).
public:
    static void UpdateCameraFromICE(const ICE::ICETake& lrTake,
                                    const ICE::CameraSpaceHandler& lrSpaces,
                                    Camera::Camera* lpCamera);

private:

    // The camera's world transform: project the authored eye/look points through their
    // reference spaces, build the look-at frame, roll it by the authored dutch angle, and
    // publish the look point as the camera's subject. @0x8221E2C8 (cpp:98).
    static void UpdateTransformationMatrix(const ICE::ICETake& lrTake,
                                           const ICE::CameraSpaceHandler& lrSpaces,
                                           Camera::Camera* lpCamera);

    // The camera's depth-of-field band, from the take's raw-focus channel. @0x821F7F50
    // (cpp:154). (The ledger homes this function under BrnDepthOfField.h; that is a TU-path
    // misattribution -- the DWARF puts it in BrnKeyAnimController.cpp, where it lives here.)
    static void UpdateFocus(const ICE::ICETake& lrTake, Camera::Camera* lpCamera);

    // The camera's FOV, from the take's authored lens length. @0x821F8068 (cpp:200).
    static void UpdateLens(const ICE::ICETake& lrTake, Camera::Camera* lpCamera);

    // ---- Layout (DWARF member order) ----------------------------------------
    rw::math::vpu::Vector3 mLookPos;          // h:133
    ICE::ICETake           mPlaybackTake;     // h:135
    ICE::eICESpace         mEyeSpace;         // h:136
    ICE::eICESpace         mLookSpace;        // h:137
    f32                    mfPlaybackTimer;   // h:138
    bool                   mbIsLooping;       // h:140
    bool                   mbPrepared;        // h:141
    bool                   mbPaused;          // h:142
    bool                   mbReversed;        // h:143
};

} // namespace BrnDirector

#ifndef CGS_ARTIST_BRNKEYANIMCONTROLLER_H_FILE
#define CGS_ARTIST_BRNKEYANIMCONTROLLER_H_FILE "..\\..\\..\\GameSource\\Director/Shots/ShotControllers/BrnKeyAnimController.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnDirector {
inline ICE::eICESpace KeyAnimController::GetEyeSpace() const
{
    CGS_ASSERT_AT(mbPrepared,
        "mbPrepared", CGS_ARTIST_BRNKEYANIMCONTROLLER_H_FILE, 107 /* ARTIST 0x821F4160 */);
    return mEyeSpace;
}

inline ICE::eICESpace KeyAnimController::GetLookSpace() const
{
    CGS_ASSERT_AT(mbPrepared,
        "mbPrepared", CGS_ARTIST_BRNKEYANIMCONTROLLER_H_FILE, 110 /* ARTIST 0x821F41B8 */);
    return mLookSpace;
}

inline rw::math::vpu::Vector3 KeyAnimController::GetLookPos() const
{
    CGS_ASSERT_AT(mbPrepared,
        "mbPrepared", CGS_ARTIST_BRNKEYANIMCONTROLLER_H_FILE, 113 /* ARTIST 0x821F4218 */);
    return mLookPos;
}

inline bool KeyAnimController::HasFinished() const
{
    CGS_ASSERT_AT(mbPrepared, "mbPrepared", CGS_ARTIST_BRNKEYANIMCONTROLLER_H_FILE, 157);

    // Forward playback is the fall-through arm (ARTIST 0x821F42A0 `bne` jumps to the reversed test, laid out last).
    if (!mbReversed)
        return mfPlaybackTimer >= GetLength();

    return mfPlaybackTimer <= 0.0f;
}
}

#endif // GAMESOURCE_DIRECTOR_SHOTS_SHOTCONTROLLERS_BRN_KEY_ANIM_CONTROLLER_H
