#ifndef GAMESOURCE_DIRECTOR_ARBITRATOR_STATES_BRN_ARB_STATE_ROAMING_H
#define GAMESOURCE_DIRECTOR_ARBITRATOR_STATES_BRN_ARB_STATE_ROAMING_H

#include "types.hpp"
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorState.h"   // ArbitratorState / ArbStateSharedInfo
#include "GameSource/Director/Camera/BrnBehaviourManager.h"              // Camera::BehaviourHandle
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourInterpolate.h" // BehaviourInterpolate::Parameters (by value)
#include "GameSource/Director/MomentController/BrnMomentSelector.h"      // MomentSelector (by value)

// ============================================================================
// GameSource/Director/Arbitrator/States/BrnArbStateRoaming.h
//
// BrnDirector::ArbStateRoaming -- the "free roam / driving" director arbitrator state. It is
// the default state the director sits in while the player drives around Paradise City: it
// runs the establishing-shot moment selector, requests the per-event camera PFX hooks
// (Smash / Billboard / Checkpoint / Wrecked / Race_Day / Damage_Crit), and decides when to
// transition out to the crashing / takedown / race-intro / drive-thru / car-select / rank-up
// states. Derives from ArbitratorState (vtable order pinned by the base).
//
// LAYOUT: the member NAMES + DWARF declaration order come from the DecFIGS DWARF
// (BrnArbStateRoaming.h, X360-attested for this build). The per-member X360 offsets are
// pinned from the ARTIST asm (Construct @0x82259C00, Release @0x82234930, Prepare
// @0x82259D58, ProcessPossibleFX @0x82234A00, ProcessPossibleStateChanges @0x82219C58):
//   * mCamera is the base ArbitratorState's by-value Camera @+0x10 (the X360
//     Construct/Prepare/FX reach it via this+0x10); this state reaches it by name through the
//     base (GetCamera()/effect-trigger free functions).
//   * mInterpolater     @+0x180 (BehaviourHandle, 0x14)  -- the interpolation cam handle
//   * mRoadRunnerCam    @+0x194 (BehaviourHandle, 0x14)  -- the road-runner cam handle
//   * mInterpolateParams@+0x1A8 (0x10)                   -- the interpolation parameters
//   * mMomentSelector   @+0x1B8 (the establishing-shot selector; embedded by value)
//   * the trailing scalar/flag block @+0x39C..+0x3C8.
// Parity is BY NAMED MEMBER (the project's x64-gate rule): the X360 4-byte-pointer offsets
// quoted above are provenance; on the x64 host the embedded Camera / MomentSelector widen, so
// absolute offsets shift -- the member ROLES are what is reproduced.
// ----------------------------------------------------------------------------

namespace BrnDirector
{
    // The interpolation behaviour the roaming state blends to (full type lands with its own
    // TU); referenced only as the BehaviourHandle template argument here.
    namespace Camera { class BehaviourInterpolate; class BehaviourRoadRunner; }

    class ArbStateRoaming : public ArbitratorState
    {
    public:
        // DWARF EState (BrnArbStateRoaming.h:94). The roaming state machine: drive, idle,
        // and the "changing to <other arbitrator state>" hand-off values. Values are the
        // X360 immediates stored into meState (Construct seeds 1==PREPARING; the transition
        // calls pass 2/3/5/6/7 directly).
        enum EState
        {
            E_STATE_INACTIVE                       = 0,
            E_STATE_PREPARING                      = 1,
            E_STATE_DRIVING                        = 2,
            E_STATE_CHANGING_TO_IDLE_INTERPOLATE   = 3,
            E_STATE_CHANGING_TO_IDLE_BLACKOUT      = 4,
            E_STATE_IDLE                           = 5,
            E_STATE_IDLE_RESET                     = 6,
            E_STATE_CHANGING_TO_CRASHING           = 7,
            E_STATE_CHANGING_TO_TAKEDOWN           = 8,
            E_STATE_CHANGING_TO_RACE_INTRO         = 9,
            E_STATE_CHANGING_TO_ONLINE_RACE_INTRO  = 10,
            E_STATE_CHANGING_TO_RACE_POST_EVENT    = 11,
            E_STATE_CHANGING_TO_DRIVETHRU          = 12,
            E_STATE_CHANGING_TO_CAR_SELECT         = 13,
            E_STATE_CHANGING_TO_RANK_UP            = 14,
            E_STATE_CHANGING_TO_ONLINE_CAR_SELECT  = 15,
            E_STATE_RELEASING                      = 16,

            E_NUM_STATES                           = 17
        };

        // ---- ArbitratorState virtual overrides (X360 vtable order; see base) -------------
        void        Construct() ;                            // @0x82259C00
        bool        Prepare(ArbStateSharedInfo& lrSharedInfo) ; // @0x82259D58
        void        Update(ArbStateSharedInfo& lrSharedInfo) ;  // @0x822643A0
        bool        Release(ArbStateSharedInfo& lrSharedInfo) ; // @0x82234930
        const char* GetName() const ;                        // @0x821F6238

