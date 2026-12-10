#pragma once

// BrnPhysics::Vehicle::VehicleDriver -- the per-car driver: one control payload plus the
// network catch-up interpolation state. Eight of these are the FIRST array in VehicleManager
// (maRaceCarDrivers @ +64), and a ninth (mPlayerAiDriver @ +171968) is the manager's spare.
//
// DWARF home: references/DecFIGS/dwarfdump/GameSource/Physics/VehicleManager/VehiclePhysics/
// BrnVehicleDriver.h (struct @ line 32; the member run is :116..:123).
//
// LAYOUT -- every offset below is asm-literal in VehicleDriver::Construct @0x825B83C8:
//   +0x00  BrnAIDriverControls mControls           (80 bytes; ends 0x50)
//   +0x50  Matrix44Affine      mCatchupTargetTransform   (four stvx128 lanes at +0x50..+0x80)
//   +0x90  Matrix44Affine      mSlerpTransform           (four stvx128 lanes at +0x90..+0xC0)
//   +0xD0  E_DRIVER_TYPE       meDriverType        (`stw r28, 0xD0(r3)` with r28 == 4)
//   +0xD4  s8                  mi8NumOfInterpSteps (`stb r11, 0xD4(r3)`)
//   +0xD5  bool                mbSnappedThisFrame  (`stb r11, 0xD5(r3)`)
//   sizeof == 224 (0xE0) -- independently confirmed by VehicleManager::Construct's per-car
//   cursor advance `addi r25, r25, 0xE0`, eight times, from this+64 to this+1856.
//
// This type is what retires VehicleManager's `RaceCarDriverRecord` stand-in. That stand-in
// carried three role-named bytes at in-record 59/60/61 behind an explicit HYPOTHESIS flag; all
// three land inside mControls and are now real members, and the DWARF names match the recovered
// roles exactly:
//   in-record 59 (0x3B) "mbBoostImpactEligible" -> mControls.mbBoost
//         (the takedown classifier promotes SLAM->BOOST_SLAM / SHUNT->BOOST_SHUNT when the
//          aggressor was HOLDING BOOST -- that is the boost button, not a derived flag)
//   in-record 60 (0x3C) "mbTakenDown"           -> mControls.mbIsInvulnerableToVehicles
//         (SetRaceCarCrashing consults it to SUPPRESS a vehicle-caused crash)
//   in-record 61 (0x3D) "mbSuppressByCause"     -> mControls.mbIsInvulnerableToWorld
//         (the same suppression, gated on the WORLD-collision cause sub-codes)
// Three role-derived guesses, three DWARF members, three exact semantic matches.

#include "types.hpp"
#include <cstddef>                                                  // offsetof (layout gate)
#include "BrnCommonTypes.h"                                         // Matrix44Affine
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h" // BrnAIDriverControls, E_DRIVER_TYPE

namespace BrnPhysics
{
namespace Vehicle
{
    class VehiclePhysics;   // pointer-only collaborator on the declare-only surface below

    struct VehicleDriver
    {
        // DWARF BrnVehicleDriver.h:114. The fixed slerp step count a network snap interpolates over.
        static const s8 ki8NumNetworkSlerpSteps = 10;

        // @0x825B83C8 -- the console constructor. Called from VehicleManager::Construct (the
        // eight-car array and the spare mPlayerAiDriver) and from PhysicalTrafficManager::Prepare.
        void Construct();

        // ---- the DWARF surface -------------------------------------------------------------------
        // Lifecycle, UpdateVehicle, StartCatchupInterpolation and ClearControls
        // are defined in BrnVehicleDriver.cpp.
        void Destruct();
        bool Prepare();
        bool Release();
        void Update(const BrnPlayerDriverControls* lpControls);
        void Update(const BrnNetworkDriverControls* lpControls, VehiclePhysics* lpVehicle);
        void Update(const BrnAIDriverControls* lpControls);
        void Update(const BrnTrafficDriverControls* lpControls);
        void UpdateVehicle(VehiclePhysics* lpVehicle);

