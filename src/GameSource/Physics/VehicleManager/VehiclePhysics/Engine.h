#pragma once

// BrnPhysics::Vehicle::Engine -- the per-vehicle engine model (gearbox + flywheel + clutch).
// Declaration shape from the DecFIGS DWARF (Engine.h:33..:234): member order, names, types,
// private / public split and the header-inline accessors; ARTIST decides the layout.
//
// LAYOUT (ARTIST Construct 0x825F3EE8 / Prepare 0x825F3F38 / Reset 0x825CF130):
//   mAttribs @ +0x00 -- EngineAttribs (0xA0); Prepare copies the supplied block over it (memcpy 0xA0)
//   mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay @ +0xA0 (Vector4)
//   mvClutchFactor_RPM_CurrentGearChangeTime                         @ +0xB0 (Vector4)
//   mu8CurrentGear @ +0xC0 (u32), mbAllowToChangeUpGear @ +0xC4, mbAllowToChangeDownGear @ +0xC5

#include "types.hpp"
#include "rw/math/fpu/constants.h"   // rw::math::fpu::PI
#include "BrnCommonTypes.h"   // Vector4, VecFloat
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (GetMaxWheelAngularVelocity)
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"   // rw::math::vpu::IsZero(VecFloat, VecFloat)
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // rw::math::vpu::GetVecFloat_Two (GetMaxTorque)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehicleAttribs.h"   // VehicleAttribs::EngineAttribs (canonical home)

#include <cstddef>

// ARTIST 0x82093308: the path baked into the header-inline asserts of Engine.h.
#define BRN_ENGINE_H_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\vehiclephysics\\Engine.h"

namespace BrnPhysics
{
namespace Vehicle
{
    class DebugComponent;
    // The canonical EngineAttribs is VehicleAttribs::EngineAttribs (VehicleAttribs.h): Engine::Construct
    // @0x825F3EE8 calls `bl VehicleAttribs::EngineAttribs::Construct` @0x825B7B90.
    typedef VehicleAttribs::EngineAttribs EngineAttribs;

    // DWARF Engine.h:33..:38 (header constants): plain namespace-scope `const` objects, no `extern` in the
    // dump (internal linkage), so every unity TU that includes this header carries its own copy and its
    // own start-up initializers. ARTIST shows exactly that: 35 copies of the same initializer triple
    // (0x82C47DF0, 0x82C49A60, ... 0x82C71950; scan: `lfs 1.0 ; lfs KR ; fdivs ; stfs ; blr` over the
    // initializer range), each reading its own KR_RADS_TO_RPM from .data (4118C9EB = 60 / (2 pi), e.g.
    // 0x82F2A3E0 for the physics unity's copy, 0x82F241A0 for the first). The shapes are:
    //   KR_RADS_TO_RPM  = 60.0f / (2.0f * rw::math::fpu::PI)   statically folded into .data, and the XDK
    //                     then treats it as a variable: later readers load it from memory;
    //   KR_RPM_TO_RADS  = 1.0f / KR_RADS_TO_RPM                dynamic `fdivs` of the loaded value (0x82C5B0A8);
    //   KVR_RADS_TO_RPM(KR_RADS_TO_RPM) / KVR_RPM_TO_RADS(KR_RPM_TO_RADS)
    //                     `lvlx` straight from the const object's address + `vspltw` (0x82C5B0C8 / 0x82C5B0E8).
    // The four named forms compile to those initializers instruction for instruction.
    //
    // KVF_IDLE_RPM(KF_IDLE_RPM) is the one residue: ARTIST's 0x82C5B108 reads the .rdata object KF_IDLE_RPM
    // (0x8208F838) the same way, but naming that object puts it at the head of every includer's .rdata and
    // moves CgsSceneManager's InSceneUpdateInterface::AddVolumeInstance 0x822CB650 (a header-inline function
    // ARTIST's copy of which was built in another unity TU) from exact to 92.1 (hoisted-constant register
    // order; bmcheck --header, 816 objects: that function is the only regression). The splat is built from the
    // literal until a faithful form holds both (msgs/physnd-r11/hdr-engine-named.txt, variant matrix in
    // logs/physnd.md round 11).
    const f32      KR_RADS_TO_RPM = 60.0f / (2.0f * rw::math::fpu::PI);   // h:33
    const f32      KR_RPM_TO_RADS = 1.0f / KR_RADS_TO_RPM;                // h:34
    const f32      KF_IDLE_RPM    = 1000.0f;                              // h:35
    const VecFloat KVR_RADS_TO_RPM(KR_RADS_TO_RPM);                       // h:36
    const VecFloat KVR_RPM_TO_RADS(KR_RPM_TO_RADS);                       // h:37
    const VecFloat KVF_IDLE_RPM(1000.0f);                                 // h:38 (ARTIST: from KF_IDLE_RPM, see above)

