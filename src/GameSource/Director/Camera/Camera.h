#pragma once

// ============================================================================
// GameSource/Director/Camera/Camera.h
//
// BrnDirector::Camera::Camera -- the director's per-frame camera state: the take
// transform, subject, FOV/aspect, the effects / depth-of-field / dirty-flag-state
// sub-blocks, the shot selection, and the near-clip / running-time scalars.
//
// This is the type's OWN ledger TU home (Camera.cpp): the layout is now recovered
// in DWARF member order with NAMED members (it was previously a minimal slice with
// reserved spans, grown for the ICE movie-player / SetCameraMatrix consumers). The
// offsets are pinned by the X360 Camera::Construct asm @0x82255E68 (which stores
// into +0x68..+0x134 and calls CameraState::Construct on the state sub-object at
// +0x138) and the ICE::ICECamera::SetCameraMatrix asm @0x82531AC8 (transform at the
// camera's +0x00, dirty-flags word at +0x140).
//
// Embedded BY VALUE in ICE::ICECamera (mCamera @+0x10) -> transform lands at
// ICECamera +0x10, flags at +0x150. Also embedded by value in the RaceCar IO headers
// (a complete sized blob suffices there).
//
// The current flag set is the 64-bit CameraState field at camera +0x140.
// ARTIST ICECamera::SetCameraMatrix uses ld/ori/std on the complete field; the behaviours and
// arbitrator states reach it through CameraState::SetFlag / ClearFlag / IsFlagSet.
//
// alignas(16): the camera carries Matrix44Affine + Vector3 (SIMD).
// ============================================================================

#include "BrnCommonTypes.h"   // Vector3
#include "GameShared/GameClasses/Graphics/CgsCamera.h"   // CgsGraphics::Camera
#include "types.hpp"
#include "rw/math/vpu/types.h"                            // rw::math::vpu::Matrix44Affine / Vector3
#include "GameSource/Director/Camera/BrnCameraEffects.h"  // BrnDirector::Camera::CameraEffects (by value)
#include "GameSource/Director/Camera/BrnDepthOfField.h"   // BrnDirector::Camera::DepthOfField (by value)
#include "GameSource/Director/Camera/BrnCameraState.h"    // BrnDirector::Camera::CameraState (by value)
#include <cstddef>                                        // offsetof
#include "GameShared/GameClasses/Core/CgsAssert.h"       // CGS_ASSERT_AT (SetFOV)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"  // ARTIST assert locations

// The path ARTIST records for Camera.h's own assertions (SetFOV, Camera.h:424).
#define CGS_ARTIST_CAMERA_FILE "..\\..\\..\\GameSource\\Director/Camera/Camera.h"

namespace Attrib { struct RefSpec; }

namespace BrnDirector
{
    // Forward decls for the pointer members (declaration-only; the camera never
    // dereferences these in this TU beyond the debug-behaviour name lookup).
    struct CrashAnalysis;

    namespace Camera
    {
        // The camera behaviour base (debug-info behaviour pointer). Forward-declared:
        // only its address is stored; the (debug-only) virtual name lookup is folded
        // away with the assert machinery (see Camera.cpp).
        class Behaviour;

        // DWARF: Camera.h:40 (struct BrnDirector::Camera::Camera).
        struct CGS_ALIGN(16) Camera
        {
            // ---- near/far-clip distance class constants (DWARF Camera.h:200-202) ----
            // Static data members the camera's near-clip selection reads. GetNearClipDistance
            // returns KF_SMALL_NEAR_CLIP_DISTANCE when the camera-state "small near clip"
            // flag (E_FLAG_SMALL_NEAR_CLIP, mask 0x10000) is set, else KF_DEFAULT_NEAR_CLIP_DISTANCE.
            // Writable data, not constants: the director debug page tunes all three ("Clipping").
            // Values: Camera.cpp.
            static f32 KF_SMALL_NEAR_CLIP_DISTANCE;
            static f32 KF_DEFAULT_NEAR_CLIP_DISTANCE;
            static f32 KF_DEFAULT_FAR_CLIP_DISTANCE;
            // DWARF Camera.h:185 -- the per-frame "which shot is selected" record.
            struct ShotSelectionInfo
            {
                s32 miType;   // Camera.h:189
                s32 miId;     // Camera.h:190