        // @0x825FED30 (877 insns) -- BODIED 2026-09-23 (crash-parity FX-VMNET, G44-D2) in
        // BrnVehicleDriver.cpp. Signature per DWARF BrnVehicleDriver.cpp:247 and the X360 prologue:
        // r4 = lpVehicle, r5 = the transform BY REFERENCE, v1/v2 = the two velocities (by value,
        // `vmr128 v127,v1 ; vmr128 v126,v2`), r6 = lbSnap. Callers: VehicleManager::
        // UpdateNetworkCatchup @0x82619160 and PhysicalTrafficManager::UpdateNetworkTrafficVehicle
        // @0x8261CC8C (both pass the snap flag in r6; the traffic one `li r6, 0` @0x8261CC78).
        void StartCatchupInterpolation(VehiclePhysics* lpVehicle,
                                       const Matrix44Affine& lCatchupTransformGraphicsSpace,
                                       const Vector3 lCatchupLinearVelocity,
                                       const Vector3 lCatchupAngularVelocity,
                                       bool lbSnap);
        // DWARF BrnVehicleDriver.h:75, no .cpp entry (_compile BrnPhysicsUnity2 lists it): header-inline, and ARTIST
        // keeps no standalone copy; the same 28-store run appears inline at ProcessCreateEvents 0x82617404..0x82617490,
        // ProcessRemoveEvents 0x826163B0..0x82616444 and ProcessNetworkCarDisconnect 0x825C5464..0x825C54D0. It writes
        // 28 of BrnAIDriverControls' 30 scalars and skips exactly mbToggle (+0x3A) and meDriverType (+0x44), so it is
        // a semantic clear, not a memset. mfBoostMaxSpeedScale (+0x34) is the one non-zero float (1.0f, flt_82001C98);
        // the zeros are flt_82001CC0.
        void ClearControls()
        {
            mControls.miVehicleID         = -1;     // +0x00  (`li r10,-1 ; stw r10,0x40(r11)`)
            mControls.mfGas               = 0.0f;   // +0x04
            mControls.mfBrake             = 0.0f;   // +0x08
            mControls.mfHandBrake         = 0.0f;   // +0x0C
            mControls.mfSteering          = 0.0f;   // +0x10
            mControls.mfForwardSteering   = 0.0f;   // +0x14
            mControls.mfAftertouchLevel   = 0.0f;   // +0x20  (stored after +0x14 at 0x825C548C, ahead of +0x18)
            mControls.mfSpin              = 0.0f;   // +0x18
            mControls.mfRequestedGas      = 0.0f;   // +0x1C
            mControls.mfXSensor           = 0.0f;   // +0x24
            mControls.mfYSensor           = 0.0f;   // +0x28
            mControls.mfZSensor           = 0.0f;   // +0x2C
            mControls.mfGSensor           = 0.0f;   // +0x30
            mControls.mfBoostMaxSpeedScale = 1.0f;  // +0x34  (`stfs f13, 0x74(r11)` -- flt_82001C98)

            // The byte stores run in this order in ProcessNetworkCarDisconnect (0x825C5470..0x825C54B8): the horn
            // (+0x42) precedes the start-line / steering-wheel flags and the merge id (-1, +0x38) comes last.
            mControls.mbReset             = false;  // +0x39
            // +0x3A mbToggle: NOT WRITTEN by the console copies.
            mControls.mbBoost                    = false;  // +0x3B
            mControls.mbIsInvulnerableToVehicles = false;  // +0x3C
            mControls.mbIsInvulnerableToWorld    = false;  // +0x3D
            mControls.mbForceDrift               = false;  // +0x3E
            mControls.mbBoostBounce              = false;  // +0x3F
            mControls.mbHorn                     = false;  // +0x42
            mControls.mbIsOnStartLine            = false;  // +0x40
            mControls.mbIsSteeringWheel          = false;  // +0x41
            mControls.miVehicleIDToMerge  = -1;     // +0x38  (`stb r9, 0x78(r11)`, 0x825C54B8)
            // +0x44 meDriverType: NOT WRITTEN by the console copies.

            mControls.mfSpeedMatchSpeed      = 0.0f;   // +0x48
            mControls.mbDoSpeedMatch         = false;  // +0x4C
            mControls.mbForceComeOutOfDrift  = false;  // +0x4D
            mControls.mbSlamPlayer           = false;  // +0x4E
        }