    class Engine
    {
        // ARTIST handling Update reads the FA0/FB0 engine register lanes.
        friend class DebugComponent;
    public:
        // DWARF h:55..:57
        static const u8 ku8ReverseGear = 0;
        static const u8 ku8FirstGear   = 1;
        static const u8 ku8HighestGear = 5;

        // @0x825F3EE8: construct the default attribs block, then Reset(0).
        void Construct();                                                 // h:61

        // @0x825F3F38: copy the supplied attribs, zero the clutch factor, select first gear,
        // Reset(0). Returns true.
        bool Prepare(const EngineAttribs* lpAttribs);                    // h:67

        // DWARF Engine.h:74 (header-inline: no Engine.cpp entry, and ARTIST keeps no copy). The PS3 body
        // (._ZN10BrnPhysics7Vehicle6Engine13SwitchAttribsEPKNS0_14VehicleAttribs13EngineAttribsE @0x6B40E4)
        // is the 0xA0-byte copy over the leading mAttribs, the `bl memcpy` ARTIST inlines into
        // VehiclePhysics::SwitchAttribs (0x8261E4B4..0x8261E4C8) with the source address computed first.
        void SwitchAttribs(const EngineAttribs* lpAttribs) { mAttribs = *lpAttribs; }

        // The live engine drive (lane x of +0xA0) and crank speed (lane y of +0xB0): ARTIST reads
        // them with `lvx128 ; vspltw` in VehicleOutputInterface::UpdateRaceCarState @0x825ECB14.
        VecFloat GetEngineTorque() const { return GetEngineDrive(); }    // h:87
        VecFloat GetRPM() const { return mvClutchFactor_RPM_CurrentGearChangeTime.Y(); }   // h:91

        // `lwz rX, 0xFC0(r31)` in UpdateWheels @0x8261E7B4 / UpdateWheelInertia / the traffic and
        // output interface readers: VehiclePhysics +0xF00 == mEngine, +0xC0 == mu8CurrentGear.
        // Gear 0 is reverse/neutral (ComputeGear's `< -0.01` leg), Prepare seeds ku8FirstGear.
        s32 GetGear() const { return static_cast<s32>(mu8CurrentGear); }   // h:83

        // `stb rX, 0xFC4(r31)` / `stb rX, 0xFC5(r31)` (VehiclePhysics::Update @0x82638248).
        void AllowToChangeUpGear(bool lbToggle)   { mbAllowToChangeUpGear   = lbToggle; }   // h:96
        void AllowToChangeDownGear(bool lbToggle) { mbAllowToChangeDownGear = lbToggle; }   // h:100

        // @0x825CB288: the powertrain (throttle -> clutch -> flywheel -> gearbox -> drive), the
        // Opt-versus-Unopt harness of DWARF Engine.cpp:184..:728; see the note above Update in Engine.cpp.
        // v1 wheel velocity, v2 gas, v3 brake, r4 handbrake, v4 steering, v5 wheel radius (unread),
        // r5 allow reverse gear, v6 vehicle speed, v7 time step.
        void Update(VecFloat lfWheelVelocity, VecFloat lfGas, VecFloat lfBrake, bool lbHandbrake, VecFloat lfSteering,
                    VecFloat lfWheelRadius, bool lbAllowReverseGear, VecFloat lfVehicleSpeedMPS, VecFloat lfTimeStep);   // h:121

        // @0x825CF130: seed the running state from a wheel angular velocity.
        void Reset(VecFloat lfWheelAngularVelocity);                     // h:126

        // @0x825BFDA0: the rev limiter mapped through the current gearing. Header-inline in DWARF (Engine.h:136, assert on
        // Engine.h line 0x8A / 138); ARTIST keeps an out-of-line copy and the callers call it. The assert is IsZero's
        // !IsZero(gearRatio * differential) (0x825BFDB0..0x825BFE30), the result MaxRPM over the same product times
        // KR_RADS_TO_RPM (vmulfp128 x2, vrefp + two Newton steps at 0x825BFE60..0x825BFEDC).
        VecFloat GetMaxWheelAngularVelocity() const                      // h:136
        {
            CGS_ASSERT_AT(!rw::math::vpu::IsZero(mAttribs.GetGearRatio(mu8CurrentGear) * mAttribs.GetDifferential()),
                          "!RwMathVPU::IsZero(mAttribs.GetGearRatio(mu8CurrentGear) * mAttribs.GetDifferential())",
                          BRN_ENGINE_H_ARTIST_FILE, 0x8A);
            return mAttribs.GetMaxRPM() / (mAttribs.GetGearRatio(mu8CurrentGear) * KR_RADS_TO_RPM * mAttribs.GetDifferential());
        }