                void Clear();  // body: Camera.cpp (the pair of -1 stores)
            };

            // DWARF Camera.h:43: `typedef const Attrib::RefSpec ShotReference;`
            typedef const Attrib::RefSpec ShotReference;

            // Default-constructible (the camera is brought up via Construct(), and is
            // embedded by value in several owners that zero/Construct it themselves).
            Camera() {}

            // The copy constructor (X360 0x821F3B88) and operator= (0x82233A80) are the compiler-generated
            // memberwise copies: DWARF's Camera (Camera.h:61) declares neither.

            // BrnDirector::Camera::Camera::operator= -- the copy-assignment counterpart of the
            // X360-attested copy constructor above (`Camera::Camera::operator_` in the ARTIST
            // pseudocode; every arbitrator-state Update copies a behaviour-produced camera into
            // its live `mCamera` with it, e.g. `lrCamera = mSomeHandle.GetProducedCamera();`).
            // No separate asm export exists for it in the available dumps (Hex-Rays elides
            // trivial memberwise-copy specials), but it is the same flat field-by-field copy as
            // the copy constructor by construction (a POD-of-PODs aggregate with no owning
            // resources), so the compiler-generated default is exact parity. Declared explicitly
            // (rather than left implicit) so it has a named, documented home.

            // X360-attested @0x8220A850 (DWARF Camera.h:108, `void ... const`). Validates the transform
            // (asserts on NaN / unreasonable position). Body: Camera.cpp.
            void ValidateTransformWithDebugInfo() const;

            // X360-attested @0x82255E68. Body: Camera.cpp.
            void Construct();

            // ---- ADDITIVE (WorldModule::GenerateFrustumQueries @0x827DADF8 copies
            //      the director's frame camera into the graphics camera the scene
            //      frustum queries are built from). Declaration-only; body with the
            //      director-camera TU. ----
            void CopyToCgsCamera( CgsGraphics::Camera* lpOutCamera ) const;

            // ---- WorldModule::GenerateDispatchLists @0x827D1CE8: the frame LOD zoom factor (DWARF Camera.h:114).
            // Body: Camera.cpp. The camera's position / direction are GetTransform().Pos() / At() (DWARF declares
            // no GetPosition / GetDirection / IsInJunkyard; the junkyard bit is the camera state's flag word). ----
            f32  GetZoomFactor() const;      // DWARF Camera.h:78 (header-inline; body Camera.cpp, ARTIST holds no copy)
            f32  GetLodZoomFactor() const;

            // ---- effect-request helpers the arbitrator states drive -----------------------
            // These write the camera's mEffects request sub-block. The X360 inlines the field
            // writes into the calling state (ArbStateRoaming::ProcessPossibleFX); de-inlined
            // here to named Camera operations so callers never poke mEffects by offset.
            // DECLARATION-ONLY (bodies land with the Camera / CameraEffects TU); the precise
            // mEffects offsets are this type's own concern. FLAG: the committed mEffects field
            // layout is nominal past +0x44 -- these setters are the offset-authoritative API.

            // ⭐ BODIED 2026-08-01 (Camera.cpp). None of the four has a standalone X360 export:
            // the console inlines all of them into their single caller,
            // ArbStateRoaming::ProcessPossibleFX @0x82234A00, so every signature below is
            // recovered from THAT asm (rule 1 -- Hex-Rays shows the caller's byte argument as a
            // plain int store). The same function pins the two base displacements the bodies
            // rely on: the state's camera is `addi rN, r31, 0x10` and mEffects is
            // `addi r29, r31, 0x78` (== camera +0x68), independently proven at 0x82234BD0 by the
            // HookNameStringWrapper::Set / `stfs f0, 0x80(r29)` / `stb r11, 0xB7(r29)` triple.
            // All four land on ALREADY-NAMED CameraEffects members -- no reserved span is
            // written, so nothing had to be carved out (rule 4 checked, clean).