        const BrnPlayerDriverControls* GetControls() const { return &mControls; }
        E_DRIVER_TYPE  GetDriverType() const               { return meDriverType; }
        bool           IsInvulnerableToVehicles() const    { return mControls.mbIsInvulnerableToVehicles; }
        bool           IsInvulnerableToWorld() const       { return mControls.mbIsInvulnerableToWorld; }
        void           SetInvulnerableToVehicles(bool lbOn){ mControls.mbIsInvulnerableToVehicles = lbOn; }
        void           SetInvulnerableToWorld(bool lbOn)   { mControls.mbIsInvulnerableToWorld = lbOn; }
        void           ClearSnappedThisFrame()             { mbSnappedThisFrame = false; }
        Matrix44Affine GetCatchupTargetTransform() const   { return mCatchupTargetTransform; }
        s8             GetNumInterpSteps() const           { return mi8NumOfInterpSteps; }
        bool           SnappedThisFrame() const            { return mbSnappedThisFrame; }

        // Members are public: VehicleManager's takedown chain reads mControls.mbBoost and the two
        // invulnerability flags directly (the X360 reaches them by absolute offset off the manager),
        // and the console's own accessor surface exposes them anyway.
        BrnAIDriverControls mControls;                 // +0x00   (80)
        Matrix44Affine      mCatchupTargetTransform;   // +0x50   (64)
        Matrix44Affine      mSlerpTransform;           // +0x90   (64)
        E_DRIVER_TYPE       meDriverType;              // +0xD0
        s8                  mi8NumOfInterpSteps;       // +0xD4
        bool                mbSnappedThisFrame;        // +0xD5
    };

    // The layout gate. Every number is an asm literal from VehicleDriver::Construct @0x825B83C8,
    // and the 224 is independently attested by VehicleManager::Construct's `addi r25, r25, 0xE0`.
    CGS_STATIC_ASSERT((sizeof(VehicleDriver) == 224),
                  "VehicleDriver is 224 bytes (VehicleManager::Construct `addi r25, r25, 0xE0`)");
    CGS_STATIC_ASSERT((offsetof(VehicleDriver, mControls) == 0x00),   "mControls @+0");
    CGS_STATIC_ASSERT((offsetof(VehicleDriver, mCatchupTargetTransform) == 0x50),
                  "mCatchupTargetTransform (Construct: stvx128 lanes off r3+0x50)");
    CGS_STATIC_ASSERT((offsetof(VehicleDriver, mSlerpTransform) == 0x90),
                  "mSlerpTransform (Construct: stvx128 lanes off r3+0x90)");
    CGS_STATIC_ASSERT((offsetof(VehicleDriver, meDriverType) == 0xD0),
                  "meDriverType (Construct: stw r28(4), 0xD0(r3))");
    CGS_STATIC_ASSERT((offsetof(VehicleDriver, mi8NumOfInterpSteps) == 0xD4),
                  "mi8NumOfInterpSteps (Construct: stb r11(0), 0xD4(r3))");
    CGS_STATIC_ASSERT((offsetof(VehicleDriver, mbSnappedThisFrame) == 0xD5),
                  "mbSnappedThisFrame (Construct: stb r11(0), 0xD5(r3))");
    // The three bytes the VehicleManager takedown chain reaches at in-record 59/60/61.
    CGS_STATIC_ASSERT((offsetof(VehicleDriver, mControls) + 0x3B == 59), "mControls.mbBoost is in-record 59");
    CGS_STATIC_ASSERT((offsetof(VehicleDriver, mControls) + 0x3C == 60), "mControls.mbIsInvulnerableToVehicles is in-record 60");
    CGS_STATIC_ASSERT((offsetof(VehicleDriver, mControls) + 0x3D == 61), "mControls.mbIsInvulnerableToWorld is in-record 61");
}
}