        // ⭐⭐ THE MISSING OVERRIDE, ADDED 2026-08-01. The old note here read "Update() /
        // Destruct() are NOT in this TU's X360 function set (they live in their own TUs); they
        // keep the base declarations (no override added here)." That was HALF right and it was
        // the single most expensive defect on the director path: Update @0x822643A0 asserts
        // against `..\..\..\GameSource\Director/Arbitrator/States/BrnArbStateRoaming.cpp`
        // line 643 (the "unhandled state" default arm), i.e. it is THIS TU. Omitting the
        // override was invisible -- vtable slot 2 silently resolved to ArbitratorState::Update
        // (BrnDirectorArbitratorState.cpp:117, body `{ (void)lrSharedInfo; }`), so meState
        // froze at E_STATE_PREPARING for the whole session, ProcessPossibleStateChanges was
        // never called, and E_STATE_CHANGING_TO_CAR_SELECT could never be written -- the
        // junkyard / car-select camera was unreachable BY CONSTRUCTION.
        // Destruct() genuinely is not in this TU's set; it keeps the base declaration.

    private:
        // The debug page registers the picture-paradise and race-end-effect toggles and the idle delay.
        friend class DebugComponent;

        // ArbStateRoaming::KF_IDLE_TIME_BEFORE_PICTURE_PARADISE: the player-idle seconds before
        // the showtime (Picture Paradise) entry. A writable tunable ("Pic Paradise Delay Secs").
        static f32 KF_IDLE_TIME_BEFORE_PICTURE_PARADISE;

        // DWARF h:89: the camera effect of each payback type.
        static const char* const KAPC_PAYBACK_EFFECT_NAMES[];

        // DWARF h:92: the seconds without pad input it also needs.
        static const f32 KF_PAD_IDLE_TIME_BEFORE_PICTURE_PARADISE;


        // ---- private per-state helpers (DWARF BrnArbStateRoaming.h) ----------------------
        void ProcessPossibleFX(ArbStateSharedInfo& lrSharedInfo);           // @0x82234A00
        void ProcessPossibleStateChanges(ArbStateSharedInfo& lrSharedInfo); // @0x82219C58

        // An export of this TU -- its assert cites this TU's own .cpp path -- and the DRIVING
        // arm of Update calls it unconditionally every frame. Bodied in BrnArbStateRoaming.cpp.
        void ProcessPossiblePaybackEffects(ArbStateSharedInfo& lrSharedInfo);

        // ---- members, DWARF order; X360 offsets in comments ------------------------------
        Camera::BehaviourHandle<Camera::BehaviourInterpolate> mInterpolater;   // X360 +0x180
        Camera::BehaviourHandle<Camera::BehaviourRoadRunner>  mRoadRunnerCam;  // X360 +0x194
        Camera::BehaviourInterpolate::Parameters      mInterpolateParams; // X360 +0x1A8
        MomentSelector                                mMomentSelector; // X360 +0x1B8

        // trailing scalar / flag block (X360 +0x39C..+0x3C8). DWARF names; Construct zeroes
        // mbHasReversed / mbDisablePictureParadise / mbPlayRaceEndEffect, Prepare seeds the
        // float/timer block.
        bool   mbHasReversed;            // +0x39C
        bool   mbStartedJumpEffect;      // +0x39D (Prepare clears, FX sets on Billboard)
        bool   mbUsingInterpolator;      // +0x39E (driven by Update; default here)
        bool   mbDisablePictureParadise; // +0x39F (StateChanges reads)
        bool   mbPlayRaceEndEffect;      // +0x3A0 (FX reads)
        f32    mfTimeInShowtimeIntro;    // +0x3A4
        f32    mfBordersTime;            // +0x3A8
        f32    mfImpactShakeAmount;      // +0x3AC
        f32    mfNormalShakeAmount;      // +0x3B0
        f32    mfTimeUntilNextStrobe;    // +0x3B4
        s32    miStrobeCount;            // +0x3B8
        EState meState;                  // +0x3BC (the roaming state-machine state)
        f32    mfStateTimer;             // +0x3C0
        u8     mu8ImpactShakeType;       // +0x3C4
        // FLAG: +0x3C8 is an extra f32 (the per-frame "Wrecked" effect counter) the X360 FX
        // reads/decrements and Prepare seeds to 1.0; absent from the DWARF member list (a
        // small merge-window delta). Named from its FX role.
        f32    mfWreckedEffectAmount;    // +0x3C8
    };
}

#endif // GAMESOURCE_DIRECTOR_ARBITRATOR_STATES_BRN_ARB_STATE_ROAMING_H