            // Set the per-frame impact-shake. Writes mEffects.mfShakeAmplitude (+0xAC),
            // .mfShakeFrequency (+0xB0) and .mu8ShakeType (+0xB4), in that store order.
            // The third argument IS a byte on the console (lbz -> stb end to end).
            void SetImpactShake(f32 lfAmplitude, f32 lfFrequency, u8 lu8ShakeType);
            // Multiply the live shake amplitude (used to decay it when the requested amount
            // is non-positive): mEffects.mfShakeAmplitude *= lfScale.
            void ScaleImpactShake(f32 lfScale);
            // ⚠️ NAME IS A MISNOMER, KEPT ONLY BECAUSE IT IS THE COMMITTED CROSS-TU API.
            // This sets NO bars. It writes the four fields of mEffects.mMotionBlurData ONLY:
            // the two enable bytes first (+0x4C / +0x4D), then the two blur amounts (+0x44 /
            // +0x48), each clamped to <= 1 by an fsel. The console shape is the DWARF's
            // MotionBlurData::Set(bool, bool, f32, f32) (BrnCameraEffects.h:56) -- i.e. the
            // parameter order here is INVERTED vs the console's own setter (rule 1). The
            // parameter NAMES were `lfBlur / lfBars / lbHasStart / lbHasStop`; renamed to the
            // fields they actually reach. The BARS live on SetRequestedPostFX below.
            void SetShowtimeBlurAndBars(f32 lfCarsBlurAmount, f32 lfWorldBlurAmount,
                                        bool lbIsActive, bool lbIsExpensiveMotionBlur);
            // ⚠️ ALSO A MISNOMER, kept for the same reason. The store is `stfs` (a FLOAT) to
            // mEffects +0xA8 -- which is the BLACK-BAR amount, NOT the u32 post-FX id at
            // +0x7C (the DWARF's CameraEffects::SetRequestedPostFX(uint32_t), :264, is a
            // different function on a different field). See the FLAG in Camera.cpp: +0xA8 is
            // committed under the name `mfRaceEndEffectAmount`, which the DWARF member chain
            // shows is itself a mis-name for `mfBlackBarAmount` (:317).
            void SetRequestedPostFX(f32 lfAmount);

            // ---- crash-mode effect requests (BrnArbStateCrashMode::Update / ::DoCloseup) ----
            // These four de-inline the per-frame motion-blur / borders post-FX / time-dilation
            // pokes the crash-mode arbitrator state makes into mEffects, so that state never
            // touches the effects block by offset. DECLARATION-ONLY (bodies land with the Camera /
            // CameraEffects TU); the mEffects offsets quoted are this type's own concern.

            // Request the per-frame motion-blur amounts (the two motion-blur fields at mEffects
            // +0x44 / +0x48, with both blur-enable flags at +0x4C / +0x4D set true).
            void RequestMotionBlur(f32 lfBlurAmountA, f32 lfBlurAmountB);

            // ⭐ BODIED 2026-09-11 (Camera.cpp). ⚠️ NAME IS A MISNOMER, kept because the call
            // site is committed: it writes NO motion-blur field. The three stores are
            // mEffects.mfShakeAmplitude (+0xAC), .mfShakeFrequency (+0xB0, the `lfBlend`
            // argument -- the caller passes 1.0) and .mu8ShakeType (+0xB4) -- the same triple,
            // in the same order, as SetImpactShake above. Only issued while mbBlurShake is set.
            void RequestMotionBlurShake(f32 lfAmount, f32 lfBlend, u8 lu8ShakeType);

            // Set the requested full-screen border post-FX amount (mEffects +0xA8). Crash mode
            // drives it from its borders timer.
            void SetRequestedBorderPostFX(f32 lfAmount);

            // Set the game time-dilation (slow-mo) factor the camera requests this frame (mEffects
            // +0x9C). Crash mode requests its close-up / impact-time slow-mo through this.
            void SetRequestedTimeDilation(f32 lfTimeScale);