        // `ForceClutch`: AIPhysicsControl::UpdateParams @0x826CE8D8 (0x826CE9B4..0x826CE9D4) forces the
        // clutch-factor lane to 1.0 before every Update: `lvx128 v13, engine+0xB0 ; vrlimi128 v13,
        // splat(1.0), 8, 0 ; stvx128`.
        void ForceClutch(VecFloat lfClutch) { SetClutchFactor(lfClutch); }   // h:147

        // DWARF h:153, header-inline (no out-of-line copy in ARTIST): the torque curve sampled at RPM over twice the
        // fall-off RPM, scaled by the gear's torque scale. Engine::Update inlines it twice (0x825CB3AC..0x825CB498 on
        // the member RPM and gear, 0x825CB72C..0x825CB8E8 on the entry snapshots): TorqueFallOffRPM * GetVecFloat_Two(),
        // vrefp with two Newton steps times the RPM, the curve's de Casteljau pair, times the gear row's y lane.
        VecFloat GetMaxTorque(VecFloat lfRPM, s32 liGear) const
        {
            return mAttribs.mTorqueCurve.GetInterped(lfRPM / (mAttribs.GetTorqueFallOffRPM() * rw::math::vpu::GetVecFloat_Two()))
                   * mAttribs.GetTorqueScale(liGear);
        }

    private:
        // ---- THE ASSERT SET ------------------------------------------------------------------
        // Engine's running state is pure POD, so the console's absolute offsets can be asserted.
        // Defined in Engine.cpp (it must be a member so that `offsetof` may name the private
        // members, and out-of-line so that Engine is complete); never called, never emitted.
        static void BpAssertConsoleLayout();

        // DWARF h:177 / h:183: @0x825CF010 (ComputeGear is an out-of-line function in ARTIST;
        // ComputeRpm is header-inline).
        u8       ComputeGear(VecFloat lfWheelVelocity);
        VecFloat ComputeRpm(VecFloat lfWheelAngularVelocity, u8 lu8Gear)
        {
            return Abs(lfWheelAngularVelocity * mAttribs.GetGearRatio(lu8Gear)
                       * mAttribs.GetDifferential() * KVR_RADS_TO_RPM);
        }

        // DWARF h:186..:234, header-inline lane accessors.
        VecFloat GetEngineDrive() const                { return mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay.X(); }     // h:186
        VecFloat GetReactionTorque() const             { return mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay.Y(); }     // h:190
        VecFloat GetFlyWheelAngularVelocity() const    { return mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay.Z(); }     // h:194
        VecFloat GetClutchDelay() const                { return mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay.W(); }     // h:198
        VecFloat GetClutchFactor() const               { return mvClutchFactor_RPM_CurrentGearChangeTime.X(); }                             // h:202
        VecFloat GetCurrentGearChangeTime() const      { return mvClutchFactor_RPM_CurrentGearChangeTime.Z(); }                             // h:206
        void SetEngineDrive(VecFloat lfEngineDrive)                       { mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay.SetX(lfEngineDrive); }               // h:210
        void SetReactionTorque(VecFloat lfReactionTorque)                 { mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay.SetY(lfReactionTorque); }            // h:214
        void SetFlyWheelAngularVelocity(VecFloat lfFlyWheelAngularVelocity) { mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay.SetZ(lfFlyWheelAngularVelocity); }   // h:218
        void SetClutchDelay(VecFloat lfClutchDelay)                       { mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay.SetW(lfClutchDelay); }               // h:222
        void SetClutchFactor(VecFloat lfClutchFactor)                     { mvClutchFactor_RPM_CurrentGearChangeTime.SetX(lfClutchFactor); }                                      // h:226
        void SetRPM(VecFloat lfRPM)                                       { mvClutchFactor_RPM_CurrentGearChangeTime.SetY(lfRPM); }                                               // h:230
        void SetCurrentGearChangeTime(VecFloat lfCurrentGearChangeTime)   { mvClutchFactor_RPM_CurrentGearChangeTime.SetZ(lfCurrentGearChangeTime); }                            // h:234

        EngineAttribs mAttribs;                                                                  // +0x00, h:158
        Vector4 mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay;                 // +0xA0, h:159
        Vector4 mvClutchFactor_RPM_CurrentGearChangeTime;                                         // +0xB0, h:160
        u32     mu8CurrentGear;                                                                   // +0xC0, h:169
        bool    mbAllowToChangeUpGear;                                                            // +0xC4, h:170
        bool    mbAllowToChangeDownGear;                                                          // +0xC5, h:171
    };
}
}
