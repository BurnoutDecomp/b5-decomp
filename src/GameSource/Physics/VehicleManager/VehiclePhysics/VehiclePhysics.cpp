// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. VehiclePhysics::UpdateAirRam 0x825FC8D8): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"  // the seat bring-up leg reads the RESIDENT spec (WheelSpecs, mMeshOffset)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"  // BrnPlayerDriverControls (C07 boost/speed-match)
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"  // KVF_HANDBRAKE_OFF_TIME_TO_ALLOW_DRIFT (CheckForEnteringDrift)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/B5PhysicsHandlingDebugComponent.h"  // DebugComponent::RecordDownForce (UpdateDownForce's tail)
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KVF_MPS_TO_MPH (SetCrashing)
#include "GameShared/GameClasses/Numeric/CgsRandom.h" // CgsNumeric::Random (the shared LCG ring)
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"   // CgsNumeric::NewtonRaphsonReciprocal (UpdateSuspensionSprings)
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"   // rw::math::vpl register layer (UpdateSuspensionSprings)
#include "GameShared/GameClasses/Core/CgsAssert.h"    // CGS_ASSERT (UpdateDownForce's attribsys guard)
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // CgsDev::PerfMonCpu::Start/StopMonitor (Update's stage brackets)
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"        // the car-asset wrapper (SetAttributes' key chase)
#include "GameSource/AttribSys/Generated/classes/physicsvehiclehandling.h" // the handling wrapper + its checked copy ctor
#include "GameSource/Physics/VehicleManager/BrnVehicleManagerPerfMonHandles.h" // the seven gs_iVPhys* monitor ids (hoisted, orchestrator wave)
#include "rw/math/vpu/vector3_operation.h"            // rw::math::vpu::{MagnitudeSquared, Normalize, Dot, operator*}
#include "rw/math/vpu/vector4_operation.h"            // VecFloat broadcast arithmetic used by UpdateInAirBehaviour
#include "rw/math/vpu/matrix44affine_operation.h"     // rw::math::vpu::{InverseOfMatrixWithOrthonormal3x3, operator*}
#include "rw/math/fpu/scalar_operation.h"            // rw::math::fpu::IsZero (SetWheelVelocities' per-axle power gates)
#include "SDKs/XboxMath/XMVectorACos.h"              // XboxMath::XMVectorACos (X360 0x821F0980), the drift angles
#include "SDKs/XboxMath/XMVectorSinCos.h"            // XboxMath::XMVectorSinCos (the steering angle's inlined SinCos)
#include "SDKs/XboxMath/XMVectorSin.h"               // ARTIST's editable wheelie-angle threshold

#include <vectorintrinsics.h>
#include <xboxmath.h>  // XMVectorPow (rw::math::vpu::Pow)
#include "GameShared/GameClasses/Numeric/CgsVPUConstantInitializers.h"   // CgsNumeric::GetVecFloat_90
#include <algorithm>  // std::min / std::max (the driving spine's vmaxfp/vminfp lowerings)
#include <cstring>    // std::memcpy (controls/engine state copies)
#include <cmath>      // speed magnitudes and scalar arithmetic
#include <cfloat>
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif


// BrnPhysics::Vehicle::VehiclePhysics -- the out-of-line ledger funcs owned by the Vehicle-physics
// group (class TU). The header-homed leaf methods (GetShowtimeDeformationScale,
// IsCounterSteeringAtLowSpeed) and the nested SlamEffect/ShuntEffect bodies live elsewhere; this
// .cpp is the home for the three scalar predicates plus the three VMX128 functions (the latter
// lowered to faithful scalar / canonical rw::math::vpu math) whose X360 addresses the ledger lists.

#define CGS_ARTIST_SURFACE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/VehiclePhysics.cpp"
#define CGS_ARTIST_FILE_WHEEL_H "..\\..\\..\\GameSource\\Physics/VehicleManager/VehiclePhysics/Wheel.h"

namespace BrnPhysics
{
namespace Vehicle
{
    namespace vpu = rw::math::vpu;

    namespace
    {
        // Native VMX operations preserve denormal, NaN and fused boundaries.
        f32 TakeoffMultiply(f32 a, f32 b)
        {
            const __vector4 va = {a,a,a,a}, vb = {b,b,b,b};
            return __vmulfp(va, vb).x;
        }
        f32 TakeoffSubtract(f32 a, f32 b)
        {
            const __vector4 va = {a,a,a,a}, vb = {b,b,b,b};
            return __vsubfp(va, vb).x;
        }
        f32 TakeoffMultiplyAdd(f32 a, f32 b, f32 c)
        {
            const __vector4 va = {a,a,a,a}, vb = {b,b,b,b}, vc = {c,c,c,c};
            return __vmaddfp(va, vb, vc).x;
        }
        bool TakeoffGreaterEqual(f32 a, f32 b)
        {
            const __vector4 va = {a,a,a,a}, vb = {b,b,b,b};
            return __vcmpgefp(va, vb).u[0] != 0;
        }
        bool TakeoffGreater(f32 a, f32 b)
        {
            const __vector4 va = {a,a,a,a}, vb = {b,b,b,b};
            return __vcmpgtfp(va, vb).u[0] != 0;
        }
        f32 TakeoffReciprocal(f32 value)
        {
            const __vector4 v = {value,value,value,value};
            const __vector4 one = {1.0f,1.0f,1.0f,1.0f};
            __vector4 estimate = __vrefp(v);
            for (s32 i = 0; i < 2; ++i)
            {
                const __vector4 residual = __vnmsubfp(estimate, v, one);
                estimate = __vmaddfp(estimate, residual, estimate);
            }
            return estimate.x;
        }
        Vector3 MakeVehicleVector3(f32 x, f32 y, f32 z, f32 w)
        {
            const Vector3 v(Vector4(x,y,z,w).mV); return v;
        }
        Vector3Plus MakeVehicleVector3Plus(f32 x, f32 y, f32 z, f32 w)
        {
            const Vector3Plus v(x,y,z,w); return v;
        }
        VecFloat MakeVehicleVecFloat(f32 x, f32 y, f32 z, f32 w)
        {
            const VecFloat v(Vector4(x,y,z,w).mV); return v;
        }
        // Scalar FPU expression compiles to fmadds at the slam sites.
        f32 VehicleScalarMadd(f32 a, f32 b, f32 c) { return a * b + c; }
    }


    // ---- DWARF VehiclePhysics.cpp:65..:6905: the file-scope Vector3 / VecFloat constants ---------------------------
    // ARTIST's physics unity initialises them at start-up in DWARF line order (initializers 0x82C5C2F8..0x82C5CC18), each from
    // the .rdata word cited; the float32_t constants of the same list need no initialiser and stay in the code. DWARF prints `extern` for
    // KVF_MAX_ANGULAR_VELOCITY only, so the non-const ones are `static`.
    const Vector3 kRearAxlePos(0.0f, 0.0f, -2.0f);        // :65  0x82001CC0, 0x82006D70 -> 0x82FB9D90
    const Vector3 kFrontAxlePos(0.0f, 0.0f, 2.0f);        // :66  0x82001CC0, 0x82001D9C -> 0x82FB8BA0
    const Vector3 K_WORLD_Y_AXIS = vpu::GetVector3_YAxis();   // :68  lvx128 0x82181510 -> 0x82FB9CE0
    const VecFloat KVF_LAST_HANDBRAKE_TIME_MAX(10000.0f); // :83  0x82005D9C -> 0x82FB9080
    const f32 KF_MINIMUM_SLAM_OR_RAM_FORCE = 0.1f;              // :86  0x8208FAD8
    const f32 KF_MINIMUM_SLAM_OR_RAM_FORCE_SQ = KF_MINIMUM_SLAM_OR_RAM_FORCE * KF_MINIMUM_SLAM_OR_RAM_FORCE;   // :88  0x82F2A430
    const f32 KF_WALL_CONTACT_TIME_SECONDS = 0.4f;              // :91  0x8208FADC
    const f32 KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_Z = -0.1f;   // :99  0x8208FAE4
    const f32 KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_VEL = 1.0f;  // :100 0x8208FAE8
    // DecFIGS VehiclePhysics.cpp:103; Breaker unk_82FB9EC0, initialised by the
    // unmarked thunk at 0x82C5C3C0 from flt_8200473C (0.4f).
    static VecFloat KF_SHOWTIME_GRIP_SCALE(0.4f);
    // DecFIGS VehiclePhysics.cpp:104; ARTIST unk_82FB8B10. The initializer
    // 0x82C5C3E8..0x82C5C40C splats flt_82004C68 (0.7f) into this vector.
    static VecFloat KF_SHOWTIME_PLAYER_ANGULAR_IMPULSE_SCALE(0.7f);
    // :105..:108 the showtime crash-mass window (0x8209D710..0x8209D71C): UpdateCrashing maps the input mass range onto the output range.
    static VecFloat KF_SHOWTIME_LOWEST_INPUT_MASS(721.0f);       // :105 0x8209D710 -> 0x82FB9270
    static VecFloat KF_SHOWTIME_HIGHEST_INPUT_MASS(3250.0f);     // :106 0x8209D714 -> 0x82FB9DC0
    static VecFloat KF_SHOWTIME_LOWEST_OUTPUT_MASS(1400.0f);     // :107 0x8209D718 -> 0x82FB9030
    static VecFloat KF_SHOWTIME_HIGHEST_OUTPUT_MASS(2100.0f);    // :108 0x8209D71C -> 0x82FB9EA0
    const Vector3 K_UP_VECTOR(0.0f, 1.0f, 0.0f);          // :126  0x82001CC0, 0x82001C98 -> 0x82FB9050 (initializer 0x82C5C4B0)
    const f32 KF_RESET_ON_TRACK_Y_OFFSET = 0.035f;        // :129  0x8208FB0C
    const f32 kfSuspensionImpulseRestitution = -0.7f;     // :132  0x8208FB10
    const f32 KF_SPEED_TO_ALLOW_LOCKING_WHEELS = 5.0f;    // :135  0x8208FB14
    const f32 KF_DEFAULT_SOLVE_PENETRATION_WEIGHT_FACTOR = 1.0f;   // :161  0x8208FB18
    const VecFloat KVF_60_HTZ(60.0f);                     // :170 0x82092BC4 -> 0x82FB8470
    const VecFloat KVF_TIME_TO_LOCK_HANDBRAKE_ON(0.275f); // :655 0x8209D720 -> 0x82FB8B00
    const VecFloat KF_MIN_TIME_SINCE_LAST_CONTACT(100.0f);   // :704 0x820049E0 -> 0x82FB9BE0
    const VecFloat KVF_COUNTER_STEER_DAMPENING_WITH_STEERING_WHEEL(0.05f);   // :838 0x820047C8 -> 0x82FB9370
    const VecFloat KVF_STANDING_STILL_VELOCITY_LIMIT(0.5f);  // :1168 0x82001DA0 -> 0x82FB8460
    // :1387 KVF_MAX_ANGULAR_VELOCITY: ARTIST's initializer 0x82C5C5B8 stores {6.5, 6.5, 6.5, 0} at 0x82FB9DA0; UpdateCrashing loads the
    // full vector and the Vehicle Manager menu registers its first three lanes. The tree names it gvMaxCrashAngularVelocity (VehiclePhysics.h:153).
    Vector3 gvMaxCrashAngularVelocity(6.5f, 6.5f, 6.5f);   // 0x82054378
    const VecFloat KF_SPEED_TO_APPLY_AUTO_BRAKING(5.0f);    // :1658 0x8200426C -> 0x82FB9240
    const VecFloat KF_AUTO_BRAKING_AMOUNT(0.2f);            // :1659 0x82004744 -> 0x82FB9280
    static VecFloat KF_BRAKE_STATIC_FRICTION(100.0f);              // :1837 0x820049E0 -> 0x82FB9E10
    static VecFloat KF_BRAKE_DYNAMIC_FRICTION(1000.0f);            // :1838 0x82009E10 -> 0x82FB9380
    static VecFloat KF_MIN_REAR_BRAKING_SPEED(60.0f);              // :1839 0x82092BC4 -> 0x82FB9E20
    static VecFloat KF_MIN_REAR_BRAKING_RANGE(10.0f);              // :1840 0x82004A20 -> 0x82FB83C0
    static VecFloat KF_MIN_REAR_BRAKE_FACTOR(0.0f);                // :1841 0x82001CC0 -> 0x82FB91A0
    static VecFloat KF_MAX_REAR_BRAKE_FACTOR(0.75f);               // :1842 0x82004018 -> 0x82FB9D00
    const VecFloat KVF_MAX_MASS_FOR_CRASH_FRICTION(3500.0f); // :1855 0x8205878C -> 0x82FB90C0
    const VecFloat KVF_BURNOUT_GAS_BRAKE_THRESHOLD(0.97f);  // :2129 0x82094B68 -> 0x82FB9010
    const VecFloat KVF_BURNOUT_MAX_SPEED_MPS_SQ(0.25f);     // :2130 0x8208F834 -> 0x82FB9250
    const VecFloat KVF_BURNOUT_REAR_FRONT_MIN_ANG_VEL_DIFF(1.0f);   // :2131 0x82001C98 -> 0x82FB9EB0
    const VecFloat KVF_BURNOUT_REAR_WHEEL_ANGULAR_VEL(70.0f);       // :2132 0x820051BC -> 0x82FB90E0
    const VecFloat KVF_BURNOUT_REAR_WHEEL_ANGULAR_VEL_MULTIPLIER(1.03f);   // :2133 0x8209D724 -> 0x82FB8DD0
    const VecFloat KVF_IN_AIR_MIN_SPEED_MPS(1.8f);          // :2285 0x82013A80 -> 0x82FB8390
    const VecFloat KF_DART_BEHAVIOUR_MAX_DOWN_COMPONENT(0.0f);   // :2422 0x82001CC0 -> 0x82FB9310
    const VecFloat KF_DART_BEHAVIOUR_TORQUE_FACTOR(1.0f);        // :2423 0x82001C98 -> 0x82FB8B60
    const VecFloat KF_DART_BEHAVIOUR_TORQUE_DAMP_FACTOR(10.0f);  // :2424 0x82004A20 -> 0x82FB9330
    const VecFloat KF_DART_BEHAVIOUR_DAMPING_TIME(0.1f);         // :2425 0x82004014 -> 0x82FB9230
    const VecFloat KF_DART_BEHAVIOUR_ROLL_THRESHOLD(0.25f);      // :2426 0x8208F834 -> 0x82FB9190
    const VecFloat KVF_DAMP_ROLL_VELOCITY(0.01f);                // :2428 0x82002138 -> 0x82FB91B0
    const VecFloat KVF_DAMP_ROLL_FLAT_VELOCITY(0.05f);           // :2429 0x820047C8 -> 0x82FB8FF0
    const VecFloat KF_CALCWEIGHTTRANSFER_ANGLECLAMP(80.0f);      // :3391 -> 0x82FB9D50
    const VecFloat KVF_TIME_FOR_HANDBRAKE_TO_EXIT_DRIFT(0.15f);  // :3778 0x82094574 -> 0x82FB8AC0
    const VecFloat KVF_MIN_DRIFT_SPEED_MPH(10.0f);               // :3779 0x82004A20 -> 0x82FB9ED0
    const VecFloat KVF_MAX_POWER_SLIDE_FACTOR(5.0f);             // :4272 0x8200426C -> 0x82FB9290
    static VecFloat kfChangeInMaxSteerAngleRad = vpu::DegToRad(0.5f);   // :4906 0x82001DA0 * 0x8208F5F4 -> 0x82FB9090
    const VecFloat KVF_MAX_DRIFT_STEER_ANGLE = vpu::DegToRad(45.0f);   // :5094 0x82009B80 * 0x8208F5F4 -> 0x82FB9020
    const VecFloat KVF_MAX_SPEED_WHEN_SHUNTED(180.0f);           // :5826 0x820025FC -> 0x82FB8B30
    const VecFloat KVF_MAX_SHUNT_LIFE(2.0f);                     // :5827 0x82001D9C -> 0x82FB90A0
    const VecFloat KF_MAX_SPEED_INCREASE_FOR_SPEED_MATCHING(50.0f);   // :6154 0x820138DC -> 0x82FB8A90
    const VecFloat KVF_ANGLE_TO_ZERO_WORLD_IMPULSES(0.8f);       // :6835 -> 0x82FB8820
    const VecFloat KVF_SPEED_FOR_NO_ANGULAR(2.0f);               // :6836 -> 0x82FB90D0
    const VecFloat KVF_SPEED_FOR_MAX_ANG_RECIP(0.5f);            // :6837 -> 0x82FB8AE0
    const VecFloat kvfCarImpulseRollDamping(1.0f);               // :6903 0x82001C98 -> 0x82FB8870
    const VecFloat kvfCarImpulseYawDamping(0.75f);               // :6904 0x82004018 -> 0x82FB9B70
    const VecFloat kvfCarImpulsePitchDamping(1.0f);              // :6905 0x82001C98 -> 0x82FB9120
    bool VehiclePhysics::msbInShowtime = false;
    // @0x825E6D50  BrnPhysics::Vehicle::VehiclePhysics::IsBeingSlamedOrShunted
    //   lfs f13,0x111C(r3) ; fcmpu f13, 0.0 ; bgt -> return 1     (slam in progress)
    //   addi r3,r3,0x1130 ; bl ShuntEffect::IsActive ; -> result  (otherwise: shunt active?)
    bool VehiclePhysics::IsBeingSlamedOrShunted() const
    {
        return mSlamEffect.IsActive() || mShuntEffect.IsActive();
    }

    // @0x82615290  BrnPhysics::Vehicle::VehiclePhysics::IsBeingSlamedOrShuntedByRaceCar
    //   lbz r11,0x13E0(r3) ; extsb r11 ; extsb a2 ; cmpw -> if (a2 != mi8LastAttackersRaceCarIndex) return 0
    //   bl IsBeingSlamedOrShunted ; -> return (that ? 1 : 0)
    //   i.e. true only when the slamming/shunting race car is the queried one AND a slam/shunt is live.
    bool VehiclePhysics::IsBeingSlamedOrShuntedByRaceCar(s8 li8RaceCarId) const
    {
        // One && expression: ARTIST materialises the bool (li 1 / li 0) after the call instead of tail-calling.
        return li8RaceCarId == mi8LastAttackersRaceCarIndex && IsBeingSlamedOrShunted();
    }

    // @0x825D0840  BrnPhysics::Vehicle::VehiclePhysics::GetDownForce
    //   The aerodynamic quadratic: F = lift * (0.5 * density * |mLinearVelocity|^2) * frontal area, in VecFloats.
    //   DWARF VehiclePhysics.cpp:2220..:2225 names the three lazily initialised function-local statics
    //   (KVF_FRONTAL_AREA 6.1, KVF_LIFT_COEFFICIENT 0.24, KVF_AIR_MASS_DENSITY 1.225) and the locals
    //   lvfSpeedMPSSq / lvfDynamicPressure; the calls are Dot, GetVecFloat_Half, VehicleBaseAttribs::GetDownForceLiftCo
    //   and operator*. (The two seed scalars were first recovered here as kAero_Rho / kAero_CdA; DWARF's order of the
    //   statics and ARTIST's init-mask bits give 6.1 to the frontal area and 1.225 to the air mass density.)
    VecFloat VehiclePhysics::GetDownForce()
    {
        // DWARF VehiclePhysics.cpp:2220..:2225. The three function-local static VecFloats are the lazily initialised
        // constants behind ARTIST's init mask at 0x82FBA0D0 (bits 0/1/2 in declaration order, 0x825D0848 / 0x825D0888 /
        // 0x825D08C0); each lands in its own 16-byte slot, highest address first.
        static VecFloat KVF_FRONTAL_AREA(6.1f);              // :2220  0x82FBA0C0 <- 0x820948D4 (0x40C33333)
        static VecFloat KVF_LIFT_COEFFICIENT(0.24f);         // :2221  0x82FBA0B0 <- 0x8200D57C (0x3E75C28F); stored, never read
        static VecFloat KVF_AIR_MASS_DENSITY(1.225f);        // :2222  0x82FBA0A0 <- 0x820948D0 (0x3F9CCCCD)

        // ARTIST: vmsum3fp128 of mLinearVelocity (+0x50) with itself, (0.5 * density) * that, then the attribute lane .w
        // (GetDownForceLiftCo, +0x720 -> +0xB0) times it, then the frontal area (0x825D0910..0x825D0930).
        const VecFloat lvfSpeedMPSSq = vpu::Dot(mLinearVelocity, mLinearVelocity);
        const VecFloat lvfDynamicPressure = vpu::GetVecFloat_Half() * KVF_AIR_MASS_DENSITY * lvfSpeedMPSSq;
        return mpAttribs->mBaseAttribs.GetDownForceLiftCo() * lvfDynamicPressure * KVF_FRONTAL_AREA;
    }

    // ---------------------------------------------------------------------------------------
    // Surface-response group: GetSurfaceGrip / GetSurfaceRoughness / GetSurfaceLinearDrag
    //   @0x825D51B8 / @0x825D5328 / @0x825D50A8. Each derives a 6-bit surface id from a
    //   RoadContact CollisionTag and looks up a global per-surface property table, blended with a
    //   lane of mpAttribs->mBaseAttribs.mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor.
    //   The per-surface grip/roughness/linear-drag tables are populated by
    //   VehicleManager::ReadSurfaceProperties @0x825C7BB8 from the generated surface attributes.
    //   The debug "properties loaded" and surface-id-bound asserts are retained below.
    // ---------------------------------------------------------------------------------------

    // @0x825D51B8  GetSurfaceGrip: result = 1 - (1 - gripTable[id]) * blend  (a lerp toward 1.0).
    VecFloat VehiclePhysics::GetSurfaceGrip(EVehicleDrivenWheel leWheel) const
    {
        CGS_ASSERT_STREAM_AT(gbReadSurfaceProperties,
            "Trying to read surface grip before properties have been loaded", CGS_ARTIST_SURFACE_FILE, 7304);
        // DWARF VehiclePhysics.cpp:7303..:7316 locals: luSurfaceId (u32), lvfSurfaceGrip, lfGrip, lvfOne
        // (VecFloat); calls GetVecFloat_One, Get{Front,Rear}SurfaceGripFactor, operator- / operator*.
        const u32 luSurfaceId = GetWheel(leWheel).GetSurfaceId();
        CGS_ASSERT_AT(static_cast<s32>(luSurfaceId) < KI_NUM_USED_SURFACES,
                   "static_cast<int32_t>( luSurfaceId ) < KI_NUM_USED_SURFACES", CGS_ARTIST_SURFACE_FILE, 7312);
        const VecFloat lvfSurfaceGrip = KAVF_SURFACE_GRIP[luSurfaceId];
        const VecFloat lvfOne = rw::math::vpu::GetVecFloat_One();

        // ARTIST tests the wheel against 0 and 1 (0x825D52AC / 0x825D52BC): the two front wheels take lane X
        // of the attribute vector, the rear wheels lane Y.
        VecFloat lfGrip;
        if (leWheel == eFrontLeftWheel || leWheel == eFrontRightWheel)
            lfGrip = lvfOne - (lvfOne - lvfSurfaceGrip) * mpAttribs->mBaseAttribs.GetFrontSurfaceGripFactor();
        else
            lfGrip = lvfOne - (lvfOne - lvfSurfaceGrip) * mpAttribs->mBaseAttribs.GetRearSurfaceGripFactor();
        if (msbInShowtime)
            return lfGrip * KF_SHOWTIME_GRIP_SCALE;
        return lfGrip;
    }

    // @0x825D5328  GetSurfaceRoughness = roughTable[id] * globalRoughScale * blend.z.
    VecFloat VehiclePhysics::GetSurfaceRoughness(EVehicleDrivenWheel leWheel) const
    {
        CGS_ASSERT_STREAM_AT(gbReadSurfaceProperties,
            "Trying to read surface roughness before properties have been loaded", CGS_ARTIST_SURFACE_FILE, 7355);
        const s32 liSurfaceId = GetWheel(leWheel).GetSurfaceId();
        CGS_ASSERT_AT(liSurfaceId < KI_NUM_USED_SURFACES,
            "static_cast<int32_t>( luSurfaceId ) < KI_NUM_USED_SURFACES", CGS_ARTIST_SURFACE_FILE, 7360);
        return (KVF_MAX_ROUGHNESS * KAVF_SURFACE_ROUGHNESS[liSurfaceId]) * mpAttribs->mBaseAttribs.GetSurfaceRoughnessFactor();
    }

    // @0x825D50A8  GetSurfaceLinearDrag = dragTable[id] * blend.w  (single representative contact).
    VecFloat VehiclePhysics::GetSurfaceLinearDrag() const
    {
        CGS_ASSERT_STREAM_AT(gbReadSurfaceProperties,
            "Trying to read surface linear drag before properties have been loaded", CGS_ARTIST_SURFACE_FILE, 7279);
        // DWARF VehiclePhysics.cpp:7279 `uint32_t luSurfaceId`; the id is the surface field of the
        // above-ground test's collision tag (+0x596 is the BE-low halfword of that tag).
        const u32 luSurfaceId = mAboveGroundTestResult.mCollisionTag.GetSurfaceId();
        CGS_ASSERT_AT(static_cast<s32>(luSurfaceId) < KI_NUM_USED_SURFACES,
                   "static_cast<int32_t>( luSurfaceId ) < KI_NUM_USED_SURFACES", CGS_ARTIST_SURFACE_FILE, 7284);
        // DWARF call list: GetSurfaceLinearDragFactor, operator*(VecFloat, VecFloat).
        return KAVF_SURFACE_LINEAR_DRAG[luSurfaceId] * mpAttribs->mBaseAttribs.GetSurfaceLinearDragFactor();
    }

    // =======================================================================================
    // Surface-grip/drag/friction group (C05): UpdateRoadNoise + the two tyre-friction solvers.
    // =======================================================================================

    // @0x825F6980  VehiclePhysics::UpdateRoadNoise (DWARF VehiclePhysics.cpp:2705)
    //   Shakes each wheel's road contact along the road normal: a part shared by the four wheels and a part of its own, scaled
    //   by the speed and by the surface.
    void VehiclePhysics::UpdateRoadNoise(const VecFloat lfTimeStep, CgsNumeric::Random& lRandom)
    {
        const f32 lfWheelDiff = 0.5f;
        const f32 lfLCGWheelLimitedRandom = lRandom.RandomFloat() * lfWheelDiff;

        for (u32 luLoop = 0; luLoop < eNumDrivenWheels; ++luLoop)
        {
            if (maWheels[luLoop].IsOnGround())
            {
                f32 lfRandom = lRandom.RandomFloat() * lfWheelDiff + lfLCGWheelLimitedRandom;

                lfRandom *= GetSurfaceRoughness(static_cast<EVehicleDrivenWheel>(luLoop)) * vpu::Min(mfSpeedMPH / mpAttribs->mBaseAttribs.GetMaxSpeed(), vpu::GetVecFloat_One());

                maWheels[luLoop].SetRoadContactPosition(maWheels[luLoop].GetRoadContact().mPosition + maWheels[luLoop].GetRoadContact().mNormal * lfRandom);
            }
        }
    }

    // ===========================================================================================
    //  @0x825FB458  BrnPhysics::Vehicle::VehiclePhysics::HandleWheelPairFriction  (1141 instrs)
    // ===========================================================================================
    // THE TYRE FORCES -- the function that turns wheel rotation into force against the road.
    // Deferred for twenty-two waves as "FIDELITY: BLOCKED", on two stated grounds: (1) the X360
    // export is a DEGENERATE VMX128 routine ("local variable allocation has failed", args render as
    // a1..a19, the vector registers are invisible in the pseudocode), and (2) VMX lane order is not
    // SSE lane order, so the BPR twin's shuffles could not be transcribed. Both grounds are now
    // DISCHARGED, from the image:
    //
    //   * The pseudocode is degenerate; the ASSEMBLY is not. All 1141 instructions were read.
    //   * The BPR twin `RoadVehiclePhysics::UpdateWheels @0xBA1420 -> sub_B9BD60` matches this
    //     function STEP FOR STEP -- every rsqrt+Newton, every cross product, the friction cone, the
    //     grip-curve evaluation, the write-back, the r x F torque. It is used ONLY as an algorithm
    //     oracle and a second witness: BPR is the diverged sibling RoadVehiclePhysics and NOT ONE
    //     of its offsets is used here. Every offset below is read out of THIS function's own X360
    //     asm and named against the committed DWARF members.
    //   * The lane question is answered, not assumed, and then made moot. Answered: stage 1 packs
    //     the pair with `vmrghw <A>,<B>` (lane0 = wheel A, lane1 = wheel B) everywhere; stage 2
    //     re-packs to {A-long, A-lat, B-long, B-lat} for the four grip-curve evaluations (the
    //     `vrlimi128 ..,3,2` / `..,0xC,2` pair on the two curves' vmrghw/vmrglw, and the slip
    //     vector `vmrghw v6, longSlip, -latSpeed` matches that packing exactly); stage 3 un-packs
    //     with `vpermwi128 ..,0x27` = {longA,longB} and `..,0x72` = {latA,latB}; the write-back
    //     splats lane 0 for A and lane 1 for B. BPR's `_mm_shuffle_epi32(v85,216)` and `(v85,141)`
    //     are the SAME two permutations, an independent witness on the one thing that mattered.
    //     Made moot: both lanes run the IDENTICAL computation on per-wheel data with no cross-lane
    //     term, so this is written per wheel and the lane order stops being load-bearing. Nothing
    //     here is a transcribed shuffle.
    //
    // ARGUMENT REGISTERS (settled by semantics, not by convention): the vector arguments start at
    // v1, not v2. `vspltw v7,v1,0 / v6,v1,1 / v5,v1,2` pulls x/y/z out of v1 for the cross product,
    // so v1 is the Vector3 roll direction; and the two adhesive-limit multiplies are
    // `vmulfp128 v0,v0(A.adhesiveLimit),v126` and `vmulfp128 v13,v13(B.adhesiveLimit),v125`, so
    // v126 <- v4 is lvfSurfaceGripA and v125 <- v5 is lvfSurfaceGripB, in DWARF order. That fixes
    // v2 = lvfDownForce and v3 = lvfTimeStep, and it agrees with UpdateWheels' own note that
    // HandleWheelFrictionCrashing takes dt in v1. r4/r5 = the wheel indices, r6 =
    // lbMostWheelsHaveTraction, r7 = lbUnusedFalse.
    //
    // OFFSETS (this function's asm; `mulli r11,r25,0xE0` + `addi r31,r27,0x130` = maWheels @+0x130,
    // stride 0xE0): wheel +0x00 RoadContact.mPosition, +0x10 .mNormal, +0x2A .mbIsCloseToGround,
    // +0x30 mIntegrationVariables, +0x40 mSlipVariables, +0x50 mForceVariables, +0x60
    // mSuspensionAndInertiaVariables, +0x70 mSpeedAndMassOnWheelVariables, +0x90
    // mStreamedPositionPlusTwistAmount, +0xB0 mWheelLongDirection, +0xC0 mWheelLatDirection,
    // +0xD0 mpTireAttribs, +0xD5 mbBrokenAdhesiveLimit, +0xD6 mbHasTraction, +0xD7 mu8State.
    // this+0x710 mbCrashing, this+0x720 mpAttribs, this+0x1352 mu8DriftState, this+0xFD0
    // mvfWheelFrictionLinearMultiplier, this+0x10 mTransform (rows +0x10/+0x20/+0x30, pos +0x40),
    // this+0x50 mLinearVelocity, this+0x60 mAngularVelocity, attribs+0x270
    // mBodyRollAttribs.mvWheelLongForceHeightOffset_WheelLatForceHeightOffset.
    //
    // TWO CORRECTIONS to the skeleton this replaces, both from the asm:
    //   * the linear residual accumulates into **mTotalLinearForce (this+0xF0)**, not "+0x240";
    //   * the drift/normal grip-curve selector at this+0x1352 is **mu8DriftState**, a member this
    //     tree already owned (BPR reads the same flag at its own `*(a1+4768)`).
    //
    // CONSTANTS -- every one that enters a FORCE is homed, and none is guessed:
    //   * unk_82FB9160 = KF_GRAVITY 9.81000042 (BrnVehicleConstants.h; the .bss splat of
    //     flt_8208F83C, image-read by an earlier wave, and the SAME slot UpdateSuspensionSprings
    //     uses for the spring stiffness -- so the load term here is literally m*g*cos(slope)).
    //   * unk_8327F240 = the shared {FALSE, TRUE} vsel mask pair (Wheel.cpp) -- a boolean select,
    //     no value needed. unk_82FB8100 / unk_82FB80D0 are the lane-0 / lane-1 clear masks, and
    //     unk_82CDA3F0 / unk_82CDADC0 are the "gather lane 0 / lane 1" permute controls: all four
    //     are pure data routing that disappears in the per-wheel form.
    //   * unk_82FBA1E0 <- flt_82013A78 (0.85, already homed) is INITIALISED here behind
    //     `dword_82FBA1F0` bit 0 and then never read by this function -- the old skeleton's
    //     "~0.85 linear-force cap" is a lazy cache for some OTHER consumer, and applying it here
    //     would have been a fabricated clamp. Not emitted.
    // * THE ONE GATE: unk_82FB9BF0 / unk_82FB9150 / unk_82FB83F0 are .bss slots referenced by
    //     NO other function in the 30,084-entry X360 export set, so their static-init writers are
    //     not recoverable here. They feed EXACTLY ONE store -- mSlipVariables.z, which
    //     UpdateRaceCarState copies to WheelLite::mfSkidFactor. That is a REPORTED value (skid FX
    //     and audio), not a force: no torque, no linear force and no wheel speed depends on it.
    //     The shape is known and written out below; the lane is left untouched rather than emitted
    //     with three unknown numbers. This is the only thing in this function that is gated.
    //
    // THE MODEL, per wheel (all of it verified twice -- X360 asm and the BPR twin):
    //   1. contact frame: n = normalize(RoadContact.mNormal);
    //      lat = normalize(n x rollDirection); lng = normalize(lat x n).   (Gram-Schmidt)
    //   2. contact velocity: v = mLinearVelocity + mAngularVelocity x (contactPos - mTransform.Pos()),
    //      recomputed here rather than read from mBodyPointVelocity.
    //   3. slip: wheelSurfaceSpeed = omega * radius;
    //      longSlip = (wheelSurfaceSpeed - dot(v,lng)) / max(|dot(v,lng)|, 1).
    //   4. load: N = max(massOnWheel * g * mNormal.y, 0).
    //   5. grip: longCoef = LongGripCurve(longSlip); latCoef = LatGripCurve(-latSpeed), the lat
    //      curve being mDriftLatGripCurve while mu8DriftState != 0.
    //   6. forces: longForce = longCoef * N * |longSpeed - wheelSurfaceSpeed|;
    //              latForce  = latCoef  * N * |latSpeed|.
    //   7. friction cone: cap = min(frictionCo * (N + downForce), adhesiveLimit * surfaceGrip),
    //      frictionCo being the tyre's DYNAMIC coefficient once mbBrokenAdhesiveLimit is latched
    //      and its STATIC one before that. If longForce^2 + latForce^2 exceeds cap^2, rebuild the
    //      force as lng*longForce + lat*latForce*(1-longForceBias), renormalise it, scale it by the
    //      DYNAMIC cap, and re-project onto lng and lat. mbBrokenAdhesiveLimit records that.
    //   8. a wheel only gets force when (crashing ? mbHasTraction : lbMostWheelsHaveTraction &&
    //      mbIsCloseToGround && mNormal.y > 0.5); otherwise every solved quantity is zeroed.
    //   9. wheel spin reaction: Wheel::ApplyFrictionReaction(-longForce*radius, longSpeed, dt).
    //  10. body reaction: each of the two force components is applied at the wheel's streamed
    //      x/z with the attrib height offset for y, as r x F into AddWorldSpaceTorque, and
    //      accumulated into mTotalLinearForce scaled by mvfWheelFrictionLinearMultiplier.
    //
    // AT REST this produces EXACTLY ZERO: v = 0 and omega = 0 give longSlip = 0 and latSpeed = 0,
    // both grip curves return 0 at zero slip, so both forces are 0, the cone is not exceeded, the
    // wheel torque is 0 and both AddWorldSpaceTorque/mTotalLinearForce contributions are 0. That is
    // a property of the model, not a special case -- and it is the test this wave was held for.
    // MEASURED: the settled body position is BIT-IDENTICAL with and without this function
    // (2986.941406 / -3.207705 / -2011.413696, vel 0/0/0, over a 275 s boot). Nothing drifts.
    //
    // ⛔ THE PARAGRAPH THAT USED TO SIT HERE IS RETIRED, AND ITS DELETE-WHEN IS DISCHARGED.
    // It said, in bold, "**NOTHING IN THIS TREE WRITES** maWheels[i].mSpeedAndMassOnWheelVariables.z
    // ... so today N == 0, and therefore longForce == latForce == 0 for every wheel on every frame".
    // That was true when it was written and it is FALSE NOW: the writer landed in
    // CalculateWeightTransfer @0x825F9DD0 (this file, `maWheels[liWheel].mSpeedAndMassOnWheelVariables.z
    // = lfMass * lfScaler + KF_RECIP_GRAVITY * lafCornerTransfer[liWheel]`, gated on
    // RoadContact.mbIsOnGround) -- exactly the `vrlimi128 mask 2` store the note predicted, found by
    // scanning the exports' ASSEMBLY for the +0xED0 mvSpringMassScalers read instead of for the
    // (inlined, unexported) SetMassOnWheel name. The old text's own DELETE-WHEN line named that
    // condition; nobody came back to delete it.
    // ⚠️ IT IS NOT A HARMLESS LEFTOVER. A stale banner that says the tyre model produces no force is
    // a diagnosis handed to every later reader: the steering wave of 2026-09-02 read it mid-
    // investigation and was one step from reporting "steering does nothing because the tyres carry no
    // load" -- while the same build was measuring a clean 0 -> 0.90 rad/s yaw ramp at 60 mph under
    // full lock with all four wheels loaded. [[diagnostics-that-lie]] / "a file's own comment can be
    // the regression": the comment WAS the regression, and the code was right.
    // ⭐ WHAT IS WORTH KEEPING FROM IT, because it is still the fastest way to falsify a "the tyre
    // model is broken" claim: the load term is that lane, N = max(massOnWheel * g * mNormal.y, 0),
    // and both grip curves return 0 at zero slip. If a wave sees zero tyre force, print
    // massOnWheel FIRST -- a zero there is a LOAD failure (weight transfer / on-ground gate), not a
    // model failure, and the two need completely different fixes.
    void VehiclePhysics::HandleWheelPairFriction(EVehicleDrivenWheel leWheelA,
                                                 EVehicleDrivenWheel leWheelB,
                                                 Vector3 lvRollDirection,
                                                 VecFloat lvfDownForce,
                                                 VecFloat lvfTimeStep,
                                                 VecFloat lvfSurfaceGripA,
                                                 VecFloat lvfSurfaceGripB,
                                                 bool lbMostWheelsHaveTraction,
                                                 bool lbUnusedFalse)
    {
        static const f32 KF_SLIP_DENOM_FLOOR  = 1.0f;   // vmaxfp against vcfsx(1,0) == 1.0
        static const f32 KF_TRACTION_NORMAL_Y = 0.5f;   // flt_82001DA0

        const EVehicleDrivenWheel laeWheel[2] = { leWheelA, leWheelB };
        const f32 lafSurfaceGrip[2] = { lvfSurfaceGripA.mV.x, lvfSurfaceGripB.mV.x };

        // One console SIMD lane's worth of solved state (lane0 = wheel A, lane1 = wheel B).
        struct WheelSolve
        {
            Vector3 mvLongDir;              // the normalised longitudinal direction
            Vector3 mvLatDir;               // the normalised lateral direction
            f32     mfLongSpeed;            // dot(contactVelocity, longDir)
            f32     mfLatSpeed;             // dot(contactVelocity, latDir)
            f32     mfLongSlip;             // (wheelSurfaceSpeed - longSpeed) / max(|longSpeed|,1)
            f32     mfWheelSurfaceSpeed;    // omega * radius
            f32     mfLongForce;            // pre-cone
            f32     mfLatForce;             // pre-cone
            f32     mfLongFinal;            // post-cone
            f32     mfLatFinal;             // post-cone
            f32     mfWheelTorque;          // -longFinal * radius
            f32     mfSlipDenom;            // max(|longSpeed|, 1) -- NOT zeroed by the enable gate
            bool    mbConeExceeded;
            bool    mbEnabled;
        };
        // ⛔ D7 (drift-symmetry wave 2026-09-02, raw words 0x825FBF4C..0x825FBFBC wheel A /
        // 0x825FC070..0x825FC0E8 wheel B): the console writes a THIRD slip lane the old body never
        // wrote -- mSlipVariables.z, the skid factor BrnVehicleOutputInterface copies into
        // WheelLite::mfSkidFactor (the VFX/audio skid input):
        //   z = min(1, (|latSpeed| * K_LAT + |longSlip * K_SLIP|) * min(1, denom * (1/K_DENOM)))
        // with K_DENOM = unk_82FB9BF0 (0.5, flt_82001DA0), K_SLIP = unk_82FB83F0 (0.9,
        // flt_82005450), K_LAT = unk_82FB9150 (1/15, flt_8200D4E0). The lat speed and the slip are
        // the ENABLE-GATED lanes (v29/v21 after the mask-8 / mask-4 zeroing), the denominator is
        // the ungated v22; both reciprocals are vrefp + two Newton steps.
        WheelSolve laSolve[2];

        // ---- phase 1: solve both wheels (the console's 2-wide SIMD body) --------------------
        for (s32 li = 0; li < 2; ++li)
        {
            Wheel& lrWheel = maWheels[laeWheel[li]];
            WheelSolve& lrOut = laSolve[li];

            // `lwz r11,0xD0(r31) ; cmplwi ; bne` -> the console's dev assert, Wheel.h:549.
            CGS_ASSERT(lrWheel.mpTireAttribs != NULL, "mpTireAttribs != NULL");
            if (lrWheel.mpTireAttribs == NULL)
            {
                // The console asserts and then dereferences anyway; a null deref here is an AV, so
                // the wheel is skipped instead. Unreachable once Wheel::Prepare has run.
                lrOut = WheelSolve();
                lrOut.mvLongDir = lrWheel.mWheelLongDirection;
                lrOut.mvLatDir  = lrWheel.mWheelLatDirection;
                continue;
            }
            const Wheel::TireAttribs& lrTire = *lrWheel.mpTireAttribs;

            // 1. the contact frame. `vrsqrtefp` + one Newton step on each of the three magnitudes.
            const Vector3 lvNormal = lrWheel.GetRoadContact().mNormal;
            const Vector3 lvN      = vpu::Normalize(lvNormal);
            const Vector3 lvLat    = vpu::Normalize(vpu::Cross(lvN, lvRollDirection));
            const Vector3 lvLong   = vpu::Normalize(vpu::Cross(lvLat, lvN));

            // 2. the contact-point velocity (`vpermwi128 0x63` cross-product idiom against
            //    mAngularVelocity, added to mLinearVelocity).
            const Vector3& lvBodyPos = mTransform.Pos();
            const Vector3  lvContact = lrWheel.GetRoadContact().mPosition;
            const Vector3  lvR(Vector4( lvContact.mV.x - lvBodyPos.mV.x,
                                lvContact.mV.y - lvBodyPos.mV.y,
                                lvContact.mV.z - lvBodyPos.mV.z, 0.0f ).mV);
            const Vector3  lvOmegaXR = vpu::Cross(mAngularVelocity, lvR);
            const Vector3  lvVel(Vector4( mLinearVelocity.mV.x + lvOmegaXR.mV.x,
                                  mLinearVelocity.mV.y + lvOmegaXR.mV.y,
                                  mLinearVelocity.mV.z + lvOmegaXR.mV.z, 0.0f ).mV);

            const f32 lfLongSpeed = vpu::Dot(lvVel, lvLong);
            const f32 lfLatSpeed  = vpu::Dot(lvVel, lvLat);

            // 3. slip. `vmulfp128 v23,v30(omega),v20(radius)` then the clamped reciprocal.
            const f32 lfRadius   = lrWheel.mSlipVariables.mV.w;
            const f32 lfSurfSpd  = lrWheel.mIntegrationVariables.mV.x * lfRadius;
            f32 lfDenom = std::fabs(lfLongSpeed);
            if (lfDenom < KF_SLIP_DENOM_FLOOR) lfDenom = KF_SLIP_DENOM_FLOOR;
            const f32 lfLongSlip = (lfSurfSpd - lfLongSpeed) / lfDenom;

            // 4. the normal load: massOnWheel * g * n.y, floored at 0 (`vmaxfp v28,v5,0`). The
            //    RAW normal .y is used here, not the normalised one -- as the asm does.
            f32 lfLoad = lrWheel.mSpeedAndMassOnWheelVariables.mV.z * KF_GRAVITY * lvNormal.mV.y;
            if (lfLoad < 0.0f) lfLoad = 0.0f;

            // 5. the grip curves. mu8DriftState != 0 swaps in the dedicated drift lateral curve
            //    (`lbz r8,0x1352(r26)` selecting tireAttribs+0x20 over +0x10).
            const Wheel::TireGripCurve& lrLatCurve =
                (mu8DriftState != 0) ? lrTire.mDriftLatGripCurve : lrTire.mLatGripCurve;
            const f32 lfLongCoef = lrTire.mLongGripCurve.GetCoefficient(
                                       MakeVehicleVecFloat( lfLongSlip, lfLongSlip, lfLongSlip, lfLongSlip )).mV.x;
            const f32 lfLatCoef  = lrLatCurve.GetCoefficient(
                                       MakeVehicleVecFloat( -lfLatSpeed, -lfLatSpeed, -lfLatSpeed, -lfLatSpeed )).mV.x;

            // 6. the raw forces.
            const f32 lfLongForce = lfLongCoef * lfLoad * std::fabs(lfLongSpeed - lfSurfSpd);
            const f32 lfLatForce  = lfLatCoef  * lfLoad * std::fabs(lfLatSpeed);

            // 7. the friction cone. maPackedVariables = {static, dynamic, adhesiveLimit, longBias}.
            const f32 lfAdhesiveCap = lrTire.maPackedVariables.mV.z * lafSurfaceGrip[li];
            const f32 lfNormalPlusDF = lfLoad + lvfDownForce.mV.x;
            // `vsel v15,v15(static),v25(dynamic),v26` -- once the limit has been broken the tyre
            // stays on its DYNAMIC coefficient until the flag clears (the standard stiction latch).
            const f32 lfSelectedCo = lrWheel.mbBrokenAdhesiveLimit ? lrTire.maPackedVariables.mV.y
                                                                   : lrTire.maPackedVariables.mV.x;
            f32 lfConeCap = lfSelectedCo * lfNormalPlusDF;
            if (lfConeCap > lfAdhesiveCap) lfConeCap = lfAdhesiveCap;
            f32 lfScaleCap = lrTire.maPackedVariables.mV.y * lfNormalPlusDF;
            if (lfScaleCap > lfAdhesiveCap) lfScaleCap = lfAdhesiveCap;

            // `vcmpgtfp v28, latF^2+longF^2, cap^2` OR'd with the lbUnusedFalse mask (the caller
            // passes false at every site, so the OR is inert -- modelled because the asm has it).
            bool lbCone = (lfLongForce * lfLongForce + lfLatForce * lfLatForce)
                              > (lfConeCap * lfConeCap);
            if (lbUnusedFalse) lbCone = true;

            f32 lfLongFinal = lfLongForce;
            f32 lfLatFinal  = lfLatForce;
            if (lbCone)
            {
                // rebuild, renormalise (rsqrt + Newton), rescale to the dynamic cap, re-project.
                const f32 lfBiasedLat = lfLatForce * (1.0f - lrTire.maPackedVariables.mV.w);
                const Vector3 lvF(Vector4( lvLong.mV.x * lfLongForce + lvLat.mV.x * lfBiasedLat,
                                   lvLong.mV.y * lfLongForce + lvLat.mV.y * lfBiasedLat,
                                   lvLong.mV.z * lfLongForce + lvLat.mV.z * lfBiasedLat, 0.0f ).mV);
                const Vector3 lvFhat = vpu::Normalize(lvF);
                const Vector3 lvCapped(Vector4( lvFhat.mV.x * lfScaleCap,
                                        lvFhat.mV.y * lfScaleCap,
                                        lvFhat.mV.z * lfScaleCap, 0.0f ).mV);
                lfLongFinal = vpu::Dot(lvCapped, lvLong);
                lfLatFinal  = vpu::Dot(lvCapped, lvLat);
            }

            // 8. the per-wheel enable. `lbz r7,0x710(r26)` selects between the crash test and the
            //    grounded test; the grounded test re-reads the contact normal's .y vs 0.5, which is
            //    exactly the mbHasTraction rule SetRoadContact applies (BPR agrees, `>0.5`).
            const bool lbEnabled =
                mbCrashing ? lrWheel.mbHasTraction
                           : (lbMostWheelsHaveTraction
                              && lrWheel.GetRoadContact().mbIsCloseToGround
                              && lrWheel.GetRoadContact().mNormal.mV.y > KF_TRACTION_NORMAL_Y);

            lrOut.mvLongDir           = lvLong;
            lrOut.mvLatDir            = lvLat;
            lrOut.mfWheelSurfaceSpeed = lfSurfSpd;
            lrOut.mfSlipDenom         = lfDenom;      // D7: the ungated v22 lane
            lrOut.mbEnabled           = lbEnabled;

            // A disabled lane is zeroed by `vrlimi128 vX, 0, 8|4, 0` on EVERY solved register, and
            // the cone mask is ANDed with the matching lane-clear constant. The directions and the
            // wheel-surface speed are NOT in that list, so they are written as computed.
            if (lbEnabled)
            {
                lrOut.mfLongSpeed    = lfLongSpeed;
                lrOut.mfLatSpeed     = lfLatSpeed;
                lrOut.mfLongSlip     = lfLongSlip;
                lrOut.mfLongForce    = lfLongForce;
                lrOut.mfLatForce     = lfLatForce;
                lrOut.mfLongFinal    = lfLongFinal;
                lrOut.mfLatFinal     = lfLatFinal;
                lrOut.mfWheelTorque  = -lfLongFinal * lfRadius;   // `vxor` sign flip * radius
                lrOut.mbConeExceeded = lbCone;
            }
            else
            {
                lrOut.mfLongSpeed    = 0.0f;
                lrOut.mfLatSpeed     = 0.0f;
                lrOut.mfLongSlip     = 0.0f;
                lrOut.mfLongForce    = 0.0f;
                lrOut.mfLatForce     = 0.0f;
                lrOut.mfLongFinal    = 0.0f;
                lrOut.mfLatFinal     = 0.0f;
                lrOut.mfWheelTorque  = 0.0f;
                lrOut.mbConeExceeded = false;
            }
        }

        // ---- phase 2: write both wheels back (console order: A's block, then B's) ------------
        for (s32 li = 0; li < 2; ++li)
        {
            Wheel& lrWheel = maWheels[laeWheel[li]];
            const WheelSolve& lrIn = laSolve[li];

            // `vcmpeqfp. splat(coneMask.lane) , 0 ; mfocrf ; not ; extrwi ; stb 0x205(wheel)`
            lrWheel.mbBrokenAdhesiveLimit = lrIn.mbConeExceeded;

            // the wheel-spin reaction (inlined for wheel A at 0x825FBE6C, a real `bl` for wheel B).
            lrWheel.ApplyFrictionReaction(
                MakeVehicleVecFloat( lrIn.mfWheelTorque, lrIn.mfWheelTorque, lrIn.mfWheelTorque, lrIn.mfWheelTorque ),
                MakeVehicleVecFloat( lrIn.mfLongSpeed,   lrIn.mfLongSpeed,   lrIn.mfLongSpeed,   lrIn.mfLongSpeed ),
                lvfTimeStep);

            // mForceVariables = {longPreCone, latPreCone, longFinal, latFinal}
            //   (+0x50: vrlimi mask 2 -> .z, mask 1 -> .w, mask 8 -> .x, mask 4 -> .y)
            lrWheel.mForceVariables.mV.x = lrIn.mfLongForce;
            lrWheel.mForceVariables.mV.y = lrIn.mfLatForce;
            lrWheel.mForceVariables.mV.z = lrIn.mfLongFinal;
            lrWheel.mForceVariables.mV.w = lrIn.mfLatFinal;

            // mSlipVariables: .x = lateral speed, .y = longitudinal slip, .w = radius (untouched).
            lrWheel.mSlipVariables.mV.x = lrIn.mfLatSpeed;
            lrWheel.mSlipVariables.mV.y = lrIn.mfLongSlip;
            {
                // D7 -- the skid factor lane (see the banner above the solve loop).
                f32 lfDenomScale = lrIn.mfSlipDenom * (1.0f / KVF_MAX_VEL_SCALE.GetFloat());
                if (lfDenomScale > 1.0f) lfDenomScale = 1.0f;                  // vminfp vs 1.0
                f32 lfSkid = (std::fabs(lrIn.mfLatSpeed) * KVF_LAT_SLIP_SCALE.GetFloat()
                              + std::fabs(lrIn.mfLongSlip * KVF_LONG_SLIP_SCALE.GetFloat())) * lfDenomScale;
                if (lfSkid > 1.0f) lfSkid = 1.0f;                              // vminfp vs 1.0
                lrWheel.mSlipVariables.mV.z = lfSkid;                              // vrlimi 2,2 -> .z
            }
            // GATED: mSlipVariables.z (WheelLite::mfSkidFactor). The console computes
            //       min( (|latSpeed| * unk_82FB9150 + |longSlip * unk_82FB83F0|)
            //            * min(max(|longSpeed|,1) / unk_82FB9BF0, 1.0), 1.0 )
            //   -- the shape is fully read (0x825FBF4C..0x825FBFC0, and the BPR twin's
            //   `min((|lat|*K1 + |longSlip*K2|) * min(|long|/K3,1), 1)` is the second witness) --
            //   but all THREE constants are .bss slots that no other function in the export set
            //   references, so their static-init writers cannot be recovered from what is here.
            //   Emitting them as zero would make the ratio 1/0 and store a NaN into a value the
            //   race-car state copies out every frame. This lane is a REPORTED skid amount and
            //   feeds no force, so it is left alone rather than fabricated. Reinstate the three
            //   lines above the moment the writers are read out of the IDB.

            // mSpeedAndMassOnWheelVariables: .x = road long speed, .y = road lat speed,
            // .w = wheel surface speed (omega*radius). .z (mass on wheel) is NOT touched.
            lrWheel.mSpeedAndMassOnWheelVariables.mV.x = lrIn.mfLongSpeed;
            lrWheel.mSpeedAndMassOnWheelVariables.mV.y = lrIn.mfLatSpeed;
            lrWheel.mSpeedAndMassOnWheelVariables.mV.w = lrIn.mfWheelSurfaceSpeed;

            // the two contact-frame axes (`stvx128 v127,r31,0xB0` / `stvx128 v126,r31,0xC0`).
            lrWheel.mWheelLongDirection = lrIn.mvLongDir;
            lrWheel.mWheelLatDirection  = lrIn.mvLatDir;
        }

        // ---- phase 3: the body reaction -- torque + linear residual, A then B ----------------
        const Vector4& lvHeightOffsets =
            mpAttribs->mBodyRollAttribs.mvWheelLongForceHeightOffset_WheelLatForceHeightOffset;
        const f32 lfLinearMultiplier = mvfWheelFrictionLinearMultiplier.mV.x;

        for (s32 li = 0; li < 2; ++li)
        {
            if (!laSolve[li].mbEnabled)
                continue;

            const Wheel& lrWheel = maWheels[laeWheel[li]];
            const WheelSolve& lrIn = laSolve[li];
            const Vector3 lvStreamed = lrWheel.mStreamedPositionPlusTwistAmount.GetVector3();

            // The two application points: the wheel's streamed x/z with the attrib height offset
            // substituted for y (`vperm128 v123,v3,v19,<gather lane0>` then `vrlimi128 v123,v2,2,2`).
            const Vector3 lavPoint[2] = {
                MakeVehicleVector3( lvStreamed.mV.x, lvHeightOffsets.mV.x, lvStreamed.mV.z, 0.0f ),   // longitudinal
                MakeVehicleVector3( lvStreamed.mV.x, lvHeightOffsets.mV.y, lvStreamed.mV.z, 0.0f )    // lateral
            };
            const Vector3 lavForce[2] = {
                MakeVehicleVector3( lrIn.mvLongDir.mV.x * lrIn.mfLongFinal,
                         lrIn.mvLongDir.mV.y * lrIn.mfLongFinal,
                         lrIn.mvLongDir.mV.z * lrIn.mfLongFinal, 0.0f ),
                MakeVehicleVector3( lrIn.mvLatDir.mV.x * lrIn.mfLatFinal,
                         lrIn.mvLatDir.mV.y * lrIn.mfLatFinal,
                         lrIn.mvLatDir.mV.z * lrIn.mfLatFinal, 0.0f )
            };

            for (s32 lj = 0; lj < 2; ++lj)
            {
                const Vector3& lvF = lavForce[lj];

                // the console's per-lane IsValid asserts (:5669/:5676 for wheel A, :5686/:5693 for
                // wheel B), lowered to the same NaN test the rest of this file uses.
                CGS_ASSERT(lvF.mV.x == lvF.mV.x && lvF.mV.y == lvF.mV.y && lvF.mV.z == lvF.mV.z,
                           (lj == 0) ? "Invalid long wheel force: lWheelLongDirection * lvfLongForcePostAdhesion"
                                     : "Invalid lateral wheel force: lWheelLatDirection * lvfLatForcePostAdhesion");

                // r = the application point ROTATED by the body transform (rows only -- the asm
                // never adds mTransform.Pos()), then tau = r x F.
                const Vector3& lvP = lavPoint[lj];
                const Vector3& lvRight = mTransform.Right();
                const Vector3& lvUp    = mTransform.Up();
                const Vector3& lvAt    = mTransform.At();
                const Vector3 lvArm(Vector4( lvRight.mV.x * lvP.mV.x + lvUp.mV.x * lvP.mV.y + lvAt.mV.x * lvP.mV.z,
                                     lvRight.mV.y * lvP.mV.x + lvUp.mV.y * lvP.mV.y + lvAt.mV.y * lvP.mV.z,
                                     lvRight.mV.z * lvP.mV.x + lvUp.mV.z * lvP.mV.y + lvAt.mV.z * lvP.mV.z, 0.0f ).mV);

                AddWorldSpaceTorque(vpu::Cross(lvArm, lvF));

                // `lvx128 v12,[this+0xF0] ; vmaddfp128 v12,v127,v0,v12 ; stvx128` -- a DIRECT
                // accumulate into mTotalLinearForce, not a call to AddWorldSpaceForce.
                mTotalLinearForce.mV.x += lvF.mV.x * lfLinearMultiplier;
                mTotalLinearForce.mV.y += lvF.mV.y * lfLinearMultiplier;
                mTotalLinearForce.mV.z += lvF.mV.z * lfLinearMultiplier;
            }
        }

    }

    // ---- [wfc] PC bring-up instrument -- NOT IN THE X360 BINARY. ------------------------------
    // OPT-IN on the existing BRN_CRASH_RESPONSE_DIAG latch, so one run carries [crash-response],
    // [rollcatch], [absorb] and this together.
    //
    // THE QUESTION IT ANSWERS: HandleWheelFrictionCrashing is the largest deliberate ROLL lever in
    // the crash update -- it pushes the friction contact point DOWN by up to 3 m (player) / 4 m
    // (AI) and levers the body over with cross(arm, friction) -- and NOTHING has ever measured it.
    // It is also invisible to [rollcatch]: it deposits TORQUE, and UpdateWheels runs no
    // CalculateNewVelocity after the crash-scrub block, so its whole contribution is integrated at
    // the NEXT drain and shows up in [rollcatch]'s `integ2` bucket, never in `wheels`. Reading
    // `wheels` as "the crash scrub" is wrong.
    //
    // The four slots are written by the four back-to-back calls of one car's block and read
    // immediately after it (single-threaded build, no interleave possible); the call site resets
    // them first and prints the block's torque delta, so nothing here accumulates across frames.
    // DELETE-WHEN the crash-scrub lever is banked.


    // @0x825D41A8  VehiclePhysics::HandleWheelFrictionCrashing (DWARF VehiclePhysics.cpp:5712)
    //   A crashing car's wheel slides: friction across the wheel, against its movement over the road. It acts below the wheel, the
    //   lower the faster the wheel moves, which rolls the car. A wheel off the road spins down.
    void VehiclePhysics::HandleWheelFrictionCrashing(EVehicleDrivenWheel leWheel, VecFloat lvfTimeStep)
    {
        Wheel::RoadContact lContact;
        Vector3 lWheelPosition;
        Vector3 lPointVelocityAtWheel;
        VecFloat lvfWeightOnWheel;
        VecFloat lvfMassOnWheel;

        CGS_ASSERT_AT(IsCrashing(), "IsCrashing()", CGS_ARTIST_SURFACE_FILE, 5724);

        if (maWheels[leWheel].HasTraction() && !maWheels[leWheel].IsDetached())
        {
            lContact = maWheels[leWheel].GetRoadContact();
            lWheelPosition = lContact.mPosition;
            lPointVelocityAtWheel = GetLocalVelocity(lWheelPosition, rw::physics::WORLD_SPACE);

            const Vector3 lMovementInPlane = lPointVelocityAtWheel - lContact.mNormal * vpu::Dot(lPointVelocityAtWheel, lContact.mNormal);

            if (vpu::MagnitudeSquared(lMovementInPlane) > 0.1f)
            {
                const Vector3 lWheelLatDirection = vpu::Normalize(vpu::Cross(lContact.mNormal, mTransform.zAxis));

                lvfMassOnWheel = maWheels[leWheel].GetMassOnWheel();
                lvfWeightOnWheel = lvfMassOnWheel * KVF_GRAVITY;

                const Vector3 lFrictionDirection = -vpu::NormalizeFast(lMovementInPlane);
                Vector3 lFriction;

                static const VecFloat KVF_SPEED_FOR_MAX_ROLL_PLAYER(30.0f);              // 0x82FBA180 <- 0x82004F5C
                static const VecFloat KVF_MAX_FRICTION_HEIGHT_OFFSET_PLAYER(3.0f);       // 0x82FBA170 <- 0x82004270
                static const VecFloat KVF_LAT_CRASHING_DYNAMIC_FRICTION_PLAYER(0.95f);   // 0x82FBA160 <- 0x82004FDC
                static const VecFloat KVF_LIN_FORCE_MULT_PLAYER(1.0f);                   // 0x82FBA150 <- 0x82001C98

                static const VecFloat KVF_SPEED_FOR_MAX_ROLL_AI(20.0f);                  // 0x82FBA140 <- 0x8208F9D4
                static const VecFloat KVF_MAX_FRICTION_HEIGHT_OFFSET_AI(4.0f);           // 0x82FBA130 <- 0x8208FA0C
                static const VecFloat KVF_LAT_CRASHING_DYNAMIC_FRICTION_AI(1.0f);        // 0x82FBA120 <- 0x82001C98
                static const VecFloat KVF_LIN_FORCE_MULT_AI(0.2f);                       // 0x82FBA110 <- 0x82004744

                VecFloat lvfSpeedForMaxRoll;
                VecFloat lvfMaxFrictionHeightOffset;
                VecFloat lvfLatCrashDynamicFriction;
                VecFloat lvfLinearForceMultiplier;

                if (mPreviousControls.GetType() == E_DRIVER_TYPE_AI || mPreviousControls.GetType() == E_DRIVER_TYPE_TRAFFIC)
                {
                    lvfSpeedForMaxRoll = KVF_SPEED_FOR_MAX_ROLL_AI;
                    lvfMaxFrictionHeightOffset = KVF_MAX_FRICTION_HEIGHT_OFFSET_AI;
                    lvfLatCrashDynamicFriction = KVF_LAT_CRASHING_DYNAMIC_FRICTION_AI;
                    lvfLinearForceMultiplier = KVF_LIN_FORCE_MULT_AI;
                }
                else
                {
                    lvfSpeedForMaxRoll = KVF_SPEED_FOR_MAX_ROLL_PLAYER;
                    lvfMaxFrictionHeightOffset = KVF_MAX_FRICTION_HEIGHT_OFFSET_PLAYER;
                    lvfLatCrashDynamicFriction = KVF_LAT_CRASHING_DYNAMIC_FRICTION_PLAYER;
                    lvfLinearForceMultiplier = KVF_LIN_FORCE_MULT_PLAYER;
                }

                const VecFloat lfVelocity = vpu::Magnitude(lPointVelocityAtWheel);
                const VecFloat lfScaleFactor = vpu::Min(lvfSpeedForMaxRoll, lfVelocity) / lvfSpeedForMaxRoll;

                lWheelPosition.SetY(lWheelPosition.Y() - lvfMaxFrictionHeightOffset * lfScaleFactor);

                lFriction = lWheelLatDirection * vpu::Dot(lWheelLatDirection, lFrictionDirection) * lvfWeightOnWheel * lvfLatCrashDynamicFriction;

                CGS_ASSERT_AT(vpu::IsValid(lvfLinearForceMultiplier), "RwMathVPU::IsValid( lvfLinearForceMultiplier )", CGS_ARTIST_SURFACE_FILE, 5803);
                CGS_ASSERT_STREAM_AT(vpu::IsValid(lFriction),
                                     "About to apply invalid friction force: lFriction = " << lFriction
                                         << ", wheel position = " << lWheelPosition
                                         << ", weight on wheel " << lvfWeightOnWheel.GetFloat() << "\n",
                                     CGS_ARTIST_SURFACE_FILE, 5807);

                const Vector3 lLocalPosition = lWheelPosition - mTransform.wAxis;
                const Vector3 lTorque = vpu::Cross(lLocalPosition, lFriction);

                AddWorldSpaceTorque(lTorque);
                AddWorldSpaceLinearForce(lFriction * lvfLinearForceMultiplier);
            }
        }
        else
        {
            maWheels[leWheel].SetAngularVelocity(maWheels[leWheel].GetAngularVelocity() * 0.95f);
        }
    }

    // ===========================================================================================
    //  C04 wheels/tire group: per-frame wheel-geometry funcs
    // ===========================================================================================

    // @0x825FB200 (DWARF VehiclePhysics.cpp:5148). The body's velocity where the wheel touches the road, or at the bottom of a wheel
    // in the air.
    void VehiclePhysics::CalculateBodyVelocityAtWheelContact(EVehicleDrivenWheel leWheel, const Vector3 lWheelDirection, VecFloat lvfTimeStep)
    {
        Vector3 lPointVelocityAtWheel;

        if (maWheels[leWheel].IsOnGround())
        {
            Wheel::RoadContact lContact = maWheels[leWheel].GetRoadContact();
            lPointVelocityAtWheel = GetLocalVelocity(lContact.mPosition, rw::physics::WORLD_SPACE);
        }
        else
        {
            Vector3 lWheelPosition;
            lWheelPosition = maWheels[leWheel].GetPosition();
            lWheelPosition.Y() -= maWheels[leWheel].GetRadius();
            lPointVelocityAtWheel = GetLocalVelocity(lWheelPosition, rw::physics::BODY_SPACE);
        }

        maWheels[leWheel].mBodyPointVelocity = lPointVelocityAtWheel;
    }

    // @0x825B7FC0  VehiclePhysics::StoreLocalWheelPositions (DWARF VehiclePhysics.cpp:1362)
    //   The four road contacts in the car's own space.
    void VehiclePhysics::StoreLocalWheelPositions()
    {
        const Matrix44Affine lInverseCarTransform = vpu::InverseOfMatrixWithOrthonormal3x3(mTransform);

        for (u32 i = 0; i < eNumDrivenWheels; ++i)
        {
            maLocalTractionPoints[i] = vpu::TransformPoint(maWheels[i].GetRoadContact().mPosition, lInverseCarTransform);
        }
    }

    namespace
    {
        // R(Up, angle) * At from the angle's sine and cosine, as the console computes it right after the inlined
        // XMVectorSinCos in SetWheelVelocities (0x825FD4A4..0x825FD530) and UpdateWheels (0x8261E6F0..0x8261E79C).
        // The two blocks are the same sequence (FX-GATE, crash parity 2026-09-25, proven on emu64):
        //   t = 1 - c (vsubfp128); tx, ty, tz = t * Up and sx, sy, sz = s * Up (vmulfp128: ROUNDING_RULE 4);
        //   each a*b + c term is ONE vmaddfp (rule 3), each a*b - c term is a vmulfp128 then a vsubfp (rule 4):
        //     row0 = ( tx*ax + c,  tx*ay + sz,  tx*az - sy )     0x8261E72C / 0x8261E728 / 0x8261E724 + 0x8261E738
        //     row1 = ( ty*ax - sz, ty*ay + c,   ty*az + sx )     0x8261E744 + 0x8261E754 / 0x8261E748 / 0x8261E730
        //     row2 = ( tz*ax + sy, tz*ay - sx,  tz*az + c  )     0x8261E750 / 0x8261E74C + 0x8261E758 / 0x8261E734
        //   then, per lane, row0 * At.x (vmulfp128 0x8261E790), + row1 * At.y (vmaddfp 0x8261E798), + row2 * At.z
        //   (vmaddfp 0x8261E79C). The console's w lane comes out equal to x (the rows are packed through the
        //   unk_82CDA350 vperm).
        inline Vector3 SteeredDirection(const Vector3& lrUp, const Vector3& lrAt, f32 lfSin, f32 lfCos)
        {
            const f32 lfT  = TakeoffSubtract(1.0f, lfCos);
            const f32 lfTx = TakeoffMultiply(lfT, lrUp.mV.x);
            const f32 lfTy = TakeoffMultiply(lfT, lrUp.mV.y);
            const f32 lfTz = TakeoffMultiply(lfT, lrUp.mV.z);
            const f32 lfSx = TakeoffMultiply(lfSin, lrUp.mV.x);
            const f32 lfSy = TakeoffMultiply(lfSin, lrUp.mV.y);
            const f32 lfSz = TakeoffMultiply(lfSin, lrUp.mV.z);

            const Vector3 lvRow0(Vector4( TakeoffMultiplyAdd(lfTx, lrUp.mV.x, lfCos), TakeoffMultiplyAdd(lfTx, lrUp.mV.y, lfSz), TakeoffSubtract(TakeoffMultiply(lfTx, lrUp.mV.z), lfSy),
                                  0.0f ).mV);
            const Vector3 lvRow1(Vector4( TakeoffSubtract(TakeoffMultiply(lfTy, lrUp.mV.x), lfSz), TakeoffMultiplyAdd(lfTy, lrUp.mV.y, lfCos), TakeoffMultiplyAdd(lfTy, lrUp.mV.z, lfSx),
                                  0.0f ).mV);
            const Vector3 lvRow2(Vector4( TakeoffMultiplyAdd(lfTz, lrUp.mV.x, lfSy), TakeoffSubtract(TakeoffMultiply(lfTz, lrUp.mV.y), lfSx), TakeoffMultiplyAdd(lfTz, lrUp.mV.z, lfCos),
                                  0.0f ).mV);

            { Vector3 lResult(Vector4( TakeoffMultiplyAdd(lvRow2.mV.x, lrAt.mV.z, TakeoffMultiplyAdd(lvRow1.mV.x, lrAt.mV.y, TakeoffMultiply(lvRow0.mV.x, lrAt.mV.x))),
                            TakeoffMultiplyAdd(lvRow2.mV.y, lrAt.mV.z, TakeoffMultiplyAdd(lvRow1.mV.y, lrAt.mV.y, TakeoffMultiply(lvRow0.mV.y, lrAt.mV.x))),
                            TakeoffMultiplyAdd(lvRow2.mV.z, lrAt.mV.z, TakeoffMultiplyAdd(lvRow1.mV.z, lrAt.mV.y, TakeoffMultiply(lvRow0.mV.z, lrAt.mV.x))),
                            0.0f ).mV); lResult.mV.w = lResult.mV.x; return lResult; }
        }
    }

    // ==============================================================================================
    //  @0x825FD218  BrnPhysics::Vehicle::VehiclePhysics::SetWheelVelocities   (728 X360 instrs)
    // ==============================================================================================
    // Re-seed the whole drivetrain from the body's current rigid-body motion. Three callers, all
    // car-PLACEMENT paths: VehiclePhysics::Reset (the `mpAttribs != NULL` branch),
    // TrafficPhysics::PreparePhysical, and VehicleManager::HandleRaceCarRaceCarContact (once per
    // car, right after a slam/shunt impulse lands).
    //
    // THE "BLOCKED" LABEL WAS INHERITED AND WRONG. The ledger and this file's own group notes
    //    called it "un-recoverable degenerate VMX128 + a dozen un-committed helpers / un-homed
    //    rodata". Disassembled first-hand 2026-08-03:
    //      * it is ONE function -- one `bl __savegprlr_14` + `stwu` prologue, one `b __restgprlr`
    //        epilogue, and 0x825FD218 + 728*4 == 0x825FDD78 == exactly where Reset starts, so the
    //        export-hole check the campaign uses passes;
    //      * the callee set is `Engine::Reset` plus BeginAssert/FireAssert/EndAssert and the assert
    //        message-builder (BasePriorityQueue::Clear + sub_82203F70) -- nothing else, and
    //        Engine::Reset has been committed since the engine-defaults wave;
    //      * the "degenerate VMX128" is an inlined `XMVectorSinCos` over unk_82000BD0..unk_82000C60,
    //        the SAME table three earlier waves already decoded (BrnBehaviourRoadRunner.cpp:988
    //        pins unk_82000C60 lane1 == 6.283185482 == 2*pi and lane3 == 0.1591549367 == 1/(2*pi),
    //        and 0x82000BD0 == {1, -1/6, 1/120, -1/5040, ...}), plus a Rodrigues axis-angle rotation
    //        and one cross product.
    //
    // THE PARAMETER IS DEAD IN THE CONSOLE BODY. Vector arguments arrive in v1 (proved by this
    //    function's own outgoing calls -- `vspltw v1,v0,0 ; bl Engine::Reset`), and the first
    //    mention of v1 in the body is a WRITE at 0x825FD364. That is not a decode gap: the caller
    //    HandleRaceCarRaceCarContact does `li r22,0x50 ; lvx128 v1,r3,r22 ; bl SetWheelVelocities`,
    //    i.e. it passes the car's own mLinearVelocity (+0x50) -- exactly the value the callee
    //    re-reads from `this` itself. The argument is redundant with `this`, so it is kept in the
    //    signature and named-but-unused here, exactly as the console has it.
    //
    // The asm, in order:
    //   0x825FD2CC  mAngularVelocity -= Up * dot3(mAngularVelocity, Up)      (lvx +0x60, lvx +0x20,
    //               vmsum3fp128, vmulfp128, vsubfp, stvx128 back to +0x60) -- the YAW-RATE KILL.
    //   0x825FD2F4..0x825FD534  one inlined XMVectorSinCos of
    //               mvSteeringAngle_..._.x (+0xFE0 lane .x), then the Rodrigues rows for
    //               R(axis = mTransform.Up(), angle = that), applied to mTransform.At():
    //               v125 = R * At.  (The three `vperm`+`vrlimi128` triples build columns 0/1/2 of
    //               the standard Rodrigues matrix; `vrlimi128 v9,v3,2,0` inserting (1-c)xz - s*y --
    //               the Z element of row 0 -- independently re-proves the mask convention
    //               8/4/2/1 == lane x/y/z/w that the two register stores below depend on.)
    //   then FOUR fully unrolled wheel blocks (bases +0x130/+0x210/+0x2F0/+0x3D0, stride 0xE0):
    //               assert(IsFinite(wheel.mPosition));      // "Invalid wheel position: " << pos <<
    //                                                       // ", please tell Graham D."  (:412)
    //               r = Right*p.x + Up*p.y + At*p.z         // p = wheel.mPosition, body-local
    //               v = cross(mAngularVelocity, r) + mLinearVelocity     // rigid-body point velocity
    //               wheel.mBodyPointVelocity      = v                        // +0xA0
    //               wheel.mIntegrationVariables.y = 0                        // vrlimi128 mask 4
    //               wheel.mIntegrationVariables.x = dot3(v, dir) / wheel.mSlipVariables.w
    //                                                                       // vmsum3fp128 * vrefp
    //                                                                       // + 2 Newton steps
    //               wheel.mbBrokenAdhesiveLimit   = false                    // +0xD5
    //               with dir = the STEERED direction v125 for wheels 0/1 and the plain
    //               mTransform.At() for wheels 2/3 (the rear pair reloads +0x30 instead of v125).
    //   0x825FDC04..end  the engine re-seed (see below).
    //
    // Two independent corroborations of the per-wheel store, both from ALREADY-COMMITTED code:
    //    StoreLocalWheelPositions above uses the transpose of the very same Right/Up/At basis, and
    //    the C07 speed-match block at VehiclePhysics.cpp:1033-1036 uses the identical
    //    `mIntegrationVariables.x = target / mSlipVariables.w` idiom with the front pair taking
    //    maWheels[0].mSlipVariables.w and the rear pair maWheels[2]'s.
    //
    // Why the yaw-rate kill is deliberate and not a misread of the lanes: each wheel's spin is
    //    re-seeded from the body velocity AT THAT WHEEL, so any residual rotation about the body's
    //    up axis would spin the outer wheels faster than the inner ones -- and the engine is then
    //    re-seeded from the AVERAGE of the four. Removing the Up component makes all four agree.
    //
    // CONSTANTS -- every one attested, none guessed. The exported Hex-Rays pseudocode folds the
    // .rdata scalar loads into literals: flt_82001CC0 == 0.0f (the two accumulator seeds),
    // flt_82001D9C == 2.0f (`v8 = 2.0` / `v8 = v8 + 2.0` -- wheels per driven axle), and
    // stru_8208F620 / flt_82002514 == +/-1.1920929e-7 == FLT_EPSILON, the rw::math::fpu::IsZero
    // band. The two per-axle gates read mpAttribs->mBaseAttribs
    // .mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo (+0xB0): lane .z == PowerToRear
    // gates the REAR pair and lane .y == PowerToFront gates the FRONT pair -- the DWARF's own lane
    // names confirm the front/rear wheel-index assignment independently of the offsets.
    //
    // THE SINCOS IS THE CONSOLE'S (FX-GATE, crash parity 2026-09-25). The inlined XMVectorSinCos is the
    //   XDK's degree-23 / degree-22 series over a 2*pi-reduced argument, now XboxMath::XMVectorSinCos
    //   (SDKs/XboxMath/XMVectorSinCos.h), proven on emu64 against these very words. The 2026-09-03 note
    //   that std::sin / std::cos could differ "by no more than a float ulp" was true, but they differ by
    //   that ulp on about two in three steering angles (267 of the 400 test rows), and it lands in the
    //   wheel spin re-seed. The Rodrigues rows and the product with At after it take the console's
    //   roundings too (SteeredDirection, shared with UpdateWheels).
    //
    // NOT REPRODUCED, deliberately: the console prologue lazily initialises two function-scope
    //   statics -- unk_82FBA210 = splat(100.0f) and unk_82FBA200 = splat(1000.0f), guarded by bits
    //   0/1 of dword_82FBA220 -- and then NEVER READS EITHER. That is magic-static init left behind
    //   by an inlined helper whose use was dead-coded; every real reader emits its own guard+init.
    //   Recorded here so a later wave does not mistake the omission for a silent-zero constant.
    void VehiclePhysics::SetWheelVelocities(Vector3 lvVelocity)
    {
        // The console's own parameter, dead in the console's own body -- see the note above. Both
        // surviving call sites pass the car's mLinearVelocity, which is re-read from `this` below.
        (void)lvVelocity;

        const Vector3& lvRight = mTransform.Right();   // +0x10
        const Vector3& lvUp    = mTransform.Up();      // +0x20
        const Vector3& lvAt    = mTransform.At();      // +0x30

        // ---- 0x825FD2CC: strip the yaw rate (the component of omega along the body up axis) -----
        const f32 lfYawRate = mAngularVelocity.mV.x * lvUp.mV.x
                            + mAngularVelocity.mV.y * lvUp.mV.y
                            + mAngularVelocity.mV.z * lvUp.mV.z;          // vmsum3fp128
        {
            const Vector3 lAggregateValue(Vector4( mAngularVelocity.mV.x - lvUp.mV.x * lfYawRate,
                                    mAngularVelocity.mV.y - lvUp.mV.y * lfYawRate,
                                    mAngularVelocity.mV.z - lvUp.mV.z * lfYawRate,
                                    0.0f ).mV);
            mAngularVelocity = lAggregateValue;
        }

        // ---- 0x825FD2F4: the steered wheel direction = R(Up, steeringAngle) * At ----------------
        // Rodrigues about the (unit) body up axis. The console evaluates sin/cos with one inlined
        // XMVectorSinCos of the +0xFE0 .x lane (0x825FD2F4..0x825FD4B0: sine in v10, cosine in v11),
        // which is XboxMath::XMVectorSinCos bit for bit -- the real words run on emu64 agree with it on
        // 1500 angles (FX-GATE, crash parity 2026-09-25; std::sin / std::cos stood in before).
        const f32 lfSteerAngle =
            mvSteeringAngle_Steering_PrevSteering_DriftGasLetOffAmount.mV.x;
        f32 lfSin;
        f32 lfCos;
        XboxMath::XMVectorSinCos(&lfSin, &lfCos, lfSteerAngle);

        // v13 (the steered direction) = R * At: the Rodrigues rows and the product with At,
        // 0x825FD4A4..0x825FD530, in the console's roundings (SteeredDirection above; the last term is
        // `vmaddfp128 v13, v12, v0` at 0x825FD530).
        const Vector3 lvSteeredDirection = SteeredDirection(lvUp, lvAt, lfSin, lfCos);

        // ---- the four unrolled wheel blocks ------------------------------------------------------
        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            Wheel& lrWheel = maWheels[liWheel];

            // CgsDev::Assert( RwMathVPU::IsValid( wheel.mPosition ) ) -- elided (debug-only finite
            // check; X360 message "Invalid wheel position: " << pos << ", please tell Graham D.",
            // VehiclePhysics.cpp:412).
            const Vector3& lvLocalPos = lrWheel.mPosition;          // +0x80, body-local at this point

            // r = R_body * localPos   (Right/Up/At are mTransform's rows -- the same basis
            // StoreLocalWheelPositions inverts by transpose).
            const f32 lfRx = lvRight.mV.x * lvLocalPos.mV.x + lvUp.mV.x * lvLocalPos.mV.y + lvAt.mV.x * lvLocalPos.mV.z;
            const f32 lfRy = lvRight.mV.y * lvLocalPos.mV.x + lvUp.mV.y * lvLocalPos.mV.y + lvAt.mV.y * lvLocalPos.mV.z;
            const f32 lfRz = lvRight.mV.z * lvLocalPos.mV.x + lvUp.mV.z * lvLocalPos.mV.y + lvAt.mV.z * lvLocalPos.mV.z;

            // v = omega x r + linearVelocity   (the vpermwi128 yzx lane-rotated cross product)
            const Vector3 lvPointVelocity(Vector4(
                mLinearVelocity.mV.x + (mAngularVelocity.mV.y * lfRz - mAngularVelocity.mV.z * lfRy),
                mLinearVelocity.mV.y + (mAngularVelocity.mV.z * lfRx - mAngularVelocity.mV.x * lfRz),
                mLinearVelocity.mV.z + (mAngularVelocity.mV.x * lfRy - mAngularVelocity.mV.y * lfRx),
                0.0f ).mV);

            // The direction the wheel rolls along: the STEERED direction for the front pair, the
            // body forward axis for the rear pair (the asm reloads +0x30 for wheels 2 and 3).
            const Vector3& lvRollDirection =
                (liWheel == eFrontLeftWheel || liWheel == eFrontRightWheel) ? lvSteeredDirection
                                                                           : lvAt;

            // The console zeroes lane .y first (vrlimi128 mask 4) and then writes lane .x
            // (vrlimi128 mask 8) from dot3(v, dir) * (1 / mSlipVariables.w) -- vrefp plus two
            // Newton refinement steps, i.e. an exact reciprocal to float precision.
            lrWheel.mIntegrationVariables.mV.y = 0.0f;

            const f32 lfWheelRadius = lrWheel.mSlipVariables.mV.w;
            const f32 lfAlongRoll   = lvPointVelocity.mV.x * lvRollDirection.mV.x
                                    + lvPointVelocity.mV.y * lvRollDirection.mV.y
                                    + lvPointVelocity.mV.z * lvRollDirection.mV.z;
            lrWheel.mIntegrationVariables.mV.x = lfAlongRoll / lfWheelRadius;

            lrWheel.mBodyPointVelocity    = lvPointVelocity;        // +0xA0
            lrWheel.mbBrokenAdhesiveLimit = false;                  // +0xD5
        }

        // ---- 0x825FDC04: re-seed the engine from the average spin of the DRIVEN wheels -----------
        // Each driven axle contributes its two wheels and 2.0 to the divisor. Which axles are driven
        // comes from mpAttribs->mBaseAttribs's +0xB0 register: lane .z == PowerToRear gates the rear
        // pair, lane .y == PowerToFront gates the front pair.
        const Vector4& lvPowerSplit =
            mpAttribs->mBaseAttribs.mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo;

        f32 lfSumWheels  = 0.0f;   // flt_82001CC0
        f32 lfDivWheels  = 0.0f;   // flt_82001CC0  (the assert below names this variable)

        if (!rw::math::fpu::IsZero(lvPowerSplit.mV.z))                                // PowerToRear
        {
            lfDivWheels  = 2.0f;                                    // flt_82001D9C
            lfSumWheels  = maWheels[eRearLeftWheel ].mIntegrationVariables.mV.x
                         + maWheels[eRearRightWheel].mIntegrationVariables.mV.x;
        }
        if (!rw::math::fpu::IsZero(lvPowerSplit.mV.y))                                // PowerToFront
        {
            lfDivWheels += 2.0f;
            lfSumWheels += maWheels[eFrontLeftWheel ].mIntegrationVariables.mV.x
                         + maWheels[eFrontRightWheel].mIntegrationVariables.mV.x;
        }

        // CgsDev::Assert( rw::math::fpu::IsZero( lfDivWheels ) == false ) -- elided (debug-only;
        // VehiclePhysics.cpp:6504). A car with neither axle driven would divide by zero here.
        const f32 lfAverage = lfSumWheels / lfDivWheels;
        mEngine.Reset(MakeVehicleVecFloat( lfAverage, lfAverage, lfAverage, lfAverage ));
    }

    // VehiclePhysics::Reset() -- DWARF VehiclePhysics.cpp:6421. The PS3 body is the base wrapper
    // (SimpleVehiclePhysics::Reset(), which also clears the frozen flag) followed by Reset(Vector3)
    // at a zero velocity built on the stack. ARTIST inlines it at every caller (see the declaration).
    void VehiclePhysics::Reset()
    {
        SimpleVehiclePhysics::Reset();
        Reset(Vector3(0.0f, 0.0f, 0.0f));
    }

    // @0x825FDD78 (DWARF VehiclePhysics.cpp:6521).
    void VehiclePhysics::Reset(const Vector3 lInitialVelocity)
    {
        SimpleVehiclePhysics::Reset(lInitialVelocity);

        if (mpAttribs != NULL)
        {
            SetWheelVelocities(lInitialVelocity);
        }
        else
        {
            maWheels[eFrontLeftWheel].Reset(vpu::GetVector3_Zero());
            maWheels[eFrontRightWheel].Reset(vpu::GetVector3_Zero());
            maWheels[eRearLeftWheel].Reset(vpu::GetVector3_Zero());
            maWheels[eRearRightWheel].Reset(vpu::GetVector3_Zero());
            mEngine.Reset(0.0f);
        }

        maLocalTractionPoints[eFrontLeftWheel].SetZero();
        maLocalTractionPoints[eFrontRightWheel].SetZero();
        maLocalTractionPoints[eRearLeftWheel].SetZero();
        maLocalTractionPoints[eRearRightWheel].SetZero();

        SetTimeHandbrakeHasBeenOn(vpu::GetVecFloat_Zero());
        SetTimeSinceLastHandbrakePress(KVF_LAST_HANDBRAKE_TIME_MAX);
        SetMaintainedSpeed(vpu::GetVecFloat_Zero());
        SetNeutralControlTime(vpu::GetVecFloat_Zero());
        SetDriftScale(vpu::GetVecFloat_Zero());
        SetPackedTimeDrifting(vpu::GetVecFloat_Zero());
        SetBrakeScale(vpu::GetVecFloat_Zero());
        SetStartSlip(vpu::GetVecFloat_Zero());
        SetTimeToReachTargetDriftSlipRecip(vpu::GetVecFloat_Zero());
        SetDesiredDriftAngleScale(vpu::GetVecFloat_Zero());
        SetCappedDriftScale(vpu::GetVecFloat_Zero());
        SetDesiredDriftSlip(vpu::GetVecFloat_Zero());
        SetTimeInFrictionState(vpu::GetVecFloat_Zero());
        SetLatDriftForceFactor(vpu::GetVecFloat_One());
        SetDriftPushTime(vpu::GetVecFloat_Zero());
        SetCurrentDriftAngle(vpu::GetVecFloat_Zero());
        SetSideForceMag(vpu::GetVecFloat_Zero());
        SetPropSpeedMaintainAlongZ(KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_Z);
        SetPropSpeedMaintainAlongVel(KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_VEL);
        mDriftFlags.EnableAll();
        miNumCollisions = 0;
        mSteeringDirection.SetZero();
        SetSteering(vpu::GetVecFloat_Zero());
        SetPrevSteering(vpu::GetVecFloat_Zero());
        SetPackedSteeringAngle(vpu::GetVecFloat_Zero());
        SetMaxSteeringAngle(vpu::GetVecFloat_Zero());
        mNormLinearVelocityMag.SetZero();
        mNormLinearVelocityMag.SetPlus(vpu::GetVecFloat_Zero());
        SetTimeBoosting(vpu::GetVecFloat_Zero());
        SetCurrentBoostKickTime(vpu::GetVecFloat_Zero());
        mbInBoostKick = false;
        mbGivenAftertouchAirBoost = false;
        mu8DriftState = eDriftState_None;
        mbAllWheelsHaveTraction = false;
        SetTimeWithoutTraction(vpu::GetVecFloat_Zero());
        SetTimeWithTraction(vpu::GetVecFloat_Zero());
        mbHasAir = false;
        mbHadAirLastFrame = false;
        SetDampRollVel(vpu::GetVecFloat_Zero());
        mbHandBrake = false;
        mbResetCarTransform = true;
        mbJustBeenSlammed = false;
        mSlamEffect.Clear();
        mShuntEffect.Clear();
        mUsedAirRams.UnSetAll();
        mUsedSpins.UnSetAll();
        mPreviousWorldSpaceVelocity = lInitialVelocity;
        mWeightTransfer.SetZero();

        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            maSprings[liWheel].Reset();
        }

        mWheelFFSpring.Construct();
        mPreviousTransform = mTransform;
        mi8LastAttackersRaceCarIndex = -1;
        SetTimeSinceLastRaceCarContact(100.0f);
        mi8LastContactedRaceCar = -1;
        mfTimeUntilStuckInCollisionTest = 5.0f;   // 0x8200426C
        mbDoingBurnout = false;
        mvSpeedOnLastCrashMPH_TimeCrashing_CounterSteerSideMag_Spare.SetZero();
        mbForceFrozen = false;
        mvTimeStandingStill_CoolDown_TimeWithoutTraction_TimeWithTraction.SetZero();
    }

    // ==============================================================================================
    //  @0x8262DBD0  BrnPhysics::Vehicle::VehiclePhysics::Construct()   (97 X360 instrs + 1 pad)
    // ==============================================================================================
    // The console constructor. Callers: VehicleManager::Construct @0x8263B7C8,
    // VehicleManager::PrepareData and TrafficPhysics::Construct.
    //
    // THIS BODY WAS *NOT* WRITTEN FROM THE BANKED DECODE. The note that sat in VehiclePhysics.h
    //    ended in an elided line whose offsets were unnamed and internally inconsistent, and it was
    //    WRONG IN TWO PLACES (see the corrected block comment in the header). All 97 instructions
    //    were re-pulled and re-read; the two errors, and the two things that caught them, are:
    //      * "mSlamEffect partial seed at +0x590+0x20" -- there is no mSlamEffect store in this
    //        function. +0x590/+0x594/+0x596/+0x598 are the tail of the ONE +0x570 block, i.e.
    //        mAboveGroundTestResult, which is what SetAboveGroundTestResult @0x826029D4 (already
    //        committed in BrnSimpleVehiclePhysics.cpp) writes through the same `addi r11,this,0x570`.
    //      * "mbCrashing(+0x70) = false" -- +0x70 is mbFrozen. ExternallySimulatedBody::Construct
    //        @0x8259CFA4 stores its zero byte at `0x60(r3)` in its own frame, and the base subobject
    //        starts at VehiclePhysics+0x10, so VP+0x70 is that byte. mbCrashing is at +0x710.
    //        UpdateFreezing @0x825CFFA0..FFE8 confirms it independently: it reads and writes
    //        0x70(r31) beside `lbz r9,0x10F6(r31)` == mbForceFrozen.
    //
    // NOT AN EXPORT HOLE. `.ida-exports/BURNOUT_X360_ARTIST.XEX/0x8262DBD0.json` carries the full
    //    assembly and xrefs_from (only its Hex-Rays pseudocode is degenerate). Every callee below is
    //    taken from that xrefs_from -- Wheel::Clear @0x825D6E88, SuspensionSpring::Prepare
    //    @0x825A7A28, VehicleAttribs::EngineAttribs::Construct @0x825B7B90, Engine::Reset
    //    @0x825CF130, VehicleAttribs::Construct @0x825F3FB8, SimpleVehiclePhysics::Reset(Vector3)
    //    @0x825D9A58, and VehiclePhysics::Reset(Vector3) @0x825FDD78. Construct supplies zero in
    //    v1 and clears the base frozen byte after the base call, i.e. the source zero-wrapper
    //    semantics are inlined; there is no ambiguity about either branch target.
    //
    // CORROBORATED BY A SECOND IMAGE. The PS3 DecFIGS build carries the same function at
    //    0x6EB1F0 with readable Hex-Rays. It reproduces every store, with a uniform -0x10 shift for
    //    everything past +0x6A0 (that build's drift bank sits 16 bytes lower), and it resolves three
    //    things the X360 inlines:
    //      * it calls `Engine::Construct` OUT OF LINE at its +0xEF0  ->  the X360's
    //        EngineAttribs::Construct + Engine::Reset(0) pair IS Engine::Construct @0x825F3EE8;
    //      * it calls `CgsContainers::BitArray<4u>::Construct` at its +0x1148 and the BitArray<8>
    //        twin at its +0x1210  ->  the X360's two bare `std 0` really are mUsedAirRams/mUsedSpins;
    //      * its two lane-inserts are `vperm` with VectorPermuteConstant<0,1,6,3> -- lanes
    //        {x, y, second-operand z, w} -- which is the same LANE Z the X360's `vrlimi128 ...,2,0`
    //        selects. Two compilers, two ISAs, one lane.
    // ----------------------------------------------------------------------------------------------
    void VehiclePhysics::Construct()
    {
        // The X360 parks 0.0f (flt_82001CC0) in three stack slots once, then broadcasts them into
        // v1/v2/v3 for every Prepare call in the loop -- i.e. all three spring seeds are zero.
        // SetupSuspension installs the real stiffness/damping/mass later.
        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            maWheels[liWheel].Clear();                                       // +0x130 stride 0xE0
            maSprings[liWheel].Prepare(VecFloat(0.0f), VecFloat(0.0f), VecFloat(0.0f)); // +0xE10 stride 0x30
        }

        mvSpringMassScalers.SetZero();          // +0xED0 (whole register, stvx128 v127)

        // +0xF00. Inlined on X360 as EngineAttribs::Construct(&mEngine) then Engine::Reset(&mEngine,
        // 0.0f) -- Engine::Construct @0x825F3EE8 instruction-for-instruction, and what the PS3 build
        // calls out of line. mEngine.mAttribs is private, which is the other reason to spell it this
        // way rather than reproducing the two inlined calls.
        mEngine.Construct();

        mpAttribs = NULL;                       // +0x720 (stw r30 -- the 4-byte console pointer)

        mAIVehicleAttribs.Construct();          // +0x730
        mPlayerVehicleAttribs.Construct();      // +0xAA0

        // Both slot allocators start empty. The X360 clears each with one `std r30(==0)`; the PS3
        // build calls BitArray<N>::Construct on the same two addresses. UnSetAll() is that store.
        mUsedAirRams.UnSetAll();                // +0x1158
        mUsedSpins.UnSetAll();                  // +0x1220

        mHandlingBodyOffset.SetZero();          // +0x690  (SimpleVehiclePhysics')
        mHalfExtent.SetZero();                  // +0x6A0  (SimpleVehiclePhysics')

        mPreviousWorldSpaceVelocity.SetZero();  // +0x1330

        // The whole +0x570 above-ground-test block, cleared in place (the X360 walks it off one
        // `addi r11,this,0x570` base). The two halfword stores are `li r29,-1 ; sth r29,0x24(r11)`
        // and `li r4,-0x8000 ; sth r4,0x26(r11)`: on big-endian PPC the halfword at the LOWER byte
        // address is the HIGH 16 bits of the u32, so the assembled tag is 0xFFFF8000. (Same
        // halfword->u32 rule the committed SetAboveGroundTestResult uses.) The PS3 build writes the
        // identical pair, `*(this+1428) = -1` then `*(this+1430) = 0x8000`.
        mAboveGroundTestResult.Reset();

        // Two LANE-Z-ONLY inserts (read-modify-write: lvx128 / vrlimi128 mask 2 / stvx128). Every
        // other lane of both registers survives -- these are NOT whole-register clears.
        mvSideForceMag_TimeBoosting_TimeSinceLastBoostKick_CurrentBoostKickTime.SetZ(rw::math::vpu::GetVecFloat_Zero());   // +0x1040
        mvTimeSinceHardLanding_SteeringOverride_CarCarResponse_SecondsSinceLastWallContact.SetZ(rw::math::vpu::GetVecFloat_Zero());  // +0x1070

        mvSpeedOnLastCrashMPH_TimeCrashing_CounterSteerSideMag_Spare.SetZero();   // +0xEF0 (whole)

        // Breaker supplies zero in v1 to the base Vector3 overload @0x825D9A58 and then clears
        // mbFrozen, which is exactly the source-level SimpleVehiclePhysics::Reset() wrapper.
        // The PS3 build wraps these last two in its own VehiclePhysics::Reset() 0-arg
        // (._ZN10BrnPhysics7Vehicle14VehiclePhysics5ResetEv @0x6EAEC4), whose entire body is
        // `SimpleVehiclePhysics::Reset(); Reset(Vector3(0));` -- which is what the X360 does here
        // in line.
        SimpleVehiclePhysics::Reset();

        Reset(Vector3(0.0f, 0.0f, 0.0f));
    }

    // ==============================================================================================
    //  @0x8262DD58  BrnPhysics::Vehicle::VehiclePhysics::Destruct
    // ==============================================================================================
    void VehiclePhysics::Destruct()
    {
        SimpleVehiclePhysics::Destruct();
        for (s32 i = 0; i < eNumDrivenWheels; ++i)
            maWheels[i].Clear();

        mEngine.Reset(VecFloat(0.0f)); // ARTIST 0x82001CC0 / 0x8262DDA4.
        mpAttribs = NULL;
        mSlamEffect.Clear();
        mShuntEffect.Clear();
        mUsedAirRams.UnSetAll();
        mUsedSpins.UnSetAll();

        SimpleVehiclePhysics::Reset();
        Reset(Vector3(0.0f, 0.0f, 0.0f));
    }

    void VehiclePhysics::Release()
    {
        // Breaker folds this source method into VehicleManager::Release and
        // ProcessRemoveEvents: std 0 at +0x1158/+0x1220, then stb 0 at +0x1359.
        mUsedAirRams.UnSetAll();
        mUsedSpins.UnSetAll();
        mbDeformationModelIsActive = false;
    }

    // =====================================================================================
    // C08 airborne/water/freeze/spin group -- BODIES.
    //   UpdateInWaterBehaviour @0x825B81A8, UpdateAirRam @0x825FC8D8, UpdateSpinEffects @0x825FCCF8,
    //   AddAirRam @0x825FE118 are bodied here.
    // this banner's "UpdateInAirBehaviour @0x825D0BE8 and UpdateFreezing
    //   @0x825CFD20 are BLOCKED -- structural skeletons" line is RETRACTED. BOTH are bodied:
    //   UpdateFreezing since the 2026-08-07 orchestrator wave (@ line ~4011) and
    //   UpdateInAirBehaviour since the 2026-08-11 driving-path wave (immediately below AddAirRam).
    // =====================================================================================

    // -------------------------------------------------------------------------------------
    // @0x825B81A8  VehiclePhysics::UpdateInWaterBehaviour -- the water "hard kill" (no buoyancy).
    //   if ( byte_82FB7DF4[(mWaterContactTag.muValue >> 4) & 0x3F] )      // contact is a water surface
    //       if ( mAboveGroundTestResult.mfVerticalDistance < flt_82F2A4E4 )                            // and deep enough to drown
    //           the X360 stvx128's a zero register to six rows: mLinearVelocity(+0x50),
    //           mAngularVelocity(+0x60), mTotalTorque(+0xF0), mTotalLinearImpulse(+0x100),
    //           mTotalAngularImpulse(+0x110), and the +0x120 row. The car stops dead and sinks.
    //
    //   FLAG (runtime data): byte_82FB7DF4 (above) + flt_82F2A4E4 (the drown-depth threshold, un-homed
    //   .rdata) are absent from the export -> flagged-inert (table returns "not water", threshold 0), so
    //   the kill stays disabled until recovered: the surface-id extraction, the depth-test shape and the
    //   exact zeroed rows are EXACT. NEVER fabricated. The two control/dt args exist to match the DWARF
    //   phase-chain signature; the body reads neither.
    //   0x825B81E4-8214: `vspltisw v0,0` then six stvx128 stores to +0x50/+0x60/+0xF0/+0x100/+0x110/
    //   +0x120. All six are now real members via the base chain: mLinearVelocity(+0x50),
    //   mAngularVelocity(+0x60), mTotalLinearForce(+0xF0), mTotalTorque(+0x100),
    //   mTotalLinearImpulse(+0x110), mTotalAngularImpulse(+0x120) -- i.e. both velocities plus ALL
    //   FOUR accumulators, the complete hard-kill. (This is the shape of the DWARF's
    //   ExternalPhysicsBody::ZeroForces, inlined; the asm issues the stores, not a `bl`.)
    // -------------------------------------------------------------------------------------
    void VehiclePhysics::UpdateInWaterBehaviour(VecFloat /*lvfDeltaTime*/)
    {
        // DecFIGS VehiclePhysics.cpp:2380-2381 copies the tag before decoding its surface ID.
        const BrnWorld::CollisionTag lCollisionTag = mAboveGroundTestResult.mCollisionTag;
        const u8 lu8SurfaceId = lCollisionTag.GetSurfaceId();
        if (!KAB_SURFACE_IS_WATER[lu8SurfaceId])
            return;

        // flt_82F2A4E4 @0x82F2A4E4 .data = 0x40000000 = 2.0 (already in the image; no initialiser).
        // ROLE CORROBORATED from the consumer: UpdateInWaterBehaviour @0x825B81D8 does `fcmpu ; bgelr`,
        // i.e. return early once the depth reaches the constant -- a drown DEPTH, exactly as named.
        // At 0.0f this test read `if (!(dist < 0))` and the in-water behaviour NEVER RAN.
        static f32 KF_WATER_DROWN_DEPTH = 2.0f;   // .data 0x82F2A4E4
        if (!(mAboveGroundTestResult.mfVerticalDistance < KF_WATER_DROWN_DEPTH))
            return;

        // Hard kill: zero BOTH velocities and ALL FOUR force/impulse accumulators. The X360 splats
        // one zero register and issues six stvx128 in the order +0x50, +0x60, +0xF0, +0x110, +0x120,
        // +0x100 (0x825B81E4-0x825B8214). Two of the six used to be a FLAG here ("+0xF0 ... no
        // settable accessor" / "+0x110 not pinned in this slice") because the flat struct had no
        // base to own them; the re-parenting supplies both, so the body is now complete.
        // DWARF's call list for UpdateInWaterBehaviour names rw::math::vpu::GetVector3_Zero six times (one per store):
        // no local zero vector exists in the original.
        SetLinearVelocity(rw::math::vpu::GetVector3_Zero());      // +0x50  == base+0x40  mLinearVelocity
        mAngularVelocity     = rw::math::vpu::GetVector3_Zero();  // +0x60  == base+0x50  mAngularVelocity
        mTotalLinearForce    = rw::math::vpu::GetVector3_Zero();  // +0xF0  == base+0xE0
        mTotalLinearImpulse  = rw::math::vpu::GetVector3_Zero();  // +0x110 == base+0x100
        mTotalAngularImpulse = rw::math::vpu::GetVector3_Zero();  // +0x120 == base+0x110
        mTotalTorque         = rw::math::vpu::GetVector3_Zero();  // +0x100 == base+0xF0
        // Note: those six offsets land on six DISTINCT members only under the corrected
        // base-at-+0x10 frame -- an independent confirmation of it.
    }

    // @0x825FC8D8 (DWARF VehiclePhysics.cpp:6078). Fires every air ram whose timer has run out, decays it and frees it once its
    // impulse is negligible.
    void VehiclePhysics::UpdateAirRam(const VecFloat lfTimeStep)
    {
        for (s32 liLoop = mUsedAirRams.GetFirstNonZeroBit(); liLoop >= 0; liLoop = mUsedAirRams.GetNextNonZeroBit(liLoop))
        {
            mAirRamEffect[liLoop].mfTimerTillFire -= lfTimeStep.GetFloat();
            if (mAirRamEffect[liLoop].mfTimerTillFire <= 0.0f)
            {
                if (vpu::MagnitudeSquared(mAirRamEffect[liLoop].mImpulse) > KF_MINIMUM_SLAM_OR_RAM_FORCE_SQ)
                {
                    CGS_ASSERT_AT(KU_MAX_AIR_RAMS > liLoop, "KU_MAX_AIR_RAMS > liLoop", CGS_ARTIST_SURFACE_FILE, 6092);
                    AddLocalImpulse(mAirRamEffect[liLoop].mImpulse, mAirRamEffect[liLoop].meImpulseSpace,
                                    mAirRamEffect[liLoop].mPosition, rw::physics::BODY_SPACE);
                    mAirRamEffect[liLoop].mImpulse = vpu::Mult(mAirRamEffect[liLoop].mImpulse, 1.0f - mAirRamEffect[liLoop].mfDecay);
                }
                else
                {
                    mUsedAirRams.UnSetBit(liLoop);
                }
            }
        }
    }

    // @0x825FCCF8 (DWARF VehiclePhysics.cpp:6118). Applies every active spin until its time has run out.
    void VehiclePhysics::UpdateSpinEffects(const VecFloat lfTimeStep)
    {
        for (s32 liLoop = mUsedSpins.GetFirstNonZeroBit(); liLoop >= 0; liLoop = mUsedSpins.GetNextNonZeroBit(liLoop))
        {
            if (maSpinEffects[liLoop].mfTimeRemaining > 0.01f)
            {
                Vector3 lForce;
                f32 lfForceScale;

                CGS_ASSERT_AT(KU_MAX_SPINS > liLoop, "KU_MAX_SPINS > liLoop", CGS_ARTIST_SURFACE_FILE, 6135);
                AddWorldSpaceAngularImpulse(maSpinEffects[liLoop].mForce);
                maSpinEffects[liLoop].mfTimeRemaining -= lfTimeStep;
            }
            else
            {
                mUsedSpins.UnSetBit(liLoop);
            }
        }
    }

    // @0x825FE118 (DWARF VehiclePhysics.cpp:6666). Queues an impulse, in world or body space, that UpdateAirRam fires after the
    // start time; with every slot in use the weakest one is replaced.
    void VehiclePhysics::AddAirRam(u32 lxEffectFlags, f32 lfMagnitude, f32 lfDecay, const Vector3 lCustomImpulse,
                                   const Vector3 lCustomPosition, f32 lfStartTime)
    {
        bool lbWorldSpaceImpulse = (lxEffectFlags & 0x1u) != 0;
        bool lbBodySpaceImpulse = (lxEffectFlags & 0x3Au) != 0;
        CGS_ASSERT_STREAM_AT(lbWorldSpaceImpulse != lbBodySpaceImpulse,
            "Air ram must either have a world-space impulse or a body-space impulse", CGS_ARTIST_SURFACE_FILE, 6674);

        Vector3 lImpulse;
        rw::physics::InputSpace leImpulseSpace;
        if (lbWorldSpaceImpulse)
        {
            CGS_ASSERT_AT(vpu::IsValid(lCustomImpulse), "IsValid( lCustomImpulse )", CGS_ARTIST_SURFACE_FILE, 6682);
            lImpulse = lCustomImpulse;
            leImpulseSpace = rw::physics::WORLD_SPACE;
        }
        else
        {
            if (lxEffectFlags & 0x4u)
            {
                CGS_ASSERT_AT(vpu::IsValid(lCustomImpulse), "IsValid( lCustomImpulse )", CGS_ARTIST_SURFACE_FILE, 6690);
                lImpulse = lCustomImpulse;
            }
            else
            {
                lImpulse = vpu::GetVector3_Zero();
                if (lxEffectFlags & 0x8u)
                {
                    lImpulse += vpu::GetVector3_YAxis();
                }
                if (lxEffectFlags & 0x10u)
                {
                    lImpulse += vpu::GetVector3_XAxis();
                }
                if (lxEffectFlags & 0x20u)
                {
                    lImpulse += vpu::GetVector3_ZAxis();
                }
                CGS_ASSERT_STREAM_AT(!vpu::IsZero(lImpulse),
                    "Body-space airram impulse must specify at least one axis", CGS_ARTIST_SURFACE_FILE, 6710);
                lImpulse = vpu::Normalize(lImpulse);
            }
            leImpulseSpace = rw::physics::BODY_SPACE;
        }

        f32 lfImpulseForce = mpAttribs->mBaseAttribs.GetMass() * lfMagnitude * 50.0f;   // 0x820138DC
        lImpulse = lImpulse * lfImpulseForce;

        Vector3 lPosition;
        if (lxEffectFlags & 0x100u)
        {
            CGS_ASSERT_AT(vpu::IsValid(lCustomPosition), "IsValid( lCustomPosition )", CGS_ARTIST_SURFACE_FILE, 6724);
            lPosition = lCustomPosition;
        }
        else
        {
            lPosition.SetZero();

            if (lxEffectFlags & 0x200u)
            {
                lPosition.SetZ(GetHalfExtent().GetZ());
            }
            else if (lxEffectFlags & 0x400u)
            {
                lPosition.SetZ(-GetHalfExtent().GetZ());
            }

            if (lxEffectFlags & 0x800u)
            {
                lPosition.SetX(-GetHalfExtent().GetX());
            }
            else if (lxEffectFlags & 0x1000u)
            {
                lPosition.SetX(GetHalfExtent().GetX());
            }
        }

        s32 liIndex = mUsedAirRams.GetFirstZeroBit();
        if (liIndex < 0)
        {
            f32 lfLowestMagnitudeSquared = rw::math::fpu::MAX_FLOAT;   // 0x8208F5EC
            for (u32 luCheckIndex = 0; luCheckIndex < KU_MAX_AIR_RAMS; ++luCheckIndex)
            {
                CGS_ASSERT_AT(mUsedAirRams.IsBitSet(luCheckIndex), "mUsedAirRams.IsBitSet(luCheckIndex)", CGS_ARTIST_SURFACE_FILE, 6760);
                f32 lfCheckedMagnitudeSquared = vpu::MagnitudeSquared(mAirRamEffect[luCheckIndex].mImpulse);
                if (lfCheckedMagnitudeSquared < lfLowestMagnitudeSquared)
                {
                    lfLowestMagnitudeSquared = lfCheckedMagnitudeSquared;
                    liIndex = luCheckIndex;
                }
            }
            CGS_ASSERT_AT(liIndex >= 0, "liIndex >= 0", CGS_ARTIST_SURFACE_FILE, 6771);
        }
        CGS_ASSERT_AT(liIndex < (s32)KU_MAX_AIR_RAMS, "liIndex < (int32_t)KU_MAX_AIR_RAMS", CGS_ARTIST_SURFACE_FILE, 6772);

        mAirRamEffect[liIndex].mImpulse = lImpulse;
        mAirRamEffect[liIndex].meImpulseSpace = leImpulseSpace;
        mAirRamEffect[liIndex].mPosition = lPosition;
        mAirRamEffect[liIndex].mfDecay = lfDecay;
        mAirRamEffect[liIndex].mfTimerTillFire = lfStartTime;
        mUsedAirRams.SetBit(liIndex);
    }

    // =====================================================================================
    // @0x825D0BE8  BrnPhysics::Vehicle::VehiclePhysics::UpdateInAirBehaviour  (809 instructions)
    //
    // THE ACTIVE AIRBORNE ATTITUDE CONTROLLER -- the reason Burnout jumps feel good. It is NOT
    // "tuned gravity": while the car is off the ground the game actively damps and steers its
    // rotation so it lands flat, and it does that with three cooperating mechanisms:
    //   (1) a ONE-SHOT take-off damp that preserves the yaw you were carrying and scales the roll damp
    //       by HOW ROLLED the car already was as it left the ground (a car that took off level gets
    //       damped hard; a car that took off sideways is left alone so a deliberate barrel roll
    //       survives), then snapshots the resulting pitch/yaw/roll rates into mPitchYawRollFromTakeOff;
    //   (2) a per-frame LANDING ASSIST that, once you have rolled past a threshold and come back
    //       towards level, lets the player's steering-against-the-roll bleed the roll off;
    //   (3) a per-frame RESTORING TORQUE that pitches/rolls the body towards its own velocity
    //       vector (climb) or bleeds the corresponding angular component out of the angular
    //       velocity AND the two pending accumulators (dive).
    //
    // The banner that stood here called it BLOCKED on two
    // grounds, and BOTH were wrong:
    //   * "the pitch-damp RATIONAL interpolation uses vrefp+Newton segment slopes whose exact
    //     polynomial form is not algebraically pinned" -- it is pinned exactly. Every `vrefp` here
    //     is followed by the compiler's standard TWO Newton-Raphson refinement steps
    //     (`e1 = e + e*(1 - b*e)` twice), i.e. it is a plain `1.0f / b` and nothing else. The
    //     "segment slopes" are an ordinary two-segment linear ramp (see the piecewise below).
    //   * "EVERY damping constant is un-homed .rdata absent from the export" -- every one of the
    //     SIXTEEN constants is IMAGE-READ below, zero flagged. The eight that read as 0 in a raw
    //     .bss dump are seeded by the init-thunk bank @0x82C5C4F0..0x82C5C95C, which copies each
    //     from a named rdata float and vspltw-splats it; the thunk for each is cited inline.
    //
    // ARGUMENTS (asm-confirmed): r3 = this, r4 = lpControls (only `lfs f12, 0x10(r4)` ==
    // mfSteering is read), v1 = lvfTimeStep. PPC float-ABI note for the verifier: the timestep
    // arrives in a VECTOR register (v1, stashed to v122 at 0x825D0C08), NOT in f1 and NOT in a GPR
    // slot -- Hex-Rays' `double a9` in the exported prototype is an artifact.
    //
    // FRAME NOTE: r22/r23/r20 are this+0x10/+0x20/+0x30 == mTransform's xAxis/yAxis/zAxis rows
    // (the ExternallySimulatedBody sub-object sits at VehiclePhysics+0x10), r27 = +0x50 ==
    // mLinearVelocity, r21 = +0x60 == mAngularVelocity, +0xE0 == mfMass, +0x100 == mTotalTorque,
    // +0x120 == mTotalAngularImpulse. `mr r3, r22` at both call sites is the ExternalPhysicsBody
    // `this`, which is why the two callees are reached as plain inherited member calls here.
    //
    // STAGE MAP:
    //   0x825D0C0C  GATE: if (!mbHasAir) { mPitchYawRollFromTakeOff = 0; mbRollingInAir = 0; return; }
    //   0x825D0C44  lfRollVelocity = dot3(mAngularVelocity, zAxis);
    //               lfYawVelocity  = dot3(mAngularVelocity, yAxis);        [both BEFORE the branch]
    //   0x825D0C64  branch on mbHadAirLastFrame:
    //     0x825D0C68  A) THE TAKE-OFF FRAME (flag clear) -- the one-shot damp + snapshot.
    //     0x825D1208  B) ALREADY AIRBORNE  (flag set)    -- landing assist + roll-limit bleed.
    //   0x825D1494  SHARED TAIL: the restoring-torque / angular-bleed pair, then
    //               mWheelFFSpring.mfStrength = 0 on every path.
    //
    // ⭐ CORROBORATED 2026-09-03 (drive-spine 1:1 audit): all fourteen cited constants re-read out
    // of the image with tools/re/x360rd.py by a second wave with a different tool path, and every
    // one matched the value written above -- the .data run 0x82F2A258..0x82F2A274
    // (0.14 / 1.4 / 0.3 / 11.0 / 0.15 / 0.125 / 0.25 / 0.3) and the five rdata sources the .bss
    // splat thunks copy (0.05 / 0.01 / 60.0 / 0.0 / 1.0 / 10.0). The "every constant is un-homed"
    // claim this banner already retired stays retired; nothing here is flagged.
    // =====================================================================================
    // The two-vsel sign ladder the X360 emits for `sign(x)` (`vcmpgtfp`+`vsel`, then
    // `vcmpgefp`+`vsel` against -1.0): +1 above zero, 0 AT zero, -1 below (and -1 for NaN).
    // Used verbatim in four places below; not a std::copysign (which has no zero case).
    static inline VecFloat InAirSelectSign(VecFloat lvfValue)
    {
        const f32 lfPositive = (lvfValue.mV.x > 0.0f) ? 1.0f : 0.0f;   // vcmpgtfp . vsel
        const f32 lfSign = (lvfValue.mV.x >= 0.0f) ? lfPositive : -1.0f; // vcmpgefp . vsel
        return VecFloat(lfSign);
    }

    // X360 debug-menu storage shared with VehicleManagerDebugComponent::OnActivate. ARTIST's
    // OnActivate export is the only reference to the three menu-only values; leave them as storage
    // and do not invent simulation consumers for them.
    bool gbEnableInAirRotation = true;                // 0x82F2A1A7; initial byte 1
    f32 gfRollCorrectionFactor = 2.6f;                // 0x82F2A254; 0x40266666
    f32 gfIncreaseRollFactor = 1.4f;                  // 0x82F2A25C; 0x3FB33333
    f32 gfFullDampThreshold = 0.125f;                 // 0x82F2A26C; UpdateInAirBehaviour reads
    f32 gfNoDampThreshold = 0.25f;                    // 0x82F2A270; UpdateInAirBehaviour reads
    f32 gfMinRollFactor = 0.30000001f;                // 0x82F2A274; UpdateInAirBehaviour reads
    f32 gfLandingAssistDamping = 0.14f;                // 0x82F2A258; UpdateInAirBehaviour reads
    f32 gfMinRollToAllowCorrection = 0.30000001f;     // 0x82F2A260; UpdateInAirBehaviour reads
    f32 gfMaxWheelieAngle = 11.0f;                    // 0x82F2A264; ApplyBoostKickForce reads
    f32 gfWheelieLimitDamping = 0.15f;                 // 0x82F2A268; ApplyBoostKickForce reads
    f32 gfForcedAcceleration = 0.0f;                  // 0x82FB7E24; UpdateEngine reads

    // @0x82FB7E20, written at 0x825D0E34 (`stfs f29, kfRollDampingUsed@l`). A DEV WATCH ONLY:
    // VehicleManagerDebugComponent::OnActivate @0x825B5D90 registers this exact address with
    // CgsDev::DebugComponent::RegisterVariable under the label "Roll damping used". Nothing in the
    // sim reads it. Kept at namespace scope (not function-static) so that component's own
    // reconstruction can `extern` it rather than re-inventing a second copy.
    // FLAG (name): the console symbol is `kfRollDampingUsed`; the `k` prefix is the X360 export's,
    // not the source's -- the variable is mutable, so it is spelled `g`-prefixed here per
    // CXX_NAMING_CONVENTIONS. The PS3 DWARF's nearest candidate is `msfTakeoffRollDamping`
    // (VehiclePhysics.cpp:163); NOT adopted, because that mapping is inference, not attestation.
    f32 gfRollDampingUsed = 0.0f;

    void VehiclePhysics::UpdateInAirBehaviour(const BrnPlayerDriverControls* lpControls,
                                              VecFloat lvfTimeStep)
    {
        // ----- every constant image-read; NONE guessed, NONE flagged --------------------------
        // These five .data variables are registered by VehicleManagerDebugComponent::OnActivate
        // and read from the same global storage here, so menu edits affect the simulation.
        // plain rdata:
        static const f32 KF_REVS_TO_HALF_TURNS = 2.0f;         // flt_82001D9C
        static const f32 KF_PI                 = 3.1415927f;   // flt_8208F5FC (0x40490FDB)
        static const f32 KF_DAMP_RATE_SCALE    = 60.0f;        // flt_82092BC4 (path B's own copy of 60)

        // ----- GATE (0x825D0C0C). On the ground this is the whole function -- which is exactly why
        //       the trap this replaces flooded the assert channel: it fires per driving car per
        //       frame even though the console body does nothing here. -----
        if (!mbHasAir)
        {
            {
                const Vector3 lAggregateValue(Vector4( 0.0f, 0.0f, 0.0f, 0.0f ).mV);
                mPitchYawRollFromTakeOff = lAggregateValue;
            }   // `stvx128 v0, r30, 0x13C0`
            mbRollingInAir           = false;                               // `stb r10, 0x13D8`
            return;
        }

        const Vector3& lvRight = mTransform.Right();   // xAxis, base +0x00 (this +0x10)
        const Vector3& lvUp    = mTransform.Up();      // yAxis, base +0x10 (this +0x20)
        const Vector3& lvAt    = mTransform.At();      // zAxis, base +0x20 (this +0x30)

        // DecFIGS types all three attitude rates as VecFloat. The two initial dots are computed
        // before the mbHadAirLastFrame branch and stashed as full broadcast registers
        // (vmsum3fp128 + stvx128 @0x825D0C44-0x825D0C60), not scalar f32 locals.
        VecFloat lvfPitchVelocity;
        VecFloat lvfYawVelocity  = VecFloat(vpu::Dot(mAngularVelocity, lvUp)); // rotation about UP
        VecFloat lvfRollVelocity = VecFloat(vpu::Dot(mAngularVelocity, lvAt)); // rotation about FORWARD

        if (!mbHadAirLastFrame)
        {
            // =============================================================================
            // A) THE TAKE-OFF FRAME (0x825D0C68). Runs exactly once per jump.
            // =============================================================================
            const VehicleAttribs::VehicleBaseAttribs& lrBaseAttribs = mpAttribs->mBaseAttribs;
            const VecFloat lvfPitchDamping = lrBaseAttribs.GetPitchDampingOnTakeOff();

            // How rolled the car is at the instant it leaves the ground: |right.y| is 0 when the
            // car is level and 1 when it is on its side.
            const VecFloat lvfAbsXAxisY = VecFloat(std::fabs(lvRight.mV.y)); // `vandc` with sign-mask splat
            const VecFloat lvfXAxisYFullDampThreshold = VecFloat(gfFullDampThreshold);
            const VecFloat lvfXAxisYNoDampThreshold   = VecFloat(gfNoDampThreshold);
            const VecFloat lvfMinRollFactor           = VecFloat(gfMinRollFactor);
            const VecFloat lvfOne(1.0f);

            // The two-segment ramp (0x825D0CD4 / 0x825D0D1C / 0x825D0D98). Level -> ramp 0 .. 0.3
            // over [0, 0.125]; then 0.3 .. 1.0 over [0.125, 0.25]; then flat 1.0.
            // ARTIST 825D0CD4..0D90 keeps both reciprocal refinements, each
            // multiply/FMA boundary, and the ordered roll > FULL retest. The
            // latter is not the complement of FULL >= roll for NaN inputs.
            const f32 lfRollAmount = lvfAbsXAxisY.mV.x;
            const f32 lfFullThreshold = lvfXAxisYFullDampThreshold.mV.x;
            const f32 lfNoDampThreshold = lvfXAxisYNoDampThreshold.mV.x;
            VecFloat lvfRollFactor;
            if (TakeoffGreaterEqual(lfFullThreshold, lfRollAmount))
            {
                const f32 lfRange = TakeoffSubtract(lvfMinRollFactor.mV.x, 0.0f);
                const f32 lfReciprocal = TakeoffReciprocal(lfFullThreshold);
                const f32 lfReciprocalScale = TakeoffMultiply(lfReciprocal, 1.0f);
                const f32 lfInterpParam = TakeoffMultiply(lfRollAmount, lfReciprocalScale);
                lvfRollFactor = VecFloat(TakeoffMultiplyAdd(lfRange, lfInterpParam, 0.0f));
            }
            else if (TakeoffGreater(lfRollAmount, lfFullThreshold) && TakeoffGreaterEqual(lfNoDampThreshold, lfRollAmount))
            {
                const f32 lfThresholdRange = TakeoffSubtract(lfNoDampThreshold, lfFullThreshold);
                const f32 lfRollOffset = TakeoffSubtract(lfRollAmount, lfFullThreshold);
                const f32 lfRange = TakeoffSubtract(1.0f, lvfMinRollFactor.mV.x);
                const f32 lfInterpParam = TakeoffMultiply(TakeoffReciprocal(lfThresholdRange), lfRollOffset);
                lvfRollFactor = VecFloat(TakeoffMultiplyAdd(lfRange, lfInterpParam, lvfMinRollFactor.mV.x));
            }
            else
            {
                lvfRollFactor = lvfOne;
            }

            // The yaw damping the ALREADY-AIRBORNE leg's roll-limit bleed will use for the rest of the
            // jump (it is parked in the member and re-read every later frame):
            // lerp Target -> Min by the roll factor, pre-multiplied by the blend rate and dt.
            // Only lane .x is written (`vrlimi128 v12, v13, 8, 0` -- the other three timers survive).
            const f32 lfBaseDampRollVel = TakeoffMultiplyAdd(
                TakeoffSubtract(KVF_DAMP_ROLL_VELOCITY.mV.x, KVF_DAMP_ROLL_FLAT_VELOCITY.mV.x), lvfRollFactor.mV.x, KVF_DAMP_ROLL_FLAT_VELOCITY.mV.x);
            const f32 lfBlendStep = TakeoffMultiply(KVF_60_HTZ.mV.x, lvfTimeStep.mV.x);
            mvDampRollVel_TimeInDriftWithStaticFriction_TimeHandbrakeHasBeenOn_TimeSinceLastHandBrake.mV.x =
                TakeoffMultiply(lfBaseDampRollVel, lfBlendStep);

            // The three damping values handed to the body are genuine VecFloats in DecFIGS. The
            // YAW value is the literal zero splatted in v126. DampPitchYawRoll subtracts
            // axis*dot*pow(damping, 60*dt), so a zero base yields a zero subtraction for positive
            // dt: it PRESERVES yaw on take-off; it does not annihilate it.
            const VecFloat lvfYawDamping  = VecFloat(0.0f); // v126 -- literal, not the yaw attrib
            const VecFloat lvfRollDamping = VecFloat(TakeoffMultiplyAdd(lvfRollFactor.mV.x, -1.0f, 1.0f));

            gfRollDampingUsed = lvfRollDamping.mV.x; // dev watch "Roll damping used" (@0x82FB7E20)

            // The three console tripwires, in order, with their own line numbers. Each is the
            // `x >= 0.0f && x <= 1.0f` shape built out of flt_82001CC0 (0.0) and flt_82001C98 (1.0).
            // The second and third stream their values through CgsDev::StrStream over
            // gpcMessageBuffer -- lowered to the literal message per house style; the streamed
            // operands are noted so the text still reads as the console's.
            CGS_ASSERT_AT(lvfPitchDamping.mV.x >= 0.0f && lvfPitchDamping.mV.x <= 1.0f,
                       "lvfPitchDamping >= 0.0f && lvfPitchDamping <= 1.0f", CGS_ARTIST_SURFACE_FILE, 2497);            // :2497 (0x9C1)
            CGS_ASSERT_AT(lvfYawDamping.mV.x >= 0.0f && lvfYawDamping.mV.x <= 1.0f,
                       "Excessive yaw damping on take-off: YawVelocity = ", CGS_ARTIST_SURFACE_FILE, 2498);             // :2498 (0x9C2)
                       // streams: lvfYawVelocity, ", MinYawDamping = " GetYawDampingOnTakeOff(), ", YawDamping = " lvfYawDamping, "\n"
            CGS_ASSERT_AT(lvfRollDamping.mV.x >= 0.0f && lvfRollDamping.mV.x <= 1.0f,
                       "Excessive roll damping on take-off: RollVelocity = ", CGS_ARTIST_SURFACE_FILE, 2499);           // :2499 (0x9C3)
                       // streams: lvfRollVelocity, ", MinRollDamping = " GetRollDampingOnTakeOff(), ", RollDamping = " lvfRollDamping, "\n"
            (void)lvfYawVelocity;   // read only by the (lowered) assert stream above

            DampPitchYawRoll(lvfPitchDamping, lvfYawDamping, lvfRollDamping, lvfTimeStep);

            // ----- snapshot the POST-damp attitude rates (0x825D10E8) -----
            // The roll limit is an attrib in TURNS; x2 x PI converts it to rad/s.
            const VecFloat lvfMaxRollVelocity(__vmulfp(
                __vmulfp(lrBaseAttribs.GetRollLimitOnTakeOff().mV, VecFloat(KF_REVS_TO_HALF_TURNS).mV),
                VecFloat(KF_PI).mV));

            lvfPitchVelocity = VecFloat(vpu::Dot(mAngularVelocity, lvRight));
            lvfYawVelocity   = VecFloat(vpu::Dot(mAngularVelocity, lvUp));
            lvfRollVelocity  = VecFloat(vpu::Dot(mAngularVelocity, lvAt));

            if (std::fabs(lvfRollVelocity.mV.x) > lvfMaxRollVelocity.mV.x)
            {
                // Clamp the take-off roll rate by removing the excess along the forward axis.
                const VecFloat lvfClamped(__vmulfp(lvfMaxRollVelocity.mV, InAirSelectSign(lvfRollVelocity).mV));
                mAngularVelocity = mAngularVelocity - lvAt * VecFloat(__vsubfp(lvfRollVelocity.mV, lvfClamped.mV));
                lvfRollVelocity  = lvfClamped;
            }

            // Three separate lane inserts (`vrlimi128` masks 8/4/2) with a store after each --
            // the .w lane is deliberately left as it was.
            mPitchYawRollFromTakeOff.mV.x = lvfPitchVelocity.mV.x;
            mPitchYawRollFromTakeOff.mV.y = lvfYawVelocity.mV.x;
            mPitchYawRollFromTakeOff.mV.z = lvfRollVelocity.mV.x;
        }
        else
        {
            // =============================================================================
            // B) ALREADY AIRBORNE (0x825D1208).
            // =============================================================================
            const VecFloat lvfXAxisY = VecFloat(std::fabs(lvRight.mV.y));
            const VecFloat lvfMinRollToAllowCorrection =
                VecFloat(gfMinRollToAllowCorrection);

            // Latch "the player has rolled this jump" once |right.y| passes the threshold...
            if (lvfXAxisY.mV.x > lvfMinRollToAllowCorrection.mV.x)
                mbRollingInAir = true;

            // ...and only assist once the car has rolled BACK inside it, is the right way up, and
            // the player is steering AGAINST the roll (0x825D1240..0x825D1340). Three nested gates
            // in the asm, each an early exit to the roll-limit bleed below.
            if (mbRollingInAir
                && lvfMinRollToAllowCorrection.mV.x > lvfXAxisY.mV.x
                && lvUp.mV.y > 0.0f)
            {
                const f32 lfSteering = lpControls->mfSteering;   // `lfs f12, 0x10(r4)`

                // `fcmpu` against 0.0 first, then `fsel f0, f12, 1.0, -1.0` -- so a dead stick
                // yields 0.0, which never matches the +-1 roll sign and therefore still assists.
                const f32 lfSteerSign = (lfSteering == 0.0f)
                                            ? 0.0f
                                            : ((lfSteering >= 0.0f) ? 1.0f : -1.0f);

                if (InAirSelectSign(lvfRollVelocity).mV.x != lfSteerSign)
                {
                    const VecFloat lvfAssist(__vmulfp(
                        __vmulfp(VecFloat(std::fabs(lfSteering) * gfLandingAssistDamping).mV, lvfTimeStep.mV),
                        VecFloat(KF_DAMP_RATE_SCALE).mV));
                    mAngularVelocity = mAngularVelocity - lvAt * VecFloat(__vmulfp(lvfRollVelocity.mV, lvfAssist.mV));
                }
            }

            // ----- roll-limit bleed (0x825D13B0). While the car is STILL rolling the same way it
            //       was at take-off, bleed the roll rate off at the per-frame rate the take-off
            //       frame parked in mvDampRollVel.x, never overshooting past zero. -----
            const VecFloat lvfCurrentRoll = VecFloat(vpu::Dot(mAngularVelocity, lvAt));
            if (InAirSelectSign(VecFloat(mPitchYawRollFromTakeOff.mV.z)).mV.x
                == InAirSelectSign(lvfCurrentRoll).mV.x)
            {
                const VecFloat lvfRate(__vmulfp(
                    __vmulfp(VecFloat(mvDampRollVel_TimeInDriftWithStaticFriction_TimeHandbrakeHasBeenOn_TimeSinceLastHandBrake.mV.x).mV, lvfTimeStep.mV),
                    VecFloat(KF_DAMP_RATE_SCALE).mV));
                const VecFloat lvfStep(__vmulfp(
                    VecFloat(std::min(lvfRate.mV.x, std::fabs(lvfCurrentRoll.mV.x))).mV, // vminfp
                    InAirSelectSign(lvfCurrentRoll).mV));
                mAngularVelocity = mAngularVelocity - lvAt * lvfStep;
            }
        }

        // =================================================================================
        // SHARED TAIL (0x825D1494) -- the restoring-torque / angular-bleed pair.
        // Two independent axes, each with the same climb-vs-dive shape:
        //   CLIMBING (the velocity component along that body axis points UP): add a torque that
        //     rotates the body towards its own velocity vector, minus a rate-proportional brake.
        //   DIVING: instead bleed that axis's component out of mAngularVelocity AND out of the two
        //     pending accumulators (mTotalTorque, mTotalAngularImpulse) -- the console damps the
        //     PENDING torque/impulse too, so a force already banked this frame cannot re-inject
        //     the rotation the bleed just removed.
        // =================================================================================
        const VecFloat lvLinearVelocityDotZAxis = VecFloat(vpu::Dot(mLinearVelocity, lvAt));
        const VecFloat lvLinearVelocityDotXAxis = VecFloat(vpu::Dot(mLinearVelocity, lvRight));
        const Vector3 lvLinearVelocityZAxis = lvAt * lvLinearVelocityDotZAxis;       // var_120
        const Vector3 lvLinearVelocityXAxis = lvRight * lvLinearVelocityDotXAxis;    // var_110

        // ----- PITCH axis (about the body X/right axis) -----
        if (lvLinearVelocityZAxis.mV.y > KF_DART_BEHAVIOUR_MAX_DOWN_COMPONENT.mV.x)
        {
            // `vcsxwfp128 v11, v123, 0` converts the all-ones splat to -1.0f: the alignment target
            // flips with the direction of travel so a car flying backwards is not pitched over.
            const Vector3 lvLinearVelocityZAxisDir =
                (lvLinearVelocityDotZAxis.mV.x >= 0.0f) ? lvAt : lvAt * -1.0f;
            const Vector3 lLinearVelocityUp = mLinearVelocity - lvLinearVelocityXAxis;
            // cross(velInPlane, right) . +-at -- the console's `vpermwi128 0x63` + `vnmsubfp` +
            // `vpermwi128 0x63` cross-product idiom (0x63 == the yzx word permute).
            const VecFloat lvfAlignment = VecFloat(
                vpu::Dot(vpu::Cross(lLinearVelocityUp, lvRight), lvLinearVelocityZAxisDir));
            const VecFloat lvfPitchVelocity = VecFloat(vpu::Dot(mAngularVelocity, lvRight));

            // mfMass is itself a VecFloat (DecFIGS ExternalPhysicsBody.h:93); retain that
            // broadcast flow through the two vector products instead of scalarising mfMass.x.
            const Vector3 lTorque = lvRight * lvfAlignment
                * VecFloat(__vmulfp(mfMass.mV, VecFloat(KF_DART_BEHAVIOUR_TORQUE_FACTOR.mV.x).mV));
            const Vector3 lTorqueDamp = lvRight * lvfPitchVelocity
                * VecFloat(__vmulfp(mfMass.mV, VecFloat(KF_DART_BEHAVIOUR_TORQUE_DAMP_FACTOR.mV.x).mV));
            AddWorldSpaceTorque(lTorque - lTorqueDamp);
        }
        else
        {
            // dt / 0.1 -- the console spells the reciprocal as vrefp + two Newton steps.
            const VecFloat lvfValue = VecFloat(KF_DART_BEHAVIOUR_DAMPING_TIME.mV.x);
            const VecFloat lvfAirDampWhenTilted =
                VecFloat(lvfTimeStep.mV.x / lvfValue.mV.x);

            const VecFloat lvfPitchVelocity = VecFloat(vpu::Dot(lvRight, mAngularVelocity));
            if (__vmulfp(lvfPitchVelocity.mV, lvLinearVelocityDotZAxis.mV).x > 0.0f)
                mAngularVelocity = mAngularVelocity - lvRight * VecFloat(__vmulfp(lvfPitchVelocity.mV, lvfAirDampWhenTilted.mV));

            const VecFloat lvfPitchTorque = VecFloat(vpu::Dot(lvRight, mTotalTorque));
            if (__vmulfp(lvfPitchTorque.mV, lvLinearVelocityDotZAxis.mV).x > 0.0f)
                mTotalTorque = mTotalTorque - lvRight * VecFloat(__vmulfp(lvfPitchTorque.mV, lvfAirDampWhenTilted.mV));

            const VecFloat lvfPitchImpulse = VecFloat(vpu::Dot(lvRight, mTotalAngularImpulse));
            if (__vmulfp(lvfPitchImpulse.mV, lvLinearVelocityDotZAxis.mV).x > 0.0f)
                mTotalAngularImpulse = mTotalAngularImpulse
                    - lvRight * VecFloat(__vmulfp(lvfPitchImpulse.mV, lvfAirDampWhenTilted.mV));
        }

        // ----- ROLL axis (about the body Z/forward axis), gated on the take-off roll snapshot.
        //       A jump that left the ground already spinning hard about Z (|snapshot| >= 0.25) is
        //       left alone entirely -- that is the deliberate barrel roll. -----
        if (KF_DART_BEHAVIOUR_ROLL_THRESHOLD.mV.x > std::fabs(mPitchYawRollFromTakeOff.mV.z))
        {
            if (lvLinearVelocityXAxis.mV.y > KF_DART_BEHAVIOUR_MAX_DOWN_COMPONENT.mV.x)
            {
                const Vector3 lvLinearVelocityXAxisDir =
                    (lvLinearVelocityDotXAxis.mV.x >= 0.0f) ? lvRight : lvRight * -1.0f;
                const Vector3 lLinearVelocityUp = mLinearVelocity - lvLinearVelocityZAxis;
                const VecFloat lvfRollVelocity = VecFloat(vpu::Dot(mAngularVelocity, lvAt));
                const VecFloat lvfAlignment = VecFloat(
                    vpu::Dot(vpu::Cross(lLinearVelocityUp, lvAt), lvLinearVelocityXAxisDir));

                const Vector3 lTorque = lvAt * lvfAlignment
                    * VecFloat(__vmulfp(mfMass.mV, VecFloat(KF_DART_BEHAVIOUR_TORQUE_FACTOR.mV.x).mV));
                const Vector3 lTorqueDamp = lvAt * lvfRollVelocity
                    * VecFloat(__vmulfp(mfMass.mV, VecFloat(KF_DART_BEHAVIOUR_TORQUE_DAMP_FACTOR.mV.x).mV));
                AddWorldSpaceTorque(lTorque - lTorqueDamp);
            }
            else
            {
                const VecFloat lvfValue = VecFloat(KF_DART_BEHAVIOUR_DAMPING_TIME.mV.x);
                const VecFloat lvfAirDampWhenTilted =
                    VecFloat(lvfTimeStep.mV.x / lvfValue.mV.x);

                // NOTE THE ASYMMETRY, IT IS THE CONSOLE'S: the roll bleed's three gates test the
                // roll component against lvLinearVelocityDotZAxis (v125), not the X-axis dot.
                const VecFloat lvfRollVelocity = VecFloat(vpu::Dot(lvAt, mAngularVelocity));
                if (__vmulfp(lvfRollVelocity.mV, lvLinearVelocityDotZAxis.mV).x > 0.0f)
                    mAngularVelocity = mAngularVelocity
                        - lvAt * VecFloat(__vmulfp(lvfRollVelocity.mV, lvfAirDampWhenTilted.mV));

                const VecFloat lvfRollTorque = VecFloat(vpu::Dot(lvAt, mTotalTorque));
                if (__vmulfp(lvfRollTorque.mV, lvLinearVelocityDotZAxis.mV).x > 0.0f)
                    mTotalTorque = mTotalTorque
                        - lvAt * VecFloat(__vmulfp(lvfRollTorque.mV, lvfAirDampWhenTilted.mV));

                const VecFloat lvfRollImpulse = VecFloat(vpu::Dot(lvAt, mTotalAngularImpulse));
                if (__vmulfp(lvfRollImpulse.mV, lvLinearVelocityDotZAxis.mV).x > 0.0f)
                    mTotalAngularImpulse = mTotalAngularImpulse
                        - lvAt * VecFloat(__vmulfp(lvfRollImpulse.mV, lvfAirDampWhenTilted.mV));
            }
        }

        // `stfs f30, 0x13D0(r30)` -- reached on EVERY tail path (including the take-off-roll-gated
        // skip): no force-feedback wheel spring while the car is in the air.
        mWheelFFSpring.mfStrength = 0.0f;
    }

    // -------------------------------------------------------------------------------------
    // @0x825CFD20  VehiclePhysics::UpdateFreezing -- FIDELITY: BLOCKED (structural skeleton only).
    //   The sleep/immobilise gate (findings doc Section 10). STRUCTURE: combine squared-speed tests
    //   (|mLinearVelocity|^2 + |mAngularVelocity|^2 vs small thresholds unk_82FB8460 / vcfsx-derived) with
    //   a control-idle test (controls stick sum (accel+steer) > 0 OR a control button byte) and a VIRTUAL
    //   base "is-asleep" query, then write the frozen flag (+0x70) -- gated by a control byte
    //   (controls+59 == 0), OR'd with a force-frozen byte (this+4342) and a flag (this[28]) -- and zero
    //   the velocity rows when frozen.
    //   WHY BLOCKED: faithful recovery needs (a) the BrnPlayerDriverControls field layout (stick/button
    //   offsets +4/+8/+59/+64) -- that type has only a forward decl, NO committed member layout; (b) a
    //   VIRTUAL base "is asleep" call ((*(vtable+20))(this)) -- this minimal slice models no vtable, so
    //   the virtual cannot be issued without inventing one; (c) the un-homed speed thresholds
    //   (unk_82FB8460); (d) several un-pinned this-offsets (the squared-speed source rows, this[28], the
    //   +4342 force-frozen byte). The masked-SIMD comparison routing is not recoverable store-for-store.
    //   A faithful body would require fabricating the control accessors + the vtable + the thresholds ->
    //   forbidden. No fabricated math emitted; the function is intentionally not declared in the header.
    // -------------------------------------------------------------------------------------

    // =======================================================================================
    // C07 boost/speed-match group: UpdateBoost / ApplyNormalBoostForce / ApplyBoostKickForce /
    //   UpdateSpeedMatch.  @0x825FACE8 / @0x825D30C8 / @0x825D3228 / @0x825D4AD8.
    //
    // All boost force = Mass * acceleration along the body forward axis (mTransform.zAxis @+0x30),
    // applied via the base ExternalPhysicsBody::AddLocalForce at a local-space point. mpAttribs
    // (+0x720) supplies Mass (mBaseAttribs.mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.x @+0x70) + the BoostAttribs lanes (+0x290..+0x2B0). The
    // boost-state timers live in mvSideForceMag_..._CurrentBoostKickTime (+0x1040): .y=TimeBoosting,
    // .z=TimeSinceLastBoostKick, .w=CurrentBoostKickTime. The heavy CgsDev::Assert mutual-exclusion
    // machinery in the two appliers is ELIDED (debug-build guards; no effect on output).
    //
    // FLAG (rodata): the boost speed FLOOR flt_8200426C (= 5.0 mph), the kick cooldown flt_82001D9C
    // (= 2.0 s) and the ratio numerator flt_82001C98 (= 1.0) are resolved constants (homed in sibling
    // TUs / the findings doc). flt_82001CC0 (the position/timer zero-init seed) is un-homed and carried
    // as a flagged-0 placeholder. kfMaxWheelieAngle / kfWheelieLimitDamping are image-pinned at
    // 0x82F2A264/0x82F2A268 as 11.0f and 0.15f respectively.
    // unk_82FB8A90 (the speed-match clamp) is NO LONGER a placeholder -- it is 50.0f; see the note
    // on UpdateSpeedMatch. The whole 0x82FB.... family reads zero in the image because those slots are
    // filled by an unexported static-initialiser block, not because their values are unrecoverable.
    // =======================================================================================

    // @0x825FACE8 (DWARF VehiclePhysics.cpp:4447). Boosts while the rear wheels grip and the car is below its boosted top speed;
    // from a slow start the boost opens with a kick whose length falls with the speed.
    void VehiclePhysics::UpdateBoost(BrnPlayerDriverControls* lpControls, const VecFloat lfTimeStep)
    {
        const VehicleAttribs::BoostAttribs* lpBoostAttribs = &mpAttribs->mBoostAttribs;
        bool lbRearWheelsHaveTraction = maWheels[eRearLeftWheel].IsOnGround() && maWheels[eRearRightWheel].IsOnGround();

        if (lpControls->mbBoost && mfSpeedMPH >= 5.0f && lbRearWheelsHaveTraction)
        {
            bool lbReachedMaxBoostSpeed = mfSpeedMPH >= lpBoostAttribs->GetMaxBoostSpeed() * lpControls->mfBoostMaxSpeedScale;
            if (!lbReachedMaxBoostSpeed)
            {
                const f32 KF_MIN_TIME_BETWEEN_BOOST_KICK = 2.0f;   // 0x82001D9C
                bool lbEnterBoostKick = GetTimeBoosting() == vpu::GetVecFloat_Zero()
                                           && GetTimeSinceLastBoostKick() > KF_MIN_TIME_BETWEEN_BOOST_KICK
                                           && mfSpeedMPH <= lpBoostAttribs->GetBoostKickMaxStartSpeed();
                if (lbEnterBoostKick)
                {
                    f32 lfSpeedMphFactor = 1.0f - mfSpeedMPH / lpBoostAttribs->GetBoostKickMaxStartSpeed();
                    lfSpeedMphFactor *= lfSpeedMphFactor;
                    SetCurrentBoostKickTime(lpBoostAttribs->GetBoostKickMaxTime() * lfSpeedMphFactor);
                    SetCurrentBoostKickTime(vpu::Clamp(GetCurrentBoostKickTime(), lpBoostAttribs->GetBoostKickMinTime(),
                                                       lpBoostAttribs->GetBoostKickMaxTime()));
                }

                mbInBoostKick = GetTimeBoosting() < GetCurrentBoostKickTime();
                if (mbInBoostKick)
                {
                    ApplyBoostKickForce(lfTimeStep);
                }
                else
                {
                    ApplyNormalBoostForce(lfTimeStep);
                }
            }

            SetTimeBoosting(GetTimeBoosting() + lfTimeStep);
        }
        else
        {
            SetTimeBoosting(vpu::GetVecFloat_Zero());
            SetCurrentBoostKickTime(vpu::GetVecFloat_Zero());
            SetTimeSinceLastBoostKick(GetTimeSinceLastBoostKick() + lfTimeStep);
        }
    }

    // @0x825D30C8  VehiclePhysics::ApplyNormalBoostForce (DWARF VehiclePhysics.cpp:4528)
    //   The steady push of the boost, at the back of the car and at the height its attributes give.
    void VehiclePhysics::ApplyNormalBoostForce(const VecFloat lfTimeStep)
    {
        CGS_ASSERT_AT(!mbInBoostKick, "!mbInBoostKick", CGS_ARTIST_SURFACE_FILE, 4530);

        if (mbAllWheelsHaveTraction)
        {
            Vector3 lForcePosLocal(0.0f, 0.0f, 0.0f);
            const Vector3 lForceDirWorld = mTransform.zAxis;
            const f32 lfForceMagnitude = mpAttribs->mBaseAttribs.GetMass() * mpAttribs->mBoostAttribs.GetNormalBoostAcceleration();

            lForcePosLocal.SetY(mpAttribs->mBoostAttribs.GetNormalBoostHeightOffset());
            lForcePosLocal.SetZ(-mHalfExtent.Z());

            AddLocalForce(lForceDirWorld * lfForceMagnitude, rw::physics::WORLD_SPACE, lForcePosLocal, rw::physics::BODY_SPACE);
        }

        SetTimeSinceLastBoostKick(GetTimeSinceLastBoostKick() + lfTimeStep);
        SetCurrentBoostKickTime(vpu::GetVecFloat_Zero());
    }

    // @0x825D3228  VehiclePhysics::ApplyBoostKickForce (DWARF VehiclePhysics.cpp:4588)
    //   The first kick of the boost at the back of the car. Past gfMaxWheelieAngle above the road the pitching up it causes
    //   is damped, in the spin the car has and in what this step adds to it.
    void VehiclePhysics::ApplyBoostKickForce(const VecFloat lfTimeStep)
    {
        CGS_ASSERT_AT(mbInBoostKick, "mbInBoostKick", CGS_ARTIST_SURFACE_FILE, 4590);

        SetTimeSinceLastBoostKick(vpu::GetVecFloat_Zero());

        Vector3 lForcePosLocal = vpu::GetVector3_Zero();
        const Vector3 lForceDirWorld = mTransform.zAxis;
        const VecFloat lfForceMagnitude = mpAttribs->mBaseAttribs.GetMass() * mpAttribs->mBoostAttribs.GetBoostKickAcceleration();

        lForcePosLocal.SetY(mpAttribs->mBoostAttribs.GetBoostKickHeightOffset());
        lForcePosLocal.SetZ(-mHalfExtent.Z());

        AddLocalForce(lForceDirWorld * lfForceMagnitude, rw::physics::WORLD_SPACE, lForcePosLocal, rw::physics::BODY_SPACE);

        const Wheel::RoadContact lRearRoadContact = maWheels[eRearLeftWheel].GetRoadContact();

        if (lRearRoadContact.mbIsOnGround)
        {
            const VecFloat lvfWheelieAngleAboveRoad = vpu::Dot(mTransform.zAxis, lRearRoadContact.mNormal);
            const VecFloat lvfSinMaxWheelieAngle = vpu::Sin(vpu::DegToRad(gfMaxWheelieAngle));

            if (lvfWheelieAngleAboveRoad > lvfSinMaxWheelieAngle)
            {
                const VecFloat lvfPitchVelocity = vpu::Dot(mTransform.xAxis, mAngularVelocity);
                const VecFloat lvfPitchTorque = vpu::Dot(mTransform.xAxis, mTotalTorque);
                const VecFloat lvfPitchImpulse = vpu::Dot(mTransform.xAxis, mTotalAngularImpulse);
                const VecFloat lvfWheelieDamping = gfWheelieLimitDamping;

                if (lvfPitchVelocity < 0.0f)
                {
                    mAngularVelocity -= mTransform.xAxis * lvfPitchVelocity * lvfWheelieDamping;
                }

                if (lvfPitchTorque < 0.0f)
                {
                    mTotalTorque -= mTransform.xAxis * lvfPitchTorque * lvfWheelieDamping;
                }

                if (lvfPitchImpulse < 0.0f)
                {
                    mTotalAngularImpulse -= mTransform.xAxis * lvfPitchImpulse * lvfWheelieDamping;
                }
            }
        }

        SetTimeSinceLastBoostKick(0.0f);
    }

    // @0x825D4AD8  VehiclePhysics::UpdateSpeedMatch (DWARF VehiclePhysics.cpp:6170)
    //   An AI driver told to match a speed gets it straight on the body and the wheels, by a limited amount per step.
    void VehiclePhysics::UpdateSpeedMatch(const BrnPlayerDriverControls* lpControls, const VecFloat lfTimestep)
    {
        if (mbAllWheelsHaveTraction && lpControls->GetType() == E_DRIVER_TYPE_AI)
        {
            const BrnAIDriverControls* lpAIDriver = static_cast<const BrnAIDriverControls*>(lpControls);

            if (lpAIDriver->mbDoSpeedMatch)
            {
                const VecFloat lfCurrentSpeed = vpu::Dot(mLinearVelocity, mTransform.zAxis);
                const VecFloat lfSpeedDiff = vpu::Clamp(lpAIDriver->mfSpeedMatchSpeed - lfCurrentSpeed,
                                                        -KF_MAX_SPEED_INCREASE_FOR_SPEED_MATCHING * lfTimestep,
                                                        KF_MAX_SPEED_INCREASE_FOR_SPEED_MATCHING * lfTimestep);

                const VecFloat lfDesiredSpeed = lfCurrentSpeed + lfSpeedDiff;

                const VecFloat lfDesiredFrontWheelSpeed = lfDesiredSpeed / maWheels[eFrontLeftWheel].GetRadius();
                const VecFloat lfDesiredRearWheelSpeed = lfDesiredSpeed / maWheels[eRearLeftWheel].GetRadius();

                maWheels[eFrontLeftWheel].SetAngularVelocity(lfDesiredFrontWheelSpeed);
                maWheels[eFrontRightWheel].SetAngularVelocity(lfDesiredFrontWheelSpeed);
                maWheels[eRearLeftWheel].SetAngularVelocity(lfDesiredRearWheelSpeed);
                maWheels[eRearRightWheel].SetAngularVelocity(lfDesiredRearWheelSpeed);

                mLinearVelocity += mTransform.zAxis * lfSpeedDiff;
            }
        }
    }

    // =====================================================================================
    // C06 steering / drift / handbrake group. Bodies for the signature steering+drift+handbrake
    // pipeline. The X360 build is dense VMX128; these are the de-SIMD'd named-member equivalents
    // against the drift state bank (+0xFE0..+0x1080) + the drift byte flags grown in the header.
    // The heavy CgsDev::Assert/StrStream "Invalid ... during drift" machinery and the per-phase
    // ExternalPhysicsBody::CheckState debug calls are ELIDED (debug-build guards, no output effect).
    //
    // Historical note: this block originally described several constants as un-homed zero
    // placeholders. Their values and consumers are now pinned below from Breaker image data/static
    // initialisers. In particular, unk_82014AC0..AF0 are the PPC compiler's inlined Pow
    // approximation coefficients, not source-level steering/drift tuning data.
    // =====================================================================================

    // File-static steering/drift gains, recovered from Breaker image data and initialiser thunks.
    // stru_8208F620 is plain readable .rdata and holds 1.1920929e-07 -- FLT_EPSILON. This is the one
    //   placeholder in this file whose zero really WAS harmless: a zero-vs-epsilon guard on a magnitude
    //   differs only for denormal inputs. Recording it as an honest negative rather than quietly
    //   "fixing" it, because the standing rule here is that a 0.0f placeholder is never inert -- and
    //   this is the documented exception, not a counter-example to the rule.
    static const f32  KF_DRIFT_STEER_EPSILON       = 1.1920929e-07f;  // stru_8208F620 == FLT_EPSILON
    // unk_82FB9020 = 0.785398185, and its NAME and VALUE are both confirmed by its initialiser:
    //   @0x82C5CA80 computes flt_82009B80 (45.0) * flt_8208F5F4 (0.0174532924 = deg->rad). It is
    //   literally 45 degrees in radians. GetSteeringAngle @0x825D4150 then loads it, XORs the sign
    //   mask and `vmaxfp`s against the negation -- a symmetric +/-45 degree clamp. At 0.0f the drift
    //   steering angle was left entirely unclamped (+/-pi instead of +/-pi/4).
    // THREE OF THE "un-homed" PLACEHOLDERS ABOVE ARE NOW RECOVERED (2026-08-03). All three read
    //    ZERO in the X360 image because they are .data slots filled at static-init time -- exactly the
    //    trap the gravity constant fell into -- so a literal scan of the export set could never find
    //    them. Read out of the IDB with headless IDA 9.3, from the initialisers themselves:
    //
    //  * flt_830180B0 is NOT a "drift slip-time gain" at all. Its initialiser is a DIVISION, not a
    //    splat, which is why even the static-init map (which only recognises the splat idiom) misses
    //    it:  0x82C6D0C0  f0 = flt_82001C98 (1.0f) ; f13 = flt_82F31928 (0.447039992f = MPH->m/s)
    //         0x82C6D0D4  fdivs f0, f0, f13 ; stfs f0, flt_830180B0     => 1/0.44704 = 2.2369363f
    //    i.e. it is **m/s -> MPH**. Its consumers say the same thing: BridgeWorldVehicleDataToGui,
    //    RaceCarEntityModuleDebugComponent::RenderHUD and three AI debug HUDs all read it. And in
    //    UpdateDriftState it converts the m/s speed parameter before comparing it against the SAME
    //    per-car attrib lane (mDriftAttribs.mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.x) that CheckForEnteringDrift compares mfSpeedMPH
    //    against -- one threshold, one unit, two directions. That is what identifies it by ROLE.
    //  * unk_82FB8AC0 <- flt_82094574 = 0.15f   (static-init splat @0x82C5C988)
    //  * unk_82FB9ED0 <- flt_82004A20 = 10.0f   (static-init splat @0x82C5C9B0)
    //    Both are still exit limits, but on DIFFERENT quantities than the committed names claimed --
    //    see UpdateDriftState below, whose guards were rebuilt from the asm this wave.
    static const f32  KF_MPS_TO_MPH_VEHICLEPHYSICS                = 2.2369363f;   // flt_830180B0 = 1/flt_82F31928
    // unk_82FB80F0 = 90.0. Its initialiser is NOT the splat idiom -- sub_82C5BE28 calls
    // CgsNumeric::CreateFloatVector(flt_82004F64), and flt_82004F64 is 90.0 (the third word of the
    // 0x82004F5C block). VALUE PROVED, ROLE NOT: nothing in this TU reads this constant today, so
    // the "drift-scale grow clamp" name is still the tree's prior guess and cannot be checked against
    // a consumer. Seated so the number stops being a lie; the NAME stays suspect.
    static const f32  KF_DRIFT_SCALE_GROW_LIMIT    = 90.0f;          // unk_82FB80F0 <- flt_82004F64
    static const f32  KF_HANDBRAKE_STOPPED_EPSILON = 1.1920928955078125e-07f; // stru_8208F620 lane 0 == FLT_EPSILON (UpdateHandBrake's "car has stopped" release arm, 0x825CFB0C)

    // @0x825D4028  VehiclePhysics::GetSteeringAngle (DWARF VehiclePhysics.cpp:5096)
    //   While the car slides, its wheels are shown turned towards the way it moves, more so the further it drifts.
    VecFloat VehiclePhysics::GetSteeringAngle() const
    {
        if (mu8DriftState == eDriftState_None || vpu::IsZero(mLinearVelocity))
        {
            return GetPackedSteeringAngle();
        }

        VecFloat lfExaggeratedSteer = GetPackedSteeringAngle();
        const Vector3 lVelDir = vpu::Normalize(mLinearVelocity);
        const VecFloat lfCosAngle = vpu::Clamp(vpu::Dot(lVelDir, mTransform.zAxis), vpu::GetVecFloat_NegativeOne(), vpu::GetVecFloat_One());
        VecFloat lfAngle = vpu::ACos(lfCosAngle);

        if (vpu::Dot(mTransform.xAxis, lVelDir) < vpu::GetVecFloat_Zero())
        {
            lfAngle = -lfAngle;
        }

        const VecFloat lfRatio = vpu::Clamp(vpu::Abs(GetDriftScale()), vpu::GetVecFloat_Zero(), vpu::GetVecFloat_One());
        lfExaggeratedSteer = lfAngle * lfRatio + lfExaggeratedSteer * (vpu::GetVecFloat_One() - lfRatio);

        return vpu::Clamp(lfExaggeratedSteer, -KVF_MAX_DRIFT_STEER_ANGLE, KVF_MAX_DRIFT_STEER_ANGLE);
    }

    // @0x825D34D8  VehiclePhysics::GetMaxSteeringAngleDuringDrift (DWARF VehiclePhysics.cpp:4863)
    //   While the car slides the wheels may turn as far as the slide angle asks, scaled by the steering and capped by the
    //   attributes, towards the side the car moves to. The steering control itself is not read.
    f32 VehiclePhysics::GetMaxSteeringAngleDuringDrift(f32 lfSteeringControl)
    {
        Vector3 lVelocityDirection;
        f32 lfSideVelocity;
        f32 lfSpeedMPS;
        f32 lfMaxSteeringAngle;

        lfSpeedMPS = vpu::Magnitude(mLinearVelocity);
        lVelocityDirection = mLinearVelocity / lfSpeedMPS;

        const f32 lfAngle = vpu::ACos(rw::math::fpu::Clamp<f32>(vpu::Dot(mTransform.zAxis, lVelocityDirection), -1.0f, 1.0f)) * vpu::Abs(GetSteering()) * 1.5f;
        const f32 lfMaxDriftAngleRad = vpu::DegToRad(mpAttribs->mSteeringAttribs.GetMaxAngle());

        lfMaxSteeringAngle = rw::math::fpu::Min(lfAngle, lfMaxDriftAngleRad);

        if (0.0f > vpu::Dot(lVelocityDirection, mTransform.xAxis))
        {
            lfMaxSteeringAngle *= -1.0f;
        }

        return lfMaxSteeringAngle;
    }

    // @0x825CFB70  VehiclePhysics::ModifyControlsForSteeringWheelInput (DWARF VehiclePhysics.cpp:842)
    //   A steering wheel's input goes through a quartic curve that keeps its sign, then the yaw is damped a little while the
    //   wheel is turned the same way. The caller has already tested mbIsSteeringWheel.
    void VehiclePhysics::ModifyControlsForSteeringWheelInput(BrnPlayerDriverControls* lpControls)
    {
        f32 lfSteering = lpControls->mfSteering;
        const f32 lfSign = rw::math::fpu::Sgn(lfSteering);

        lfSteering = lfSteering * lfSteering;
        lfSteering = rw::math::fpu::Clamp(lfSign * lfSteering * lfSteering * 1.25f, -1.0f, 1.0f);

        const VecFloat lvfYaw = vpu::Dot(mTransform.yAxis, mAngularVelocity);

        if (lvfYaw * lfSteering > 0.0f)
        {
            mAngularVelocity -= mTransform.yAxis * lvfYaw * KVF_COUNTER_STEER_DAMPENING_WITH_STEERING_WHEEL;
        }

        lpControls->mfSteering = lfSteering;
    }

    // @0x825CFC68  VehiclePhysics::ModifyControlsForDrift (DWARF VehiclePhysics.cpp:880)
    //   Remaps a sliding player's steering around the middle value the gas holds the drift at: the range towards the drift
    //   and the range against it each get their own scale. An AI driver steers the drift himself.
    void VehiclePhysics::ModifyControlsForDrift(BrnPlayerDriverControls* lpControls)
    {
        if (mu8DriftState != eDriftState_None && lpControls->GetType() != E_DRIVER_TYPE_AI)
        {
            const f32 lfDirection = rw::math::fpu::Select<f32>(rw::math::fpu::MaskScalarTemplate<f32>(mu8DriftState == eDriftState_FacingLeft), 1.0f, -1.0f);
            const f32 lfRange = lfDirection * lpControls->mfSteering;
            const f32 lfGas = lpControls->mfGas;

            const f32 lfMidSteering = mpAttribs->mDriftAttribs.GetCappedScale().GetFloat() * lfGas;
            const f32 lfLowSteeringRange = mpAttribs->mDriftAttribs.GetTimeToCapScale().GetFloat() + lfMidSteering;
            const f32 lfHighSteeringRange = 1.0f - lfMidSteering * lfGas;

            lpControls->mfSteering = lfDirection * (lfHighSteeringRange * rw::math::fpu::Max(0.0f, lfRange)
                                                    + lfLowSteeringRange * rw::math::fpu::Min(0.0f, lfRange)
                                                    + lfMidSteering);
        }
    }

    // @0x825B8220  VehiclePhysics::ExitDrift
    //   ⭐⭐ REWRITTEN LANE-EXACT 2026-08-24 (deform-land wave, drift bundle R1; blindfns audit
    //   leg 3/7, asm 0x825B8220..0x825B82B0 decoded mask-by-mask). The previous body had FIVE
    //   lane errors and one INVENTED store:
    //     wrote +0x1000.x (Spare)          -- console clears +0x1000.w (DriftScale)
    //     wrote +0x1020.w (TimeInFriction) -- console clears +0x1020.x (DesiredDriftAngleScale)
    //     wrote +0x1030.y = 1.0 (PushTime) -- console writes +0x1030.x = 1.0 (vcfsx 1): the
    //                                         LatDriftForceFactor LATCH (its only non-crash writer)
    //     wrote +0x1030.x = 0.0            -- ⛔ THE INVENTED KILL: with it, LatDriftForceFactor
    //                                         is 0 forever after the first drift ends (no other
    //                                         writer until crash/reset), and ApplyDriftLatForce's
    //                                         side force dies. DELETED.
    //     wrote +0x1040.w                  -- console clears +0x1040.x (SideForceMag)
    //     missed +0xEF0.z (CounterSteerSideMag) entirely.
    //   Console store set, in asm order: state=0; 1000.w=0; 1010.z=0; 1020.x=0; 1030.x=1.0;
    //   1030.w=0; 1040.x=0; EF0.z=0; flags=0xFF.
    void VehiclePhysics::ExitDrift()
    {
        mu8DriftState = eDriftState_None;                                                        // stb 0, +0x1352
        mvSpare_MaintainedSpeed_NeutralControlTime_DriftScale.SetW(rw::math::vpu::GetVecFloat_Zero());                          // +0x1000 mask1 (DriftScale)
        mvTimeToReachTargetDriftSlipRecip_StartSlip_TimeDrifting_BrakeScale.SetZ(rw::math::vpu::GetVecFloat_Zero());            // +0x1010 mask2 (TimeDrifting)
        mvDesiredDriftAngleScale_CappedDriftScale_DesiredDriftSlip_TimeInFrictionState.SetX(rw::math::vpu::GetVecFloat_Zero()); // +0x1020 mask8
        mvLatDriftForceFactor_DriftPushTime_MaxSteeringAngle_CurrentDriftAngle.SetX(rw::math::vpu::GetVecFloat_One());         // +0x1030 mask8 = vcfsx(1) -- the latch
        mvLatDriftForceFactor_DriftPushTime_MaxSteeringAngle_CurrentDriftAngle.SetW(rw::math::vpu::GetVecFloat_Zero());         // +0x1030 mask1 (CurrentDriftAngle)
        mvSideForceMag_TimeBoosting_TimeSinceLastBoostKick_CurrentBoostKickTime.SetX(rw::math::vpu::GetVecFloat_Zero());        // +0x1040 mask8
        mvSpeedOnLastCrashMPH_TimeCrashing_CounterSteerSideMag_Spare.SetZ(rw::math::vpu::GetVecFloat_Zero());                   // +0xEF0 mask2
        mDriftFlags.mu8DriftFlags = DriftFlags::KU_DRIFT_FLAG_DO_ALL;                            // stb 0xFF, +0x10F4
    }

    // @0x825FA268 (DWARF VehiclePhysics.cpp:3613). Starts a drift to the side the driver steers to and resets the drift's own state.
    void VehiclePhysics::EnterDrift(const BrnPlayerDriverControls* lpControls, f32 lfSpeedMPS, f32 lfDriftPushTime)
    {
        if (lpControls->mfSteering > 0.0f)
        {
            mu8DriftState = eDriftState_FacingLeft;
        }
        else
        {
            mu8DriftState = eDriftState_FacingRight;
        }

        SetDesiredDriftAngleScale(0.9f + vpu::Abs(GetSteering()) * 0.1f);

        if (GetTimeNotDrifting() < vpu::GetVecFloat_One())
        {
            SetCappedDriftScale(vpu::GetVecFloat_One());
        }
        else
        {
            SetCappedDriftScale(mpAttribs->mDriftAttribs.GetCappedScale());
        }

        SetMaintainedSpeed(lfSpeedMPS);
        SetDriftScale(vpu::GetVecFloat_Zero());
        SetPackedTimeDrifting(vpu::GetVecFloat_Zero());
        SetPropSpeedMaintainAlongZ(KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_Z);
        SetPropSpeedMaintainAlongVel(KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_VEL);
        SetDriftPushTime(lfDriftPushTime);
        SetDriftGasLetOffAmount(vpu::GetVecFloat_Zero());
        SetCurrentDriftAngle(vpu::GetVecFloat_Zero());
        SetSideForceMag(vpu::GetVecFloat_Zero());
        SetCounterSteerSideMag(vpu::GetVecFloat_Zero());
    }

    // @0x825CFA10  VehiclePhysics::UpdateHandBrake (DWARF VehiclePhysics.cpp:659)
    //   Latches the hand brake on past 0.1 of its input. It comes off again when released, once the car slides, has held it
    //   for KVF_TIME_TO_LOCK_HANDBRAKE_ON, or has stopped.
    void VehiclePhysics::UpdateHandBrake(const VecFloat lvfSimTimerTimeStep, f32 lfHandbrakeControl)
    {
        if (!mbHandBrake)
        {
            if (lfHandbrakeControl > 0.1f)
            {
                mbHandBrake = true;
                SetTimeHandbrakeHasBeenOn(vpu::GetVecFloat_Zero());
            }
            else
            {
                SetTimeSinceLastHandbrakePress(vpu::Min(GetTimeSinceLastHandbrakePress() + lvfSimTimerTimeStep, KVF_LAST_HANDBRAKE_TIME_MAX));
            }
        }
        else
        {
            SetTimeHandbrakeHasBeenOn(vpu::Min(GetTimeHandbrakeHasBeenOn() + lvfSimTimerTimeStep, KVF_LAST_HANDBRAKE_TIME_MAX));

            if (lfHandbrakeControl < 0.1f
                && (mu8DriftState != eDriftState_None
                    || GetTimeHandbrakeHasBeenOn() > KVF_TIME_TO_LOCK_HANDBRAKE_ON
                    || vpu::IsZero(mfSpeedMPH)))
            {
                mbHandBrake = false;
                SetTimeHandbrakeHasBeenOn(vpu::GetVecFloat_Zero());
                SetTimeSinceLastHandbrakePress(vpu::GetVecFloat_Zero());
            }
        }
    }

    // @0x825D2F78  VehiclePhysics::ApplyNaturalDriftForces (DWARF VehiclePhysics.cpp:4397)
    //   Lets the drift fade while its angle is past the natural limit, and turns the car out of it with the brake.
    void VehiclePhysics::ApplyNaturalDriftForces(const VecFloat lfTimeStep, const VecFloat lfDriftAngle,
                                                 const VecFloat lfFactor, const VecFloat lfGas,
                                                 const VecFloat lfBrake)
    {
        const VecFloat lfAngleForNoDecay = mpAttribs->mDriftAttribs.GetNaturalYawTorqueCutOffAngle();
        const VecFloat lfAbsDriftAngle = vpu::Abs(lfDriftAngle);

        if (lfAbsDriftAngle > lfAngleForNoDecay)
        {
            const VecFloat lfDecayFactor = mpAttribs->mDriftAttribs.GetNaturalDriftDecay() * lfFactor * lfTimeStep;

            if (0.0f < GetDriftScale())
            {
                SetDriftScale(GetDriftScale() - vpu::Min(lfDecayFactor, GetDriftScale()));
            }
            else
            {
                SetDriftScale(GetDriftScale() + vpu::Min(lfDecayFactor, -GetDriftScale()));
            }
        }

        VecFloat lvfTorque = mpAttribs->mDriftAttribs.GetNaturalYawTorque() * lfBrake;
        lvfTorque = vpu::Select(vpu::MaskScalar(mu8DriftState == eDriftState_FacingLeft), -lvfTorque, lvfTorque);

        AddWorldSpaceTorque(mTransform.yAxis * lvfTorque);
    }

    namespace
    {
   // the opt-in [drift] probe gate (BRN_DRIFT_PROBE), defined with the probe below
    }

    // @0x825D2270  VehiclePhysics::MaintainDriftSpeed (DWARF VehiclePhysics.cpp:4001)
    //   Pushes a drifting car on the gas back to the speed it had, partly along the car and partly along its movement, and
    //   never into the road. Any other car records its speed instead.
    void VehiclePhysics::MaintainDriftSpeed(const BrnPlayerDriverControls* lpControls, const Vector3 lDirection, const VecFloat lfSpeedMPS)
    {
        if (mDriftFlags.DoMaintainSpeed()
            && !(lfSpeedMPS > GetMaintainedSpeed())
            && mbAllWheelsHaveTraction
            && !(lpControls->mfGas < 0.3f)   // 0x82004740
            && !mbHandBrake
            && mAboveGroundTestResult.mbValid)
        {
            Vector3 lImpulse;
            const VecFloat lfRequiredMagnitude = (GetMaintainedSpeed() - lfSpeedMPS) * mpAttribs->mBaseAttribs.GetMass();

            lImpulse = lDirection * lfRequiredMagnitude * GetPropSpeedMaintainAlongZ();

            if (!vpu::IsZero(lfSpeedMPS))
            {
                lImpulse += mLinearVelocity / lfSpeedMPS * lfRequiredMagnitude * GetPropSpeedMaintainAlongVel();
            }

            CheckState(NULL);
            CGS_ASSERT_AT(mAboveGroundTestResult.mbValid, "mAboveGroundTestResult.mbValid", CGS_ARTIST_SURFACE_FILE, 4030);

            AddWorldSpaceImpulse(lImpulse - mAboveGroundTestResult.mIntersectionNormal * vpu::Dot(mAboveGroundTestResult.mIntersectionNormal, lImpulse));

            CGS_ASSERT_STREAM_AT(vpu::IsValid(mTotalLinearImpulse),
                                 "Invalid total linear impulse during drift: MaintainedSpeed = " << static_cast<f32>(GetMaintainedSpeed())
                                     << ", SpeedMPS = " << lfSpeedMPS.GetFloat()
                                     << ", PropSpeedMaintainAlongZ = " << static_cast<f32>(GetPropSpeedMaintainAlongZ())
                                     << ", PropSpeedMaintainAlongVel = " << static_cast<f32>(GetPropSpeedMaintainAlongVel()),
                                 CGS_ARTIST_SURFACE_FILE, 4036);
            CheckState(NULL);
        }
        else
        {
            SetMaintainedSpeed(lfSpeedMPS);
        }
    }

    // @0x825FA448 (DWARF VehiclePhysics.cpp:3882). A drift starts from the brake with some steering, on the driver's request, or by
    // itself once all four tyres have let go at a moderate slip angle and yaw.
    void VehiclePhysics::CheckForEnteringDrift(const BrnPlayerDriverControls* lpControls, f32 lfAbsSteering, f32 lfAbsDriftScale,
                                               f32 lfSpeedMPS, const VecFloat lfTimeStep)
    {
        bool lbAIAllowingDrift = lpControls->GetType() != E_DRIVER_TYPE_AI
                              || !static_cast<const BrnAIDriverControls*>(lpControls)->mbForceComeOutOfDrift;

        if (mu8DriftState == eDriftState_None && !mbHandBrake && mbAllWheelsHaveTraction
            && mfSpeedMPH > mpAttribs->mDriftAttribs.GetMinSpeedForDrift()
            && mi8NumWorldCollisions == 0 && lbAIAllowingDrift
            && GetTimeSinceLastHandbrakePress() > KVF_HANDBRAKE_OFF_TIME_TO_ALLOW_DRIFT)
        {
            bool lbStabbedBrake = lpControls->mfBrake > 0.1f;   // 0x82004014

            if ((lbStabbedBrake && lfAbsSteering > 0.1f) || lpControls->mbForceDrift)
            {
                SetSteering(lpControls->mfSteering);
                SetPrevSteering(GetSteering());
                SetPackedSteeringAngle(GetSteering() * vpu::DegToRad(-GetMaxSteeringAngle() * 1.5f));   // 0x820945DC
                EnterDrift(lpControls, lfSpeedMPS, mpAttribs->mDriftAttribs.GetDriftPushTime());
                return;
            }

            static f32 KF_MAX_YAW_FOR_NATURAL_DRIFT = 2.0f;          // 0x82F2A518
            static f32 KF_MIN_COS_ANGLE_FOR_NATURAL_DRIFT = 0.985f;  // 0x82F2A51C
            static f32 KF_MAX_COS_ANGLE_FOR_NATURAL_DRIFT = 0.76f;   // 0x82F2A520

            if (maWheels[eFrontLeftWheel].mbBrokenAdhesiveLimit && maWheels[eFrontRightWheel].mbBrokenAdhesiveLimit
                && maWheels[eRearLeftWheel].mbBrokenAdhesiveLimit && maWheels[eRearRightWheel].mbBrokenAdhesiveLimit)
            {
                Vector3 lVelocityDirection = mLinearVelocity / lfSpeedMPS;
                f32 lfCosSlipAngle = vpu::Dot(lVelocityDirection, mTransform.zAxis);
                f32 lfYawSpeed = vpu::Abs(vpu::Dot(mAngularVelocity, mTransform.yAxis));

                if (lfCosSlipAngle > KF_MAX_COS_ANGLE_FOR_NATURAL_DRIFT && lfCosSlipAngle < KF_MIN_COS_ANGLE_FOR_NATURAL_DRIFT
                    && lfYawSpeed < KF_MAX_YAW_FOR_NATURAL_DRIFT)
                {
                    EnterDrift(lpControls, lfSpeedMPS, 0.0f);
                }
            }
        }
    }

    // @0x8261F728  VehiclePhysics::UpdateDriftState
    //   The drift state machine. Runs CheckForEnteringDrift (a straight pass-through of all five
    //   arguments -- `bl` at 0x8261F73C with r3/r4/f1/f2/f3/v1 untouched), then a battery of
    //   ExitDrift guards while drifting (mu8DriftState != 0 AND controls.mbForceDrift (+0x3E) NOT
    //   set -- 0x8261F74C reads r31 == controls).
    //
    // REBUILT FROM THE ASM 2026-08-03. The committed guard battery was written before the three
    //   .data constants below were recoverable, and six of its ten guards named the WRONG register,
    //   the WRONG lane, or a quantity the function never touches. What the X360 actually does, in
    //   asm order, with every threshold now homed:
    //     1. 0x8261F758  TimeHandbrakeHasBeenOn (+0x1080 .z) >  0.15f      (unk_82FB8AC0)
    //     2. 0x8261F78C  mbHandBrake && 0.5f > TimeSinceLastHandBrake (+0x1080 .w)
    //     3. 0x8261F7C0  TimeInDriftWithStaticFriction (+0x1080 .y) = allAdhesive ? t + dt : 0
    //     4. 0x8261F844  TimeDrifting (+0x1010 .z) > 1.0f && (3) > 0.0625f
    //     5. 0x8261F890  mi8NumWorldCollisions > 0 ; miNumCollisions > 0
    //     6. 0x8261F8AC  mDriftAttribs.mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.x > lfSpeedMPS * KF_MPS_TO_MPH_VEHICLEPHYSICS
    //     7. 0x8261F900  TimeWithoutTraction (+0x1060 .z) > 1.0f       (ungated)
    //     8. 0x8261F94C  !mAboveGroundTestResult.mbValid
    //     9. 0x8261F958  10.0f > mfSpeedMPH                            (unk_82FB9ED0)
    //    10. 0x8261F984  the steering-crossed-centre pair, on a slip computed HERE
    //   Retired with this rewrite: a "drift slip too small" guard on +0x1020 .y, an "airborne too
    //   long" guard on +0x1060 .w, a steering^4 compare, and a "DesiredDriftSlip > 1.0" guard. None
    //   of those four registers/lanes is read by this function at all -- there is no +0x1020 access
    //   anywhere in 0x8261F728..0x8261FAA8.
    //
    // Guard 3 is the reason the dropped `VecFloat` mattered: it is the ONLY consumer of the
    //   time-step in the whole drift family, and with the parameter missing it had been written as a
    //   `(void)` no-op. `vsel` selects between {0,0,0,0} and {~0,~0,~0,~0} -- the two halves of the
    //   static-init table at unk_8327F240 (0x82C74368), read out of the IDB -- so it is a plain
    //   conditional select, not a blend.

    // ---- [drift] PC bring-up instrument -- DELETE WHEN drift entry/exit is proven 1:1 -----------
    // OPT-IN (BRN_DRIFT_PROBE=1, flow_run.ps1 -DiagEnv "BRN_DRIFT_PROBE=1"). Prints BOTH SIDES of
    // every compare CheckForEnteringDrift / UpdateDriftState make, every frame the brake or the
    // steering is past the 0.1 dead zone or a drift is latched (else every 60th frame), plus the
    // guard id of every ExitDrift the battery fires. A verdict-only print has lied to three waves;
    // this one prints the operands. Nothing here is console state.


    // @0x8261F728 (DWARF VehiclePhysics.cpp:3787).
    void VehiclePhysics::UpdateDriftState(const BrnPlayerDriverControls* lpControls, f32 lfAbsSteering, f32 lfAbsDriftScale,
                                          f32 lfSpeedMPS, const VecFloat lfTimeStep)
    {
        CheckForEnteringDrift(lpControls, lfAbsSteering, lfAbsDriftScale, lfSpeedMPS, lfTimeStep);

        if (mu8DriftState != eDriftState_None && !lpControls->mbForceDrift)
        {
            if (GetTimeHandbrakeHasBeenOn() > KVF_TIME_FOR_HANDBRAKE_TO_EXIT_DRIFT
                || (mbHandBrake && GetTimeSinceLastHandbrakePress() < vpu::GetVecFloat_Half()))
            {
                ExitDrift();
                return;
            }

            const vpu::MaskScalar lbNoAdhesiveLimit(!maWheels[eFrontLeftWheel].mbBrokenAdhesiveLimit
                                                    && !maWheels[eFrontRightWheel].mbBrokenAdhesiveLimit
                                                    && !maWheels[eRearLeftWheel].mbBrokenAdhesiveLimit
                                                    && !maWheels[eRearRightWheel].mbBrokenAdhesiveLimit);
            SetTimeInDriftWithStaticFriction(vpu::Select(lbNoAdhesiveLimit, lfTimeStep + GetTimeInDriftWithStaticFriction(),
                                                         vpu::GetVecFloat_Zero()));

            if (GetPackedTimeDrifting() > vpu::GetVecFloat_One()
                && GetTimeInDriftWithStaticFriction() > vpu::GetVecFloat_Half() * vpu::GetVecFloat_Half()
                                                        * vpu::GetVecFloat_Half() * vpu::GetVecFloat_Half())
            {
                ExitDrift();
                return;
            }

            if (mi8NumWorldCollisions > 0
                || miNumCollisions > 0
                || CgsCore::KF_MPS_TO_MPH * lfSpeedMPS < mpAttribs->mDriftAttribs.GetMinSpeedForDrift()
                || GetTimeInAir() > 1.0f
                || !mAboveGroundTestResult.mbValid
                || mfSpeedMPH < KVF_MIN_DRIFT_SPEED_MPH)
            {
                ExitDrift();
                return;
            }

            Vector3 lDriftVector = mLinearVelocity / lfSpeedMPS;
            f32 lfCosDriftAngle = vpu::Dot(lDriftVector, mTransform.xAxis);

            if ((mu8DriftState == eDriftState_FacingLeft || mu8DriftState == eDriftState_FacingRight)
                && GetPackedTimeDrifting() > 0.5f)
            {
                if (mu8DriftState == eDriftState_FacingRight)
                {
                    if (lfCosDriftAngle >= -0.01f /* 0x8201FDB8 */ && lpControls->mfSteering >= -0.005f /* 0x82058304 */)
                    {
                        ExitDrift();
                    }
                }
                else
                {
                    if (lfCosDriftAngle <= 0.01f /* 0x82002138 */ && lpControls->mfSteering <= 0.005f /* 0x8200CE04 */)
                    {
                        ExitDrift();
                    }
                }
            }
        }
    }

    // @0x825FA748 (DWARF VehiclePhysics.cpp:4057). Steering, gas and brake build the drift scale up or take it back; without
    // steering, and below the drift speed, the natural forces straighten the car out.
    void VehiclePhysics::UpdateDriftScale(const BrnPlayerDriverControls* lpControls, f32 lfAbsSteering, f32 lfAbsDriftScale,
                                          const VecFloat lfTimeStep)
    {
        bool lbForceOutOfDrift = false;
        if (lpControls->GetType() == E_DRIVER_TYPE_AI)
        {
            lbForceOutOfDrift = static_cast<const BrnAIDriverControls*>(lpControls)->mbForceComeOutOfDrift;
        }
        bool lbCounterSteering = GetDriftScale() * lpControls->mfSteering < 0.0f;

        Vector3 lLinearVelocityDir = vpu::Normalize(mLinearVelocity);
        f32 lfDriftAngle = vpu::AngleBetweenVectors(mTransform.zAxis, lLinearVelocityDir, mTransform.yAxis);
        lfDriftAngle = vpu::RadToDeg(lfDriftAngle);
        if (lfDriftAngle > 180.0f)
        {
            lfDriftAngle -= 360.0f;
        }

        if (mfSpeedMPH > mpAttribs->mDriftAttribs.GetMinSpeedForDrift() && !lbForceOutOfDrift)
        {
            if (lfAbsSteering > 0.1f)
            {
                VecFloat lfDriftScaleDelta;
                if (lbCounterSteering)
                {
                    VecFloat lfSlipAngleRatio = lfDriftAngle / CgsNumeric::GetVecFloat_90();
                    lfSlipAngleRatio = vpu::Abs(vpu::Clamp(lfSlipAngleRatio, vpu::GetVecFloat_NegativeOne(), vpu::GetVecFloat_One()));
                    lfDriftScaleDelta = GetSteering() * lpControls->mfBrake * mpAttribs->mDriftAttribs.GetBrakingDriftScaleFactor()
                                      + GetSteering() * mpAttribs->mDriftAttribs.GetCounterSteeringDriftScaleFactor()
                                        * (mpAttribs->mDriftAttribs.GetBaseCounterSteeringDriftScaleFactor() + lfSlipAngleRatio * lfSlipAngleRatio)
                                        * (GetSteering() * GetSteering());
                    SetDriftScale(GetDriftScale() + lfDriftScaleDelta * lfTimeStep);
                }
                else
                {
                    lfDriftScaleDelta = GetSteering() * mpAttribs->mDriftAttribs.GetSteeringDriftScaleFactor()
                                      + GetSteering() * lpControls->mfGas * mpAttribs->mDriftAttribs.GetGasDriftScaleFactor()
                                      + GetSteering() * lpControls->mfBrake * mpAttribs->mDriftAttribs.GetBrakingDriftScaleFactor();
                    ApplyDriftScaleInc(lfDriftScaleDelta * lfTimeStep);
                }
            }
            else
            {
                ApplyNaturalDriftForces(lfTimeStep, lfDriftAngle, 1.0f, lpControls->mfGas, lpControls->mfBrake);
            }

            const VecFloat lfDecayFactor = vpu::Min(vpu::GetVecFloat_One() - lpControls->mfGas, vpu::GetVecFloat_One() - lpControls->mfBrake);
            ApplyNaturalDriftForces(lfTimeStep, lfDriftAngle, lfDecayFactor, lpControls->mfGas, lpControls->mfBrake);
        }
        else
        {
            ApplyNaturalDriftForces(lfTimeStep, lfDriftAngle, 1.0f, lpControls->mfGas, lpControls->mfBrake);
        }
    }

    // DWARF VehiclePhysics.cpp:4154; ARTIST expands it in UpdateDriftScale (0x825FAB94..0x825FABC4). The scale grows on the side of
    // the increment and never beyond the steering.
    void VehiclePhysics::ApplyDriftScaleInc(const VecFloat lvfDriftScaleInc)
    {
        SetDriftScale(vpu::Max(vpu::Min(GetDriftScale() * vpu::Sgn(lvfDriftScaleInc) + vpu::Abs(lvfDriftScaleInc), vpu::Abs(GetSteering())),
                               vpu::GetVecFloat_Zero())
                      * vpu::Sgn(lvfDriftScaleInc));
    }

    // @0x825D25A0  VehiclePhysics::ApplyDriftYaw (DWARF VehiclePhysics.cpp:4195)
    //   Turns a drifting car. The drift itself turns it by a curve over its scale until it reaches the largest angle: one
    //   steered straight turns back out of it, one steered turns with the steering, by another factor against the drift.
    //   Letting go of the gas gives a kick on top.
    void VehiclePhysics::ApplyDriftYaw(const BrnPlayerDriverControls* lpControls,
                                       const VecFloat lfAbsSteering, const VecFloat lfAbsDriftScale)
    {
        const Vector3 lLinearVelocityDir = vpu::Normalize(mLinearVelocity);
        VecFloat lfDriftAngle = vpu::AngleBetweenVectors(mTransform.zAxis, lLinearVelocityDir, mTransform.yAxis);

        lfDriftAngle = vpu::RadToDeg(lfDriftAngle);
        if (lfDriftAngle > 180.0f)
        {
            lfDriftAngle -= 360.0f;
        }

        SetDriftGasLetOffAmount(rw::math::fpu::Max<VecFloat>(vpu::GetVecFloat_One() - lpControls->mfGas, GetDriftGasLetOffAmount()));

        if (!vpu::IsZero(GetDriftScale()) && mDriftFlags.DoApplyTorque())
        {
            VecFloat lrTorque(0.0f);

            if (vpu::Abs(lfDriftAngle) < mpAttribs->mDriftAttribs.GetMaxDriftAngle())
            {
                lrTorque = mpAttribs->mDriftAttribs.mDriftScaleToYawTorque.GetInterped(vpu::Abs(GetDriftScale()));

                if (lfAbsSteering < 0.1f)
                {
                    if (GetDriftScale() > 0.0f)
                    {
                        lrTorque *= -1.0f;
                    }

                    if (lfAbsDriftScale < mpAttribs->mDriftAttribs.GetDriftTorqueFallOff())
                    {
                        lrTorque *= vpu::Sqrt(lfAbsDriftScale * (1.0f / mpAttribs->mDriftAttribs.GetDriftTorqueFallOff()));
                    }
                }
                else
                {
                    lrTorque *= -GetSteering() * vpu::Abs(GetSteering());

                    const bool lbCounterSteering = GetDriftScale() * GetSteering() < 0.0f;
                    if (lbCounterSteering)
                    {
                        lrTorque *= mpAttribs->mDriftAttribs.GetCounterSteerTorqueScaleFactor();
                    }
                }
            }

            const VecFloat lfTorqueFromGas = mpAttribs->mDriftAttribs.GetTorqueKickFromGasLetOff() * lpControls->mfGas * GetDriftGasLetOffAmount() * -GetSteering();
            lrTorque += lfTorqueFromGas * (vpu::GetVecFloat_One() - lpControls->mfGas);

            AddWorldSpaceTorque(mTransform.yAxis * lrTorque);
        }
    }

    // @0x825D2B20  VehiclePhysics::ApplyDriftLatForce (DWARF VehiclePhysics.cpp:4281)
    //   Pushes a drifting car sideways. The push grows with the drift and with the speed and falls off past a drift angle; a
    //   car that yaws the way it is steered gets more of it, which fades again over time.
    void VehiclePhysics::ApplyDriftLatForce(const VecFloat lfAbsDriftScale, const VecFloat lvfSpeedMPS,
                                            const VecFloat lvfSteering, const VecFloat lvfBrake,
                                            const VecFloat lvfGas, const VecFloat lvfTimeStep)
    {
        Vector3 lVelDir;
        VecFloat lfAngle;
        VecFloat lfCosAngle;
        VecFloat lfRatio;

        lVelDir = vpu::Normalize(mLinearVelocity);
        lfCosAngle = vpu::Clamp(vpu::Dot(lVelDir, mTransform.zAxis), vpu::GetVecFloat_NegativeOne(), vpu::GetVecFloat_One());
        lfAngle = vpu::ACos(lfCosAngle);
        SetCurrentDriftAngle(vpu::RadToDeg(lfAngle));

        VecFloat lfSideForceMag;
        VecFloat lfSideForceFactor;

        const VecFloat lfMaxSteeringAngle = mpAttribs->mDriftAttribs.GetSideForcePeakDriftAngle();
        lfRatio = vpu::Min(lfAbsDriftScale, mpAttribs->mDriftAttribs.GetSideForceDriftScaleCutOff()) / mpAttribs->mDriftAttribs.GetSideForceDriftScaleCutOff();

        if (!vpu::IsZero(mLinearVelocity))
        {
            lfSideForceFactor = lfRatio
                * (vpu::GetVecFloat_One()
                   - vpu::Clamp(vpu::Abs(GetCurrentDriftAngle()) - lfMaxSteeringAngle, vpu::GetVecFloat_Zero(), mpAttribs->mDriftAttribs.GetSideForceDriftAngleCutOff() - lfMaxSteeringAngle)
                         / (mpAttribs->mDriftAttribs.GetSideForceDriftAngleCutOff() - lfMaxSteeringAngle));
        }
        else
        {
            lfSideForceFactor = vpu::GetVecFloat_Zero();
        }

        VecFloat lfSpeedRatio;
        if (mpAttribs->mDriftAttribs.GetMinSpeedForDrift() < mpAttribs->mDriftAttribs.GetSideForceDriftSpeedCutOff())
        {
            lfSpeedRatio = (vpu::Clamp(mfSpeedMPH, mpAttribs->mDriftAttribs.GetMinSpeedForDrift(), mpAttribs->mDriftAttribs.GetSideForceDriftSpeedCutOff()) - mpAttribs->mDriftAttribs.GetMinSpeedForDrift())
                           / (mpAttribs->mDriftAttribs.GetSideForceDriftSpeedCutOff() - mpAttribs->mDriftAttribs.GetMinSpeedForDrift());
        }
        else
        {
            lfSpeedRatio = vpu::GetVecFloat_One();
        }

        lfSideForceFactor = lfSideForceFactor * (vpu::Clamp(lfSpeedRatio, vpu::GetVecFloat_Zero(), vpu::GetVecFloat_One()) * GetLatDriftForceFactor());

        const VecFloat lvfYaw = vpu::Dot(mAngularVelocity, mTransform.yAxis);

        if (lvfSteering * lvfYaw > vpu::GetVecFloat_Zero())
        {
            const VecFloat lvfMaxPowerSlideFactor = mpAttribs->mDriftAttribs.GetMaxPowerSlideFactor() * vpu::Abs(GetDriftScale());

            SetCounterSteerSideMag(rw::math::fpu::Max<VecFloat>(GetCounterSteerSideMag(),
                                                                lvfMaxPowerSlideFactor * vpu::Clamp(vpu::Abs(lvfYaw) * vpu::GetVecFloat_Half(), vpu::GetVecFloat_Zero(), vpu::GetVecFloat_One())));
        }

        SetCounterSteerSideMag(rw::math::fpu::Max<VecFloat>(GetCounterSteerSideMag() - lvfTimeStep * vpu::GetVecFloat_Two(), vpu::GetVecFloat_Zero()));

        SetSideForceMag(vpu::Min(lfSideForceFactor * (vpu::GetVecFloat_One() + GetCounterSteerSideMag()), KVF_MAX_POWER_SLIDE_FACTOR)
                        * mpAttribs->mBaseAttribs.GetMass() * mpAttribs->mDriftAttribs.GetSideForceMagnitude());

        if (mu8DriftState == eDriftState_FacingLeft)
        {
            lfSideForceMag = GetSideForceMag();
        }
        else
        {
            lfSideForceMag = -GetSideForceMag();
        }

        Vector3 lImpulse;

        CGS_ASSERT_AT(mAboveGroundTestResult.mbValid, "mAboveGroundTestResult.mbValid", CGS_ARTIST_SURFACE_FILE, 4371);

        lImpulse = mTransform.xAxis * lfSideForceMag;
        lImpulse -= mAboveGroundTestResult.mIntersectionNormal * vpu::Dot(mAboveGroundTestResult.mIntersectionNormal, lImpulse);
        AddWorldSpaceForce(lImpulse);
    }

    // @0x8261FAB0 (DWARF VehiclePhysics.cpp:3961).
    void VehiclePhysics::ApplyDriftForces(const BrnPlayerDriverControls* lpControls, f32 lfAbsSteering,
                                          f32 lfAbsDriftScale, f32 lfSpeedMPS, const VecFloat lfTimeStep)
    {
        CheckState(NULL);
        MaintainDriftSpeed(lpControls, mTransform.zAxis, lfSpeedMPS);
        CheckState(NULL);
        UpdateDriftScale(lpControls, lfAbsSteering, lfAbsDriftScale, lfTimeStep);
        CheckState(NULL);
        ApplyDriftYaw(lpControls, lfAbsSteering, lfAbsDriftScale);
        CheckState(NULL);

        if (mbAllWheelsHaveTraction && mAboveGroundTestResult.mbValid && !mbHandBrake)
        {
            ApplyDriftLatForce(lfAbsDriftScale, lfSpeedMPS, lpControls->mfSteering, lpControls->mfBrake, lpControls->mfGas, lfTimeStep);
        }

        CheckState(NULL);
    }

    // @0x8262E200 (DWARF VehiclePhysics.cpp:3689).
    void VehiclePhysics::UpdateDrift(const BrnPlayerDriverControls* lpControls, const VecFloat lfTimeStep)
    {
        const f32 lfAbsSteering = vpu::Abs(GetSteering());
        const f32 lfAbsDriftScale = vpu::Abs(GetDriftScale());
        const f32 lfSpeedMPS = vpu::Magnitude(mLinearVelocity);

        CheckState(NULL);
        UpdateDriftState(lpControls, lfAbsSteering, lfAbsDriftScale, lfSpeedMPS, lfTimeStep);
        CheckState(NULL);

        if (mu8DriftState != eDriftState_None)
        {
            VecFloat lvfDriftSidewaysDamping;
            VecFloat lvfDriftAngularDamping;

            IncPackedTimeDrifting(lfTimeStep);
            CheckState(NULL);

            lvfDriftAngularDamping = vpu::Pow(mpAttribs->mDriftAttribs.GetDriftAngularDamping(), KVF_60_HTZ * lfTimeStep);
            mAngularVelocity -= mTransform.yAxis * (lvfDriftAngularDamping * vpu::Dot(mAngularVelocity, mTransform.yAxis));
            CheckState(NULL);

            lvfDriftSidewaysDamping = vpu::Pow(mpAttribs->mDriftAttribs.GetDriftSidewaysDamping(), KVF_60_HTZ * lfTimeStep);
            mLinearVelocity -= mTransform.xAxis * (lvfDriftSidewaysDamping * vpu::Dot(mLinearVelocity, mTransform.xAxis));
            CheckState(NULL);

            if (mbAllWheelsHaveTraction)
            {
                CheckState(NULL);
                ApplyDriftForces(lpControls, lfAbsSteering, lfAbsDriftScale, lfSpeedMPS, lfTimeStep);
                CheckState(NULL);
            }
        }
        else
        {
            IncPackedTimeDrifting(-lfTimeStep);

            if (mfSpeedMPH > mpAttribs->mBaseAttribs.GetLowSpeedDrivingMPH() && !mbHandBrake)
            {
                const f32 lfDampeningFactor = vpu::Min<f32>((mfSpeedMPH - mpAttribs->mBaseAttribs.GetLowSpeedDrivingMPH())
                                                            / (mpAttribs->mBaseAttribs.GetMaxSpeed() - mpAttribs->mBaseAttribs.GetLowSpeedDrivingMPH()), 1.0f);
                mAngularVelocity -= mTransform.yAxis * vpu::Dot(mTransform.yAxis, mAngularVelocity)
                                    * (mpAttribs->mBaseAttribs.GetHighSpeedAngularDamping() * lfDampeningFactor);
            }
        }
    }

    // ============================ C03 suspension/downforce/weight group ============================

    // ---- [wsus] PC bring-up instrument -- DELETE-WHEN the kerb response is proven 1:1 ------------
    // OPT-IN (BRN_WHEEL_SUS_PROBE=1, flow_run.ps1 -DiagEnv BRN_WHEEL_SUS_PROBE=1). NOT console code.
    // Off by default: the latch reads 0 once and every print is unreachable thereafter.
    //
    // WHY. The kerb wave (2026-09-02, kerbw_r1..r4) proved the world-contact path applies NO body
    // impulse at a kerb; the one sharp event on film (6.2 mph lost in ONE frame at the frame the
    // front wheel mounted) had zero solver impulses behind it and therefore lives in THIS chain --
    // ApplyWheelWeight -> UpdateSuspensionSprings -> ApplySuspensionForces -> UpdateWheels' tyre
    // pass -> UpdateSuspensionPostSimulation. No existing probe sees it: [traction] prints only the
    // hit height (no normal, no spring state) and [tyre] prints every 20th call. This prints, for
    // the PLAYER car only, EVERY physics step:
    //   [wsus]      per frame: pose, velocity, mph, angular velocity, air/crash/world-collision state
    //   [wsus-w]    per wheel: ground flags, hit position + NORMAL, line distance, wheel y vs the
    //               streamed seat and both travel stops, the spring's eight lanes after the
    //               integrate, and the mass-on-wheel lane
    //   [wsus-t]    per wheel, after UpdateWheels: tyre long/lat force (pre-cone / post-cone), slip,
    //               wheel spin vs road speed
    //   [wsus-post] per frame, UpdateSuspensionPostSimulation: the compressed-spring flags, the
    //               deepest penetration and its normal, the body translation applied
    //   [wsus-rep]  the first-loop "wheel above its plane" repair, when it fires
    //   [wsus-imp]  each inanimate-world recovery impulse, with the normal velocity it answered
    //   [wsus-attr] every 600 frames: the suspension attribs the maths above consumes
    // Budget-limited and SAYS SO when the budget runs out -- a silent stop reads exactly like
    // "nothing happened". All numbers are the members the console reads, printed unmodified.


    // ---- [susv] THE POST-SIM VELOCITY LEDGER -- DELETE-WHEN-STABLE -------------------------------
    // OPT-IN (BRN_SUSV_PROBE=<metres per second>, flow_run.ps1 -DiagEnv BRN_SUSV_PROBE=1). NOT
    // console code. Unset => the latch reads 0 once and every print below is unreachable.
    //
    // ⭐ WHY IT EXISTS. One one-step velocity drop in this campaign is still unexplained: the
    // st_scoutB f1011->f1012 event, 9.45 m/s lost in a single 16.67 ms step at 28 mph, with
    // `crash 0` on every surrounding frame and NO impulse on either solver arm. Every other
    // one-step drop is now attributed (car-on-car traffic contacts, proven with a call-site tag).
    // The closed mechanism list leaves exactly one function unwatched --
    // VehiclePhysics::UpdateSuspensionPostSimulation @0x825F6BB0 -- and it holds TWO writers that
    // leave no accumulator entry, no contact and no counter:
    //   * StabiliseAfterHardLanding @0x825D1890, which OVERWRITES the velocity directly:
    //       v -= agNormal * (dot(v, agNormal) * pow(damp, dt*60))
    //   * the mi8NumWorldCollisions == 0 recovery impulses (restitution -0.7 @0x8208FB10)
    // ⭐⭐ AND A PROBE CAN WATCH HALF A SOLVER. This one states its coverage on its face: it is a
    // LEDGER, printing mLinearVelocity at every boundary INSIDE the function, so the residual
    // column ("other") is the honest name for anything the named stages do not account for. It
    // does NOT see writers outside this function; [dv] and the contact probes cover those.
    //
    // Threshold-gated on the WHOLE-FUNCTION |dv| so an ordinary step prints nothing: the value of
    // BRN_SUSV_PROBE is that threshold in m/s (a bare "1" means 1.0 m/s). One line per crossing.

    // ---- end [susv] helpers ---------------------------------------------------------------------
    // ---- end [wsus] helpers ---------------------------------------------------------------------

// [clean] UpdateSuspension  @0x8261F698
    // @0x8261F698  BrnPhysics::Vehicle::VehiclePhysics::UpdateSuspension  (virtual)
    //   The driving-path suspension spine. The X360 first advances the hard-landing timer: it loads the
    //   +0x4208 register (= the +0x1070 drift-bank register, mvTimeSinceHardLanding_...), splats its .x
    //   lane and adds dt (vspltw v0,v0,0 ; vaddfp v0,v0,v127 ; vrlimi128 lane0 ; stvx128) -- i.e.
    //   TimeSinceHardLanding += dt. It then runs the four suspension phases in order, snapshotting the
    //   +0x50 weight register into the +4912 mirror between UpdateSuspensionSprings and
    //   CalculateWeightTransfer (lvx128 r31,0x50 ; stvx128 r31,4912).
    // DWARF lists no local; its call list is SetTimeSinceHardLanding, GetTimeSinceHardLanding and vpu::operator+
    // (the timer advance, ARTIST 0x8261F6B8..0x8261F6D0). ARTIST then runs the four phases with the incoming
    // vector re-issued before each call (0x8261F6D8 / 0x8261F6EC / 0x8261F704) and copies mLinearVelocity (+0x50) into
    // mPreviousWorldSpaceVelocity (+0x1330) with one lvx128 / stvx128 pair between the springs and the weight
    // transfer (0x8261F6F4 / 0x8261F6F8).
    void VehiclePhysics::UpdateSuspension(const VecFloat lfTimeStep)
    {
        SetTimeSinceHardLanding(GetTimeSinceHardLanding() + lfTimeStep);
        ApplyWheelWeight(lfTimeStep);
        UpdateSuspensionSprings(lfTimeStep);
        mPreviousWorldSpaceVelocity = mLinearVelocity;
        CalculateWeightTransfer(lfTimeStep);
        ApplySuspensionForces(lfTimeStep);
    }

// [clean] ApplyWheelWeight  @0x825F7898
    // @0x825F7898  BrnPhysics::Vehicle::VehiclePhysics::ApplyWheelWeight   (149 insns)
    // =============================================================================================
    // THE "PARTIAL" VERDICT THAT STOOD HERE
    // IS RETRACTED, AND IT WAS WRONG IN A WAY THAT MATTERED: it claimed the sources were "wheel
    // +0x180/+0x1A0-region offsets, well past the committed Wheel layout" and the destination "a
    // wheel-internal suspension-length lane NOT pinned in this minimal slice". EVERY offset this
    // function touches is a committed member, and the un-pinned addresses were a mis-attribution --
    // the walker's base register is `this + 0x1B0`, which is maWheels[0].mPosition (maWheels @0x130
    // + 0x80), not a raw this-relative address in some unmapped region. The same trap as
    // [[junkyard-state-writer-found]]: an offset read against the wrong base.
    //
    // WHY IT MATTERS EXACTLY: **this writes maWheels[i].mPosition.y, which is the one and only
    // input the grounded arm of UpdateSuspensionSprings reads** (0x825F874C `lvx128 v12,[wheel+0x80]`
    // ; `vspltw v12,v12,1`). With this inert the spring's position never changes, Hooke's law
    // returns a constant, and the car cannot settle no matter how correct the spring solver is.
    // It is not "push static chassis weight down the contact normal" (that is
    // ApplySuspensionForces, the LAST phase); it is the suspension-compression solve, and the
    // asserts in the sibling call its output "suspension length".
    //
    // READ STORE-FOR-STORE (r31 = &maWheels[i].mPosition, stepping 0xE0; r11 = this + 0x10):
    //   gate   `lbz r11, -0x58(r31)`  == maWheels[i].mRoadContact.mbIsOnGround  (0x1B0-0x58 = 0x158)
    //   0x825F7A80/AA4/AA8   world = xAxis*p.x + yAxis*p.y + zAxis*p.z + Pos()
    //                        (three vmaddfp off [this+0x10]/[+0x20]/[+0x30], seeded with [this+0x40]
    //                         -- the translation IS included here, because this is a POINT; the
    //                         sibling's lever-arm transform deliberately omits it)
    //   0x825F7AAC           world -= mRoadContact.mPosition        (the 48-byte contact copy)
    //   0x825F7AB0           gap = dot3([this+0x20] == mTransform.Up(), that)
    //   0x825F7AB4/AB8       -(gap - mSlipVariables.w)              (the WHEEL RADIUS -- Wheel::
    //                        Prepare's committed lane map, `f1 -> mSlipVariables.w = THE WHEEL RADIUS`)
    //   0x825F7ABC           += mPosition.y
    //   0x825F7AC0           vmaxfp against mSuspensionAndInertiaVariables.x  (= streamedY - travelDown,
    //                        again Wheel::Prepare's committed lane map: the travel-DOWN bound)
    //   0x825F7AC4/AC8       vrlimi128 mask 4 (lane 1) ; stvx128 -> mPosition.y
    // ⇒ raise the wheel, in body space, by exactly how far it is penetrating the road, and stop at
    // the down-travel bump stop. Nothing here is fabricated; the two "magic" lanes are both named
    // by the lane map this tree already proved from Wheel::Prepare's own asm.
    // The per-wheel CgsDev::Assert "Invalid wheel position" (Wheel.h:412) guards are elided as
    // debug-build plumbing, per the project convention.
    // =============================================================================================
    // DWARF VehiclePhysics.cpp:3141..3169 (PS3 line sequence 0x6ECC68..0x6ECED0): per wheel, copy the road contact
    // (:3147, Wheel.h:355 GetRoadContact by value), gate on mbIsOnGround (:3150), take the wheel's position to world
    // space (:3153: Wheel::GetPosition with its header assert, then TransformPoint), measure its distance to the contact
    // along the body up axis (:3155: operator- and Dot), and push the wheel up by the penetration (:3166:
    // MoveUpSuspension(-(distance - radius)), inlined from Wheel.cpp:651). ARTIST 0x825F7910..0x825F7920 copies
    // the 48-byte contact, 0x825F7924 gates, 0x825F7A84..0x825F7AC8 is the arithmetic.
    void VehiclePhysics::ApplyWheelWeight(const VecFloat lfTimeStep)
    {
        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            const Wheel::RoadContact lRoadContact = maWheels[liWheel].GetRoadContact();
            if (maWheels[liWheel].IsOnGround())
            {
                const Vector3 lWheelContactPoint = rw::math::vpu::TransformPoint(maWheels[liWheel].GetPosition(), mTransform);
                const VecFloat lfDistanceToRoad = rw::math::vpu::Dot(mTransform.Up(), lWheelContactPoint - lRoadContact.mPosition);
                maWheels[liWheel].MoveUpSuspension(-(lfDistanceToRoad - maWheels[liWheel].GetRadius()));
            }
        }
    }

// [clean] CalculateWeightTransfer  @0x825F9DD0
    // @0x825F9DD0  BrnPhysics::Vehicle::VehiclePhysics::CalculateWeightTransfer (1176 B)
    // DWARF VehiclePhysics.cpp:3406 (_compile/BrnPhysicsUnity2.cpp): locals lWorldSpaceVelocity :3413,
    // lAccelerationWorldSpace :3414, lAccelerationLocalSpace :3415, lInverseTransform :3425,
    // lvfCoMHeightFromFloorRear :3434 / Front :3436, lvfWheelbaseX :3440, lvfWheelbaseZ :3444,
    // lvfCOMRearRatio :3447, lvfCoMHeightFromFloor :3449, lTransferedWeight :3453, lMaxWeightTransferX / Z
    // :3461 / :3462, lafWeightOnWheel[4] :3492, liWheel :3501; mPreviousWorldSpaceVelocity is overwritten at :3519.
    void VehiclePhysics::CalculateWeightTransfer(const VecFloat lfTimeStep)
    {
        mWeightTransfer.SetX(mWeightTransfer.GetX() * mpAttribs->mBodyRollAttribs.GetWeightTransferDecayX());
        mWeightTransfer.SetY(0.0f);
        mWeightTransfer.SetZ(mWeightTransfer.GetZ() * mpAttribs->mBodyRollAttribs.GetWeightTransferDecayZ());

        Vector3 lWorldSpaceVelocity = mLinearVelocity;
        Vector3 lAccelerationWorldSpace = (lWorldSpaceVelocity - mPreviousWorldSpaceVelocity) / lfTimeStep;
        Matrix44Affine lInverseTransform = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(mTransform);
        Vector3 lAccelerationLocalSpace = rw::math::vpu::Mult3x3(lAccelerationWorldSpace, lInverseTransform);
        lAccelerationLocalSpace.SetX(lAccelerationLocalSpace.GetX() * mpAttribs->mBodyRollAttribs.GetFactorOfWeightX());
        lAccelerationLocalSpace.SetZ(lAccelerationLocalSpace.GetZ() * mpAttribs->mBodyRollAttribs.GetFactorOfWeightZ());

        VecFloat lvfCoMHeightFromFloorRear = rw::math::vpu::Abs(maWheels[2].GetRadius() - maWheels[2].GetStreamedPosition().GetY());
        VecFloat lvfCoMHeightFromFloorFront = rw::math::vpu::Abs(maWheels[0].GetRadius() - maWheels[0].GetStreamedPosition().GetY());
        VecFloat lvfWheelbaseX = rw::math::vpu::Abs(maWheels[2].GetStreamedPosition().GetX() - maWheels[3].GetStreamedPosition().GetX());
        VecFloat lvfWheelbaseZ = rw::math::vpu::Abs(maWheels[2].GetStreamedPosition().GetZ() - maWheels[0].GetStreamedPosition().GetZ());
        VecFloat lvfCOMRearRatio = maWheels[0].GetStreamedPosition().GetZ() / lvfWheelbaseZ;
        VecFloat lvfCoMHeightFromFloor = rw::math::vpu::Lerp(lvfCoMHeightFromFloorFront, lvfCoMHeightFromFloorRear, lvfCOMRearRatio);

        Vector3 lTransferedWeight;
        lTransferedWeight.Set(lvfCoMHeightFromFloor / lvfWheelbaseX * mpAttribs->mBaseAttribs.GetMass() * lAccelerationLocalSpace.GetX(),
                              VecFloat(0.0f),
                              lvfCoMHeightFromFloor / lvfWheelbaseZ * mpAttribs->mBaseAttribs.GetMass() * lAccelerationLocalSpace.GetZ());
        mWeightTransfer = mWeightTransfer + lTransferedWeight;

        VecFloat lMaxWeightTransferX = mpAttribs->mBodyRollAttribs.GetFactorOfWeightX() * mpAttribs->mBaseAttribs.GetMass();
        VecFloat lMaxWeightTransferZ = mpAttribs->mBodyRollAttribs.GetFactorOfWeightZ() * mpAttribs->mBaseAttribs.GetMass();
        mWeightTransfer.SetX(rw::math::vpu::Clamp(mWeightTransfer.GetX(), -lMaxWeightTransferX, lMaxWeightTransferX));
        mWeightTransfer.SetZ(rw::math::vpu::Clamp(mWeightTransfer.GetZ(), -lMaxWeightTransferZ, lMaxWeightTransferZ));

        VecFloat lafWeightOnWheel[4];
        lafWeightOnWheel[0] = static_cast<float>(mWeightTransfer.GetX()) - mWeightTransfer.GetZ();
        lafWeightOnWheel[1] = -mWeightTransfer.GetX() - mWeightTransfer.GetZ();
        lafWeightOnWheel[2] = static_cast<float>(mWeightTransfer.GetZ()) + mWeightTransfer.GetX();
        lafWeightOnWheel[3] = -mWeightTransfer.GetX() + mWeightTransfer.GetZ();

        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            if (maWheels[liWheel].GetRoadContact().mbIsOnGround)
            {
                // 0x82097C60 (the .rdata word 0x3DD0C43D, 0.10193679481744766f = 1 / 9.81)
                maWheels[liWheel].SetMassOnWheel(mpAttribs->mBaseAttribs.GetMass() * mvSpringMassScalers[liWheel] + 0.10193679481744766f * lafWeightOnWheel[liWheel]);
                maSprings[liWheel].ApplyForce(-lafWeightOnWheel[liWheel]);
            }
        }

        mPreviousWorldSpaceVelocity = lWorldSpaceVelocity;
    }

// [clean] ApplySuspensionForces  @0x825D1EE8
    // @0x825D1EE8  BrnPhysics::Vehicle::VehiclePhysics::ApplySuspensionForces
    // =============================================================================================
    // THREE THINGS WERE WRONG HERE, AND THE
    // WORST OF THEM LAUNCHED THE CAR AT 91 m/s THE MOMENT THE MAGNITUDE STOPPED BEING ZERO.
    // Every one was invisible while `mag` was identically 0 -- [[silent-drop-stubs]]: "not on the
    // live path" expires silently, and it expired this wave.
    //
    // 1. THE LEVER ARM. The X360 passes **maWheels[i].mPosition** -- the BODY-SPACE wheel
    //    position, which is why r5 == 1 (BODY_SPACE) -- straight out of the register the whole
    //    function walks (`r27 = this + 0x1B0`, i.e. &maWheels[0].mPosition, stepping 0xE0):
    //        0x825D20F8  vmr128 v1, v127          ; the force
    //        0x825D20FC  li     r5, 1             ; position space = BODY
    //        0x825D2100  li     r4, 0             ; force space    = WORLD
    //        0x825D2104  lvx128 v2, r0, r27       ; <- maWheels[i].mPosition
    //        0x825D2108  addi   r3, r20, 0x10
    //        0x825D210C  bl     ExternalPhysicsBody::AddLocalForce
    //    The committed body passed `mRoadContact.mPosition`, which is a WORLD position -- in the
    //    junkyard, (2986, -3.5, -2012). Declared BODY_SPACE, that is a **~3,600 m lever arm**, so
    //    a perfectly correct 4,933 N suspension push became ~1.8e7 N.m of torque, the body spun
    //    up in a single step, and the suspension-point velocity (omega x r) reached ~860 m/s.
    //    MEASURED, not reasoned: with this wrong the car left the ground at +91.7 m/s on step 21.
    //
    // 2. THE DIRECTION is the NORMALIZED BODY UP AXIS, not the contact normal:
    //        0x825D1FB4  lvx128 v13, r20, 0x20        ; mTransform.Up()
    //        0x825D1FD4  vmsum3fp128 v0, v13, v13     ; |up|^2
    //        0x825D1FFC..0x825D201C  vrsqrtefp + two Newton refinements
    //        0x825D2020  vmulfp128 v0, v13, v0        ; up * (1/|up|)
    //        0x825D2024  vmulfp128 v127, v0, v9       ; * magnitude
    //    The old note guessed "the normalized contact normal ... FLAG if the +0x1B0 lane proves
    //    distinct". It is distinct, and the +0x1B0 "un-pinned region" was never un-pinned -- it is
    //    maWheels[0].mPosition (maWheels @0x130 + 0x80). Same mis-based-offset trap as the one in
    //    ApplyWheelWeight's old banner.
    //
    // 3. THE GATE is **mbHasTraction**, not mbIsOnGround: `lbz r11,0x56(r27)` reads wheel+0xD6
    //    (0x1B0+0x56 = 0x206 = wheel base 0x130 + 0xD6), and `lbz r11,0x57(r27)` is mu8State.
    //    On flat ground the two agree (SetRoadContact derives traction from normal.y > 0.5), which
    //    is exactly why it never showed -- it would only have shown on a steep wall.
    //
    // UNCHANGED and already correct: the magnitude is maSprings[i].reg0.z * reg1.y (mass x
    // acceleration -- so it IS the net spring force), gated > 0 by `fcmpu cr6,f0,f31 ; ble`.
    // The trailing ExternalPhysicsBody::CalculateNewVelocity(this+0x10) checkpoint stays a
    // faithful comment (base-owned, not declared on this slice), as before.
    //
    // ⭐ RE-VERIFIED 2026-09-03 (drive-spine 1:1 audit), instruction by instruction against the
    // 225-instruction body. Everything above holds: the two gate bytes, the mass x acceleration
    // magnitude and its `ble` on > 0, the vrsqrtefp + two-Newton normalise of the body up axis, the
    // WORLD force / BODY position argument pair, the wheel-position lever arm, the four-iteration
    // loop (r18 0x3B0..0x3E0 step 0x10, r27 += 0xE0, r16 += 0x30) and the tail CalculateNewVelocity.
    // The original debug records and both Wheel.h:412 position assertions are recovered below.
    // =============================================================================================
    // DWARF VehiclePhysics.cpp:3538..3549 lists liWheel and, in the per-wheel block, lSuspensionVector,
    // lSuspensionForce, lfSuspensionForceMagnitude and lRoadContact (never read here); its call list is
    // GetMass / GetAcceleration / operator* / VecFloat::operator float, vpu::Normalize, vpu::operator*,
    // Wheel::GetPosition (twice: the force, then the record), DebugComponent::RecordSuspensionForce and
    // RecordNoSuspensionForce. ARTIST 0x825D1F68..0x825D1F7C gates on mbHasTraction (wheel +0xD6) and mu8State
    // (+0xD7) != 2, 0x825D1F94..0x825D1FA4 on mass * acceleration > 0.0f (0x82001CC0), and 0x825D210C pushes the
    // force in WORLD space at the BODY-space wheel position.
    void VehiclePhysics::ApplySuspensionForces(VecFloat lfTimeStep)
    {
        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            if (maWheels[liWheel].mbHasTraction && maWheels[liWheel].mu8State != 2)
            {
                const f32 lfSuspensionForceMagnitude = maSprings[liWheel].GetMass() * maSprings[liWheel].GetAcceleration();
                if (lfSuspensionForceMagnitude > 0.0f)
                {
                    const Vector3 lSuspensionVector = rw::math::vpu::Normalize(mTransform.Up());
                    const Vector3 lSuspensionForce = lSuspensionVector * lfSuspensionForceMagnitude;
                    AddLocalForce(lSuspensionForce, rw::physics::WORLD_SPACE,
                                  maWheels[liWheel].GetPosition(), rw::physics::BODY_SPACE);
                    if (mpDebugComponent)
                        mpDebugComponent->RecordSuspensionForce(lSuspensionForce, maWheels[liWheel].GetPosition(),
                                                                static_cast<EVehicleDrivenWheel>(liWheel));
                    continue;
                }
            }
            if (mpDebugComponent)
                mpDebugComponent->RecordNoSuspensionForce(static_cast<EVehicleDrivenWheel>(liWheel));
        }

        // 0x825D2244..0x825D224C restores the incoming v1 and tail-integrates after all wheel forces.
        CalculateNewVelocity(lfTimeStep);
    }

    // @0x825D1890  VehiclePhysics::StabiliseAfterHardLanding (DWARF VehiclePhysics.cpp:3029)
    //   For a time after a hard landing the car's pitch, roll and speed into the road are damped, less and less. A car that
    //   came down nose first keeps its pitch until its wheels are on the road.
    void VehiclePhysics::StabiliseAfterHardLanding(const VecFloat lfTimeStep)
    {
        const Vector3 lRoadNormal = mAboveGroundTestResult.mIntersectionNormal;

        CalculateNewVelocity(lfTimeStep);

        const VecFloat lvfSecondsToDampAfterLanding = mpAttribs->mSuspensionAttribs.GetTimeToDampAfterLanding();

        if (GetTimeSinceHardLanding() < lvfSecondsToDampAfterLanding)
        {
            const VecFloat lvfTimeDampingFactor = 1.0f - GetTimeSinceHardLanding() / lvfSecondsToDampAfterLanding;
            VecFloat lvfPitchDamping = vpu::GetVecFloat_Zero();
            VecFloat lvfYawDamping = vpu::GetVecFloat_Zero();
            VecFloat lvfRollDamping = vpu::GetVecFloat_Zero();

            bool lbWheelsOnGround;
            lbWheelsOnGround = (maWheels[eFrontLeftWheel].IsOnGround() || maWheels[eFrontRightWheel].IsOnGround())
                               && (maWheels[eRearLeftWheel].IsOnGround() || maWheels[eRearRightWheel].IsOnGround());
            bool lbFrontOnGround = false;

            if (mAboveGroundTestResult.mbValid)
            {
                lbFrontOnGround = vpu::Dot(mTransform.zAxis, lRoadNormal) < vpu::GetVecFloat_Zero();
            }

            if (!lbFrontOnGround || lbWheelsOnGround)
            {
                const VecFloat lvfMaxPitchDamping = mpAttribs->mSuspensionAttribs.GetMaxPitchDampingOnLanding();
                lvfPitchDamping = vpu::Min(lvfTimeDampingFactor, lvfMaxPitchDamping);
            }

            const VecFloat lvfMaxRollDamping = mpAttribs->mSuspensionAttribs.GetMaxRollDampingOnLanding();
            lvfRollDamping = vpu::Min(lvfTimeDampingFactor, lvfMaxRollDamping);

            DampPitchYawRoll(lvfPitchDamping, lvfYawDamping, lvfRollDamping, lfTimeStep);

            if (mAboveGroundTestResult.mbValid)
            {
                const VecFloat lvfMaxLinearVelocityDamping = mpAttribs->mSuspensionAttribs.GetMaxVertVelocityDampingOnLanding();
                VecFloat lvfLinearVelocityDamping = vpu::Min(lvfTimeDampingFactor, lvfMaxLinearVelocityDamping);

                lvfLinearVelocityDamping = vpu::Pow(lvfLinearVelocityDamping, kvfSixty * lfTimeStep);
                mLinearVelocity -= lRoadNormal * (vpu::Dot(mLinearVelocity, lRoadNormal) * lvfLinearVelocityDamping);
            }
        }
    }

// [clean] SetupSuspension  @0x825CF718
    // @0x825CF718  BrnPhysics::Vehicle::VehiclePhysics::SetupSuspension   (190 insns)
    // =============================================================================================
    // THE 2026-08-03 "BLOCKED" VERDICT THAT STOOD
    // HERE IS RETRACTED, AND IT WAS WRONG FOR A REASON WORTH RECORDING: it rested on four
    // "un-homed rodata" symbols. Three of them are not rodata VALUES at all, and the fourth is now
    // readable. Re-derived from the image this wave, nothing assumed:
    //   * `flt_8208F83C`  = **9.8100004196167**  -- GRAVITY. (A third independent witness for
    //     KF_GRAVITY, alongside BrnVehicleConstants.h:10-46 and the ReadUpdatedBodies wave.)
    //   * `flt_82001C98`  = **1.0**
    //   * `dword_8208FAFC[0..3]` = **{2, 3, 0, 1}** -- the SAME-SIDE, OTHER-AXLE wheel (FL<->RL,
    //     FR<->RR).
    //   * `dword_8208FAEC[0..3]` = **{1, 0, 3, 2}** -- the SAME-AXLE, OTHER-SIDE wheel (FL<->FR,
    //     RL<->RR).
    //   * `byte_8327F240` IS NOT A LOOP BOUND VALUE -- it is the END ADDRESS the walker is compared
    //     against (`cmpw cr6, r11, r6` with r11 stepping +0x40 from `unk_8327F140`), so the loop
    //     runs (0x8327F240 - 0x8327F140)/0x40 == **4** times: once per wheel. The old banner read
    //     it as a value.
    //   * `unk_8327F140` is a 4-entry (stride 0x40) table of `vperm` CONTROL vectors consumed as
    //     `vperm v0, <current mvSpringMassScalers>, <splat of the new scalar>, control` and stored
    //     straight back to +0xED0. Its SEMANTICS are pinned by that dataflow and by the destination's
    //     own DWARF name: **it inserts lane i**. Expressed here as the named lane write it is; no
    //     permute table is fabricated and none is needed.
    //
    // THE DESTINATION NAMES THE ALGORITHM. `this+0xED0` is `mvSpringMassScalers` (DWARF
    // VehiclePhysics.h:849, already declared) -- "the per-spring mass scalers" -- and what loop 1
    // builds is exactly a four-lane weight distribution that sums to 1 for a symmetric car.
    //
    // LOOP 1 (0x825CF824..0x825CF94C) -- the per-wheel weight split, read store-for-store.
    // The four staged vectors are built in the prologue from `maWheels[i] + 0x90`
    // (== Wheel::mStreamedPositionPlusTwistAmount; the four `lvx128` bases 0x1C0/0x2A0/0x380/0x460
    // are 0x130 + i*0xE0 + 0x90, i.e. the committed maWheels seat and stride):
    //     staged[i].lane0 = pos[i].x   (`vrlimi128 vD, vB, 8, 0`  -> lane 0, no rotate)
    //     staged[i].lane1 = pos[i].z   (`vrlimi128 vD, vB, 4, 1`  -> lane 1 of vB rotated left 1)
    // then, per wheel:
    //     dz     = staged[ FAFC[i] ].lane1 - staged[i].lane1      (0x825CF868 vsubfp + vspltw ,1)
    //     dx     = staged[ FAEC[i] ].lane0 - staged[i].lane0      (0x825CF870 vsubfp + vspltw ,0)
    //     ratioZ = | staged[i].lane1 * (1/dz) |                   (vrefp + TWO Newton refinements,
    //     ratioX = | staged[i].lane0 * (1/dx) |                    then `vandc` against a 0x80000000
    //                                                              splat == fabsf)
    //     mvSpringMassScalers[i] = (1 - ratioX) * (1 - ratioZ)    (0x825CF928 fmuls, then the vperm
    //                                                              lane insert at 0x825CF944/48)
    // SANITY, CHECKED BY HAND BEFORE WRITING: for a symmetric car (x = -+a, z = -+b) every ratio
    // is |-+a / (2*-+a)| = 0.5, so every lane is 0.25 and the four scalers sum to 1. An asymmetric
    // wheelbase biases the split toward the heavier end. That is what a mass scaler must do.
    //
    // LOOP 2 (0x825CF958..0x825CFA04) -- four springs, `maSprings[i]` at +0xE10 stride 0x30 (the
    // console spells the seat `(0x4B + i) * 0x30` == 3600 + i*48; both are the committed member).
    // The three arguments are recovered from the INTERLEAVE of the stores to var_F0 and the three
    // `lvlx`+`vspltw` reads of it -- read in address order, not source order:
    //     0x825CF9B4 var_F0 = scaler[i] * mpAttribs->mBaseAttribs.mv...Mass...x
    //     0x825CF9C8/CC  v3 (arg3, MASS)      <- that value
    //     0x825CF9D0 var_F0 = MASS * 9.81 / mSuspensionAttribs.mv...RestDisplacement...x
    //     0x825CF9DC/E4  v1 (arg1, STIFFNESS) <- that value
    //     0x825CF9E8 var_F0 = mSuspensionAttribs.mv...Dampening...y
    //     0x825CF9EC/F0  v2 (arg2, DAMPING)   <- that value
    //     0x825CF9F4 bl SuspensionSpring::Prepare(stiffness, damping, mass)   [that parameter order
    //                is asm-literal and is already recorded in SuspensionSpring.cpp:79-83]
    // `stiffness = mass * g / restDisplacement` is the textbook "the spring settles by exactly
    // its rest displacement under its own share of the weight" -- which is why the constant at
    // flt_8208F83C is gravity and not a tuning number.
    //
    // THE `a2 double` IN THE HEX-RAYS PROTOTYPE IS NOT A PARAMETER OF THIS FUNCTION. Nothing in
    // the 190 instructions reads f1/f2; the old banner's "plus the rest displacement and dt (the a2
    // double)" described an argument the body never touches. The committed declaration is already
    // `void SetupSuspension()` and stays that way.
    // Faithful, NOT bit-exact: the console's `vrefp` + two Newton-Raphson refinements and its
    // `fdivs` are both spelled as C division here (more accurate, not identical in the last ulp) --
    // the same standing allowance the traction-line drain records for its `1/sqrt`.
    //
    // WHAT THIS DOES **NOT** DO, measured, so nobody reads more into it than is there: it makes
    // `maSprings[i].mvStiffness_Damping_Mass_Position` real, but `ApplySuspensionForces`
    // (:3096 below) multiplies the MASS lane by the ACCELERATION lane, and the acceleration lane's
    // only writer is `UpdateSuspensionSprings` @0x825F7AF0, still an empty [blocked] body. So the
    // push magnitude stays 0 and this changes no behaviour today. It is the SEED, not the solve.
    // =============================================================================================
    void VehiclePhysics::SetupSuspension()
    {
        // flt_8208F83C, read out of the X360 image this wave.
        static const f32 KF_SETUP_SUSPENSION_GRAVITY = 9.8100004196167f;
        // flt_82001C98, ditto (the `1 -` in each ratio).
        static const f32 KF_ONE = 1.0f;

        // dword_8208FAFC / dword_8208FAEC, read out of the X360 image this wave.
        static const s32 KAI_OTHER_AXLE_SAME_SIDE[eNumDrivenWheels] = { 2, 3, 0, 1 };
        static const s32 KAI_SAME_AXLE_OTHER_SIDE[eNumDrivenWheels] = { 1, 0, 3, 2 };

        // ---- the prologue's four staged vectors: each wheel's streamed rest position, x in lane
        //      0 and z in lane 1 (the two `vrlimi128` passes at 0x825CF76C..0x825CF80C).
        f32 lafWheelX[eNumDrivenWheels];
        f32 lafWheelZ[eNumDrivenWheels];
        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            lafWheelX[liWheel] = maWheels[liWheel].mStreamedPositionPlusTwistAmount.mV.x;
            lafWheelZ[liWheel] = maWheels[liWheel].mStreamedPositionPlusTwistAmount.mV.z;
        }

        // ---- LOOP 1: the per-wheel mass split into mvSpringMassScalers (this+0xED0).
        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            const s32 liAxlePartner = KAI_OTHER_AXLE_SAME_SIDE[liWheel];
            const s32 liSidePartner = KAI_SAME_AXLE_OTHER_SIDE[liWheel];

            const f32 lfDeltaZ = lafWheelZ[liAxlePartner] - lafWheelZ[liWheel];
            const f32 lfDeltaX = lafWheelX[liSidePartner] - lafWheelX[liWheel];

            // `vandc <value>, <0x80000000 splat>` is fabsf; the reciprocal is vrefp + 2 NR.
            const f32 lfRatioZ = std::fabs(lafWheelZ[liWheel] / lfDeltaZ);
            const f32 lfRatioX = std::fabs(lafWheelX[liWheel] / lfDeltaX);

            const f32 lfScaler = (KF_ONE - lfRatioX) * (KF_ONE - lfRatioZ);

            // the `vperm` lane insert at 0x825CF944 + the `stvx128 v0, r0, r28` at 0x825CF948.
            switch (liWheel)
            {
            case 0: mvSpringMassScalers.mV.x = lfScaler; break;
            case 1: mvSpringMassScalers.mV.y = lfScaler; break;
            case 2: mvSpringMassScalers.mV.z = lfScaler; break;
            default: mvSpringMassScalers.mV.w = lfScaler; break;
            }
        }

        // ---- LOOP 2: seed the four springs.
        const f32 lfBodyMass =
            mpAttribs->mBaseAttribs.mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.mV.x;   // attribs+0x70 .x
        const f32 lfRestDisplacement =
            mpAttribs->mSuspensionAttribs
                     .mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.mV.x;    // attribs+0x230 .x
        const f32 lfDampening =
            mpAttribs->mSuspensionAttribs
                     .mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.mV.y;    // attribs+0x230 .y

        for (s32 liSpring = 0; liSpring < eNumDrivenWheels; ++liSpring)
        {
            // `vperm v0, <mvSpringMassScalers>, <same>, vspltw(lvsl(0, i*4), 0)` == lane i, splatted.
            const f32 lfScaler = (liSpring == 0) ? mvSpringMassScalers.mV.x
                               : (liSpring == 1) ? mvSpringMassScalers.mV.y
                               : (liSpring == 2) ? mvSpringMassScalers.mV.z
                                                 : mvSpringMassScalers.mV.w;

            const f32 lfSpringMass = lfScaler * lfBodyMass;
            const f32 lfStiffness  = (lfSpringMass * KF_SETUP_SUSPENSION_GRAVITY) / lfRestDisplacement;

            maSprings[liSpring].Prepare(MakeVehicleVecFloat( lfStiffness, lfStiffness, lfStiffness, lfStiffness ),
                                        MakeVehicleVecFloat( lfDampening, lfDampening, lfDampening, lfDampening ),
                                        MakeVehicleVecFloat( lfSpringMass, lfSpringMass, lfSpringMass, lfSpringMass ));
        }
    }

// [clean] UpdateSuspensionSprings  @0x825F7AF0
    // @0x825F7AF0  BrnPhysics::Vehicle::VehiclePhysics::UpdateSuspensionSprings (8,924 B)
    // DWARF VehiclePhysics.cpp:3185 (_compile/BrnPhysicsUnity2.cpp:27794): the locals are the 36 named in the entry, the arithmetic
    // is the vpl register layer (VecGetZero / VecMult / VecAdd / VecSub / VecMax / VecMin / VecSplat_Word / VecRotateLeft...) over
    // `VectorIntrinsicUnion::VectorIntrinsic` locals, and the integrate is the header-inline SuspensionSpring::Integrate (Spring1D.h:
    // 360-385, PS3 call at VehiclePhysics.cpp:3308). The ARTIST register map (prologue 0x825F7B08..0x825F7BF8): v114 mass, v117 rest
    // displacement, v113 spring damping, v110 in-air damping, v111 its reciprocal, v116 mvSpringMassScalers, v118 the timestep, v112
    // KVF_GRAVITY (0x82FB9160), v119 zero; the `_Assert` locals are separate copies of the same values that the prologue's six
    // finite-value asserts (:3215..:3220) stream. Three loops: the accumulation of the airborne wheels' share (:3223), the per-wheel
    // spring update (:3251) and the clamp of the airborne wheels (:3316).
    // Statement order: the PS3 line table (msgs/physnd51_vp.json, 0x71ED0C), the lines cited at each statement.
    void VehiclePhysics::UpdateSuspensionSprings(const VecFloat lfTimeStep)
    {
        int32_t liWheel;                                                                   // :3189
        rw::math::vpu::VectorIntrinsic lvfExtraWeight = rw::math::vpl::VecGetZero();       // :3192
        rw::math::vpu::VectorIntrinsic lvfScaleTotal  = rw::math::vpl::VecGetZero();       // :3193

        rw::math::vpu::VectorIntrinsic lvSpringMassScalers = mvSpringMassScalers;          // :3196

        rw::math::vpu::VectorIntrinsic lvfMass = mpAttribs->mBaseAttribs.GetMass().mV;                       // :3199
        rw::math::vpu::VectorIntrinsic lvfRestDisplacement = mpAttribs->mSuspensionAttribs.GetRestDisplacement().mV;   // :3200
        rw::math::vpu::VectorIntrinsic lvfRecipRestDisplacement = CgsNumeric::NewtonRaphsonReciprocal(lvfRestDisplacement);   // :3201
        rw::math::vpu::VectorIntrinsic lvfGravity = KVF_GRAVITY.mV;                                          // :3202
        rw::math::vpu::VectorIntrinsic lvfInAirDamping = mpAttribs->mSuspensionAttribs.GetInAirDamping().mV; // :3203
        rw::math::vpu::VectorIntrinsic lvfDamping = mpAttribs->mSuspensionAttribs.GetDampening().mV;         // :3204

        Vector4 lvSpringMassScalers_Assert = mvSpringMassScalers;                                            // :3208
        VecFloat lvfMass_Assert = mpAttribs->mBaseAttribs.GetMass();                                         // :3209
        VecFloat lvfRestDisplacement_Assert = mpAttribs->mSuspensionAttribs.GetRestDisplacement();           // :3210
        VecFloat lvfRecipRestDisplacement_Assert = CgsNumeric::NewtonRaphsonReciprocal(lvfRestDisplacement_Assert);   // :3211
        VecFloat lvfInAirDamping_Assert = mpAttribs->mSuspensionAttribs.GetInAirDamping();                   // :3212
        VecFloat lvfDamping_Assert = mpAttribs->mSuspensionAttribs.GetDampening();                           // :3213

        // The five VecFloat messages stream `GetFloat()`, the lane read in place, as the SuspensionSpring setters' messages do
        // (SuspensionSpring.cpp, exact): ARTIST stores each `_Assert` register to its own stack slot right after computing it
        // (0x825F7BBC stvx128 v126 -> 0x320, v124 -> 0x340, v122 -> 0x330, v121 -> 0x310, v123 -> 0x350) and the asserts read
        // `lfs` from those slots (0x825F7D80 / 0x825F7E10 ...); the union-copy `operator float` stores a fresh temporary inside
        // each assert instead (62.6 against 42.5 measured in BrnPhysicsUnity2).
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvSpringMassScalers_Assert),
                             "Invalid spring mass scalar: " << lvSpringMassScalers_Assert << ", please tell Graham D",
                             CGS_ARTIST_SURFACE_FILE, 3215);
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvfMass_Assert),
                             "Invalid mass: " << lvfMass_Assert.GetFloat() << ", please tell Graham D", CGS_ARTIST_SURFACE_FILE, 3216);
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvfRestDisplacement_Assert),
                             "Invalid rest displacement: " << lvfRestDisplacement_Assert.GetFloat() << ", please tell Graham D",
                             CGS_ARTIST_SURFACE_FILE, 3217);
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvfRecipRestDisplacement_Assert),
                             "Invalid recip. rest displ.: " << lvfRecipRestDisplacement_Assert.GetFloat() << ", please tell Graham D",
                             CGS_ARTIST_SURFACE_FILE, 3218);
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvfInAirDamping_Assert),
                             "Invalid in air damping: " << lvfInAirDamping_Assert.GetFloat() << ", please tell Graham D",
                             CGS_ARTIST_SURFACE_FILE, 3219);
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvfDamping_Assert),
                             "Invalid spring damping: " << lvfDamping_Assert.GetFloat() << ", please tell Graham D",
                             CGS_ARTIST_SURFACE_FILE, 3220);

        for (liWheel = 0; liWheel < eNumDrivenWheels;
             ++liWheel, lvSpringMassScalers = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<15, 1>(lvSpringMassScalers, lvSpringMassScalers))   // :3223
        {
            rw::math::vpu::VectorIntrinsic lvCurrentSpringMassScaler = rw::math::vpl::VecSplat_Word<0>(lvSpringMassScalers);   // :3226
            if (maWheels[liWheel].IsDetached() || maWheels[liWheel].GetRoadContact().mbIsOnGround)
            {
                lvfScaleTotal = rw::math::vpl::VecAdd(lvfScaleTotal, lvCurrentSpringMassScaler);                              // :3230
            }
            else
            {
                lvfExtraWeight = rw::math::vpl::VecAdd(lvfExtraWeight, rw::math::vpl::VecMult(lvfMass, lvCurrentSpringMassScaler));   // :3228
            }
        }

        rw::math::vpu::VectorIntrinsic lvfScaleTotalRecip = CgsNumeric::NewtonRaphsonReciprocal(lvfScaleTotal);   // :3249

        for (liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)   // :3251
        {
            if (!maWheels[liWheel].IsDetached())
            {
                rw::math::vpu::VectorIntrinsic lvfCurrentSpringMassScaler = rw::math::vpl::VecSplat_Word<0>(lvSpringMassScalers);   // :3259
                rw::math::vpu::VectorIntrinsic lvfMassOnSpring = rw::math::vpl::VecMult(lvfMass, lvfCurrentSpringMassScaler);        // :3261
                rw::math::vpu::VectorIntrinsic lvfSpringConstant =
                    rw::math::vpl::VecMult(rw::math::vpl::VecMult(lvfMassOnSpring, lvfGravity), lvfRecipRestDisplacement);           // :3264
                maSprings[liWheel].SetStiffness(VecFloat(lvfSpringConstant));                                                        // :3266

                if (maWheels[liWheel].GetRoadContact().mbIsOnGround)
                {
                    maSprings[liWheel].SetMass(VecFloat(rw::math::vpl::VecAdd(
                        rw::math::vpl::VecMult(rw::math::vpl::VecMult(lvfExtraWeight, lvfCurrentSpringMassScaler), lvfScaleTotalRecip),
                        lvfMassOnSpring)));
                    maSprings[liWheel].SetDamping(VecFloat(lvfDamping));

                    Vector3 lfSusPointVelocity = GetLocalVelocity(maWheels[liWheel].GetPosition(), rw::physics::BODY_SPACE);   // :3279
                    Vector3 lRoadNormal = maWheels[liWheel].GetRoadContact().mNormal;                                          // :3280
                    VecFloat lvfSuspensionVelocity = rw::math::vpu::Dot(lfSusPointVelocity, lRoadNormal);                      // :3281
                    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvfSuspensionVelocity),
                                         "Invalid suspension velocity: " << lvfSuspensionVelocity
                                             << ", please tell Graham D. lfSusPointVelocity = " << lfSusPointVelocity
                                             << ", lRoadNormal = " << lRoadNormal << ", wheel " << liWheel << " position = "
                                             << maWheels[liWheel].GetPosition(),
                                         CGS_ARTIST_SURFACE_FILE, 3283);
                    maSprings[liWheel].SetVelocity(lvfSuspensionVelocity);

                    rw::math::vpu::VectorIntrinsic lvfSuspensionLength = rw::math::vpl::VecMult(
                        rw::math::vpl::VecGetNegOne(),
                        rw::math::vpl::VecAdd(maWheels[liWheel].GetSuspensionLength().mV, lvfRestDisplacement));   // :3289
                    Vector4 lvfSuspensionLength_Assert = lvfSuspensionLength;                                      // :3292
                    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lvfSuspensionLength_Assert),
                                         "Invalid suspension length: " << lvfSuspensionLength_Assert
                                             << ", please tell Graham D. Wheel " << liWheel << " suspension length = "
                                             << maWheels[liWheel].GetSuspensionLength() << ", lvfRestDisplacement = "
                                             << VecFloat(lvfRestDisplacement),
                                         CGS_ARTIST_SURFACE_FILE, 3293);
                    maSprings[liWheel].SetPosition(VecFloat(lvfSuspensionLength));
                }
                else
                {
                    maSprings[liWheel].SetMass(maWheels[liWheel].GetMass());
                    maSprings[liWheel].SetDamping(VecFloat(lvfInAirDamping));
                }

                maSprings[liWheel].Integrate(lfTimeStep);                                                                      // :3308
                lvSpringMassScalers = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<15, 1>(lvSpringMassScalers, lvSpringMassScalers);
            }
        }

        for (liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)   // :3316
        {
            Wheel* lpWheel = &maWheels[liWheel];                                                                              // :3318
            if (!lpWheel->IsDetached() && !lpWheel->GetRoadContact().mbIsOnGround)
            {
                rw::math::vpu::VectorIntrinsic lvfVerticalStreamedPos =
                    rw::math::vpl::VecSplat_Word<1>(lpWheel->mStreamedPositionPlusTwistAmount.mV);                           // :3323
                rw::math::vpu::VectorIntrinsic lvfSpringPosition = maSprings[liWheel].GetPosition().mV;                        // :3324
                rw::math::vpu::VectorIntrinsic lvfVerticalPosition = rw::math::vpl::VecAdd(
                    rw::math::vpl::VecSub(lvfVerticalStreamedPos, lvfRestDisplacement), lvfSpringPosition);                  // :3325
                rw::math::vpu::VectorIntrinsic lvfMinSuspensionHeight = lpWheel->GetMinSuspensionHeight().mV;                 // :3328
                rw::math::vpu::VectorIntrinsic lvfMaxSuspensionHeight = lpWheel->GetMaxSuspensionHeight().mV;                 // :3329
                rw::math::vpu::VectorIntrinsic lvfClampedWheelPos = rw::math::vpl::VecMin(
                    rw::math::vpl::VecMax(lvfVerticalPosition, lvfMinSuspensionHeight), lvfMaxSuspensionHeight);              // :3330
                lpWheel->SetVerticalPosition(VecFloat(lvfClampedWheelPos));
                CGS_ASSERT_AT(VecFloat(lvfClampedWheelPos) == lpWheel->GetPosition().GetY(),
                              "RwMathVPU::VecFloat( lvfClampedWheelPos ) == lpWheel->GetPosition().GetY()",
                              CGS_ARTIST_SURFACE_FILE, 3336);
                rw::math::vpu::VectorIntrinsic lvfClampedSpringPos = rw::math::vpl::VecSub(
                    rw::math::vpl::VecAdd(lvfClampedWheelPos, lvfRestDisplacement), lvfVerticalStreamedPos);                  // :3339
                maSprings[liWheel].SetPosition(VecFloat(lvfClampedSpringPos));
            }
        }
    }

    // VehiclePhysics::UpdatePostSimulation(VecFloat)
    // DecFIGS emits this at PS3 0x6EDFA4. Breaker inlines it twice: race cars at
    // 0x826428A8..0x826428D8 and full-physics traffic at 0x82637388..0x826373B4.
    // Both copies call virtual slot +0x10 (IsPlayerVehicleInShowtime) and forward the
    // untouched splatted timestep to UpdateSuspensionPostSimulation only when it is false.
    void VehiclePhysics::UpdatePostSimulation(VecFloat lvfTimeStep)
    {
        if (!IsPlayerVehicleInShowtime())
            UpdateSuspensionPostSimulation(lvfTimeStep);
    }

    // @0x825F6BB0  BrnPhysics::Vehicle::VehiclePhysics::UpdateSuspensionPostSimulation
    // Assembly-first reconstruction. Hex-Rays failed allocation, but the PPC body is regular once
    // its four wheel loops are followed by address: RoadContact is copied from wheel+0x00, mPosition
    // sits at +0x80, streamed position at +0x90, and each wheel advances by 0xE0. DecFIGS supplies
    // the source-local names (`labCompressedSpring`, `lWheelContactPoint`, `lTranslation`, and the
    // impulse locals). Constants are image/static-init pinned: -0.7 restitution @0x8208FB10,
    // 0.05 bottom tolerance @0x820047C8, and KF_GRAVITY via unk_82FB9160.
    void VehiclePhysics::UpdateSuspensionPostSimulation(VecFloat lvfTimeStep)
    {
        if (mbFrozen)   // @0x825F6BE8, VehiclePhysics+0x70
            return;

        // [susv] entry snapshot -- see the helper banner. Player car only; the ledger prints at the
        // bottom, gated on the WHOLE-FUNCTION |dv|.

        bool labCompressedSpring[eNumDrivenWheels] = { false, false, false, false };

        // @0x825F6C74..7130: project each wheel's suspension line onto its road plane and
        // repair a wheel which is still above that plane along the vehicle's up axis.
        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            Wheel& lrWheel = maWheels[liWheel];
            const Wheel::RoadContact& lrRoadContact = lrWheel.GetRoadContact();

            if (!lrRoadContact.mbIsOnGround || lrWheel.mu8State == 2)
                continue;

            CGS_ASSERT_AT(vpu::IsValid(lrWheel.mPosition),
                       "Invalid wheel position, please tell Graham D.", CGS_ARTIST_FILE_WHEEL_H, 412);

            const Vector3& lrPlaneNormal = lrRoadContact.mNormal;
            const f32 lfPlaneDistance = vpu::Dot(lrPlaneNormal, lrRoadContact.mPosition);
            const Vector3 lLineStart = vpu::TransformPoint(mTransform, lrWheel.mPosition);
            const Vector3 lLineDirection = vpu::Negate(lrPlaneNormal);
            const f32 lfLinePlaneDistance =
                (lfPlaneDistance - vpu::Dot(lrPlaneNormal, lLineStart)) /
                vpu::Dot(lrPlaneNormal, lLineDirection);
            const Vector3 lWheelContactPoint =
                vpu::Add(lLineStart, vpu::Mult(lLineDirection, lfLinePlaneDistance));

            CGS_ASSERT_AT(vpu::IsValid(lrWheel.mPosition),
                       "Invalid wheel position, please tell Graham D.", CGS_ARTIST_FILE_WHEEL_H, 412);

            const f32 lfRadius = lrWheel.mSlipVariables.mV.w;
            const f32 lfMinSuspensionHeight = lrWheel.mSuspensionAndInertiaVariables.mV.x;
            const Vector3 lRoadContactPoint = vpu::Subtract(
                vpu::TransformPoint(mTransform, lrWheel.mPosition),
                vpu::Mult(lrPlaneNormal, lfRadius));

            // G52-D1 (crash parity 2026-09-23): the reach is compared against the LINE-PLANE
            // DISTANCE t, not 0. 0x825F6EB0 vmulfp128 v13 = recip(dot(n,-n)) * (dot(n,contact) -
            // dot(n,W)) = t, stored to var_190; 0x825F6EB8 lfs f31 = t; 0x825F700C stfs f31,var_1D0
            // (var_1CC..1C4 zeroed); 0x825F7058/705C lvx128 + vspltw v4 = splat(t).
            // 0x825F7048 vsubfp v3 = splat(p.y) - splat(wheel+0x60 .x); 0x825F7060 vaddfp
            // v13 = v3 + splat(wheel+0x40 .w radius); 0x825F7064 vcmpgefp. v13,v13,v4 -- CR6
            // all-true gates the Up.n > 0.5 test and the repair. (PS3 twin 0x6ECEF0 agrees:
            // 0x6ED51C vcmpgefp. v1,v1,v0 with v1 = (p.y - susp.x) + r and v0 = lfLinePlaneDist
            // in all four lanes.) vcmpgefp is false on NaN, as >= is here.
            const bool lbWheelWithinSuspensionReach =
                (lrWheel.mPosition.mV.y - lfMinSuspensionHeight + lfRadius) >= lfLinePlaneDistance;
            const bool lbRoadFacesVehicleUp =
                vpu::Dot(mTransform.yAxis, lrPlaneNormal) > 0.5f;

            if (lbWheelWithinSuspensionReach && lbRoadFacesVehicleUp)
            {
                const f32 lfDistanceToRoad =
                    vpu::Dot(mTransform.yAxis,
                             vpu::Subtract(lWheelContactPoint, lRoadContactPoint));
                if (lfDistanceToRoad > 0.0f)
                {
                    // ---- [wsus-rep] the above-plane repair, when it fires ---------------------
                    // ---- end [wsus-rep] -------------------------------------------------------
                    lrWheel.mPosition.mV.y = std::max(
                        lrWheel.mPosition.mV.y + lfDistanceToRoad,
                        lfMinSuspensionHeight);
                }
            }
        }

        // @0x825F7134..729C: identify springs compressed beyond the configured upward travel,
        // remembering the deepest penetration and that wheel's road normal.
        f32 lfMaximumSuspensionPenetration = 0.0f;
        Vector3 lMaximumPenetrationNormal(Vector4( 0.0f, 0.0f, 0.0f, 0.0f ).mV);
        const f32 lfUpwardMovement =
            mpAttribs->mSuspensionAttribs
                .mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.mV.z;

        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            Wheel& lrWheel = maWheels[liWheel];
            const Wheel::RoadContact& lrRoadContact = lrWheel.GetRoadContact();
            if (!lrRoadContact.mbIsOnGround || lrWheel.mu8State == 2)
                continue;

            const f32 lfDisplacement =
                lrWheel.mPosition.mV.y - lrWheel.mStreamedPositionPlusTwistAmount.mV.y;
            if (lfDisplacement >= lfUpwardMovement)
            {
                labCompressedSpring[liWheel] = true;
                const f32 lfSuspensionPenetration = lfDisplacement - lfUpwardMovement;
                if (lfSuspensionPenetration > lfMaximumSuspensionPenetration)
                {
                    lfMaximumSuspensionPenetration = lfSuspensionPenetration;
                    lMaximumPenetrationNormal = lrRoadContact.mNormal;
                }
            }
        }

        // ---- [wsus-post] the post-simulation half of the witness (player car only) -----------

        // ---- end [wsus-post] ------------------------------------------------------------------

        // @0x825F72A0..7398: move the body out along the selected contact normal, then pull every
        // attached grounded wheel back by the same amount in suspension-y space.
        if (lfMaximumSuspensionPenetration > 0.0f)
        {
            const Vector3 lTranslation =
                vpu::Mult(mTransform.yAxis, lfMaximumSuspensionPenetration);
            const f32 lfTranslationInVehicleYAxis =
                vpu::Dot(lTranslation, lMaximumPenetrationNormal);
            const Vector3 lTranslationNormal =
                vpu::Mult(lMaximumPenetrationNormal, lfTranslationInVehicleYAxis);
            mTransform.wAxis = vpu::Add(mTransform.wAxis, lTranslationNormal);

            for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
            {
                Wheel& lrWheel = maWheels[liWheel];
                if (!lrWheel.GetRoadContact().mbIsOnGround || lrWheel.mu8State == 2)
                    continue;

                lrWheel.mPosition.mV.y = std::max(
                    lrWheel.mPosition.mV.y - lfTranslationInVehicleYAxis,
                    lrWheel.mSuspensionAndInertiaVariables.mV.x);
            }
        }

        // @0x825F739C..7498: latch a hard landing after more than half a second without
        // traction when either a wheel, or a sufficiently close world contact, reaches ground.
        if (mbHasAir &&
            mvTimeStandingStill_CoolDown_TimeWithoutTraction_TimeWithTraction.mV.z > 0.5f &&
            !IsCrashing())
        {
            const bool lbAtLeastOneWheelOnGround =
                maWheels[eRearLeftWheel].GetRoadContact().mbIsOnGround ||
                maWheels[eRearRightWheel].GetRoadContact().mbIsOnGround ||
                maWheels[eFrontLeftWheel].GetRoadContact().mbIsOnGround ||
                maWheels[eFrontRightWheel].GetRoadContact().mbIsOnGround;

            bool lbHardLanding = lbAtLeastOneWheelOnGround;
            if (!lbHardLanding && mi8NumWorldCollisions > 0 && mAboveGroundTestResult.mbValid)
            {
                lbHardLanding =
                    mAboveGroundTestResult.mfVerticalDistance < GetCarGroundDistanceCheck();
            }

            if (lbHardLanding)
            {
                mvTimeSinceHardLanding_SteeringOverride_CarCarResponse_SecondsSinceLastWallContact.mV.x = 0.0f;
            }
        }
        StabiliseAfterHardLanding(lvfTimeStep);
        CalculateNewVelocity(lvfTimeStep);

        // @0x825F74B8..7654: with no world collision response, compressed traction springs get
        // an inanimate-world recovery impulse at their streamed suspension point.
        if (mi8NumWorldCollisions == 0)
        {
            const VecFloat lvfRestitution(-0.7f);

            for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
            {
                Wheel& lrWheel = maWheels[liWheel];
                if (!lrWheel.mbHasTraction || lrWheel.mu8State == 2 ||
                    !labCompressedSpring[liWheel])
                {
                    continue;
                }

                const Vector3 lSusPointLocal =
                    lrWheel.mStreamedPositionPlusTwistAmount.GetVector3();
                const Vector3 lSusPointWorld = vpu::TransformPoint(mTransform, lSusPointLocal);
                const Vector3 lPointVelocity =
                    GetLocalVelocity(lSusPointWorld, rw::physics::WORLD_SPACE);
                const Vector3& lrCollisionNormal = lrWheel.GetRoadContact().mNormal;

                if (vpu::Dot(lPointVelocity, lrCollisionNormal) < 0.0f)
                {
                    Vector3 lImpulse(Vector4( 0.0f, 0.0f, 0.0f, 0.0f ).mV);
                    VecFloat lvfInvInertia(0.0f);
                    CalculateCollisionImpulseWithInanimateObject(
                        lSusPointWorld, lPointVelocity, lrCollisionNormal, lvfRestitution,
                        &lImpulse, &lvfInvInertia);
                    // ---- [wsus-imp] one line per recovery impulse, both sides -----------------

                    // ---- end [wsus-imp] -------------------------------------------------------
                    AddLocalImpulse(lImpulse, rw::physics::WORLD_SPACE,
                                    lSusPointLocal, rw::physics::BODY_SPACE);
                    CalculateNewVelocity(lvfTimeStep);
                }
            }
        }

        // @0x825F7658..7858: an unattached wheel resting on its lower stop contributes its
        // own weight at the wheel's body-space position.
        for (s32 liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
        {
            Wheel& lrWheel = maWheels[liWheel];
            const f32 lfDistanceFromBottom =
                lrWheel.mPosition.mV.y - lrWheel.mSuspensionAndInertiaVariables.mV.x;

            if (lrWheel.mbHasTraction || lfDistanceFromBottom > 0.05f || lrWheel.mu8State == 2)
                continue;

            const Vector3 lWheelForce(Vector4(
                0.0f, -lrWheel.mIntegrationVariables.mV.w * KF_GRAVITY, 0.0f, 0.0f ).mV);
            CGS_ASSERT_AT(vpu::IsValid(lrWheel.mPosition),
                       "Invalid wheel position, please tell Graham D.", CGS_ARTIST_FILE_WHEEL_H, 412);
            AddLocalForce(lWheelForce, rw::physics::WORLD_SPACE,
                          lrWheel.mPosition, rw::physics::BODY_SPACE);
        }

        CalculateNewVelocity(lvfTimeStep);

        // ---- [susv] THE LEDGER ------------------------------------------------------------------
        // One line whenever this function moved the player car's velocity by more than the armed
        // threshold, with every stage's contribution named. DELETE-WHEN-STABLE.
        // ⭐ WHAT THIS PROBE COVERS, stated so it cannot be over-read: the stages BETWEEN the entry
        //   and exit of UpdateSuspensionPostSimulation only.
        //     bump   the pre-Stabilise section (the above-plane wheel repair and the bump-stop body
        //            translation -- neither writes velocity, so a non-zero here is itself a finding)
        //     stabI  StabiliseAfterHardLanding's ENTRY CalculateNewVelocity (the ordinary drain)
        //     stabD  its DIRECT overwrite  v -= n * (dot(v,n) * pow(damp, dt*60))
        //     integ  the CalculateNewVelocity that follows it
        //     imp    the mi8NumWorldCollisions == 0 recovery-impulse arm (restitution -0.7)
        //     wforce the unattached-wheel weight loop plus the tail integrate
        //   `total` is v(exit) - v(entry) for this call. Anything a caller sees beyond `total` in
        //   the same step was written somewhere else and this line says nothing about it.

        // ---- end [susv] -------------------------------------------------------------------------
    }

    // @0x825D4C10  VehiclePhysics::ApplyCarContactImpulse (DWARF VehiclePhysics.cpp:6913)
    //   A hit from another car. A car that is not crashing takes nothing of it upwards, a scaled part of it along its length,
    //   and its rotation about each of its own axes damped.
    void VehiclePhysics::ApplyCarContactImpulse(Vector3 lImpulse,
                                                rw::physics::InputSpace leImpulseSpace,
                                                Vector3 lWorldImpulseDirection,
                                                Vector3 lContactPosition,
                                                rw::physics::InputSpace leContactPositionSpace)
    {
        Vector3 lLinearImpulse;
        Vector3 lAngularImpulse;

        ++miNumCollisions;

        GetImpulsesFromLocalImpulse(lImpulse, leImpulseSpace, lContactPosition, leContactPositionSpace, &lLinearImpulse, &lAngularImpulse);

        if (!IsCrashing())
        {
            VecFloat lvfCarRotationSpeedAxis;

            lLinearImpulse -= mTransform.yAxis * vpu::Dot(lLinearImpulse, mTransform.yAxis);
            lLinearImpulse -= mTransform.zAxis * (vpu::Dot(mTransform.zAxis, lLinearImpulse) * GetCarCarResponse());

            lvfCarRotationSpeedAxis = vpu::Dot(lAngularImpulse, mTransform.zAxis);
            lAngularImpulse -= mTransform.zAxis * lvfCarRotationSpeedAxis * kvfCarImpulseRollDamping;

            lvfCarRotationSpeedAxis = vpu::Dot(lAngularImpulse, mTransform.yAxis);
            lAngularImpulse -= mTransform.yAxis * lvfCarRotationSpeedAxis * kvfCarImpulseYawDamping;

            lvfCarRotationSpeedAxis = vpu::Dot(lAngularImpulse, mTransform.xAxis);
            lAngularImpulse -= mTransform.xAxis * lvfCarRotationSpeedAxis * kvfCarImpulsePitchDamping;
        }

        AddWorldSpaceImpulse(lLinearImpulse);
        AddWorldSpaceAngularImpulse(lAngularImpulse);
    }

// [clean] ApplyCrashedContactImpulse  @
    // @0x825D4D50  BrnPhysics::Vehicle::VehiclePhysics::ApplyCrashedContactImpulse
    //   ++miNumCollisions ; GetImpulsesFromLocalImpulse(localImpulse, contactPos) -> (J, rxJ).
    //   if ( lbIsWorldCollision ): RecordWorldCollision() (++mi8NumWorldCollisions ; zero the +0x1070 lane .w:
    //                          vrlimi128 mask 1 -> insert 0 into lane 3).
    //   else:                  rxJ *= mpAttribs->mCollisionAttribs.mvCrashSpeedMPS_CarAngularImpulseScale_Spare_Spare.y  (lvx128 mpAttribs+0x280 ;
    //                          vspltw v13,v13,1 ; vmulfp J,J,scale) -- scales the ANGULAR impulse.
    //   AddWorldSpaceImpulse(J) ; AddWorldSpaceAngularImpulse(rxJ).
    void VehiclePhysics::ApplyCrashedContactImpulse(Vector3 lImpulse,
                                                    rw::physics::InputSpace leImpulseSpace,
                                                    Vector3 lContactPosition,
                                                    rw::physics::InputSpace leContactPositionSpace,
                                                    bool lbIsWorldCollision)
    {
    ++miNumCollisions;   // +0x1354

    // DWARF VehiclePhysics.cpp:6970 / :6971.
    Vector3 lLinearImpulse;
    Vector3 lAngularImpulse;
    // r4/r5 untouched before the `bl` at 0x825D4D80 (`mr r30,r6` proves lbIsWorldCollision is the
    // THIRD integer argument) -> both tags are passed through.
    GetImpulsesFromLocalImpulse(lImpulse, leImpulseSpace,
                                lContactPosition, leContactPositionSpace, &lLinearImpulse, &lAngularImpulse);

    if (lbIsWorldCollision)
    {
        // 0x825D4D90..0x825D4DAC: the world-collision count and the .w lane (SecondsSinceLastWallContact,
        // `vrlimi128 mask 1`) zeroed: DWARF's header-inline RecordWorldCollision.
        RecordWorldCollision();
    }
    else
    {
        // scale the angular impulse by the per-car crashed-contact scale (mpAttribs+0x280 lane .y;
        // 0x825D4DBC..0x825D4DD0: lvx128 ; vspltw 1 ; vmulfp128), DWARF's GetCarAngularImpulseScale.
        lAngularImpulse = lAngularImpulse * mpAttribs->mCollisionAttribs.GetCarAngularImpulseScale();
    }

    AddWorldSpaceImpulse(lLinearImpulse);
    AddWorldSpaceAngularImpulse(lAngularImpulse);
    }
    // @0x825FEA18 (DWARF VehiclePhysics.cpp:6845). A quarter of the wall's impulse; against a mostly upright wall it acts at the
    // height of the centre of mass and nearer the middle of the car, so that it neither lifts nor tips it.
    void VehiclePhysics::ApplyWallContactImpulse(Vector3 lImpulse, rw::physics::InputSpace leImpulseSpace,
                                                 Vector3 lWorldImpulseDirection, Vector3 lContactPosition,
                                                 rw::physics::InputSpace leContactPositionSpace)
    {
        Vector3 lLinearImpulse;
        Vector3 lAngularImpulse;
        Vector3 lHackedLocalDirection;

        RecordWorldCollision();
        ++miNumCollisions;

        Vector3 lFriggedImpulse = lImpulse * vpu::GetVecFloat_Half() * vpu::GetVecFloat_Half();
        Vector3 lLocalPosition;

        CGS_ASSERT_AT(leContactPositionSpace == rw::physics::WORLD_SPACE, "leContactPositionSpace == rw::physics::WORLD_SPACE",
                      CGS_ARTIST_SURFACE_FILE, 6862);

        lLocalPosition = lContactPosition - mTransform.wAxis;
        lLocalPosition.Set(vpu::Dot(mTransform.xAxis, lLocalPosition), vpu::Dot(mTransform.yAxis, lLocalPosition),
                           vpu::Dot(mTransform.zAxis, lLocalPosition));

        if (lWorldImpulseDirection.GetY() < 0.65f)
        {
            lFriggedImpulse.SetY(vpu::GetVecFloat_Zero());
            lLocalPosition.SetY(vpu::GetVecFloat_Zero());
            lLocalPosition.GetZ() *= 0.7f;
        }

        GetImpulsesFromLocalImpulse(lFriggedImpulse, leImpulseSpace, lLocalPosition, rw::physics::BODY_SPACE,
                                    &lLinearImpulse, &lAngularImpulse);
        AddWorldSpaceImpulse(lLinearImpulse);
        AddWorldSpaceAngularImpulse(lAngularImpulse);
    }

    // @0x825D4E00  VehiclePhysics::ApplyShowtimeContactImpulse (DWARF VehiclePhysics.cpp:7014)
    //   A hit on the player's car in Showtime: its spin is damped about every axis of the car, then nearly removed when it
    //   would roll the car back against its travel, and scaled as a whole.
    void VehiclePhysics::ApplyShowtimeContactImpulse(Vector3 lImpulse,
                                                     rw::physics::InputSpace leImpulseSpace,
                                                     Vector3 lContactPosition,
                                                     rw::physics::InputSpace leContactPositionSpace,
                                                     bool lbIsWorldCollision)
    {
        ++miNumCollisions;
        if (lbIsWorldCollision)
        {
            RecordWorldCollision();
        }

        Vector3 lLinearImpulse;
        Vector3 lAngularImpulse;

        GetImpulsesFromLocalImpulse(lImpulse, leImpulseSpace, lContactPosition, leContactPositionSpace, &lLinearImpulse, &lAngularImpulse);

        VecFloat lfCarRotationSpeedAxis;
        static VecFloat kvfCarImpulseRotationDamping(0.3f);   // 0x82FBA1C0 <- 0x82004740

        lfCarRotationSpeedAxis = vpu::Dot(lAngularImpulse, mTransform.zAxis);
        lAngularImpulse -= mTransform.zAxis * lfCarRotationSpeedAxis * kvfCarImpulseRotationDamping;

        lfCarRotationSpeedAxis = vpu::Dot(lAngularImpulse, mTransform.yAxis);
        lAngularImpulse -= mTransform.yAxis * lfCarRotationSpeedAxis * kvfCarImpulseRotationDamping;

        lfCarRotationSpeedAxis = vpu::Dot(lAngularImpulse, mTransform.xAxis);
        lAngularImpulse -= mTransform.xAxis * lfCarRotationSpeedAxis * kvfCarImpulseRotationDamping;

        static VecFloat kvfCarImpulseForwardRotationDamping(0.0f);     // 0x82FBA1B0 <- 0x82001CC0
        static VecFloat kvfCarImpulseBackwardRotationDamping(0.97f);   // 0x82FBA1A0 <- 0x82094B68

        Vector3 lvSidewaysVector = vpu::Cross(mLinearVelocity, K_UP_VECTOR);
        vpu::CheckedNormalizeReturnMagnitude(lvSidewaysVector, lvSidewaysVector);

        lfCarRotationSpeedAxis = vpu::Dot(lAngularImpulse, lvSidewaysVector);
        if (lfCarRotationSpeedAxis < 0.0f)
        {
            lAngularImpulse -= lvSidewaysVector * lfCarRotationSpeedAxis * kvfCarImpulseForwardRotationDamping;
        }
        else
        {
            lAngularImpulse -= lvSidewaysVector * lfCarRotationSpeedAxis * kvfCarImpulseBackwardRotationDamping;
        }

        AddWorldSpaceImpulse(lLinearImpulse);

        lAngularImpulse = lAngularImpulse * KF_SHOWTIME_PLAYER_ANGULAR_IMPULSE_SCALE;
        AddWorldSpaceAngularImpulse(lAngularImpulse);
    }

    // ARTIST 0x825D48E0 reads this initialized writable scalar at 0x82F2A294.
    static f32 gfSlamSpeedReferenceMPH = 150.0f;

    // ARTIST 0x825D4870 retains an active slam until the retrigger delay expires.
    s8 VehiclePhysics::AddSlam(bool lbIsOnline, f32 lfDuration, f32 lfSteeringDirection,
                               f32 lfRecoveryTime, s8 li8AttackerIndex)
    {
        // Both compares are ordered, so an unordered value takes the retrigger path.
        if (mSlamEffect.IsActive() && (mSlamEffect.mfTotalSlamTime - mSlamEffect.mfSlamLife) < 0.5f) // 0x82001DA0
            return 0;

        f32 KF_MAG = 4.0f; // 0x8208FA0C
        if (lbIsOnline)
        {
            // ARTIST 0x825D48C8-0x825D4900 converts the MPH VecFloat to a scalar,
            // divides by the speed reference, and clamps the ratio before scaling the kick.
            const f32 lfSpeedFactor = static_cast<f32>(mfSpeedMPH) / gfSlamSpeedReferenceMPH;
            KF_MAG *= rw::math::fpu::Clamp(lfSpeedFactor, 0.0f, 1.0f); // 0x82001CC0 / 0x82001C98
        }

        // The signed comparison at 0x825D4910 caps the count at 2.
        mSlamEffect.mi8SlamNumber = static_cast<s8>(
            rw::math::vpu::Min<s32>(mSlamEffect.mi8SlamNumber + 1, 2));
        mSlamEffect.mfTotalSlamTime = lfDuration;
        mSlamEffect.mfSlamLife = lfDuration;
        mi8LastAttackersRaceCarIndex = li8AttackerIndex;
        mSlamEffect.mfRecoveryTime = lfRecoveryTime;
        mSlamEffect.mfSteering = KF_MAG * lfSteeringDirection;
        mSlamEffect.mfOriginalSteering = KF_MAG * lfSteeringDirection;
        mbJustBeenSlammed = true;
        return 0;
    }

    // @0x825FC630 (DWARF VehiclePhysics.cpp:5834). A fresh enough shunt is not replaced; otherwise the car is pushed along the
    // world direction up to its own ground speed in that direction plus the magnitude.
    s8 VehiclePhysics::AddShunt(const VecFloat lvfMagnitude, const Vector3 lWorldDirection,
                                const VecFloat lvfSpeedIncreaseToQuit, s8 li8AttackerIndex)
    {
        if (mShuntEffect.IsActive() && mShuntEffect.GetLife() > vpu::GetVecFloat_One())
        {
            return 0;
        }

        VecFloat lvfDesiredSpeedInSlamDirection;
        Vector3 lGroundVelocity;
        Vector3 lLocalDirection;

        lGroundVelocity = mLinearVelocity;
        lGroundVelocity -= mTransform.yAxis * vpu::Dot(mTransform.yAxis, lGroundVelocity);
        lvfDesiredSpeedInSlamDirection = vpu::Dot(lWorldDirection, lGroundVelocity) + lvfMagnitude;
        lvfDesiredSpeedInSlamDirection = vpu::Min(lvfDesiredSpeedInSlamDirection, KVF_MAX_SPEED_WHEN_SHUNTED);

        mShuntEffect.mDirectionPlusDesiredSpeed.SetVector3(lWorldDirection);
        mShuntEffect.mDirectionPlusDesiredSpeed.SetPlus(lvfDesiredSpeedInSlamDirection);
        mShuntEffect.SetSpeedIncreaseToQuit(lvfSpeedIncreaseToQuit);
        mShuntEffect.SetLife(KVF_MAX_SHUNT_LIFE);

        mi8LastAttackersRaceCarIndex = li8AttackerIndex;

        return 0;
    }

    const f32 KF_MIN_SLAM_LIFE = -10.0f;   // :5932  0x8208FB24

    // @0x825D4950  BrnPhysics::Vehicle::VehiclePhysics::UpdateSlam (DWARF VehiclePhysics.cpp:5937)
    //   The slam's steering is a parabola over its life, 2 * original * (t - t^2). An AI driver keeps next to no steering
    //   of his own while it runs; any other driver has it added on top of his input.
    void VehiclePhysics::UpdateSlam(BrnPlayerDriverControls* lpVehicleControls, const VecFloat lfTimeStep)
    {
        // DWARF :5939 / :5940. Both sit in .data, so they are not const.
        static f32 KF_AI_MAX_SLAM_STEERING_IN_SLAM = 0.005f;   // 0x82F2A4FC
        static f32 KF_MAX_AI_STEERING = 0.0025f;               // 0x82F2A500

        mSlamEffect.mfSlamLife = rw::math::fpu::Max(KF_MIN_SLAM_LIFE, mSlamEffect.mfSlamLife - lfTimeStep.GetFloat());

        if (mSlamEffect.IsActive())
        {
            const f32 lfSteeringOverrideFactor = mSlamEffect.mfSlamLife / mSlamEffect.mfTotalSlamTime;

            mSlamEffect.mfSteering = (mSlamEffect.mfOriginalSteering * 2.0f) * (lfSteeringOverrideFactor - lfSteeringOverrideFactor * lfSteeringOverrideFactor);

            if (lpVehicleControls->GetType() == E_DRIVER_TYPE_AI)
            {
                lpVehicleControls->mfSteering = rw::math::fpu::Clamp(lpVehicleControls->mfSteering, -KF_MAX_AI_STEERING, KF_MAX_AI_STEERING);
                lpVehicleControls->mfSteering += rw::math::fpu::Clamp(mSlamEffect.mfSteering * KF_AI_MAX_SLAM_STEERING_IN_SLAM, -1.0f, 1.0f);
                lpVehicleControls->mfGas = 1.0f;
            }
            else
            {
                lpVehicleControls->mfSteering += mSlamEffect.mfSteering * (0.9f + lpVehicleControls->mfGas * 0.1f);
                lpVehicleControls->mfSteering = rw::math::fpu::Clamp(lpVehicleControls->mfSteering, -0.95f, 0.95f);
                lpVehicleControls->mfGas = rw::math::fpu::Max(lpVehicleControls->mfGas, 0.9f);
            }

            mbHandBrake = false;
            lpVehicleControls->mfBrake = 0.0f;
            lpVehicleControls->mfHandBrake = 0.0f;
        }
        else if (mSlamEffect.mfSlamLife < -mSlamEffect.mfRecoveryTime)
        {
            mSlamEffect.Clear();
        }
    }

    // @0x825FD088 (DWARF VehiclePhysics.cpp:6371). Leaves the drift, records the speed of the crash and adds the per-car extra spin
    // and horizontal speed.
    void VehiclePhysics::SetCrashing()
    {
        Vector3 lAdditionalLinVel;

        ExitDrift();
        SimpleVehiclePhysics::SetCrashing();

        SetSpeedOnLastCrashMPH(GetLinearVelocityMagnitude() * CgsCore::KVF_MPS_TO_MPH);
        SetTimeBoosting(vpu::GetVecFloat_Zero());
        mbOverrideSteering = false;

        const Vector3 lAdditionalAngVelocity = mpAttribs->mBaseAttribs.GetCrashExtraAngularVelocityFactor();
        const VecFloat lAdditionalPitchVelocity = mAngularVelocity.GetX() * lAdditionalAngVelocity.GetX();
        const VecFloat lAdditionalYawVelocity = mAngularVelocity.GetY() * lAdditionalAngVelocity.GetY();
        const VecFloat lAdditionalRollVelocity = mAngularVelocity.GetZ() * lAdditionalAngVelocity.GetZ();

        mAngularVelocity.GetX() += lAdditionalPitchVelocity;
        mAngularVelocity.GetY() += lAdditionalYawVelocity;
        mAngularVelocity.GetZ() += lAdditionalRollVelocity;

        lAdditionalLinVel = mLinearVelocity;
        lAdditionalLinVel.SetY(vpu::GetVecFloat_Zero());
        mLinearVelocity += lAdditionalLinVel * mpAttribs->mBaseAttribs.GetCrashExtraLinearVelocityFactor();
    }

    // ==============================================================================================
    //  @0x825D5450  BrnPhysics::Vehicle::VehiclePhysics::ClearCrashing   (virtual override)
    //
    //  RACECARPHYSICS VTABLE SLOT 1 -- SETTLED 2026-08-26 BY PROBING THE IMAGE, NOT BY REASONING
    //  (the tree has paid once already for guessing a slot's identity: the slot-0 `Create` shim).
    //  How it was pinned, so no later wave repeats the work:
    //    * VehicleManager::VehicleManager @0x827E4D58 seats `off_820D1034` as the FINAL vptr of
    //      every element of the 0x1460-stride maRaceCarVehicles array (`v2 = a1 + 1856 ; ... ;
    //      *v2 = off_820D1034 ; v2 += 1304`), so 0x820D1034 IS the RaceCarPhysics vtable.
    //    * Cross-check, independent of that constructor: 0x820D1034 + 0x30 == 0x820D1064 ==
    //      0x82639CB8 == RaceCarPhysics::Prepare, which this tree already documents as reached
    //      through "vtable slot +0x30" (see SetTransformFromPositionOnRoad's banner).
    //    * vtable[1] (0x820D1038) == 0x825D5450. That address is an EXPORT-SET HOLE -- there is no
    //      .json for it -- so it was read out of the image bytes directly.
    //    * Its identity is MEASURED, not inferred. It opens with CGS_ASSERT("IsCrashing()") citing
    //      ".../Physics/VehicleManager/VehiclePhysics/VehiclePhysics.cpp":7408 (both strings read
    //      from .rdata at 0x82094B54 and 0x82094860), and its first two stores are the whole body
    //      of SimpleVehiclePhysics::ClearCrashing @0x825B8EA8, byte for byte
    //      (`li r11,0 ; stb r11,0x710(r3) ; stb r11,0x711(r3) ; blr`). It is therefore the derived
    //      override of the virtual declared in BrnSimpleVehiclePhysics.h.
    //    * The neighbouring slots agree with the declared virtual order:
    //        [0] 0x825D4028 VehiclePhysics::GetSteeringAngle
    //        [1] 0x825D5450 THIS
    //        [2] 0x825FFBB0 VehiclePhysics::SetCrashing   (the `vtable +8` this tree already cites)
    //        [3] 0x826415E8 RaceCarPhysics::Update
    //
    //  THE TAIL IS NOT NEW MATH. 0x825D54BC..0x825D54E8 is the SAME partial slam/shunt clear that
    //  VehiclePhysics::Reset and VehiclePhysics::Destruct already emit in this TU, instruction for
    //  instruction: `stfs f0,0x1114/0x1118/0x111C/0x1120` with f0 == flt_82001CC0 == 0.0f,
    //  `stb -1,0x1128`, `stvx128 <zero> -> +0x1130`, then the two vrlimi128 read-modify-writes of
    //  +0x1140 -- word 0x19840710 is `vrlimi128 v12, v0, 4, 0` (calibrated against the IDA-labelled
    //  copy of that identical word at 0x82633AE0; mask 4 == lane .y) and word 0x18086F10 is mask 8
    //  == lane .x, with v13 == vcfsx(vspltisw -1) == splat(-1.0f).
    //  It is PARTIAL ON PURPOSE, exactly as at the other two sites: mSlamEffect.mForce, .mfDecay
    //  and .mfRecoveryTime survive, and so do the .z/.w lanes of the shunt register.
    //
    //  WHAT IT DOES **NOT** DO, said out loud because a reader will go looking for it: it does not
    //  clear mfTimeCrashing (+0xEF0 lane .y). The console does not clear it here either -- the
    //  counter simply stops accumulating, because its only writer (UpdateCrashing) is gated on
    //  mbCrashing, and SetCrashing re-seeds the register at the start of the next crash.
    // ==============================================================================================
    void VehiclePhysics::ClearCrashing()
    {
        CGS_ASSERT_AT(IsCrashing(), "IsCrashing()", CGS_ARTIST_SURFACE_FILE, 7408);   // ARTIST 0x825D5478

        SimpleVehiclePhysics::ClearCrashing();
        mSlamEffect.Clear();
        mShuntEffect.Clear();
    }

    // the vtable-closure gate `IsIgnoringPassedOnImpulses`
    // that lived here is RETIRED. The +0x10 slot is now image-settled as the DWARF virtual
    // IsPlayerVehicleInShowtime (both concrete vtables read off the image -- see the header's
    // banner), and the base default `return false` in VehiclePhysics.h IS the recovered console
    // default (`li r3,0 ; blr`), so there is no missing body left for a trap to guard.

    // flt_8208FB0C -- the seat's tyre-compression allowance, read from the image (x360rd, the
    // calibrated .id1 reader): 0.03500000014901161f. The seat plants the car this much LOW and the
    // suspension settles it out.

    // @0x825D1C00  VehiclePhysics::SetTransformFromPositionOnRoad (DWARF VehiclePhysics.cpp:3362)
    //   Puts the car on a point of the road: up by the height of the front axle, less the 3.5 cm the tyres give, and along
    //   by the centre of mass's offset.
    void VehiclePhysics::SetTransformFromPositionOnRoad(const Matrix44Affine lTransform)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "rw::math::IsValid( lTransform )", CGS_ARTIST_SURFACE_FILE, 3364);
        CGS_ASSERT_AT(mpAttribs != NULL, "mpAttribs != NULL", CGS_ARTIST_SURFACE_FILE, 3365);
        CGS_ASSERT_AT(mpAttribs->IsValid(), "mpAttribs->IsValid()", CGS_ARTIST_SURFACE_FILE, 3366);

        Vector3 lPosition = lTransform.wAxis;

        const VecFloat lfFrontAxelHeight = maWheels[eFrontRightWheel].GetRadius() - maWheels[eFrontRightWheel].GetStreamedPosition().Y();
        const VecFloat lfHeightAboveRoad = lfFrontAxelHeight - KF_RESET_ON_TRACK_Y_OFFSET;

        lPosition += lTransform.yAxis * lfHeightAboveRoad;
        lPosition += lTransform.zAxis * mpAttribs->mBaseAttribs.mCOMOffset.Z();

        mTransform = lTransform;
        mTransform.wAxis = lPosition;
    }

    // ============================================================================================
    // THE ORCHESTRATOR (orchestrator wave, 2026-08-07): VehiclePhysics::Update @0x826412C0
    // and the driving spine it conducts. Every body below is a full transcription of its X360
    // asm (addresses cited per stage); the PS3 DecFIGS out-of-line copies corroborate the
    // signatures (Update @0x748A90 inlines most of these callees -- a different build -- so the
    // X360 call structure is authoritative throughout).
    // ============================================================================================

    // @0x825D0A50  VehiclePhysics::UpdateInAirStats (DWARF VehiclePhysics.cpp:2289)
    //   The car has air when no wheel touches, it is clear of the ground below when it has hit the world, and it moves.
    void VehiclePhysics::UpdateInAirStats(f32 lfTimestep)
    {
        mbHadAirLastFrame = mbHasAir;

        if (!HasAtLeastOneWheelOnGround()
            && (mi8NumWorldCollisions == 0 || !mAboveGroundTestResult.mbValid || mAboveGroundTestResult.mfVerticalDistance > GetCarGroundDistanceCheck())
            && vpu::Abs(GetLinearVelocityMagnitude()) > KVF_IN_AIR_MIN_SPEED_MPS)
        {
            SetTimeWithoutTraction(GetTimeWithoutTraction() + lfTimestep);
            SetTimeWithTraction(vpu::GetVecFloat_Zero());
            mbHasAir = true;
        }
        else
        {
            SetTimeWithoutTraction(vpu::GetVecFloat_Zero());
            SetTimeWithTraction(GetTimeWithTraction() + lfTimestep);
            mbHasAir = false;
        }
    }

    const f32 KF_UPDATE_FREEZE_GAS_BRAKE_THRESHOLD = 0.25f;   // :1156  0x8208FB1C
    const f32 KF_UPDATE_FREEZE_HANDBRAKE_THRESHOLD = 0.15f;   // :1157  0x8208FB20

    // @0x825CFD20  VehiclePhysics::UpdateFreezing (DWARF VehiclePhysics.cpp:1173)
    //   Freezes a car that has been at rest for a second. Its driver wakes it with the gas or the brake, unless he also holds
    //   the hand brake; on the start line it stays frozen until he boosts.
    void VehiclePhysics::UpdateFreezing(const BrnPlayerDriverControls* lpControls, const VecFloat lfTimeStep)
    {
        VecFloat lvfMaxWheelAngVelocity;
        bool lbStationaryWithLowGas = false;

        lvfMaxWheelAngVelocity = vpu::Max(vpu::Abs(maWheels[eFrontLeftWheel].GetAngularVelocity()), vpu::Abs(maWheels[eFrontRightWheel].GetAngularVelocity()));
        lvfMaxWheelAngVelocity = vpu::Max(lvfMaxWheelAngVelocity, vpu::Abs(maWheels[eRearLeftWheel].GetAngularVelocity()));
        lvfMaxWheelAngVelocity = vpu::Max(lvfMaxWheelAngVelocity, vpu::Abs(maWheels[eRearRightWheel].GetAngularVelocity()));

        const VecFloat lvfLinearVelMagSq = vpu::MagnitudeSquared(mLinearVelocity);
        const VecFloat lvfAngularVelMagSq = vpu::MagnitudeSquared(mAngularVelocity);
        const VecFloat lvfTotalVelMagSq = lvfLinearVelMagSq + lvfAngularVelMagSq;

        if (vpu::IsZero(lvfTotalVelMagSq, KVF_STANDING_STILL_VELOCITY_LIMIT))
        {
            SetTimeStandingStill(GetTimeStandingStill() + lfTimeStep);
        }
        else
        {
            SetTimeStandingStill(vpu::GetVecFloat_Zero());
        }

        const VecFloat lvfMovement = lvfMaxWheelAngVelocity + lvfTotalVelMagSq;

        if (vpu::IsZero(lvfMovement, vpu::GetVecFloat_Half() * vpu::GetVecFloat_Half()))
        {
            SetCoolDown(GetCoolDown() + lfTimeStep);

            const f32 lfGasAndBrake = lpControls->mfBrake + lpControls->mfGas;

            lbStationaryWithLowGas = lfGasAndBrake > KF_UPDATE_FREEZE_GAS_BRAKE_THRESHOLD && lpControls->mfHandBrake > KF_UPDATE_FREEZE_HANDBRAKE_THRESHOLD;
        }
        else
        {
            SetCoolDown(vpu::GetVecFloat_Zero());
        }

        if (!vpu::IsZero(VecFloat(lpControls->mfBrake + lpControls->mfGas), VecFloat(KF_UPDATE_FREEZE_GAS_BRAKE_THRESHOLD)) && !lbStationaryWithLowGas)
        {
            SetCoolDown(vpu::GetVecFloat_Zero());
        }

        mbFrozen = GetCoolDown() > vpu::GetVecFloat_One() || lpControls->mbIsOnStartLine;
        mbFrozen &= !lpControls->mbBoost;
        mbFrozen &= !IsPlayerVehicleActuallyInShowtime();
        mbFrozen |= mbForceFrozen;

        if (mbFrozen)
        {
            mLinearVelocity.SetZero();
            mAngularVelocity.SetZero();
        }
    }

    // @0x8262E848 (DWARF VehiclePhysics.cpp:4699). Boosting without the hand brake is full gas.
    void VehiclePhysics::UpdateEngine(const BrnPlayerDriverControls* lpControls, const VecFloat lrTimeStep)
    {
        VecFloat lfGas;
        VecFloat lfBrake;

        lfGas.SetFloat(lpControls->mfGas);
        lfGas = vpu::Clamp(lfGas + gfForcedAcceleration, vpu::GetVecFloat_Zero(), vpu::GetVecFloat_One());
        lfBrake.SetFloat(lpControls->mfBrake);

        if (!mbHandBrake && lpControls->mbBoost)
        {
            lfGas.SetFloat(1.0f);
        }

        const f32 lfVehicleZSpeedMPS = vpu::Dot(mTransform.zAxis, mLinearVelocity).GetFloat();
        ApplyEngineForces(lfGas.GetFloat(), lfBrake.GetFloat(), mbHandBrake, lpControls->mfSteering, lfVehicleZSpeedMPS,
                          lpControls->mfBoostMaxSpeedScale, lrTimeStep);
    }

    // @0x8261FC10 (DWARF VehiclePhysics.cpp:4746).
    void VehiclePhysics::ApplyEngineForces(f32 lfGas, f32 lfBrake, bool lbHandbrake, f32 lfSteering, f32 lfVehicleZSpeedMPS,
                                           f32 lfBoostMaxSpeedScale, const VecFloat lfTimeStep)
    {
        f32 lfMaxWheelVelocity;
        f32 lfTorqueFactor = 1.0f;

        // Traction control: less torque for a slow car that yaws without counter steering.
        const VecFloat lvfSpeedZ = vpu::Dot(mLinearVelocity, mTransform.zAxis);
        if (IsCounterSteeringAtLowSpeed(lvfSpeedZ, lfSteering, lfGas))
        {
            const f32 lfVehicleYaw = rw::math::fpu::Abs<f32>(ExternallySimulatedBody::GetAngularVelocity().GetY());
            lfTorqueFactor = 1.0f - mpAttribs->mBaseAttribs.GetLowSpeedThrottleTractionControl() * 0.01f
                                    * rw::math::fpu::Max(0.25f, rw::math::fpu::Min(lfVehicleYaw * 0.5f, 1.0f));
        }

        if (mEngine.GetGear() == 0)
        {
            const f32 lfTempGas = lfGas;
            lfGas = lfBrake;
            lfBrake = lfTempGas;
        }

        lfMaxWheelVelocity = vpu::Min(maWheels[eRearLeftWheel].GetAngularVelocity(), maWheels[eRearRightWheel].GetAngularVelocity());

        const f32 KF_TIME_STANDING_STILL_TO_ALLOW_REVERSING = 0.25f;   // 0x8208F834
        mEngine.Update(lfMaxWheelVelocity, lfGas, lfBrake, lbHandbrake, lfSteering, maWheels[eRearLeftWheel].GetRadius(),
                       GetTimeStandingStill() > KF_TIME_STANDING_STILL_TO_ALLOW_REVERSING || mfSpeedMPH < -0.2f,
                       lfVehicleZSpeedMPS, lfTimeStep);

        if (!mbFrozen)
        {
            ApplyEngineForcesOntoWheels(lfTorqueFactor, lbHandbrake, lfVehicleZSpeedMPS, lfBoostMaxSpeedScale);
        }
    }

    // @0x825FB000 (DWARF VehiclePhysics.cpp:4813). No torque beyond the top speed; under the hand brake at speed it all goes to
    // the rear wheels.
    void VehiclePhysics::ApplyEngineForcesOntoWheels(f32 lfTorqueFactor, bool lbHandbrake, f32 lfVehicleZSpeedMPS,
                                                     f32 lfBoostMaxSpeedScale)
    {
        VecFloat lfEngineTorque = mEngine.GetEngineTorque() * lfTorqueFactor;

        if (GetTimeBoosting() > vpu::GetVecFloat_Zero())
        {
            if (mfSpeedMPH > mpAttribs->mBoostAttribs.GetMaxBoostSpeed() * lfBoostMaxSpeedScale)
            {
                lfEngineTorque = vpu::GetVecFloat_Zero();
            }
        }
        else
        {
            if (mfSpeedMPH > mpAttribs->mBaseAttribs.GetMaxSpeed() * lfBoostMaxSpeedScale)
            {
                lfEngineTorque = vpu::GetVecFloat_Zero();
            }
        }

        if (lbHandbrake && !(lfVehicleZSpeedMPS < VecFloat(KF_SPEED_TO_ALLOW_LOCKING_WHEELS)))
        {
            maWheels[eRearLeftWheel].AddLocalTorque(lfEngineTorque);
            maWheels[eRearRightWheel].AddLocalTorque(lfEngineTorque);
        }
        else
        {
            maWheels[eRearLeftWheel].AddLocalTorque(lfEngineTorque * mpAttribs->mBaseAttribs.GetPowerToRear());
            maWheels[eRearRightWheel].AddLocalTorque(lfEngineTorque * mpAttribs->mBaseAttribs.GetPowerToRear());
            maWheels[eFrontLeftWheel].AddLocalTorque(lfEngineTorque * mpAttribs->mBaseAttribs.GetPowerToFront());
            maWheels[eFrontRightWheel].AddLocalTorque(lfEngineTorque * mpAttribs->mBaseAttribs.GetPowerToFront());
        }
    }

    // @0x825F6338  VehiclePhysics::UpdateDownForce (DWARF VehiclePhysics.cpp:1573)
    //   In the air a force of the car's mass and its down force attribute, growing with the speed along the ground, brings it
    //   back down. On the road the aerodynamic one is raised when the car points up or down or slides sideways.
    void VehiclePhysics::UpdateDownForce()
    {
        Vector3 lDownForce;

        if (mbHasAir)
        {
            VecFloat lvfDownForceScale;
            static f32 lfMaxDownforceSpeedRatio = 0.3f;   // 0x82F2A514

            CGS_ASSERT_AT(!vpu::IsZero(mpAttribs->mBaseAttribs.GetMaxSpeed()), "Zero max speed in attribsys data updating downforce", CGS_ARTIST_SURFACE_FILE, 1582);
            Vector3 lLinearVelocity = mLinearVelocity;

            lLinearVelocity.SetY(vpu::GetVecFloat_Zero());
            lvfDownForceScale = vpu::Max(VecFloat(lfMaxDownforceSpeedRatio), vpu::Magnitude(lLinearVelocity) / mpAttribs->mBaseAttribs.GetMaxSpeed()) / VecFloat(lfMaxDownforceSpeedRatio);
            lDownForce = vpu::GetVector3_Zero();
            lDownForce.SetY(-mpAttribs->mBaseAttribs.GetMass() * mpAttribs->mBaseAttribs.GetDownForce() * lvfDownForceScale);

            AddLocalForce(lDownForce, rw::physics::WORLD_SPACE, vpu::GetVector3_Zero(), rw::physics::BODY_SPACE);
        }
        else
        {
            VecFloat lfDownforceStabilityFactor = vpu::GetVecFloat_One();
            const f32 KF_DOWN_FORCE_NORMAL_FACTOR = 20.0f;   // 0x8208F9D4

            if (!vpu::IsZero(mLinearVelocity))
            {
                lfDownforceStabilityFactor = vpu::GetFloat(vpu::Abs(GetTransform().zAxis.Y()) + vpu::Abs(vpu::Dot(vpu::Normalize(mLinearVelocity), mTransform.xAxis))) * KF_DOWN_FORCE_NORMAL_FACTOR;
            }

            lDownForce.Set(vpu::GetVecFloat_Zero(), -GetDownForce() * lfDownforceStabilityFactor, vpu::GetVecFloat_Zero());

            AddWorldSpaceForce(lDownForce);
        }

        if (mpDebugComponent)
        {
            mpDebugComponent->RecordDownForce(lDownForce);
        }
    }

// [clean] SwitchAttribs  @0x8261E498
    // @0x8261E498  BrnPhysics::Vehicle::VehiclePhysics::SwitchAttribs  (21 insns; was an
    //   export-set JSON hole -- exported fresh from the .i64 this wave)
    //     bl SimpleVehiclePhysics::SwitchAttribs (this, lpAttribs)
    //     mpAttribs (+0x720) = lpAttribs
    //     memcpy(&mEngine (+0xF00), lpAttribs + 0x190 (mEngineAttribs), 0xA0)
    //     bl SetupSuspension
    void VehiclePhysics::SwitchAttribs(VehicleAttribs* lpAttribs)
    {
        SimpleVehiclePhysics::SwitchAttribs(lpAttribs);
        mpAttribs = lpAttribs;
        mEngine.SwitchAttribs(&lpAttribs->mEngineAttribs);   // Engine.h:74, the 0xA0 copy (0x8261E4B4..0x8261E4C8)
        SetupSuspension();
    }

// [clean] SwitchAIDonuttingAttribs  @0x8261FED8
    // @0x8261FED8  BrnPhysics::Vehicle::VehiclePhysics::SwitchAIDonuttingAttribs  (29 insns)
    //   Entering (lbDonutting): VehicleAttribs::SetupAttribsForDonutAI(&mAIVehicleAttribs);
    //     latch mbIsUsingAIDonutAttribs = 1. (The caller -- Update -- follows with the
    //     SimpleVehiclePhysics::SwitchAttribs / mpAttribs / engine-memcpy / SetupSuspension
    //     sequence itself.)
    //   Leaving: VehicleAttribs::SetupAttribsForAI(&mAIVehicleAttribs, &mPlayerVehicleAttribs);
    //     then the full switch sequence onto mPlayerVehicleAttribs, then clear the latch.
    // ARTIST stores the parameter itself in both exits (`stb r29, 0x10f7(r31)`, 0x8261FF00 / 0x8261FF40): one
    // statement after the if / else, not the constants 1 and 0 per arm.
    void VehiclePhysics::SwitchAIDonuttingAttribs(bool lbDoDonutting)
    {
        if (lbDoDonutting)
        {
            mAIVehicleAttribs.SetupAttribsForDonutAI();
        }
        else
        {
            mAIVehicleAttribs.SetupAttribsForAI(&mPlayerVehicleAttribs);
            // The full switch is VehiclePhysics::SwitchAttribs (0x8261E498), which ARTIST inlines here (0x8261FF1C..0x8261FF3C).
            SwitchAttribs(&mPlayerVehicleAttribs);
        }
        mbIsUsingAIDonutAttribs = lbDoDonutting;
    }

    // ==============================================================================================
    // THE WHEEL CLUSTER (wheel-cluster wave, 2026-08-07). UpdateWheels @0x8261E4F0 (1130
    // insns) + its four exclusive helper callees (X360 xrefs-to are exactly {UpdateWheels} for
    // all four). Every constant below is image-attested: the 0x82FBxxxx names are static-init'd
    // BSS splats whose writer thunks (the 0x82C5C5F0..0x82C5CE3x initializer bank) each name one
    // rdata source scalar, read via x360rd (self-test 10/10). NOTHING here is tuned or guessed.
    // ==============================================================================================

    // @0x825D05F0  VehiclePhysics::UpdateBurnout (DWARF VehiclePhysics.cpp:2137)
    //   Gas and brake down with the rear wheels outrunning the front ones is a burnout, which has to begin (nearly) at rest.
    //   The rear wheels then spin up to KVF_BURNOUT_REAR_WHEEL_ANGULAR_VEL.
    void VehiclePhysics::UpdateBurnout(const BrnPlayerDriverControls* lpControls)
    {
        CGS_ASSERT_AT(lpControls != NULL, "lpControls != NULL", CGS_ARTIST_SURFACE_FILE, 2139);

        bool lbGasAndBrakeLockedOn;
        bool lbRearWheelsSpinningForward;
        bool lbRearWheelsSpinningFasterThanFront;

        const VecFloat lvfFrontLeftAngularVel = maWheels[eFrontLeftWheel].GetAngularVelocity();
        const VecFloat lvfFrontRightAngularVel = maWheels[eFrontRightWheel].GetAngularVelocity();
        const VecFloat lvfRearLeftAngularVel = maWheels[eRearLeftWheel].GetAngularVelocity();
        const VecFloat lvfRearRightAngularVel = maWheels[eRearRightWheel].GetAngularVelocity();

        lbGasAndBrakeLockedOn = lpControls->mfGas > KVF_BURNOUT_GAS_BRAKE_THRESHOLD && lpControls->mfBrake > KVF_BURNOUT_GAS_BRAKE_THRESHOLD;

        lbRearWheelsSpinningForward = lvfRearLeftAngularVel > vpu::GetVecFloat_Zero() && lvfRearRightAngularVel > vpu::GetVecFloat_Zero();

        const VecFloat lvfFrontAvgWheelVel = (lvfFrontLeftAngularVel + lvfFrontRightAngularVel) * vpu::GetVecFloat_Half();
        const VecFloat lvfRearAvgWheelVel = (lvfRearLeftAngularVel + lvfRearRightAngularVel) * vpu::GetVecFloat_Half();
        const VecFloat lvfWheelVelDiff = vpu::Max(lvfRearAvgWheelVel - lvfFrontAvgWheelVel, vpu::GetVecFloat_Zero());

        lbRearWheelsSpinningFasterThanFront = lvfWheelVelDiff > KVF_BURNOUT_REAR_FRONT_MIN_ANG_VEL_DIFF;

        if (lbGasAndBrakeLockedOn && lbRearWheelsSpinningForward && lbRearWheelsSpinningFasterThanFront)
        {
            const bool lbStartNewBurnout = vpu::MagnitudeSquared(mLinearVelocity) < KVF_BURNOUT_MAX_SPEED_MPS_SQ;

            if (mbDoingBurnout || lbStartNewBurnout)
            {
                if (lvfRearAvgWheelVel < KVF_BURNOUT_REAR_WHEEL_ANGULAR_VEL)
                {
                    const VecFloat lvfNewRearLeftAngularVel = lvfRearLeftAngularVel * KVF_BURNOUT_REAR_WHEEL_ANGULAR_VEL_MULTIPLIER;
                    const VecFloat lvfNewRearRightAngularVel = lvfRearRightAngularVel * KVF_BURNOUT_REAR_WHEEL_ANGULAR_VEL_MULTIPLIER;

                    maWheels[eRearLeftWheel].SetAngularVelocity(lvfNewRearLeftAngularVel);
                    maWheels[eRearRightWheel].SetAngularVelocity(lvfNewRearRightAngularVel);
                }

                mbDoingBurnout = true;
            }
        }
        else
        {
            mbDoingBurnout = false;
        }
    }

    // @0x825F6648  VehiclePhysics::UpdateWheelInertia (DWARF VehiclePhysics.cpp:1774)
    //   Wheels roll freely unless a burnout makes the four of them heavy, or the hand brake locks an axle: the rear one of a
    //   slow car with driven rear wheels and of a car in a forward gear, the front one otherwise.
    void VehiclePhysics::UpdateWheelInertia()
    {
        maWheels[eRearLeftWheel].SetInertiaType(Wheel::eWheelInertiaTypeDriven);
        maWheels[eRearRightWheel].SetInertiaType(Wheel::eWheelInertiaTypeDriven);
        maWheels[eFrontLeftWheel].SetInertiaType(Wheel::eWheelInertiaTypeDriven);
        maWheels[eFrontRightWheel].SetInertiaType(Wheel::eWheelInertiaTypeDriven);

        if (mbDoingBurnout)
        {
            maWheels[eFrontLeftWheel].SetInertiaType(Wheel::eWheelInertiaTypeDriven_Burnout);
            maWheels[eFrontRightWheel].SetInertiaType(Wheel::eWheelInertiaTypeDriven_Burnout);
            maWheels[eRearLeftWheel].SetInertiaType(Wheel::eWheelInertiaTypeDriven_Burnout);
            maWheels[eRearRightWheel].SetInertiaType(Wheel::eWheelInertiaTypeDriven_Burnout);
        }
        else if (mbHandBrake)
        {
            mbDoingBurnout = false;

            if (vpu::Abs(vpu::Magnitude(mLinearVelocity)) < VecFloat(KF_SPEED_TO_ALLOW_LOCKING_WHEELS))
            {
                if (!rw::math::fpu::IsZero(mpAttribs->mBaseAttribs.GetPowerToRear()))
                {
                    maWheels[eRearLeftWheel].SetAngularVelocity(vpu::GetVecFloat_Zero());
                    maWheels[eRearLeftWheel].SetInertiaType(Wheel::eWheelInertiaTypeLocked);
                    maWheels[eRearRightWheel].SetAngularVelocity(vpu::GetVecFloat_Zero());
                    maWheels[eRearRightWheel].SetInertiaType(Wheel::eWheelInertiaTypeLocked);
                }
                else
                {
                    maWheels[eFrontLeftWheel].SetAngularVelocity(vpu::GetVecFloat_Zero());
                    maWheels[eFrontLeftWheel].SetInertiaType(Wheel::eWheelInertiaTypeLocked);
                    maWheels[eFrontRightWheel].SetAngularVelocity(vpu::GetVecFloat_Zero());
                    maWheels[eFrontRightWheel].SetInertiaType(Wheel::eWheelInertiaTypeLocked);
                }
            }
            else
            {
                if (mEngine.GetGear() != 0)
                {
                    maWheels[eRearLeftWheel].SetAngularVelocity(vpu::GetVecFloat_Zero());
                    maWheels[eRearLeftWheel].SetInertiaType(Wheel::eWheelInertiaTypeLocked);
                    maWheels[eRearRightWheel].SetAngularVelocity(vpu::GetVecFloat_Zero());
                    maWheels[eRearRightWheel].SetInertiaType(Wheel::eWheelInertiaTypeLocked);
                }
                else
                {
                    maWheels[eFrontLeftWheel].SetAngularVelocity(vpu::GetVecFloat_Zero());
                    maWheels[eFrontLeftWheel].SetInertiaType(Wheel::eWheelInertiaTypeLocked);
                    maWheels[eFrontRightWheel].SetAngularVelocity(vpu::GetVecFloat_Zero());
                    maWheels[eFrontRightWheel].SetInertiaType(Wheel::eWheelInertiaTypeLocked);
                }
            }
        }
    }

    // @0x825D0238  VehiclePhysics::UpdateBrakesAndGetBrakingFactor (DWARF VehiclePhysics.cpp:1675)
    //   The brakes come on over time and go off at once. The pedal that slows the car is the brake in a forward gear and the
    //   gas in reverse; the hand brake counts as one that the steering eases. A car left alone near rest brakes itself.
    VecFloat VehiclePhysics::UpdateBrakesAndGetBrakingFactor(const BrnPlayerDriverControls* lpControls, const VecFloat lfTimeStep)
    {
        f32 lfBrakeValue;
        const f32 lfGasValue = lpControls->mfGas;
        bool lbNoControlsPressed;

        lbNoControlsPressed = lfGasValue < 0.1f && lpControls->mfBrake < 0.1f;

        if (mbHandBrake)
        {
            if (mu8DriftState != eDriftState_None || mbHasAir)
            {
                return vpu::GetVecFloat_Zero();
            }

            DampPitchYawRoll(vpu::GetVecFloat_Zero(), mpAttribs->mBaseAttribs.GetRollDampingOnTakeOff(), vpu::GetVecFloat_Zero(), lfTimeStep);
            lfBrakeValue = vpu::GetVecFloat_One() - rw::math::fpu::Abs(lpControls->mfSteering);
        }
        else if (mEngine.GetGear() != 0)
        {
            if (mfSpeedMPH < 0.0f)
            {
                return vpu::GetVecFloat_Zero();
            }

            lfBrakeValue = lpControls->mfBrake;

            if (mfSpeedMPH > mpAttribs->mDriftAttribs.GetMinSpeedForDrift() && mi8NumWorldCollisions > 0)
            {
                SetBrakeScale(vpu::Min(GetBrakeScale(), KF_AUTO_BRAKING_AMOUNT));
            }

            if (mfSpeedMPH < KF_SPEED_TO_APPLY_AUTO_BRAKING && lbNoControlsPressed)
            {
                SetBrakeScale(KF_AUTO_BRAKING_AMOUNT);
            }
        }
        else
        {
            if (mfSpeedMPH > 0.0f)
            {
                return vpu::GetVecFloat_Zero();
            }

            lfBrakeValue = lfGasValue;

            if (mfSpeedMPH > -KF_SPEED_TO_APPLY_AUTO_BRAKING && lbNoControlsPressed)
            {
                SetBrakeScale(KF_AUTO_BRAKING_AMOUNT);
            }
        }

        if (lfBrakeValue > 0.1f)
        {
            if (lfBrakeValue > GetBrakeScale())
            {
                SetBrakeScale(GetBrakeScale() + lfTimeStep * lfBrakeValue * mpAttribs->mBaseAttribs.GetTimeForFullBrakeRecip());
            }
            else
            {
                SetBrakeScale(lfBrakeValue);
            }

            SetBrakeScale(vpu::Min(GetBrakeScale(), vpu::GetVecFloat_One()));

            return mpAttribs->mBaseAttribs.mBrakeScaleToFactorCurve.GetInterped(GetBrakeScale());
        }

        SetBrakeScale(vpu::GetVecFloat_Zero());
        return vpu::GetVecFloat_Zero();
    }

    // @0x825D0940  BrnPhysics::Vehicle::VehiclePhysics::LimitDifferential  (67 insns, leaf)
    // The open-differential coupling: clamp both driven wheels' spin (mIntegrationVariables.x)
    // into a +/-(10% of |average|) band around their average. Both constants are the function's
    // own lazy-init statics (unk_82FBA0F0 <- flt_82001DA0 == 0.5, guard bit 0 of dword_82FBA100;
    // unk_82FBA0E0 <- flt_82004014 == 0.1, guard bit 1).
    void VehiclePhysics::LimitDifferential(EVehicleDrivenWheel leWheelA, EVehicleDrivenWheel leWheelB)
    {
        // DWARF VehiclePhysics.cpp:2250..:2260: the four VecFloat locals, then the two function-local statics in
        // declaration order (guard bits 0 and 1 of 0x82FBA100, 0x825D0948 / 0x825D0988..0x825D09A0).
        VecFloat lfAverageWheelVel;
        VecFloat lfAllowedVariance;
        VecFloat lfMaxVel;
        VecFloat lfMinVel;

        static const VecFloat KF_NUM_WHEELS_RECIP(0.5f);   // :2255  0x82001DA0 (0.5f) -> slot 0x82FBA0F0
        lfAverageWheelVel = (maWheels[leWheelA].mIntegrationVariables.X() + maWheels[leWheelB].mIntegrationVariables.X())
                          * KF_NUM_WHEELS_RECIP;

        static const VecFloat KF_ALLOWED_VARIANCE(0.1f);   // :2260  0x82004014 (0.1f) -> slot 0x82FBA0E0
        lfAllowedVariance = vpu::Abs(lfAverageWheelVel) * KF_ALLOWED_VARIANCE;   // vandc sign mask == Abs

        lfMaxVel = lfAverageWheelVel + lfAllowedVariance;
        lfMinVel = lfAverageWheelVel - lfAllowedVariance;

        // Wheel::GetAngularVelocity / SetAngularVelocity are the spin-rate lane (x) of mIntegrationVariables; the clamp is
        // vmaxfp then vminfp (0x825D0A1C..0x825D0A20, 0x825D0A38..0x825D0A3C).
        maWheels[leWheelA].mIntegrationVariables.GetX() =
            vpu::Clamp(maWheels[leWheelA].mIntegrationVariables.X(), lfMinVel, lfMaxVel);
        maWheels[leWheelB].mIntegrationVariables.GetX() =
            vpu::Clamp(maWheels[leWheelB].mIntegrationVariables.X(), lfMinVel, lfMaxVel);
    }

    // ---- [wheel-bpv] PC bring-up instrument -- NOT IN THE X360 BINARY -----------------------------
    // OPT-IN (BRN_WHEEL_BPV_PROBE=1). UpdateWheels prints, for the PLAYER car, the first 40 AIRBORNE
    // wheels of a ROTATING body (|omega| > 0.05) -- mBodyPointVelocity as written by
    // CalculateBodyVelocityAtWheelContact, as the lever arm it implies:
    // |mBodyPointVelocity - mLinearVelocity| / |mAngularVelocity| (the component of r perpendicular
    // to omega). G54-D1: the console's airborne arm is the body-local wheel position
    // rotated (a body-scale arm, ~1-3 m); the old streamed-minus-Pos() arm implied |worldPos|.

// [clean] UpdateWheels  @0x8261E4F0
    // @0x8261E4F0  BrnPhysics::Vehicle::VehiclePhysics::UpdateWheels  (1130 insns)
    // THE PER-WHEEL TRACTION/CONTACT CORE -- the stage UpdateDriving runs between the
    // suspension virtual and UpdateInAirBehaviour. Register-traced end to end; the stage list:
    //
    //   0x8261E518  UpdateBurnout(controls) ; UpdateWheelInertia()
    //   0x8261E524  mSteeringDirection (+0x10E0) = R(Up, mvSteeringAngle .x) * At -- one inlined
    //               XMVectorSinCos over unk_82000BD0..C60 (the table three waves decoded; now
    //               XboxMath::XMVectorSinCos, as in SetWheelVelocities) + the Rodrigues rows, applied
    //               to mTransform.At()
    //   0x8261E7A4  lbInReverse   = (0 > mfSpeedMPH) || mEngine.mu8CurrentGear == 0  (r22)
    //   0x8261E7CC  lbGasReleased = controls->mfGas < 0.1 [flt_82004014]             (r23)
    //   0x8261E7E8  CalculateBodyVelocityAtWheelContact x4, order 2,3,0,1 -- v1 carries the
    //               pair's roll direction (At for the rear pair, mSteeringDirection front),
    //               v2 = dt; both DEAD in the callee
    //   0x8261E838  JUST-LANDED SPIN-UP x4 (order 2,3,0,1): wheels with mbIsOnGround set and
    //               mbWasOnGroundLastUpdate clear get mIntegrationVariables.y = 0 [vrlimi 4],
    //               .x = dot3(mBodyPointVelocity, rollDir) / mSlipVariables.w (radius; vrefp +
    //               two Newton) [vrlimi 8], mbBrokenAdhesiveLimit = false -- the SetWheelVelocities
    //               per-wheel idiom, re-seeded from the touchdown velocity
    //   0x8261EA58  TORQUE INTEGRATE x4 (order 1,0,3,2): mIntegrationVariables.x +=
    //               .y * dt * mSuspensionAndInertiaVariables.w (invInertia); .y = 0
    //   0x8261EB68  v124 = UpdateBrakesAndGetBrakingFactor(controls, dt)
    //   0x8261EB6C  THE MAGIC BRAKE FORCE (only while mu8DriftState == 0 && !mbHasAir):
    //               t = min(|mfSteering|, 1.0); blend = lerp(MagicBrakeFactorStraightLine [.z
    //               lane], MagicBrakeFactorTurning [.y lane], t) (asserts IsValid of both,
    //               :1928/:1929); force.z = -brakeFactor * mfMass * blend * sign(mfSpeedMPH) *
    //               clamp01(|dot3(mLinearVelocity, At)|); lane-finite assert ("Invalid brake
    //               force: ...", :1951); AddLocalSpaceForce({0,0,z})
    //   0x8261EDF8  THE DRIVEN-AXLE FACTOR v126: while driving (gas > 0 || brake < 0.9
    //               [flt_82005450]) = clamp((mfSpeedMPH - 60 [unk_82FB9E20]) / 10 [unk_82FB83C0,
    //               vrefp+Newton recip], 0 [unk_82FB91A0], 0.75 [unk_82FB9D00]) * v124; else v124
    //   0x8261EE94  PowerToRear < 0.1 (FWD car) -> SWAP v124/v126 (the reduced factor follows
    //               the driven axle)
    //   0x8261EF0C  a front wheel spinning faster than its rear counterpart (w1 > w3 || w0 > w2)
    //               -> v126 = 0
    //   0x8261EF80  front pair maxAngVel = Engine::GetMaxWheelAngularVelocity().x, or 10000.0
    //               [flt_82005D9C] when PowerToFront is (eps-)zero; rear pair reloads the engine
    //               vector fresh before EACH wheel
    //   0x8261F038  Wheel::UpdateVelocity x4 (order 1,0 with v124; 3,2 with v126; v4/v5 =
    //               unk_82FB9E10 == 100.0 / unk_82FB9380 == 1000.0)
    //   0x8261F0C4  LimitDifferential(REAR pair)
    //   0x8261F0D4  count wheels with (mbIsOnGround && mbHasTraction) -> r27
    //   0x8261F14C  CalculateNewVelocity(dt)
    //   0x8261F158  [+0x14 vcall == IsPlayerVehicleActuallyInShowtime -> skip friction]
    //   0x8261F180  GetDownForce(); fwd = dot3(mLinearVelocity, At)
    //   0x8261F1C4  IsCounterSteeringAtLowSpeed(splat(fwd), mfSteering, mfGas):
    //                 YES -> boosted = (|min(yawRate, 3.0 [flt_82004270])| *
    //                        LowSpeedTyreFrictionTractionControl [+0x90 .z] + 1.0) * downforce;
    //                        rear grip = (fwd >= -5.0 [flt_82094774]) ? boosted : downforce;
    //                        front grip = boosted
    //                 NO  -> both = downforce
    //   0x8261F2F4  HandleWheelPairFriction(2,3, At, rearGrip, dt, grip(2), grip(3), r27>2, 0);
    //               CalculateNewVelocity(dt);
    //               HandleWheelPairFriction(0,1, mSteeringDirection, frontGrip, dt, grip(0),
    //               grip(1), r27>2, 0)  [GetSurfaceGrip call order per pair: B then A]
    //   0x8261F410  CalculateNewVelocity(dt)
    //   0x8261F414  [mbCrashing && 3500.0 [unk_82FB90C0] > attribs Mass]
    //               HandleWheelFrictionCrashing(2)(3)(0)(1) with v1 = dt
    //   0x8261F494  [!mbFrozen || controls->mbIsOnStartLine] ROTATION ADVANCE x4 (order 1,0,3,2):
    //               mIntegrationVariables.z = wrap(.z + .x * dt) into [-pi, pi) via
    //               unk_82FB9260 == 1/(2pi), unk_82FB92A0 == 2pi, unk_82FB92C0 == pi
    void VehiclePhysics::UpdateWheels(const BrnPlayerDriverControls* lpControls, VecFloat lvfTimeStep)
    {
        static const f32 KF_PEDAL_DEADZONE      = 0.1f;      // flt_82004014
        static const f32 KF_BRAKE_DRIVING_GATE  = 0.9f;      // flt_82005450
        static const f32 KF_UNDRIVEN_MAX_SPIN   = 10000.0f;  // flt_82005D9C
        static const f32 KF_YAW_RATE_CAP        = 3.0f;      // flt_82004270
        static const f32 KF_REVERSE_SPEED_GATE  = -5.0f;     // flt_82094774
        static const f32 KF_PI                  = 3.1415927410125732f;    // unk_82FB92C0 <- flt_8208F5FC
        static const f32 KF_EPSILON             = 1.1920928955078125e-07f;   // stru_8208F620[0]

        UpdateBurnout(lpControls);
        UpdateWheelInertia();

        // ---- 0x8261E524: mSteeringDirection = R(Up, steeringAngle) * At ----------------------
        // The same inlined XMVectorSinCos + Rodrigues block SetWheelVelocities carries; the store
        // target here is the member (+0x10E0). The SinCos (0x8261E524..0x8261E710: sine in v10, cosine
        // in v11) is XboxMath::XMVectorSinCos bit for bit -- the real words run on emu64 agree with it on
        // 1500 angles (FX-GATE, crash parity 2026-09-25; std::sin / std::cos stood in before).
        {
            const Vector3& lvUp = mTransform.Up();
            const Vector3& lvAt = mTransform.At();

            const f32 lfSteerAngle =
                mvSteeringAngle_Steering_PrevSteering_DriftGasLetOffAmount.mV.x;
            f32 lfSin;
            f32 lfCos;
            XboxMath::XMVectorSinCos(&lfSin, &lfCos, lfSteerAngle);

            // The Rodrigues rows and the product with At, 0x8261E6F0..0x8261E79C, in the console's
            // roundings (SteeredDirection above), stored by `stvx128 v0, r0, r14` at 0x8261E7A0.
            mSteeringDirection = SteeredDirection(lvUp, lvAt, lfSin, lfCos);
        }

        const Vector3& lvAt = mTransform.At();

        // r22 / r23: reverse and gas-released, computed once beside the sincos block.
        const bool lbInReverse   = (0.0f > mfSpeedMPH.mV.x) || (mEngine.GetGear() == 0);
        const bool lbGasReleased = lpControls->mfGas < KF_PEDAL_DEADZONE;

        // ---- 0x8261E7E8: body velocity at each wheel contact (order 2,3,0,1) -----------------
        CalculateBodyVelocityAtWheelContact(eRearLeftWheel,   lvAt,               lvfTimeStep);
        CalculateBodyVelocityAtWheelContact(eRearRightWheel,  lvAt,               lvfTimeStep);
        CalculateBodyVelocityAtWheelContact(eFrontLeftWheel,  mSteeringDirection, lvfTimeStep);
        CalculateBodyVelocityAtWheelContact(eFrontRightWheel, mSteeringDirection, lvfTimeStep);

        // ---- [wheel-bpv] witness (opt-in, see WheelBpvProbeArmed; not console state) -----------

        // ---- 0x8261E838: just-landed spin-up (order 2,3,0,1) ---------------------------------
        static const EVehicleDrivenWheel kaeLandOrder[eNumDrivenWheels] = {
            eRearLeftWheel, eRearRightWheel, eFrontLeftWheel, eFrontRightWheel };
        for (s32 li = 0; li < eNumDrivenWheels; ++li)
        {
            Wheel& lrWheel = maWheels[kaeLandOrder[li]];
            if (!lrWheel.GetRoadContact().mbIsOnGround ||
                lrWheel.GetRoadContact().mbWasOnGroundLastUpdate)
                continue;

            const Vector3& lvRollDir =
                (kaeLandOrder[li] == eFrontLeftWheel || kaeLandOrder[li] == eFrontRightWheel)
                    ? mSteeringDirection : lvAt;

            lrWheel.mIntegrationVariables.mV.y = 0.0f;                        // vrlimi 4 (y)
            lrWheel.mIntegrationVariables.mV.x =                              // vrlimi 8 (x)
                vpu::Dot(lrWheel.mBodyPointVelocity, lvRollDir) / lrWheel.mSlipVariables.mV.w;
            lrWheel.mbBrokenAdhesiveLimit = false;                         // stb 0 -> +0xD5
        }

        // ---- 0x8261EA58: integrate the accumulated torque (order 1,0,3,2) --------------------
        static const EVehicleDrivenWheel kaeIntegrateOrder[eNumDrivenWheels] = {
            eFrontRightWheel, eFrontLeftWheel, eRearRightWheel, eRearLeftWheel };
        for (s32 li = 0; li < eNumDrivenWheels; ++li)
        {
            Wheel& lrWheel = maWheels[kaeIntegrateOrder[li]];
            lrWheel.mIntegrationVariables.mV.x += lrWheel.mIntegrationVariables.mV.y * lvfTimeStep.mV.x
                                             * lrWheel.mSuspensionAndInertiaVariables.mV.w;
            lrWheel.mIntegrationVariables.mV.y = 0.0f;
        }

        // ---- 0x8261EB68: the braking factor + the magic brake force --------------------------
        VecFloat lvfBrakeFactor = UpdateBrakesAndGetBrakingFactor(lpControls, lvfTimeStep);

        if (mu8DriftState == 0 && !mbHasAir)
        {
            // t = min(|steering|, 1.0) (the fsel vs f29 == 1.0).
            f32 lfT = std::fabs(lpControls->mfSteering);
            if (lfT > 1.0f) lfT = 1.0f;

            const Vector4& lvMagic = mpAttribs->mBaseAttribs
                .mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels;
            CGS_ASSERT_AT(lvMagic.mV.z == lvMagic.mV.z,
                       "IsValid( mpAttribs->mBaseAttribs.GetMagicBrakeFactorStraightLine() )", CGS_ARTIST_SURFACE_FILE, 1928);   // :1928
            CGS_ASSERT_AT(lvMagic.mV.y == lvMagic.mV.y,
                       "IsValid( mpAttribs->mBaseAttribs.GetMagicBrakeFactorTurning() )", CGS_ARTIST_SURFACE_FILE, 1929);        // :1929
            const f32 lfBlend = lvMagic.mV.z + lfT * (lvMagic.mV.y - lvMagic.mV.z);   // lerp(Straight, Turning, t)

            // sign(mfSpeedMPH) as the {+1, 0, -1} vsel chain.
            const f32 lfSgn = (mfSpeedMPH.mV.x > 0.0f) ? 1.0f
                             : ((mfSpeedMPH.mV.x >= 0.0f) ? 0.0f : -1.0f);

            // clamp01(|forward speed|).
            f32 lfFwdScale = std::fabs(vpu::Dot(mLinearVelocity, lvAt));
            if (lfFwdScale > 1.0f) lfFwdScale = 1.0f;

            const f32 lfForceZ = -lvfBrakeFactor.mV.x * mfMass.mV.x * lfBlend * lfSgn * lfFwdScale;

            CGS_ASSERT_AT(lfForceZ == lfForceZ,
                       "Invalid brake force: lfBrakeFactor, mfMass, lvfSteeringBrakeFactor, "
                       "lvfSgnSpeedMph", CGS_ARTIST_SURFACE_FILE, 1951);   // the gpcMessageBuffer stream, :1951 -- lowered
            AddLocalSpaceForce(MakeVehicleVector3( 0.0f, 0.0f, lfForceZ, 0.0f ));   // vrlimi 2 (z) of zero
        }

        // ---- 0x8261EDF8: the driven-axle brake factor ----------------------------------------
        f32 lfFrontFactor = lvfBrakeFactor.mV.x;   // v124
        f32 lfRearFactor;                       // v126
        if (lpControls->mfGas > 0.0f || lpControls->mfBrake < KF_BRAKE_DRIVING_GATE)
        {
            f32 lfRamp = (mfSpeedMPH.mV.x - KF_MIN_REAR_BRAKING_SPEED.mV.x) / KF_MIN_REAR_BRAKING_RANGE.mV.x;
            if (lfRamp < KF_MIN_REAR_BRAKE_FACTOR.mV.x) lfRamp = KF_MIN_REAR_BRAKE_FACTOR.mV.x;
            if (lfRamp > KF_MAX_REAR_BRAKE_FACTOR.mV.x) lfRamp = KF_MAX_REAR_BRAKE_FACTOR.mV.x;
            lfRearFactor = lfRamp * lvfBrakeFactor.mV.x;
        }
        else
        {
            lfRearFactor = lvfBrakeFactor.mV.x;
        }

        // FWD car (PowerToRear < 0.1): the reduced factor follows the driven axle.
        if (KF_PEDAL_DEADZONE > mpAttribs->mBaseAttribs
                .mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.mV.z)
        {
            const f32 lfSwap = lfRearFactor;
            lfRearFactor  = lfFrontFactor;
            lfFrontFactor = lfSwap;
        }

        // A front wheel spinning faster than its rear counterpart zeroes the rear factor.
        if (maWheels[eFrontRightWheel].mIntegrationVariables.mV.x >
                maWheels[eRearRightWheel].mIntegrationVariables.mV.x ||
            maWheels[eFrontLeftWheel].mIntegrationVariables.mV.x >
                maWheels[eRearLeftWheel].mIntegrationVariables.mV.x)
        {
            lfRearFactor = 0.0f;
        }

        // ---- 0x8261EF80: per-axle rev limits + the four Wheel::UpdateVelocity calls ----------
        f32 lfFrontMax = mEngine.GetMaxWheelAngularVelocity().mV.x;
        if (std::fabs(mpAttribs->mBaseAttribs
                .mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.mV.y) <= KF_EPSILON)
            lfFrontMax = KF_UNDRIVEN_MAX_SPIN;   // undriven front: effectively unlimited

        const VecFloat lvfFrontMax(lfFrontMax);
        const VecFloat lvfFrontFactor(lfFrontFactor);
        const VecFloat lvfRearFactor(lfRearFactor);
        const VecFloat lvfCapScale(KF_BRAKE_STATIC_FRICTION.mV.x);
        const VecFloat lvfDecelScale(KF_BRAKE_DYNAMIC_FRICTION.mV.x);

        maWheels[eFrontRightWheel].UpdateVelocity(lvfTimeStep, lvfFrontMax, lvfFrontFactor,
                                                  lvfCapScale, lvfDecelScale,
                                                  lbGasReleased, lbInReverse);
        maWheels[eFrontLeftWheel ].UpdateVelocity(lvfTimeStep, lvfFrontMax, lvfFrontFactor,
                                                  lvfCapScale, lvfDecelScale,
                                                  lbGasReleased, lbInReverse);
        // the rear pair reloads the engine vector FRESH before each wheel (two calls, as shipped).
        maWheels[eRearRightWheel].UpdateVelocity(lvfTimeStep, mEngine.GetMaxWheelAngularVelocity(),
                                                 lvfRearFactor, lvfCapScale, lvfDecelScale,
                                                 lbGasReleased, lbInReverse);
        maWheels[eRearLeftWheel ].UpdateVelocity(lvfTimeStep, mEngine.GetMaxWheelAngularVelocity(),
                                                 lvfRearFactor, lvfCapScale, lvfDecelScale,
                                                 lbGasReleased, lbInReverse);

        LimitDifferential(eRearLeftWheel, eRearRightWheel);

        // ---- 0x8261F0D4: wheels with real traction -------------------------------------------
        s32 liTractionCount = 0;
        for (s32 li = 0; li < eNumDrivenWheels; ++li)
        {
            if (maWheels[li].GetRoadContact().mbIsOnGround && maWheels[li].mbHasTraction)
                ++liTractionCount;
        }

        CalculateNewVelocity(lvfTimeStep);

        // ---- 0x8261F158: the tyre-friction pass (skipped entirely in showtime) ---------------
        if (!IsPlayerVehicleActuallyInShowtime())   // the +0x14 vcall
        {
            const f32 lfDownForce = GetDownForce().mV.x;
            const f32 lfFwdSpeed  = vpu::Dot(mLinearVelocity, lvAt);
            const bool lbMostWheels = liTractionCount > 2;

            f32 lfRearGrip;
            f32 lfFrontGrip;
            if (IsCounterSteeringAtLowSpeed(
                    MakeVehicleVecFloat( lfFwdSpeed, lfFwdSpeed, lfFwdSpeed, lfFwdSpeed ),
                    lpControls->mfSteering, lpControls->mfGas))
            {
                // boosted = (|min(yawRate, 3.0)| * LowSpeedTyreFrictionTractionControl + 1.0)
                //           * downforce   (fsel min, fabs, fmadds vs f29 == 1.0, fmuls)
                f32 lfYaw = mAngularVelocity.mV.y;
                if (lfYaw > KF_YAW_RATE_CAP) lfYaw = KF_YAW_RATE_CAP;
                const f32 lfBoosted =
                    (std::fabs(lfYaw) * mpAttribs->mBaseAttribs
                         .mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl.mV.z
                     + 1.0f) * lfDownForce;

                lfRearGrip  = (lfFwdSpeed >= KF_REVERSE_SPEED_GATE) ? lfBoosted : lfDownForce;
                lfFrontGrip = lfBoosted;
            }
            else
            {
                lfRearGrip  = lfDownForce;
                lfFrontGrip = lfDownForce;
            }

            // rear axle (GetSurfaceGrip call order per pair: B then A, as shipped).
            { const VecFloat lvGripRR = GetSurfaceGrip(eRearRightWheel);
              const VecFloat lvGripRL = GetSurfaceGrip(eRearLeftWheel);
              HandleWheelPairFriction(eRearLeftWheel, eRearRightWheel, lvAt,
                                      MakeVehicleVecFloat( lfRearGrip, lfRearGrip, lfRearGrip, lfRearGrip ),
                                      lvfTimeStep,
                                      MakeVehicleVecFloat( lvGripRL.mV.x, lvGripRL.mV.y, lvGripRL.mV.z, lvGripRL.mV.w ),
                                      MakeVehicleVecFloat( lvGripRR.mV.x, lvGripRR.mV.y, lvGripRR.mV.z, lvGripRR.mV.w ),
                                      lbMostWheels, false); }

            CalculateNewVelocity(lvfTimeStep);

            // front axle.
            { const VecFloat lvGripFR = GetSurfaceGrip(eFrontRightWheel);
              const VecFloat lvGripFL = GetSurfaceGrip(eFrontLeftWheel);
              HandleWheelPairFriction(eFrontLeftWheel, eFrontRightWheel, mSteeringDirection,
                                      MakeVehicleVecFloat( lfFrontGrip, lfFrontGrip, lfFrontGrip, lfFrontGrip ),
                                      lvfTimeStep,
                                      MakeVehicleVecFloat( lvGripFL.mV.x, lvGripFL.mV.y, lvGripFL.mV.z, lvGripFL.mV.w ),
                                      MakeVehicleVecFloat( lvGripFR.mV.x, lvGripFR.mV.y, lvGripFR.mV.z, lvGripFR.mV.w ),
                                      lbMostWheels, false); }
        }

        CalculateNewVelocity(lvfTimeStep);

        // ---- 0x8261F414: the crash scrub (light cars only) -----------------------------------
        // [wfc] instrument (opt-in, BRN_CRASH_RESPONSE_DIAG -- see the banner above
        // HandleWheelFrictionCrashing). The gate is sampled OUTSIDE the `if` on purpose: an
        // "it never runs" answer has to be distinguishable from "the probe never printed".
        // (mpAttribs is dereferenced only under mbCrashing, exactly as the shipped short-circuit does)
        const f32 lfWfcMass = mbCrashing
            ? mpAttribs->mBaseAttribs.mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.mV.x
            : 0.0f;


        if (mbCrashing && KVF_MAX_MASS_FOR_CRASH_FRICTION.mV.x > lfWfcMass)
        {
            HandleWheelFrictionCrashing(eRearLeftWheel,   lvfTimeStep);
            HandleWheelFrictionCrashing(eRearRightWheel,  lvfTimeStep);
            HandleWheelFrictionCrashing(eFrontLeftWheel,  lvfTimeStep);
            HandleWheelFrictionCrashing(eFrontRightWheel, lvfTimeStep);
        }

        // ---- [wfc] the ledger line -----------------------------------------------------------

        // ---- end [wfc] -----------------------------------------------------------------------

        // ---- 0x8261F494: advance the wheel rotation angles (order 1,0,3,2) -------------------
        // Runs unless the body is frozen -- except on the start line, where the wheels animate
        // through the freeze (controls->mbIsOnStartLine).
        if (!IsFrozen() || lpControls->mbIsOnStartLine)
        {
            for (s32 li = 0; li < eNumDrivenWheels; ++li)
            {
                Wheel& lrWheel = maWheels[kaeIntegrateOrder[li]];   // 1,0,3,2

                // angle' = z + x*dt, wrapped into [-pi, pi): subtract floor(angle/(2pi))*2pi,
                // then the two compare/select steps against +pi / -pi.
                f32 lfAngle = lrWheel.mIntegrationVariables.mV.z
                            + lrWheel.mIntegrationVariables.mV.x * lvfTimeStep.mV.x;
                lfAngle -= std::floor(lfAngle * (1.0f / rw::math::fpu::TWO_PI)) * rw::math::fpu::TWO_PI;   // vrfim
                if (lfAngle >= KF_PI)  lfAngle -= rw::math::fpu::TWO_PI;
                if (lfAngle < -KF_PI)  lfAngle += rw::math::fpu::TWO_PI;
                lrWheel.mIntegrationVariables.mV.z = lfAngle;   // vrlimi 2 (z)
            }
        }

        // ---- [wsus-t] the tyre half of the witness (player car only; same frame index) -------
        // ---- end [wsus-t] ---------------------------------------------------------------------
    }

    // @0x8262DE58 (DWARF VehiclePhysics.cpp:356). Reads the attributes again from the car's asset and sets the wheels, engine and
    // suspension up at their current places.
    bool VehiclePhysics::SetAttributes()
    {
        SimpleVehiclePhysics::SetAttributes();

        Vector3 laWheelPositions[eNumDrivenWheels];
        f32 lafWheelRadii[eNumDrivenWheels];
        for (u32 luWheelIdx = 0; luWheelIdx < eNumDrivenWheels; ++luWheelIdx)
        {
            lafWheelRadii[luWheelIdx] = maWheels[luWheelIdx].GetRadius();
            laWheelPositions[luWheelIdx] = maWheels[luWheelIdx].GetStreamedPosition() + mpAttribs->mBaseAttribs.mCOMOffset;
        }

        laWheelPositions[eFrontLeftWheel].GetY() -= mpAttribs->mSuspensionAttribs.GetFrontWheelHeightOffset();
        laWheelPositions[eFrontRightWheel].GetY() -= mpAttribs->mSuspensionAttribs.GetFrontWheelHeightOffset();
        laWheelPositions[eRearLeftWheel].GetY() -= mpAttribs->mSuspensionAttribs.GetRearWheelHeightOffset();
        laWheelPositions[eRearRightWheel].GetY() -= mpAttribs->mSuspensionAttribs.GetRearWheelHeightOffset();

        CGS_ASSERT_AT(mpAttribs != NULL, "mpAttribs != NULL", CGS_ARTIST_SURFACE_FILE, 378);
        CGS_ASSERT_AT(mpAttribs->IsValid(), "mpAttribs->IsValid()", CGS_ARTIST_SURFACE_FILE, 379);

        Attrib::Gen::burnoutcarasset lBaseCarAsset(mpAttribs->mAttribsKey, NULL);
        Attrib::Gen::physicsvehiclehandling lHandling(
            const_cast<Attrib::Collection*>(lBaseCarAsset.PhysicsVehicleHandlingAsset().GetCollection()), NULL);
        mpAttribs->SetupAttribs(lHandling);
        mpAttribs->mBaseAttribs.mCOMOffset += mHandlingBodyOffset;

        SetAttributes(laWheelPositions, lafWheelRadii);

        return true;
    }

    // DWARF VehiclePhysics.cpp:431; ARTIST expands it in SetAttributes() (0x8262E0A4..0x8262E10C).
    bool VehiclePhysics::SetAttributes(const Vector3* lpaWheelPositions, const f32* lpafWheelRadii)
    {
        SimpleVehiclePhysics::SetAttributes(lpaWheelPositions, lpafWheelRadii);
        mEngine.Prepare(&mpAttribs->mEngineAttribs);
        SetupSuspension();

        return true;
    }

// [clean] SetAttributes(VehicleAttribs*, const Vector3*, const f32*)  @0x8262E140
    // ==============================================================================================
    // @0x8262E140  BrnPhysics::Vehicle::VehiclePhysics::SetAttributes  (48 insns)
    //
    // THE IDA DATABASE LEAVES THIS ONE UNNAMED (`sub_8262E140`); the identification is settled by
    // three independent facts, not by its role -- see the declaration banner in VehiclePhysics.h.
    // The decisive one is the second assert's BAKED __FILE__/__LINE__ pair:
    // ".../VehicleManager/VehiclePhysics/VehiclePhysics.cpp", 0x19A == 410. A SimpleVehiclePhysics
    // function cannot carry a VehiclePhysics.cpp line number.
    //
    // Store/call map, read off the asm:
    //   0x8262E168  the :299 assert -- file ".../BrnSimpleVehiclePhysics.cpp", line 0x12B == 299
    //   0x8262E190  bl SimpleVehicleAttribs::SetupAttribs      r3 = this + 0x5A0 == &mSimpleAttribs
    //   0x8262E1A0  bl SimpleVehiclePhysics::SetAttributes     r4 = positions, r5 = radii
    //   0x8262E1A8  the :410 assert (VehiclePhysics.cpp), same "lpAttribs" message string
    //   0x8262E1CC  stw r30, 0x720(r31)                        mpAttribs = lpAttribs
    //   0x8262E1D8  bl SimpleVehiclePhysics::SetAttributes     the SECOND call, same two arguments
    //   0x8262E1E8  bl Engine::Prepare  r3 = this+0xF00, r4 = mpAttribs + 0x190 (mEngineAttribs);
    //               note the console RE-READS mpAttribs from +0x720 rather than reusing r30
    //   0x8262E1F0  bl VehiclePhysics::SetupSuspension
    //   0x8262E1F4  li r3, 1
    //
    // THE IDENTIFICATION IS NO LONGER CIRCUMSTANTIAL -- CONFIRMED 2026-08-11 by the sibling
    // wave: the PS3 build EXPORTS THIS FUNCTION NAMED at 0x735D20
    // (`_ZN10BrnPhysics7Vehicle14VehiclePhysics13SetAttributesEPNS0_14VehicleAttribsE`
    // `PKN2rw4math3vpu7Vector3EPKf` -- verified in references/DecFIGS/decfigs_func_files.json),
    // and the PS3 body of VehiclePhysics::Prepare @0x735DEC calls it BY THAT NAME with
    // `this + 2704 == &mPlayerVehicleAttribs` -- exactly the `addi r4,r31,0xAA0` the X360 passes.
    // The three circumstantial facts above still hold; they are corroboration now, not the proof.
    //
    // The first three statements are the console-INLINED
    // `SimpleVehiclePhysics::SetAttributes(VehicleAttribs*, const Vector3*, const f32*)`. That
    // overload was DECLARE-ONLY when this body first landed, so it was spelled flat here. It is no
    // longer: the sibling wave bodied it (BrnSimpleVehiclePhysics.cpp, recovered from this very
    // inline plus the matching one in SimpleVehiclePhysics::Prepare, PS3-attested at 0x734B10), so
    // the inline is REVERSED back into the call the original source wrote. That is this project's
    // own de-optimization rule, and it closes a declared-but-undefined symbol no per-TU gate could
    // see (the [[shadowing-redeclarations]] landmine).
    // ==============================================================================================
    bool VehiclePhysics::SetAttributes(VehicleAttribs* lpAttribs,
                                       const Vector3* lpaWheelPositions,
                                       const f32* lpafWheelRadii)
    {
        // ---- the base 3-arg overload, which the console INLINES here (0x8262E16C..0x8262E1A0):
        //      the :299 assert, SimpleVehicleAttribs::SetupAttribs @0x8262E190, then the 2-arg
        //      SetAttributes @0x8262E1A0. Reached BY NAME now that it has a body of its own.
        SimpleVehiclePhysics::SetAttributes(lpAttribs, lpaWheelPositions, lpafWheelRadii);

        // ---- this function's own body ----------------------------------------------------------
        CGS_ASSERT_AT(lpAttribs != 0, "lpAttribs", CGS_ARTIST_SURFACE_FILE, 410);                 // VehiclePhysics.cpp:410 (0x19A)
        mpAttribs = lpAttribs;                                   // stw r30, 0x720(r31)
        SimpleVehiclePhysics::SetAttributes(lpaWheelPositions, lpafWheelRadii);   // bl @0x8262E1D8

        mEngine.Prepare(&mpAttribs->mEngineAttribs);             // bl @0x8262E1E8 -- the console
                                                                 // RE-READS mpAttribs from +0x720
                                                                 // rather than reusing r30
        SetupSuspension();                                       // bl @0x8262E1F0
        return true;                                             // li r3, 1
    }

    // @0x82637C80 (DWARF VehiclePhysics.cpp:536).
    bool VehiclePhysics::Prepare(Matrix44Affine lTransform, Vector3 lLinearVelocity, Vector3 lAngularVelocity,
                                 Vector3 lHandlingBodyOffset, Vector3 lHalfExtent, const CgsGeometric::AxisAlignedBox& lAABB,
                                 VehicleAttribs* lpAttribs, const Vector3* lpaWheelPositions, const f32* lpafWheelRadii)
    {
        CGS_ASSERT_AT(lpAttribs != NULL, "lpAttribs != NULL", CGS_ARTIST_SURFACE_FILE, 538);

        mPlayerVehicleAttribs = *lpAttribs;
        mpAttribs = &mPlayerVehicleAttribs;

        SimpleVehiclePhysics::Prepare(lTransform, lLinearVelocity, lAngularVelocity, lHandlingBodyOffset, lHalfExtent, lAABB,
                                      lpAttribs, lpaWheelPositions, lpafWheelRadii);
        CGS_ASSERT_AT(vpu::IsValid(mHandlingBodyOffset), "rw::math::IsValid( mHandlingBodyOffset )", CGS_ARTIST_SURFACE_FILE, 555);

        SetAttributes(&mPlayerVehicleAttribs, lpaWheelPositions, lpafWheelRadii);
        CGS_ASSERT_AT(vpu::IsValid(mLocalInverseInertia.xAxis) && vpu::IsValid(mLocalInverseInertia.yAxis)
                      && vpu::IsValid(mLocalInverseInertia.zAxis),
                      "rw::math::IsValid( mLocalInverseInertia )", CGS_ARTIST_SURFACE_FILE, 560);
        CGS_ASSERT_AT(vpu::IsValid(mfMass), "rw::math::IsValid( mfMass )", CGS_ARTIST_SURFACE_FILE, 561);

        mAIVehicleAttribs.Construct();
        mAIVehicleAttribs.SetupAttribsForAI(lpAttribs);
        mAIVehicleAttribs.mAttribsKey = lpAttribs->mAttribsKey;

        Reset(lLinearVelocity);

        SetPlayerStatSpeed(vpu::GetVecFloat_One());
        SetPlayerStatStrength(vpu::GetVecFloat_One());
        SetPlayerStatControl(vpu::GetVecFloat_One());
        SetPlayerStatBoost(vpu::GetVecFloat_One());
        SetPropSpeedMaintainAlongZ(KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_Z);
        SetPropSpeedMaintainAlongVel(KF_DEFAULT_PROP_SPEED_MAINTAIN_ALONG_VEL);
        mSlamEffect.Clear();
        mShuntEffect.Clear();
        mUsedAirRams.Prepare();
        mUsedSpins.Prepare();
        mbCrashing = false;
        mbStartedDeforming = false;
        mbDeformationModelIsActive = false;
        mbIsUsingAIDonutAttribs = false;
        mbDeformedThisFrame = false;
        mbResetCarTransform = true;
        mbJustBeenSlammed = false;
        mbContactingWall = false;
        SetSecondsSinceLastWallContact(KF_WALL_CONTACT_TIME_SECONDS);
        mbOverrideSteering = false;
        SetSteeringOverride(vpu::GetVecFloat_Zero());
        mLastLinearVelocity.SetZero();
        SetTimeStandingStill(vpu::GetVecFloat_Zero());
        SetCoolDown(vpu::GetVecFloat_Zero());
        mPreviousControls.ResetType();
        mPreviousTransform = lTransform;
        meCarType = 3;
        mvfWheelFrictionLinearMultiplier = vpu::GetVecFloat_One();
        mLastLinearVelocity = lLinearVelocity;
        SetSolvePenetrationWeightFactor(KF_DEFAULT_SOLVE_PENETRATION_WEIGHT_FACTOR);

        return true;
    }

    // @0x825D0008  VehiclePhysics::HackedResetAndFlyAround (DWARF VehiclePhysics.cpp:1283; the PS3 build keeps an empty body)
    //   A development aid: stands the car upright, lets the controls slide it around as it rises, and clears everything that
    //   moves it.
    void VehiclePhysics::HackedResetAndFlyAround(const BrnPlayerDriverControls* lpControls, const VecFloat lfTimeStep)
    {
        mTransform.yAxis = Vector3(0.0f, 1.0f, 0.0f);
        mTransform.xAxis = vpu::Cross(mTransform.yAxis, mTransform.zAxis);
        mTransform.zAxis = vpu::Cross(mTransform.xAxis, mTransform.yAxis);

        mTransform.wAxis += mTransform.xAxis * -lpControls->mfSteering;
        mTransform.wAxis += mTransform.zAxis * (lpControls->mfGas - lpControls->mfBrake);
        mTransform.wAxis += mTransform.yAxis * 0.1f;

        mLinearVelocity.SetZero();
        mAngularVelocity.SetZero();
        ZeroForces();

        mbContactingWall = false;
        SetSecondsSinceLastWallContact(KF_WALL_CONTACT_TIME_SECONDS);

        mSlamEffect.Clear();
        mShuntEffect.Clear();
        mUsedAirRams.UnSetAll();
        mUsedAirRams.UnSetAll();

        SetTimeWithoutTraction(0.0f);
        SetTimeWithTraction(0.0f);
        SetTimeSinceHardLanding(0.0f);
    }

    // @0x82638148 (DWARF VehiclePhysics.cpp:928).
    void VehiclePhysics::UpdateDriving(const VecFloat lvfSimTimerTimeStep, const rw::math::vpu::Matrix44Affine* lCameraMatrix,
                                       const BrnPlayerDriverControls* lpControls, CgsNumeric::Random& lRandom)
    {
        CheckState("Before driving update");

        BrnPlayerDriverControls lVehicleControls;
        std::memcpy(&lVehicleControls, lpControls, sizeof(BrnPlayerDriverControls));
        if (lVehicleControls.mbIsSteeringWheel)
        {
            ModifyControlsForSteeringWheelInput(&lVehicleControls);
        }
        ModifyControlsForDrift(&lVehicleControls);

        mfSpeedMPH = vpu::Dot(mLinearVelocity, mTransform.zAxis) * krMPS2MPH;
        mfMass = mpAttribs->mBaseAttribs.GetMass();
        UpdateInAirStats(lvfSimTimerTimeStep.GetFloat());
        LayOffGasWhilstInAir(&lVehicleControls);

        UpdateSlam(&lVehicleControls, lvfSimTimerTimeStep);
        UpdateShunt(&lVehicleControls, lvfSimTimerTimeStep);
        CheckState("After update slam");
        CheckState("After LayOffGasWhilstInAir");
        UpdateRoadNoise(lvfSimTimerTimeStep, lRandom);
        CheckState("After update road noise");
        CalculateWorldIntertia();
        UpdateSpeedMatch(lpControls, lvfSimTimerTimeStep);
        CheckState("After update speed match");
        UpdateDownForce();
        CheckState("After Update down force");
        UpdateBoost(&lVehicleControls, lvfSimTimerTimeStep);
        CheckState("After update boost");
        UpdateEngine(&lVehicleControls, lvfSimTimerTimeStep);
        CheckState("After update engine");
        CalculateNewVelocity(lvfSimTimerTimeStep);
        UpdateSteering(lVehicleControls.mfSteering, lVehicleControls.mfGas, lvfSimTimerTimeStep, lVehicleControls.mbIsSteeringWheel);
        CheckState("After update steering");

        if (lpControls->GetType() != E_DRIVER_TYPE_PLAYER)
        {
            UpdateDrift(lpControls, lvfSimTimerTimeStep);
        }
        else
        {
            UpdateDrift(&lVehicleControls, lvfSimTimerTimeStep);
        }
        CheckState("After update drift");

        UpdateSuspension(lvfSimTimerTimeStep);
        mbAllWheelsHaveTraction = maWheels[eFrontLeftWheel].IsOnGround() && maWheels[eFrontRightWheel].IsOnGround()
                               && maWheels[eRearLeftWheel].IsOnGround() && maWheels[eRearRightWheel].IsOnGround();
        CheckState("After update suspension");
        UpdateWheels(&lVehicleControls, lvfSimTimerTimeStep);
        CheckState("After update Wheels");
        UpdateInAirBehaviour(&lVehicleControls, lvfSimTimerTimeStep);
        UpdateInWaterBehaviour(lvfSimTimerTimeStep);
        CheckState("After in air behavior");
        CalculateNewVelocity(lvfSimTimerTimeStep);

        if (!mbHasAir)
        {
            VecFloat lfLinearDrag;
            if (GetTimeBoosting() > vpu::GetVecFloat_Zero())
            {
                lfLinearDrag = mpAttribs->mBoostAttribs.GetBoostLinearDrag();
            }
            else
            {
                lfLinearDrag = mpAttribs->mBaseAttribs.GetLinearDrag();
            }
            if (mbAllWheelsHaveTraction)
            {
                lfLinearDrag = lfLinearDrag + GetSurfaceLinearDrag();
            }

            VecFloat lDragConstant = -lfLinearDrag;
            Vector3 lVelocityUnitDirection;
            VecFloat lSpeed = vpu::NormalizeReturnMagnitude(mLinearVelocity, lVelocityUnitDirection);
            if (!vpu::IsZero(lSpeed))
            {
                Vector3 lDrag = lVelocityUnitDirection * (lDragConstant * (lSpeed * lSpeed));
                AddWorldSpaceForce(lDrag);
            }
        }

        CalculateNewVelocity(lvfSimTimerTimeStep);
        CheckState("After linear drag");
        StoreLocalWheelPositions();
        CheckState("After update wheel effects");
        mfSpeedMPH = vpu::Dot(mLinearVelocity, mTransform.zAxis) * krMPS2MPH;
        mbCrashedThisFrame = false;
        CheckState("After update freezing");

        if (lVehicleControls.mbReset)
        {
            SetAttributes();
            HackedResetAndFlyAround(&lVehicleControls, lvfSimTimerTimeStep);
        }
        else
        {
            mbContactingWall = GetSecondsSinceLastWallContact() < 0.4f;   // 0x8200473C
            SetSecondsSinceLastWallContact(GetSecondsSinceLastWallContact() + lvfSimTimerTimeStep);
        }

        CalculateNewWheelPlane();
        SetTimeCrashing(vpu::GetVecFloat_Zero());

        if (maWheels[eFrontLeftWheel].IsOnGround() && maWheels[eFrontRightWheel].IsOnGround())
        {
            mWheelFFSpring.mfStrength = vpu::Clamp(mfSpeedMPH / VecFloat(40.0f), vpu::GetVecFloat_Zero(), vpu::GetVecFloat_One());   // 0x8208FBD0
        }
        else
        {
            mWheelFFSpring.mfStrength = 0.0f;
        }

        if (!vpu::IsZero(vpu::MagnitudeSquared(mLinearVelocity)))
        {
            mWheelFFSpring.mfOffset = vpu::Dot(vpu::Normalize(mLinearVelocity), mTransform.xAxis);
        }
        else
        {
            mWheelFFSpring.mfOffset = 0.0f;
        }

        CheckState("End of driving update");
    }

    // DWARF VehiclePhysics.cpp:2327; ARTIST expands it in UpdateDriving (0x8263823C..0x82638258): no gear changes in the air.
    void VehiclePhysics::LayOffGasWhilstInAir(BrnPlayerDriverControls* lpControls)
    {
        mEngine.AllowToChangeUpGear(true);
        mEngine.AllowToChangeDownGear(true);
        if (mbHasAir)
        {
            mEngine.AllowToChangeUpGear(false);
            mEngine.AllowToChangeDownGear(false);
        }
    }

    // @0x825FC748 (DWARF VehiclePhysics.cpp:6017). Drives a shunted car towards its desired speed until it loses traction, the
    // speed still missing exceeds the quit limit, or the shunt's life runs out.
    void VehiclePhysics::UpdateShunt(BrnPlayerDriverControls* lpVehicleControls, const VecFloat lfTimeStep)
    {
        if (mShuntEffect.IsActive())
        {
            if (mbAllWheelsHaveTraction)
            {
                VecFloat lvfDesiredSpeedIncrease;
                Vector3 lGroundVelocity;
                Vector3 lImpulse;

                lGroundVelocity = mLinearVelocity - mTransform.yAxis * vpu::Dot(mTransform.yAxis, mLinearVelocity);
                lvfDesiredSpeedIncrease = mShuntEffect.GetDesiredSpeed()
                                        - vpu::Dot(mShuntEffect.mDirectionPlusDesiredSpeed.GetVector3(), lGroundVelocity);

                if (!(lvfDesiredSpeedIncrease > mShuntEffect.GetSpeedIncreaseToQuit()))
                {
                    lImpulse = mShuntEffect.mDirectionPlusDesiredSpeed.GetVector3() * lvfDesiredSpeedIncrease * mfMass;
                    AddWorldSpaceImpulse(lImpulse - mTransform.yAxis * vpu::Dot(mTransform.yAxis, lImpulse));

                    lpVehicleControls->mfGas = rw::math::fpu::Max(lpVehicleControls->mfGas, 0.8f);
                    lpVehicleControls->mfBrake = 0.0f;
                    lpVehicleControls->mfHandBrake = 0.0f;
                    mbHandBrake = false;
                    mShuntEffect.SetLife(mShuntEffect.GetLife() - lfTimeStep);
                    return;
                }
            }

            mShuntEffect.Clear();
        }
    }

    // @0x82638810 (DWARF VehiclePhysics.cpp:1395).
    void VehiclePhysics::UpdateCrashing(f32 lfSimTimerTimeStep, const rw::math::vpu::Matrix44Affine* lCameraMatrix,
                                        const BrnPlayerDriverControls* lpControls, bool lbImpactTime, bool lbDoForceAdditiveAftertouch,
                                        bool lbUseSixaxis)
    {
        CheckState("Start of update crashing");

        BrnPlayerDriverControls lVehicleControls;
        std::memcpy(&lVehicleControls, lpControls, sizeof(BrnPlayerDriverControls));

        static f32 KVF_LINEAR_DRAG = 0.995f;             // 0x82F2A530
        static f32 KVF_LINEAR_DRAG_SHOWTIME = 0.9999f;   // 0x82F2A528
        static f32 KVF_ANGULAR_DRAG = 0.995f;            // 0x82F2A52C
        static f32 KVF_ANGULAR_DRAG_SHOWTIME = 0.992f;   // 0x82F2A524
        f32 lfCurrentLinearDrag;
        f32 lfCurrentAngularDrag;

        CheckState("After update slam");

        if (IsCrashingNormally())
        {
            lfCurrentLinearDrag = KVF_LINEAR_DRAG;
            lfCurrentAngularDrag = KVF_ANGULAR_DRAG;
        }
        else
        {
            lfCurrentLinearDrag = KVF_LINEAR_DRAG_SHOWTIME;
            lfCurrentAngularDrag = KVF_ANGULAR_DRAG_SHOWTIME;
        }

        mLinearVelocity *= vpu::Pow(lfCurrentLinearDrag, VecFloat(60.0f) * lfSimTimerTimeStep);
        mAngularVelocity *= vpu::Pow(lfCurrentAngularDrag, VecFloat(60.0f) * lfSimTimerTimeStep);

        Matrix44Affine lInvTrans = vpu::InverseOfMatrixWithOrthonormal3x3(mTransform);
        Vector3 lLocalAngVel = vpu::TransformVector(mAngularVelocity, lInvTrans);
        lLocalAngVel = vpu::Clamp(lLocalAngVel, -gvMaxCrashAngularVelocity, gvMaxCrashAngularVelocity);
        mAngularVelocity = vpu::TransformVector(lLocalAngVel, mTransform);

        if (IsCrashingNormally())
        {
            mfMass = mpAttribs->mBaseAttribs.GetMass();
        }
        else
        {
            mfMass = vpu::Clamp((mpAttribs->mBaseAttribs.GetMass() - KF_SHOWTIME_LOWEST_INPUT_MASS)
                                / (KF_SHOWTIME_HIGHEST_INPUT_MASS - KF_SHOWTIME_LOWEST_INPUT_MASS),
                                vpu::GetVecFloat_Zero(), vpu::GetVecFloat_One());
            mfMass = mfMass * (KF_SHOWTIME_HIGHEST_OUTPUT_MASS - KF_SHOWTIME_LOWEST_OUTPUT_MASS) + KF_SHOWTIME_LOWEST_OUTPUT_MASS;
        }

        mLastLinearVelocity = mLinearVelocity;
        UpdateInAirStats(lfSimTimerTimeStep);
        LayOffGasWhilstInAir(&lVehicleControls);
        lVehicleControls.mfGas *= 0.5f;
        CalculateWorldIntertia();
        UpdateAirRam(lfSimTimerTimeStep);
        CheckState("After update air ram");
        UpdateSpinEffects(lfSimTimerTimeStep);

        if (lbDoForceAdditiveAftertouch)
        {
            UpdateAftertouch(&lVehicleControls, lCameraMatrix, lfSimTimerTimeStep, lbDoForceAdditiveAftertouch, lbUseSixaxis);
            CheckState("After aftertouch");
        }

        if (IsCrashingNormally())
        {
            Vector3 lDownForce(0.0f, -GetDownForce().GetFloat(), 0.0f);
            AddLocalForce(lDownForce, rw::physics::BODY_SPACE, Vector3(0.0f, 0.0f, 0.0f), rw::physics::BODY_SPACE);
        }
        CheckState("After Update down force");
        UpdateEngine(&lVehicleControls, lfSimTimerTimeStep);
        CheckState("After update engine");
        CalculateNewVelocity(lfSimTimerTimeStep);
        UpdateSteering(lVehicleControls.mfSteering, lVehicleControls.mfGas, lfSimTimerTimeStep, lVehicleControls.mbIsSteeringWheel);
        UpdateSuspension(lfSimTimerTimeStep);
        mbAllWheelsHaveTraction = maWheels[eFrontLeftWheel].IsOnGround() && maWheels[eFrontRightWheel].IsOnGround()
                               && maWheels[eRearLeftWheel].IsOnGround() && maWheels[eRearRightWheel].IsOnGround()
                               && !IsPlayerVehicleInShowtime();
        UpdateWheels(lpControls, lfSimTimerTimeStep);
        CalculateNewWheelPlane();
        CheckState("After update wheels");
        CalculateNewVelocity(lfSimTimerTimeStep);

        for (u32 i = 0; i < eNumDrivenWheels; ++i)
        {
            maWheels[i].mBodyPointVelocity = GetLocalVelocity(maWheels[i].GetStreamedPosition(), rw::physics::BODY_SPACE);
        }

        mfSpeedMPH = vpu::Dot(mLinearVelocity, mTransform.zAxis) * krMPS2MPH;
        mbCrashedThisFrame = false;

        if (lpControls->mbIsOnStartLine && mAboveGroundTestResult.mbValid)
        {
            UpdateOnStartLine();
        }

        mbContactingWall = GetSecondsSinceLastWallContact() < 0.4f;   // 0x8200473C
        SetSecondsSinceLastWallContact(GetSecondsSinceLastWallContact() + lfSimTimerTimeStep);
        UpdateInWaterBehaviour(lfSimTimerTimeStep);
        IncrementTimeCrashing(lfSimTimerTimeStep);
    }

    // @0x825D3720  VehiclePhysics::UpdateSteering (DWARF VehiclePhysics.cpp:4913)
    //   First the largest steering angle: it opens up while the car counter steers a slide, closes again when it is wider than
    //   the attributes allow, and otherwise narrows with the speed. Then the steering itself follows the input at a limited
    //   rate; a steering wheel sets it directly and is only capped.
    void VehiclePhysics::UpdateSteering(f32 lfSteering, f32 lfGas, const VecFloat lfTimeStep, bool lbUseSteeringWheel)
    {
        const VehicleAttribs::SteeringAttribs* lpSteerAttribs = &mpAttribs->mSteeringAttribs;

        const VecFloat lfMaxSteerAngleAttribRad = vpu::DegToRad(lpSteerAttribs->GetMaxAngle());

        VecFloat lfMaxSteeringDelta;
        VecFloat lfSteeringDelta;
        VecFloat lfCappedSpeedMPH;
        VecFloat lfMaxSpeedFx;
        VecFloat lfCurrentSpeedFx;
        VecFloat lfCurrentProp;
        const VecFloat lfMinSpeedThreshold = 30.0f;

        if (mbOverrideSteering)
        {
            lfSteering = GetSteeringOverride();
            mbOverrideSteering = false;
        }

        SetPrevSteering(GetSteering());

        if (mfSpeedMPH < -5.0f && mbHandBrake)
        {
            lfCappedSpeedMPH = mfSpeedMPH;
        }
        else
        {
            lfCappedSpeedMPH = vpu::Abs(mfSpeedMPH) * (lfGas * 0.1f + 0.9f);
        }

        const bool lbRearWheelsSlipping = maWheels[eRearLeftWheel].HasBrokenAdhesiveLimit() && maWheels[eRearRightWheel].HasBrokenAdhesiveLimit();

        const VecFloat lfDesiredMaxAngleRad(GetMaxSteeringAngleDuringDrift(lfSteering));

        VecFloat lfReactionInDriftMultiplier = vpu::GetVecFloat_One();

        const VecFloat lfCurrentMaxSteeringAngleRad = vpu::DegToRad(GetMaxSteeringAngle());

        const VecFloat lfSideVelocity = vpu::Dot(mLinearVelocity, mTransform.xAxis);

        const bool lbCounterSteering = lfSideVelocity * lfSteering < vpu::GetVecFloat_Zero();

        if (mu8DriftState != eDriftState_None)
        {
            lfReactionInDriftMultiplier = mpAttribs->mDriftAttribs.GetDriftPushTime();
        }

        if (lbRearWheelsSlipping && vpu::Abs(lfCurrentMaxSteeringAngleRad) < vpu::Abs(lfDesiredMaxAngleRad) && lbCounterSteering)
        {
            SetMaxSteeringAngle(vpu::RadToDeg(vpu::Min(lfCurrentMaxSteeringAngleRad + kfChangeInMaxSteerAngleRad, vpu::Abs(lfDesiredMaxAngleRad))));
        }
        else if (vpu::Abs(lfMaxSteerAngleAttribRad) < vpu::Abs(lfCurrentMaxSteeringAngleRad))
        {
            SetMaxSteeringAngle(vpu::RadToDeg(lfCurrentMaxSteeringAngleRad - kfChangeInMaxSteerAngleRad));
        }
        else if (lfCappedSpeedMPH < lfMinSpeedThreshold)
        {
            SetMaxSteeringAngle(lpSteerAttribs->GetMaxAngle());
        }
        else
        {
            lfMaxSpeedFx = vpu::GetVecFloat_One() / (mpAttribs->mBaseAttribs.GetMaxSpeed() + vpu::GetVecFloat_One());
            lfCurrentProp = mpAttribs->mBaseAttribs.GetMaxSpeed() / (mpAttribs->mBaseAttribs.GetMaxSpeed() - lfMinSpeedThreshold);

            lfMaxSpeedFx = rw::math::fpu::Pow<f32>(lfMaxSpeedFx, 0.1f);
            lfCurrentSpeedFx = rw::math::fpu::Pow<f32>(vpu::GetVecFloat_One() / ((lfCappedSpeedMPH - lfMinSpeedThreshold) * lfCurrentProp + vpu::GetVecFloat_One()), 0.1f);

            lfCurrentProp = vpu::Clamp((lfCurrentSpeedFx - lfMaxSpeedFx) / (vpu::GetVecFloat_One() - lfMaxSpeedFx), vpu::GetVecFloat_Zero(), vpu::GetVecFloat_One());

            SetMaxSteeringAngle(vpu::Lerp(lpSteerAttribs->GetMinAngle(), lpSteerAttribs->GetMaxAngle(), lfCurrentProp));
        }

        if (!lbUseSteeringWheel)
        {
            const VecFloat lfAbsSteeringAngle = vpu::RadToDeg(vpu::Abs(GetPackedSteeringAngle()));
            const VecFloat lfFactor = vpu::Exp((GetMaxSteeringAngle() - lfAbsSteeringAngle) / GetMaxSteeringAngle());
            const VecFloat lfDeltaCap = lpSteerAttribs->GetMinAngle();

            lfMaxSteeringDelta = lpSteerAttribs->GetReactionPerSec() * lfTimeStep * lfReactionInDriftMultiplier * lfFactor * GetMaxSteeringAngle();
            lfMaxSteeringDelta = vpu::Clamp(lfMaxSteeringDelta, -lfDeltaCap, lfDeltaCap) / GetMaxSteeringAngle();

            if (mu8DriftState == eDriftState_None)
            {
                if (GetPrevSteering() > vpu::GetVecFloat_Zero())
                {
                    if (GetPrevSteering() > lfSteering)
                    {
                        lfMaxSteeringDelta *= mpAttribs->mSteeringAttribs.GetStraightReactionBias();
                    }
                }
                else
                {
                    if (GetPrevSteering() < lfSteering)
                    {
                        lfMaxSteeringDelta *= mpAttribs->mSteeringAttribs.GetStraightReactionBias();
                    }
                }
            }

            lfSteeringDelta = lfSteering - GetPrevSteering();
            lfSteeringDelta = vpu::Clamp(lfSteeringDelta, -lfMaxSteeringDelta, lfMaxSteeringDelta);

            SetPrevSteering(GetPrevSteering() + lfSteeringDelta);
            SetSteering(vpu::Clamp(GetPrevSteering(), vpu::GetVecFloat_NegativeOne(), vpu::GetVecFloat_One()));
            SetPackedSteeringAngle(GetSteering() * vpu::DegToRad(-GetMaxSteeringAngle() * 1.5f));
        }
        else
        {
            SetSteering(lfSteering);

            VecFloat lvfSteeringAngle = lpSteerAttribs->GetMaxAngle() * GetSteering();
            const VecFloat lvfMaxAngleInRads = vpu::DegToRad(GetMaxSteeringAngle() * 1.5f);

            lvfSteeringAngle = vpu::Clamp(lvfSteeringAngle, -lvfMaxAngleInRads, lvfMaxAngleInRads);
            SetPackedSteeringAngle(-lvfSteeringAngle);
        }
    }

    // ============================================================================================
    // [air] NOT IN THE X360 BINARY -- FX-WITNESS, 2026-09-24. Opt-in: BRN_AIR_DIAG=1.
    //
    // WHY. "Rivals fly more" has been argued from a height proxy (seconds more than 0.25 m above the
    // takedown height); nothing printed whether the car was actually off its wheels. This line prints,
    // per race car, every span of steps on which ALL FOUR wheels were out of contact, read from the
    // flag the physics already keeps: RoadContact::mbIsOnGround. It is FINAL for the step here --
    // VehicleManager::UpdateVehiclePhysics clears it (ResetAboveGroundTestResult) and re-sets it from
    // the traction-line reads (ReadRaceCarTractionLineTestResults -> AddTractionPoint) BEFORE it calls
    // this Update, and traction lines run for every used race car, crashing or not.
    // ⚠ "All wheels out of contact" is not "airborne": a car on its roof has no wheel contact either.
    // So each span also carries the lowest up.y it reached (below 0 = inverted) and the peak height
    // above the take-off point (the pose on the first all-off step); read them together.
    // IDENTITY: the per-car state is keyed by the VehiclePhysics object itself (the race cars live in
    // a fixed array, so the address is stable), NOT by lpControls->miVehicleID: an INACTIVE AI record
    // carries miVehicleID = -1 (AIModule's per-slot record, BrnAIModule_Drive.cpp), and a crashed
    // victim is exactly when that can happen. `car` is the last miVehicleID >= 0 this object was
    // driven with (the race-car slot; -1 if never seen), `obj` the table index.
    // Fields: car, obj, span (per car), start/end present,
    // steps, dur (sum of dt, s), peak (m), upyMin, crash (mbCrashing at start -> end), vyTakeoff and
    // hspdTakeoff (m/s), dist (horizontal start-to-end, m), end (ground | jump: a one-step move over
    // 10 m, i.e. a reset/teleport, which ends the span), shortSkipped (spans of 1-2 steps since the
    // last printed line, counted not printed). Reads only; hard cap 5000 lines.
    // DELETE-WHEN the airtime table (HINGE_FINAL.md) is banked.
    // ============================================================================================


    // @0x826412C0 (DWARF VehiclePhysics.cpp:714).
    void VehiclePhysics::Update(const VecFloat lfSimTimerTimeStep, const VecFloat lfGameTimerTimeStep,
                                const rw::math::vpu::Matrix44Affine* lCameraMatrix, const BrnPlayerDriverControls* lpControls,
                                bool lbImpactTime, bool lbDoForceAdditiveAftertouch, bool lbUseSixaxis, CgsNumeric::Random& lRandom)
    {
        CgsDev::PerfMonCpu::StartMonitor(gs_iVPhysUpdatePM);

        mLastLinearVelocity = mLinearVelocity;
        mPreviousTransform = mTransform;

        CgsDev::PerfMonCpu::StartMonitor(gs_iVPhysSwitchAttribsPM);
        if (lpControls->GetType() != mPreviousControls.GetType())
        {
            if (lpControls->GetType() == E_DRIVER_TYPE_AI)
            {
                SwitchAttribs(&mAIVehicleAttribs);
            }
            else
            {
                SwitchAttribs(&mPlayerVehicleAttribs);
            }
        }
        std::memcpy(&mPreviousControls, lpControls, sizeof(BrnPlayerDriverControls));
        if (mbIsUsingAIDonutAttribs)
        {
            SwitchAIDonuttingAttribs(true);
            SwitchAttribs(&mAIVehicleAttribs);
        }
        CgsDev::PerfMonCpu::StopMonitor(gs_iVPhysSwitchAttribsPM);

        UpdateFreezing(lpControls, lfSimTimerTimeStep);
        if (lpControls->mbIsOnStartLine && mAboveGroundTestResult.mbValid)
        {
            UpdateOnStartLine();
        }
        UpdateHandBrake(lfSimTimerTimeStep, lpControls->mfHandBrake);

        if (mbFrozen)
        {
            UpdateEngine(lpControls, lfSimTimerTimeStep);
            CheckState("After update engine");
            if (mbCrashing)
            {
                IncrementTimeCrashing(lfSimTimerTimeStep);
            }
            else
            {
                SetTimeCrashing(vpu::GetVecFloat_Zero());
            }
        }
        else
        {
            if (mbCrashing)
            {
                CgsDev::PerfMonCpu::StartMonitor(gs_iVPhysUpdateCrashingPM);
                UpdateCrashing(lfSimTimerTimeStep.GetFloat(), lCameraMatrix, lpControls, lbImpactTime, lbDoForceAdditiveAftertouch, lbUseSixaxis);
                CgsDev::PerfMonCpu::StopMonitor(gs_iVPhysUpdateCrashingPM);
            }
            else
            {
                CgsDev::PerfMonCpu::StartMonitor(gs_iVPhysUpdateAirRamsPM);
                UpdateAirRam(lfSimTimerTimeStep);
                CgsDev::PerfMonCpu::StopMonitor(gs_iVPhysUpdateAirRamsPM);

                CgsDev::PerfMonCpu::StartMonitor(gs_iVPhysUpdateSpinPM);
                UpdateSpinEffects(lfSimTimerTimeStep);
                CgsDev::PerfMonCpu::StopMonitor(gs_iVPhysUpdateSpinPM);

                CgsDev::PerfMonCpu::StartMonitor(gs_iVPhysUpdateDrivingPM);
                UpdateDriving(lfSimTimerTimeStep, lCameraMatrix, lpControls, lRandom);
                CgsDev::PerfMonCpu::StopMonitor(gs_iVPhysUpdateDrivingPM);
            }

            CgsDev::PerfMonCpu::StartMonitor(gs_iVPhysUpdateLVPM);
            UpdateLinearVelocityMagnitude();
            CgsDev::PerfMonCpu::StopMonitor(gs_iVPhysUpdateLVPM);
        }

        miNumCollisions = 0;
        SetTimeSinceLastRaceCarContact(vpu::Min(GetTimeSinceLastRaceCarContact() + lfSimTimerTimeStep, KF_MIN_TIME_SINCE_LAST_CONTACT));

        CgsDev::PerfMonCpu::StopMonitor(gs_iVPhysUpdatePM);
    }

    // DWARF VehiclePhysics.cpp:1249; ARTIST expands it in Update (0x82641408..0x82641460): only the speed into the ground is kept.
    void VehiclePhysics::UpdateOnStartLine()
    {
        mLinearVelocity = -mAboveGroundTestResult.mIntersectionNormal
                        * static_cast<f32>(vpu::Dot(mLinearVelocity, -mAboveGroundTestResult.mIntersectionNormal));
        mbFrozen = false;
    }
}
}

#undef CGS_ARTIST_SURFACE_FILE

#undef CGS_ARTIST_FILE_WHEEL_H