            // ---- crash-nav (picture-paradise) effect request (BrnArbStateCrashNav::Update) ------
            // Drop this frame's start-hook request (X360 `stb 0` at mEffects +0xB7 ==
            // camera +0x11F). BODIED 2026-08-01 as a header inline -- the console inlines the
            // single byte store at every site (ArbStateRoaming::Update @0x82264670 /
            // @0x822648B8, ArbStateCrashNav::Update, and the head of both
            // Camera::StopCurrentEffect @0x82205BCC and Camera::EnsureEffectIsPlaying
            // @0x821F2744, which is what proves the byte is a SEPARATE source statement from
            // StopCurrentEffect rather than part of it).
            // ⭐ THE OLD "FLAG: the +0xB7 byte's precise role is not recovered" IS RETIRED --
            // BrnCameraEffects.h names +0xB7 mbHasStartHookNameString (the accessor
            // GetStartHookNameString @0x821F1968 asserts on exactly this byte). So this is not
            // an opaque "gate": it clears the camera's has-a-start-hook latch. The NAME is kept
            // because it is the DWARF-side name the crash-nav state's call site carries.
            void ClearCrashNavEffectGate() { mEffects.mbHasStartHookNameString = false; }

            // FLAG: minimal-slice decl used by the ICE movie-player family. Body lands
            // with this TU's Clear (@0x8223CE70, a separate function); declaration-only.
            void Clear();

            // ---- FOV / transform / depth-of-field accessors --------------------------------
            // The look-at + zoom post-process (BrnLooker) reads/writes the camera FOV, reads
            // the live transform, and drives the depth-of-field band through these. The X360
            // inlines them as direct field loads/stores (mfFOV @+0x58, mTransform @+0x00,
            // mDepthOfField @+0x124); de-inlined to named Camera operations so BrnLooker never
            // pokes those fields by offset. DECLARATION-ONLY here (bodies land with the Camera
            // TU; the per-TU `cl /c` gate does not link). SetFOV asserts the FOV stays > 0
            // (Camera.h:424 in the X360 source). FLAG: these are Camera's own offset-authoritative
            // API; declared additively for the BrnLooker consumer.
            f32  GetFOV() const { return mfFOV; }
            f32  GetAspectRatio() const { return mfAspectRatio; }   // DWARF Camera.h, header-inline
            // Header-inline: ARTIST's SetFOV assert names Camera.h (not Camera.cpp) at line 424
            // (assert_kind: plain, line 424, file Camera.h), the standalone copy 0x821F26B8 plus
            // inlined copies (ICE::ICECameraMover::UpdateLens 0x8252E548 inlines it through
            // ICECamera::SetFieldOfView).
            void SetFOV(f32 lfFOV)
            {
                CGS_ASSERT_AT(lfFOV > 0.0f, "lfFOV > 0.0f", CGS_ARTIST_CAMERA_FILE, 424);

                mfFOV = lfFOV;
            }

            // X360-attested @0x82205B68 (DWARF Camera.h:174). The active near-clip distance:
            // the per-camera custom override when one is set, else the small/default constant
            // selected by the camera-state flag. Body: Camera.cpp. (CameraInterpolationController
            // ::Update reads it.)
            // ARTIST 0x82205B68. A header inline: CameraInterpolationController::Update keeps the first
            // distance in f30 across the second call (0x82251720), which this body does not touch.
            f32  GetNearClipDistance() const
            {
                if (mbHasCustomNearClipDistance)
                {
                    return mfCustomNearClipDistance;
                }
                if (mState.IsFlagSet(CameraState::E_FLAG_SMALL_NEAR_CLIP))
                {
                    return KF_SMALL_NEAR_CLIP_DISTANCE;
                }
                return KF_DEFAULT_NEAR_CLIP_DISTANCE;
            }

            rw::math::vpu::Matrix44Affine& GetTransform() { return mTransform; }
            const rw::math::vpu::Matrix44Affine& GetTransform() const { return mTransform; }

            // DWARF Camera.h:123 / :126 (header-inline: ARTIST holds no function of either name).
            void SetDebugInfoBehaviour(const Behaviour* lpBehaviour) { mpDebugInfoBehaviour = lpBehaviour; }
            const Behaviour* GetDebugInfoBehaviour() const { return mpDebugInfoBehaviour; }
            // The setter validates what it stored: the PS3 build has the copy and the call of ValidateTransformWithDebugInfo on one header line
            // (Camera.h:355) in every one of its 28 callers. ARTIST DestructionPathTakedownPlayer::Prepare 0x8226C908.
            void SetTransform(rw::math::vpu::Matrix44Affine::InParam lTransform)
            {
                mTransform = lTransform;
                ValidateTransformWithDebugInfo();
            }

            // DWARF Camera.h:180 (header-inline: CalculateFrustumLineTests 0x8220DF68..0x8220DF80 expands it).
            void SetCustomNearClipDistance(f32 lfNearClipDistance)
            {
                mbHasCustomNearClipDistance = true;
                mfCustomNearClipDistance    = lfNearClipDistance;
            }

            // DWARF Camera.h:170 / :198 (header-inline: ARTIST holds no function of either name; MomentHardStop::Update
            // 0x82271438 expands both: the 8-byte ShotSelectionInfo copy to +0x154, the pointer store to +0x64).
            void SetAnalysis(const CrashAnalysis* lpCrashAnalysis) { mpCrashAnalysis = lpCrashAnalysis; }
            void SetShotSelectionInfo(const ShotSelectionInfo& lShotSelectionInfo) { mShotSelectionInfo = lShotSelectionInfo; }

            // DWARF Camera.h:141 / :144: the per-camera flag state; the validity account is its first
            // member (CameraState::GetValidityAccount). The X360 reaches both with `addi rN, camera, 0x138`.
            CameraState&           GetState()           { return mState; }
            const CameraState&     GetState() const     { return mState; }

            // The per-frame effects block (DWARF-named accessor: the PS3 hint for
            // PerlinShakeController::Update calls Camera::GetEffects() then
            // CameraEffects::GetShakeAmplitude()).
            const CameraEffects& GetEffects() const { return mEffects; }
            CameraEffects&       GetEffects()       { return mEffects; }
            DepthOfField& GetDepthOfField() { return mDepthOfField; }
            const DepthOfField& GetDepthOfField() const { return mDepthOfField; }

            // ---- Layout (DWARF member order; offsets X360-pinned) -----------------
            rw::math::vpu::Matrix44Affine mTransform;        // +0x00  (64B)
            rw::math::vpu::Vector3        mSubject;          // +0x40  (16B)
            const Behaviour*              mpDebugInfoBehaviour; // +0x50  (read by ValidateTransform)
            ShotReference*                mpSourceShot;      // +0x54
            f32                           mfFOV;             // +0x58
            f32                           mfAspectRatio;     // +0x5C
            f32                           mfRunningTime;     // +0x60
            const CrashAnalysis*          mpCrashAnalysis;   // +0x64
            CameraEffects                 mEffects;          // +0x68  (0xBC -> ends +0x124)
            DepthOfField                  mDepthOfField;     // +0x124 (0x14 -> ends +0x138)

            // +0x138: the CameraState (DWARF Camera.h:223). Its validity account is the head set
            // (Behaviour::Fail 0x822063E8, SetCantSwitchFromMeNow 0x82206388 and BehaviourHelper::Update
            // 0x82220688 form `camera + 0x138` for it) and its current flags are the qword at +0x140
            // (ICECamera::SetCameraMatrix 0x82531AC8 `ld / ori / std`); both are CameraState's own members.
            CameraState                   mState;            // +0x138 (0x18)

            f32              mfCustomNearClipDistance;       // +0x150
            ShotSelectionInfo mShotSelectionInfo;            // +0x154 (8B)
            bool             mbHasSubject;                   // +0x15C
            bool             mbHasCustomNearClipDistance;    // +0x15D
        };

        // Pin the one pointer-size-independent offset (the transform at the head, which
        // the ICE matrix copy targets). The interior member offsets quoted in the comments
        // above are the CONSOLE (32-bit, 4-byte-pointer) offsets the X360 asm proves; on the
        // x64 compile-gate host the pointer members (mpDebugInfoBehaviour / mpSourceShot /
        // mpCrashAnalysis) widen to 8 bytes, so those interior offsets shift -- parity here
        // is BY NAMED MEMBER, not by byte offset (the x64-gate rule). The transform stays at
        // +0x00 on both. The 64-bit current-flag field is CameraState::mFlags.
        CGS_STATIC_ASSERT((offsetof(Camera, mTransform) == 0x00),
                      "BrnDirector::Camera::Camera transform must be at +0x00");
    }
}
