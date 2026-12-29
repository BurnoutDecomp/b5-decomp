#include "GameSource/Physics/VehicleManager/VehiclePhysics/Engine.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_STREAM_AT, CGS_FAIL_STREAM_AT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (the Mismatch asserts)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint, CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModule.h"   // AttribSysModule::GetVaultArray (Update :277)
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultArray.h"   // operator<<(StrStreamBase&, const VaultArray&)
#include "GameShared/GameClasses/Numeric/CgsVPUConstantInitializers.h"   // CgsNumeric::GetVecFloat_Epsilon / _Quarter
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero / _One / _Two
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::IsZero (Update's gas test)

#include <cstddef>   // offsetof

// ARTIST 0x820947E0: the unity path baked into Engine::Update's asserts.
#define BRN_ENGINE_CPP_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/Engine.cpp"

// BrnPhysics::Vehicle::Engine -- the two ledger functions owned by the Vehicle-physics group.
// The X360 build is VMX128 inline asm; these are the de-SIMD'd named-member equivalents
// recovered store-for-store from the asm at 0x825F3EE8 (Construct) and 0x825F3F38 (Prepare).

namespace BrnPhysics
{
namespace Vehicle
{
    // ---- THE ASSERT SET (declared private in Engine.h; see the comment there) -----------------
    // Every number is an address literal in Reset @0x825CF130 / Prepare @0x825F3F38.
    void Engine::BpAssertConsoleLayout()
    {
        CGS_STATIC_ASSERT((offsetof(Engine, mvEngineDrive_ReactionTorque_FlyWheelAngularVelocity_ClutchDelay)
                      == 0xA0), "Reset writes EngineDrive/ReactionTorque/FlyWheel/ClutchDelay at [this+0xA0]");
        CGS_STATIC_ASSERT((offsetof(Engine, mvClutchFactor_RPM_CurrentGearChangeTime)
                      == 0xB0), "Reset writes ClutchFactor/RPM/CurrentGearChangeTime at [this+0xB0]");
        CGS_STATIC_ASSERT((offsetof(Engine, mu8CurrentGear)
                      == 0xC0), "Reset: stw <gear>, 0xC0(this); Prepare: stw <1>, 0xC0(this)");
        CGS_STATIC_ASSERT((offsetof(Engine, mbAllowToChangeUpGear)
                      == 0xC4), "Reset: stb <1>, 0xC4(this)");
        CGS_STATIC_ASSERT((offsetof(Engine, mbAllowToChangeDownGear)
                      == 0xC5), "Reset: stb <1>, 0xC5(this)");

        // The gear array is addressed by the console as `16 * (gear + 4) + this` -- the `+4` IS
        // the 0x40 base of mAttribs.mavGearRatios, and mAttribs is Engine's leading member. If
        // either of those two facts moved, Reset and ComputeGear would index the wrong register.
        CGS_STATIC_ASSERT((offsetof(Engine, mAttribs) == 0),
                      "mAttribs is Engine's leading member (Prepare memcpy's to `this`)");
        CGS_STATIC_ASSERT((offsetof(Engine, mAttribs)
                      + offsetof(EngineAttribs, mavGearRatios_TorqueScales_GearUpRPMs)
                      == 16 * 4), "gear[g] must sit at 16*(g+4) from `this`");
        CGS_STATIC_ASSERT((sizeof(EngineAttribs) == 0xA0), "Prepare's memcpy size is the literal 160");
    }

    // ---- DWARF Engine.cpp:43..:161: the file-scope VecFloat constants ------------------------------------------------
    // Printed without `extern` (internal linkage). ARTIST's physics unity initialises them at start-up in this order
    // (0x82C5BFB0..0x82C5C2F4), each splatting the .rdata word cited into its .data slot; Update loads the slots.
    const VecFloat KF_DOWNSHIFT_FACTOR(50.0f);              // :43  0x820138DC -> 0x82FB8B90
    const VecFloat KF_UP_SHIFT_CLUTCH_TIME(0.3f);           // :45  0x82004740 -> 0x82FB90F0
    const VecFloat KF_DOWN_SHIFT_CLUTCH_TIME(0.5f);         // :46  0x82001DA0 -> 0x82FB8850
    const VecFloat KF_DRIFTING_FACTOR(0.85f);               // :48  0x82013A78 -> 0x82FB9B60
    // :50 / :51: 1000 RPM in rad/s (fdivs KF_IDLE_RPM / KR_RADS_TO_RPM, 0x82C5C050) and twice that (0x82C5C088:
    // the VecFloat times the 2.0f word 0x82001D9C).
    const VecFloat KVF_FLY_WHEEL_IDLE_VELOCITY(KF_IDLE_RPM / KR_RADS_TO_RPM);          // :50 -> 0x82FB9B10
    const VecFloat KVF_TWO_FLY_WHEEL_IDLE_VELOCITY(KVF_FLY_WHEEL_IDLE_VELOCITY * 2.0f); // :51 -> 0x82FB9360
    const VecFloat KVF_MAX_CURRENT_GEAR_CHANGE_TIME(10.0f);                // :149 0x82004A20 -> 0x82FB8420
    const VecFloat KVF_UPDATEENGINE_STOP_GAS(0.1f);                        // :150 0x82004014 -> 0x82FB8AA0
    const VecFloat KVF_UPDATEENGINE_BRAKING_THRESHOLD(0.95f);              // :151 0x82004FDC -> 0x82FB83D0
    const VecFloat KVF_UPDATEENGINE_HANDBRAKE_THRESHOLD(0.1f);             // :152 0x82004014 -> 0x82FB9E90
    const VecFloat KVF_UPDATEENGINE_HANDBRAKE_MAX_SPEED(5.0f);             // :153 0x8200426C -> 0x82FB90B0
    const VecFloat KVF_LOW_SPEED_FIRST_GEAR_LOCK_THRESHOLD(8.0f);          // :154 0x82004C88 -> 0x82FB83E0
    // :155: the refined vector reciprocal of the slot above (0x82C5C1C8: vrefp, two Newton steps, no final multiply).
    const VecFloat KVF_RECIP_LOW_SPEED_FIRST_GEAR_LOCK_THRESHOLD(rw::math::vpu::Reciprocal(KVF_LOW_SPEED_FIRST_GEAR_LOCK_THRESHOLD));   // -> 0x82FB92E0
    const VecFloat KVF_STEERING_LOCK_THRESHOLD(0.2f);                      // :156 0x82004744 -> 0x82FB8860
    const VecFloat KVF_BRAKE_LOCK_THRESHOLD(0.1f);                         // :157 0x82004014 -> 0x82FB9130
    const VecFloat KVF_BURN_CLUTCH_IF_NOT_GOING_FORWARDS(0.9f);            // :158 0x82005450 -> 0x82FB8B70
    const VecFloat KVF_REVERSING_POWER_THROUGH_THESHOLD(-5.0f);            // :159 0x82094774 -> 0x82FB9340
    const VecFloat KVF_START_REVERSING_BRAKE_THRESHOLD(0.6f);              // :160 0x82004D00 -> 0x82FB8410
    const VecFloat KVF_START_REVERSING_GASBRAKE_THRESHOLD(0.1f);           // :161 0x82004014 -> 0x82FB8400

    // ---------------------------------------------------------------------------------------
    // Construct  @0x825F3EE8 (DWARF Engine.cpp:67): build the default attribs block, then
    // Reset(0). ARTIST builds the zero VecFloat once (lfs 0x82001CC0; stfs; lvlx; vspltw) and
    // calls Reset out of line.
    // ---------------------------------------------------------------------------------------
    void Engine::Construct()
    {
        mAttribs.Construct();
        Reset(0.0f);
    }

    // ---------------------------------------------------------------------------------------
    // Prepare  @0x825F3F38 (DWARF Engine.cpp:103): copy the supplied attribs over mAttribs
    // (`li r5, 0xA0 ; bl memcpy`), zero the clutch factor lane (a first VecFloat(0.0f), 0x50(r1)),
    // select first gear (`stw 1, 0xC0`), Reset(VecFloat(0.0f)) (a second splat, 0x54(r1)), true.
    // ---------------------------------------------------------------------------------------
    bool Engine::Prepare(const EngineAttribs* lpAttribs)
    {
        mAttribs = *lpAttribs;
        mu8CurrentGear = ku8FirstGear;
        SetClutchFactor(0.0f);
        Reset(0.0f);
        return true;
    }

    // ---------------------------------------------------------------------------------------
    // ComputeGear  @0x825CF010 (DWARF Engine.cpp:729; `uint8_t lu8Gear` :732, `VecFloat lfRpm` :737).
    //   The automatic gearbox: reverse below -0.01 (ARTIST loads the literal from 0x8201FDB8 and
    //   tests `vcmpgefp.`), otherwise the highest gear 1..5 whose gear-up RPM is exceeded by the
    //   wheel speed seen through that gear (ComputeRpm: |v * ratio * differential * KVR_RADS_TO_RPM|).
    //   The parameter is a VecFloat in v1 (`vcmpgefp. v0, v1, v0`); the result is the u8 gear
    //   (`clrlwi r3, r11, 24`).
    // ---------------------------------------------------------------------------------------
    u8 Engine::ComputeGear(VecFloat lfWheelVelocity)
    {
        u8 lu8Gear = ku8FirstGear;
        if (lfWheelVelocity >= -0.01f)
        {
            VecFloat lfRpm = ComputeRpm(lfWheelVelocity, lu8Gear);
            while (lfRpm > mAttribs.GetGearUpRPM(lu8Gear) && lu8Gear < ku8HighestGear)
            {
                ++lu8Gear;
                lfRpm = ComputeRpm(lfWheelVelocity, lu8Gear);
            }
        }
        else
        {
            lu8Gear = ku8ReverseGear;
        }
        return lu8Gear;
    }

    // ---------------------------------------------------------------------------------------
    // Reset  @0x825CF130 (DWARF Engine.cpp:770; the export set has a hole here, read with ppcdis):
    // seed the running state from a wheel angular velocity. ARTIST's store order, each a
    // load / vrlimi128 / store of one lane, each argument converted implicitly to VecFloat at the call
    // (its own stack temporary, as ARTIST stfs 0x50/0x54/0x58/0x5C; an explicit VecFloat(0.0f) wrapper
    // schedules differently and scored 90.1):
    //     engine drive, reaction torque, clutch delay, clutch factor = 0
    //     flywheel angular velocity = KVF_FLY_WHEEL_IDLE_VELOCITY (unk_82FB9B10)
    //     current gear = ComputeGear(wheel velocity)
    //     RPM = ComputeRpm(wheel velocity, gear)
    //     both allow-change flags = true
    //     current gear change time = 10.0f (flt_82004A20 through a VecFloat temporary)
    // ---------------------------------------------------------------------------------------
    void Engine::Reset(VecFloat lfWheelAngularVelocity)
    {
        SetEngineDrive(0.0f);
        SetReactionTorque(0.0f);
        SetClutchDelay(0.0f);
        SetClutchFactor(0.0f);
        SetFlyWheelAngularVelocity(KVF_FLY_WHEEL_IDLE_VELOCITY);
        mu8CurrentGear = ComputeGear(lfWheelAngularVelocity);
        SetRPM(ComputeRpm(lfWheelAngularVelocity, mu8CurrentGear));
        AllowToChangeUpGear(true);
        AllowToChangeDownGear(true);
        SetCurrentGearChangeTime(10.0f);
    }

    // ---------------------------------------------------------------------------------------
    // GetMaxWheelAngularVelocity  @0x825BFDA0
    //   The rev limiter mapped through the current gearing. The X360:
    //     denom = gearRatio[mu8CurrentGear] * Differential            (asserted non-zero)
    //     result = MaxRPM / (gearRatio * Differential * flt_82F2A3E0) (vrefp + 2 Newton refinements)
    //   stored broadcast across the caller's Vector4 result (stvx128 into the sret buffer).
    //   (mu8CurrentGear @+0xC0; gear[curr] @ 16*(curr+4)+this; Differential @+0x10.x; MaxRPM @+0x20.z.)
    //
    //   The X360 emits an inlined RwMathVPU::IsZero(denom) assert guard first: it splats the
    //   |denom| > epsilon (stru_8208F620) compare into an int and cmpwi/bne to the assert.
    //   The assert text (ARTIST 0x820932B0, Engine.h line 0x8A):
    //   "!RwMathVPU::IsZero(mAttribs.GetGearRatio(mu8CurrentGear) * mAttribs.GetDifferential())".
    //   Header-inline in Engine.h (DWARF h:136): the body lives there, over rw::math::vpu::IsZero(VecFloat, VecFloat).
    // ---------------------------------------------------------------------------------------


    // ---------------------------------------------------------------------------------------
    // Update  @0x825CB288 (DWARF Engine.cpp:184..:728): the powertrain, run twice and cross-checked.
    //
    // The function is a development harness. The branchy original ("Unopt", the lf* locals of :203..:208 and the
    // member accessors) and its branchless rewrite ("Opt", the lvf* / lvb* locals of :190..:198 and :250..:640,
    // MaskScalar selects on a snapshot of the running state) are computed stage by stage, and after each stage the
    // two are compared through IsZero(unopt - opt) asserts that stream "Mismatch: Opt:<opt>, Unopt:<unopt>"
    // (62 FireAssert sites at :278..:700; the first one prints the attribute vault and asks to "Tell Graham D").
    // The member state the Unopt leg wrote is overwritten at the end with the Opt leg's results (:703..:712),
    // except mbAllowToChangeUpGear, which ARTIST's epilogue never stores.
    //
    // Structure from the PS3 line table (DecFIGS lineinfo, PS3 0x712834): the Unopt torque / clutch / first-gear
    // statements at :203..:243, the Opt stage at :250..:275 and its asserts :278..:285, the Opt clutch masks
    // :292..:324 and asserts :333..:344, the Unopt lock :348 and its Opt twin :371..:377 (asserts :400..:411),
    // the Unopt flywheel :415..:442 and Opt :468..:473 (asserts :489..:500), the gear-down RPM :510..:536
    // (asserts :541..:551), the Unopt gear box :555..:584 and the Opt branch cases :629..:640 (asserts
    // :691..:700), then the write-back. ARTIST interleaves the stages' arithmetic across both legs, so the bytes
    // are judged per assert cluster. The Unopt leg compares against .rdata float words (0.1f 0x82004014,
    // 0.95f 0x82004FDC, 5.0f 0x8200426C, 2.0f 0x82001D9C, 0.2f 0x82004744, 0.9f 0x82005450, 0.6f 0x82004D00,
    // -5.0f 0x82094774, 0.25f 0x8208F834); the Opt leg loads the VecFloat slots of the constants above.
    // The five tests at :275..:285 pass the epsilon as a float (0x825CBBD0..0x825CBC04 forms the difference first), where the
    // gear box's :569 leaves it to the default. ARTIST evaluates the Unopt friction's Sgn once, as a float (stfs twice,
    // 0x825CD2F0 / 0x825CD2FC); DWARF has no local for it, so the two calls stay. That, and one more inline call per IsZero
    // for the inliner's budget (ARTIST expands the first eight asserts' streams), is all that is left of the difference.
    // ---------------------------------------------------------------------------------------
    void Engine::Update(const VecFloat lfWheelVelocity, const VecFloat lfGas, const VecFloat lfBrake, bool lbHandbrake,
                        const VecFloat lfSteering, const VecFloat lfWheelRadius, bool lbAllowReverseGear,
                        const VecFloat lfVehicleSpeedMPS, const VecFloat lfTimeStep)
    {
        // :190..:198 the state the Opt leg starts from.
        VecFloat lvfCurrentGearChangeTime = GetCurrentGearChangeTime();
        VecFloat lvfCurrentClutchFactor = GetClutchFactor();
        bool lbCurrentAllowToChangeUpGear = mbAllowToChangeUpGear;
        bool lbCurrentAllowToChangeDownGear = mbAllowToChangeDownGear;
        VecFloat lvfCurrentFlyWheelAngularVelocity = GetFlyWheelAngularVelocity();
        VecFloat lvfCurrentEngineDrive = GetEngineDrive();
        VecFloat lvfCurrentRPM = GetRPM();
        VecFloat lvfCurrentAttribsGearDownRPM = mAttribs.GetGearDownRPM();
        int32_t liCurrentGear = GetGear();

        // The Unopt leg.
        VecFloat lfTorque;
        VecFloat lfWheelRPM;
        VecFloat lfWheelAngularVelocity;
        VecFloat lfGearChangeRPM;
        VecFloat lfEngineInvInertia = 1.0f / mAttribs.GetFlyWheelInertia();
        VecFloat lfBurnClutch = 0.0f;

        SetCurrentGearChangeTime(Min(GetCurrentGearChangeTime() + lfTimeStep, KVF_MAX_CURRENT_GEAR_CHANGE_TIME));
        lfTorque = GetMaxTorque(GetRPM(), GetGear()) * lfGas;
        lfWheelRPM = ComputeRpm(lfWheelVelocity, mu8CurrentGear);
        lfWheelAngularVelocity = lfWheelRPM / KR_RADS_TO_RPM;

        if (lfWheelAngularVelocity < KVF_FLY_WHEEL_IDLE_VELOCITY && mu8CurrentGear == ku8FirstGear && lfGas < 0.1f)
        {
            SetClutchFactor(0.0f);
        }

        if (rw::math::fpu::IsZero(lfGas.GetFloat()) && lfBrake > 0.95f && mu8CurrentGear != ku8ReverseGear)   // read in place, 0x825CB538; 0.95 0x82004FDC
        {
            SetClutchFactor(0.0f);
        }

        if (lbHandbrake && lfVehicleSpeedMPS <= 5.0f)
        {
            SetClutchFactor(0.0f);
        }

        if (GetCurrentGearChangeTime() < mAttribs.GetGearChangeTime())
        {
            SetClutchFactor(0.0f);
        }

        if (GetClutchFactor() == 0.0f && mu8CurrentGear > ku8FirstGear && lfWheelAngularVelocity < KVF_FLY_WHEEL_IDLE_VELOCITY * 2.0f)
        {
            mu8CurrentGear = ku8FirstGear;
        }

        // :248 The Opt leg. DWARF records `using namespace rw::math::vpu;` here; with the tree's global VecFloat typedef
        // (BrnCommonTypes.h) the XDK reports every VecFloat as ambiguous (C2872), so the names are brought in one by one.
        using rw::math::vpu::MaskScalar;
        using rw::math::vpu::GetVecFloat_Zero;
        using rw::math::vpu::GetVecFloat_One;
        using rw::math::vpu::GetVecFloat_Two;

        VecFloat lvfTorque;
        VecFloat lvfWheelRPM;
        VecFloat lvfWheelAngularVelocity;
        VecFloat lvfGearChangeRPM;
        VecFloat lvfEngineInvInertia = Reciprocal(mAttribs.GetFlyWheelInertia());
        VecFloat lvfBurnClutch = GetVecFloat_Zero();

        VecFloat lvfZero = GetVecFloat_Zero();
        VecFloat lvfOne = GetVecFloat_One();

        MaskScalar lvbInFirstGear(liCurrentGear == ku8FirstGear);
        MaskScalar lvbInReverseGear(liCurrentGear == ku8ReverseGear);
        MaskScalar lvbHandbrake(lbHandbrake);

        lvfCurrentGearChangeTime = Min(lvfCurrentGearChangeTime + lfTimeStep, KVF_MAX_CURRENT_GEAR_CHANGE_TIME);
        lvfTorque = GetMaxTorque(lvfCurrentRPM, liCurrentGear) * lfGas;
        lvfWheelRPM = ComputeRpm(lfWheelVelocity, liCurrentGear);
        lvfWheelAngularVelocity = lvfWheelRPM * KVR_RPM_TO_RADS;

        if (!IsZero(lfEngineInvInertia - lvfEngineInvInertia, rw::math::fpu::EPSILON))
        {
            using namespace CgsDev::Message;
            if ((gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << *CgsAttribSys::AttribSysModule::GetVaultArray();
            }
            CGS_FAIL_STREAM_AT("\n\nMismatch: Opt: " << lfEngineInvInertia << ", Unopt: " << lvfEngineInvInertia.GetFloat()
                               << ". Tell Graham D and include the TTY!", BRN_ENGINE_CPP_ARTIST_FILE, 278);
        }

        CGS_ASSERT_STREAM_AT(IsZero(lfEngineInvInertia - lvfEngineInvInertia, rw::math::fpu::EPSILON), "Mismatch: Opt:" << lvfEngineInvInertia << ", Unopt:" << lfEngineInvInertia << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 282);
        CGS_ASSERT_STREAM_AT(IsZero(lfTorque - lvfTorque, rw::math::fpu::EPSILON), "Mismatch: Opt:" << lvfTorque << ", Unopt:" << lfTorque << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 283);
        CGS_ASSERT_STREAM_AT(IsZero(lfWheelRPM - lvfWheelRPM, rw::math::fpu::EPSILON), "Mismatch: Opt:" << lvfWheelRPM << ", Unopt:" << lfWheelRPM << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 284);
        CGS_ASSERT_STREAM_AT(IsZero(lfWheelAngularVelocity - lvfWheelAngularVelocity, rw::math::fpu::EPSILON), "Mismatch: Opt:" << lvfWheelAngularVelocity << ", Unopt:" << lfWheelAngularVelocity << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 285);

        // :292..:324 the clutch cuts and the drop to first gear.
        MaskScalar lvbStopped = CompLessThan(lvfWheelAngularVelocity, KVF_FLY_WHEEL_IDLE_VELOCITY);
        lvfCurrentClutchFactor = Select(And(And(lvbStopped, lvbInFirstGear), CompLessThan(lfGas, KVF_UPDATEENGINE_STOP_GAS)), lvfZero, lvfCurrentClutchFactor);

        MaskScalar lvbGasZero = CompLessThan(Abs(lfGas), CgsNumeric::GetVecFloat_Epsilon());
        MaskScalar lvbJustBraking = And(And(lvbGasZero, CompGreaterThan(lfBrake, KVF_UPDATEENGINE_BRAKING_THRESHOLD)), Not(lvbInReverseGear));
        lvfCurrentClutchFactor = Select(lvbJustBraking, lvfZero, lvfCurrentClutchFactor);

        MaskScalar lvbHandbraking = And(lvbHandbrake, CompLessEqual(lfVehicleSpeedMPS, KVF_UPDATEENGINE_HANDBRAKE_MAX_SPEED));
        lvfCurrentClutchFactor = Select(lvbHandbraking, lvfZero, lvfCurrentClutchFactor);

        MaskScalar lvbChangingGear = CompLessThan(lvfCurrentGearChangeTime, mAttribs.GetGearChangeTime());
        lvfCurrentClutchFactor = Select(lvbChangingGear, lvfZero, lvfCurrentClutchFactor);

        MaskScalar lvbIdlingInNeutral = And(CompEqual(lvfCurrentClutchFactor, lvfZero), CompLessThan(lvfWheelAngularVelocity, KVF_TWO_FLY_WHEEL_IDLE_VELOCITY));
        if (liCurrentGear > ku8FirstGear && lvbIdlingInNeutral.GetBool())
        {
            liCurrentGear = ku8FirstGear;
            lvbInFirstGear.SetTrue();
            lvbInReverseGear.SetFalse();
        }

        CGS_ASSERT_STREAM_AT(IsZero(lfBurnClutch - lvfBurnClutch, 0.01f), "Mismatch: Opt:" << lvfBurnClutch << ", Unopt:" << lfBurnClutch << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 333);
        CGS_ASSERT_STREAM_AT(IsZero(lfTorque - lvfTorque, 0.01f), "Mismatch: Opt:" << lvfTorque << ", Unopt:" << lfTorque << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 334);
        CGS_ASSERT_STREAM_AT(IsZero(GetCurrentGearChangeTime() - lvfCurrentGearChangeTime, 0.01f), "Mismatch: Opt:" << lvfCurrentGearChangeTime << ", Unopt:" << GetCurrentGearChangeTime() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 335);
        CGS_ASSERT_STREAM_AT(IsZero(GetClutchFactor() - lvfCurrentClutchFactor, 0.01f), "Mismatch: Opt:" << lvfCurrentClutchFactor << ", Unopt:" << GetClutchFactor() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 336);
        CGS_ASSERT_STREAM_AT(IsZero(GetFlyWheelAngularVelocity() - lvfCurrentFlyWheelAngularVelocity, 0.01f), "Mismatch: Opt:" << lvfCurrentFlyWheelAngularVelocity << ", Unopt:" << GetFlyWheelAngularVelocity() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 337);
        CGS_ASSERT_STREAM_AT(IsZero(GetEngineDrive() - lvfCurrentEngineDrive, 0.01f), "Mismatch: Opt:" << lvfCurrentEngineDrive << ", Unopt:" << GetEngineDrive() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 338);
        CGS_ASSERT_STREAM_AT(IsZero(GetRPM() - lvfCurrentRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentRPM << ", Unopt:" << GetRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 339);
        CGS_ASSERT_STREAM_AT(IsZero(mAttribs.GetGearDownRPM() - lvfCurrentAttribsGearDownRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentAttribsGearDownRPM << ", Unopt:" << mAttribs.GetGearDownRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 340);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 341);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 342);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeDownGear == lbCurrentAllowToChangeDownGear, "Mismatch: Opt:" << lbCurrentAllowToChangeDownGear << ", Unopt:" << mbAllowToChangeDownGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 343);
        CGS_ASSERT_STREAM_AT(mu8CurrentGear == static_cast<uint8_t>(liCurrentGear), "Mismatch: Opt:" << static_cast<uint8_t>(liCurrentGear) << ", Unopt:" << mu8CurrentGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 344);

        // :348 Unopt: below the lock speed, hard steering, braking or rolling backwards pins first gear.
        if (lfVehicleSpeedMPS < KVF_LOW_SPEED_FIRST_GEAR_LOCK_THRESHOLD && mu8CurrentGear != ku8ReverseGear)
        {
            if (rw::math::fpu::Abs(lfSteering) > 0.2f || lfBrake > 0.1f || lfVehicleSpeedMPS < 0.0f)
            {
                AllowToChangeUpGear(false);
                mu8CurrentGear = ku8FirstGear;
                if (lfVehicleSpeedMPS > 0.0f)
                {
                    lfBurnClutch = 1.0f - lfVehicleSpeedMPS / KVF_LOW_SPEED_FIRST_GEAR_LOCK_THRESHOLD;
                }
                else
                {
                    lfTorque *= 2.0f;
                    lfBurnClutch = 0.9f;
                }
            }
        }

        // :371..:377 Opt.
        MaskScalar lvbSpeedLowerThanLockThreshold = CompLessThan(lfVehicleSpeedMPS, KVF_LOW_SPEED_FIRST_GEAR_LOCK_THRESHOLD);
        MaskScalar lvbPassedSteeringThreshold = CompGreaterThan(Abs(lfSteering), KVF_STEERING_LOCK_THRESHOLD);
        MaskScalar lvbPassedBrakeThreshold = CompGreaterThan(lfBrake, KVF_BRAKE_LOCK_THRESHOLD);
        MaskScalar lvbGoingBackwards = CompLessThan(lfVehicleSpeedMPS, lvfZero);
        MaskScalar lvbSteeringOrBrakeOrBack = Or(Or(lvbPassedSteeringThreshold, lvbPassedBrakeThreshold), lvbGoingBackwards);
        MaskScalar lvbLock = And(And(Not(lvbInReverseGear), lvbSpeedLowerThanLockThreshold), lvbSteeringOrBrakeOrBack);
        if (lvbLock.GetBool())
        {
            lbCurrentAllowToChangeUpGear = false;
            liCurrentGear = ku8FirstGear;
            lvbInFirstGear.SetTrue();
            lvbInReverseGear.SetFalse();
            MaskScalar lvbGoingForwards = CompGreaterThan(lfVehicleSpeedMPS, lvfZero);   // :393
            lvfBurnClutch = Select(lvbGoingForwards, lvfOne - lfVehicleSpeedMPS * KVF_RECIP_LOW_SPEED_FIRST_GEAR_LOCK_THRESHOLD, KVF_BURN_CLUTCH_IF_NOT_GOING_FORWARDS);
            lvfTorque = Select(lvbGoingForwards, lvfTorque, lvfTorque * GetVecFloat_Two());
        }

        CGS_ASSERT_STREAM_AT(IsZero(lfBurnClutch - lvfBurnClutch, 0.01f), "Mismatch: Opt:" << lvfBurnClutch << ", Unopt:" << lfBurnClutch << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 400);
        CGS_ASSERT_STREAM_AT(IsZero(lfTorque - lvfTorque, 0.01f), "Mismatch: Opt:" << lvfTorque << ", Unopt:" << lfTorque << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 401);
        CGS_ASSERT_STREAM_AT(IsZero(GetCurrentGearChangeTime() - lvfCurrentGearChangeTime, 0.01f), "Mismatch: Opt:" << lvfCurrentGearChangeTime << ", Unopt:" << GetCurrentGearChangeTime() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 402);
        CGS_ASSERT_STREAM_AT(IsZero(GetClutchFactor() - lvfCurrentClutchFactor, 0.01f), "Mismatch: Opt:" << lvfCurrentClutchFactor << ", Unopt:" << GetClutchFactor() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 403);
        CGS_ASSERT_STREAM_AT(IsZero(GetFlyWheelAngularVelocity() - lvfCurrentFlyWheelAngularVelocity, 0.01f), "Mismatch: Opt:" << lvfCurrentFlyWheelAngularVelocity << ", Unopt:" << GetFlyWheelAngularVelocity() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 404);
        CGS_ASSERT_STREAM_AT(IsZero(GetEngineDrive() - lvfCurrentEngineDrive, 0.01f), "Mismatch: Opt:" << lvfCurrentEngineDrive << ", Unopt:" << GetEngineDrive() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 405);
        CGS_ASSERT_STREAM_AT(IsZero(GetRPM() - lvfCurrentRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentRPM << ", Unopt:" << GetRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 406);
        CGS_ASSERT_STREAM_AT(IsZero(mAttribs.GetGearDownRPM() - lvfCurrentAttribsGearDownRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentAttribsGearDownRPM << ", Unopt:" << mAttribs.GetGearDownRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 407);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 408);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 409);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeDownGear == lbCurrentAllowToChangeDownGear, "Mismatch: Opt:" << lbCurrentAllowToChangeDownGear << ", Unopt:" << mbAllowToChangeDownGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 410);
        CGS_ASSERT_STREAM_AT(mu8CurrentGear == static_cast<uint8_t>(liCurrentGear), "Mismatch: Opt:" << static_cast<uint8_t>(liCurrentGear) << ", Unopt:" << mu8CurrentGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 411);

        // :415..:442 Unopt: the flywheel follows the wheels through the clutch once no gear change is in flight,
        // takes the engine torque and loses its friction without crossing zero; then the [idle, MaxRPM] clamp.
        if (GetCurrentGearChangeTime() >= mAttribs.GetGearChangeTime())
        {
            SetFlyWheelAngularVelocity(Lerp(GetFlyWheelAngularVelocity(), lfWheelAngularVelocity,
                                            mAttribs.GetTransmissionEfficiency() * GetClutchFactor() * (1.0f - lfBurnClutch)));
            SetFlyWheelAngularVelocity(GetFlyWheelAngularVelocity() + lfTorque * lfEngineInvInertia * lfTimeStep);
            const f32 lfVelocitySign = Sgn(GetFlyWheelAngularVelocity());   // :426 float32_t
            SetFlyWheelAngularVelocity(GetFlyWheelAngularVelocity() - Min(lfVelocitySign * GetFlyWheelAngularVelocity(), lfVelocitySign * mAttribs.GetFlyWheelFriction() * lfTimeStep));
        }
        SetFlyWheelAngularVelocity(Clamp(GetFlyWheelAngularVelocity(), KVF_FLY_WHEEL_IDLE_VELOCITY, mAttribs.GetMaxRPM() * KVR_RPM_TO_RADS));
        SetRPM(GetFlyWheelAngularVelocity() * KVR_RADS_TO_RPM);

        // :468..:473 Opt. The friction term reads the member flywheel the Unopt leg just wrote (0x825CD3DC).
        MaskScalar lvbBurningThroughClutch = CompGreaterEqual(lvfCurrentGearChangeTime, mAttribs.GetGearChangeTime());
        VecFloat lvfFlyWheelAngularVelocityTemp = Lerp(lvfCurrentFlyWheelAngularVelocity, lvfWheelAngularVelocity,
                                                       mAttribs.GetTransmissionEfficiency() * GetClutchFactor() * (lvfOne - lvfBurnClutch));
        lvfFlyWheelAngularVelocityTemp += lvfTorque * lvfEngineInvInertia * lfTimeStep;
        VecFloat lvfVelocitySign = Sgn(lvfFlyWheelAngularVelocityTemp);
        lvfFlyWheelAngularVelocityTemp -= Min(lvfVelocitySign * GetFlyWheelAngularVelocity(), lvfVelocitySign * mAttribs.GetFlyWheelFriction() * lfTimeStep);
        lvfCurrentFlyWheelAngularVelocity = Select(lvbBurningThroughClutch, lvfFlyWheelAngularVelocityTemp, lvfCurrentFlyWheelAngularVelocity);
        lvfCurrentFlyWheelAngularVelocity = Clamp(lvfCurrentFlyWheelAngularVelocity, KVF_FLY_WHEEL_IDLE_VELOCITY, mAttribs.GetMaxRPM() * KVR_RPM_TO_RADS);
        lvfCurrentRPM = lvfCurrentFlyWheelAngularVelocity * KVR_RADS_TO_RPM;

        CGS_ASSERT_STREAM_AT(IsZero(lfBurnClutch - lvfBurnClutch, 0.01f), "Mismatch: Opt:" << lvfBurnClutch << ", Unopt:" << lfBurnClutch << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 489);
        CGS_ASSERT_STREAM_AT(IsZero(lfTorque - lvfTorque, 0.01f), "Mismatch: Opt:" << lvfTorque << ", Unopt:" << lfTorque << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 490);
        CGS_ASSERT_STREAM_AT(IsZero(GetCurrentGearChangeTime() - lvfCurrentGearChangeTime, 0.01f), "Mismatch: Opt:" << lvfCurrentGearChangeTime << ", Unopt:" << GetCurrentGearChangeTime() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 491);
        CGS_ASSERT_STREAM_AT(IsZero(GetClutchFactor() - lvfCurrentClutchFactor, 0.01f), "Mismatch: Opt:" << lvfCurrentClutchFactor << ", Unopt:" << GetClutchFactor() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 492);
        CGS_ASSERT_STREAM_AT(IsZero(GetFlyWheelAngularVelocity() - lvfCurrentFlyWheelAngularVelocity, 0.01f), "Mismatch: Opt:" << lvfCurrentFlyWheelAngularVelocity << ", Unopt:" << GetFlyWheelAngularVelocity() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 493);
        CGS_ASSERT_STREAM_AT(IsZero(GetEngineDrive() - lvfCurrentEngineDrive, 0.01f), "Mismatch: Opt:" << lvfCurrentEngineDrive << ", Unopt:" << GetEngineDrive() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 494);
        CGS_ASSERT_STREAM_AT(IsZero(GetRPM() - lvfCurrentRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentRPM << ", Unopt:" << GetRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 495);
        CGS_ASSERT_STREAM_AT(IsZero(mAttribs.GetGearDownRPM() - lvfCurrentAttribsGearDownRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentAttribsGearDownRPM << ", Unopt:" << mAttribs.GetGearDownRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 496);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 497);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 498);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeDownGear == lbCurrentAllowToChangeDownGear, "Mismatch: Opt:" << lbCurrentAllowToChangeDownGear << ", Unopt:" << mbAllowToChangeDownGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 499);
        CGS_ASSERT_STREAM_AT(mu8CurrentGear == static_cast<uint8_t>(liCurrentGear), "Mismatch: Opt:" << static_cast<uint8_t>(liCurrentGear) << ", Unopt:" << mu8CurrentGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 500);

        // :510..:536 the gear-down RPM: the current gear's up-shift RPM seen through the gear below, less the
        // down-shift margin. Both legs write it under the Opt gear's test (one `cmpwi r20,0`, 0x825CDC18).
        lfGearChangeRPM = GetRPM();
        lvfGearChangeRPM = lvfCurrentRPM;
        if (liCurrentGear > ku8ReverseGear)
        {
            mAttribs.SetGearDownRPM(mAttribs.GetGearUpRPM(mu8CurrentGear)
                                    * (mAttribs.GetGearRatio(mu8CurrentGear) / mAttribs.GetGearRatio(mu8CurrentGear - 1)));
            mAttribs.SetGearDownRPM(mAttribs.GetGearDownRPM() - mAttribs.GetGearRatio(mu8CurrentGear - 1) * KF_DOWNSHIFT_FACTOR);

            lvfCurrentAttribsGearDownRPM = mAttribs.GetGearUpRPM(liCurrentGear)
                                           * (mAttribs.GetGearRatio(liCurrentGear) / mAttribs.GetGearRatio(liCurrentGear - 1));
            lvfCurrentAttribsGearDownRPM -= mAttribs.GetGearRatio(liCurrentGear - 1) * KF_DOWNSHIFT_FACTOR;
        }

        CGS_ASSERT_STREAM_AT(IsZero(lfGearChangeRPM - lvfGearChangeRPM, 0.01f), "Mismatch: Opt:" << lvfGearChangeRPM << ", Unopt:" << lfGearChangeRPM << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 541);
        CGS_ASSERT_STREAM_AT(IsZero(GetCurrentGearChangeTime() - lvfCurrentGearChangeTime, 0.01f), "Mismatch: Opt:" << lvfCurrentGearChangeTime << ", Unopt:" << GetCurrentGearChangeTime() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 542);
        CGS_ASSERT_STREAM_AT(IsZero(GetClutchFactor() - lvfCurrentClutchFactor, 0.01f), "Mismatch: Opt:" << lvfCurrentClutchFactor << ", Unopt:" << GetClutchFactor() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 543);
        CGS_ASSERT_STREAM_AT(IsZero(GetFlyWheelAngularVelocity() - lvfCurrentFlyWheelAngularVelocity, 0.01f), "Mismatch: Opt:" << lvfCurrentFlyWheelAngularVelocity << ", Unopt:" << GetFlyWheelAngularVelocity() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 544);
        CGS_ASSERT_STREAM_AT(IsZero(GetEngineDrive() - lvfCurrentEngineDrive, 0.01f), "Mismatch: Opt:" << lvfCurrentEngineDrive << ", Unopt:" << GetEngineDrive() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 545);
        CGS_ASSERT_STREAM_AT(IsZero(GetRPM() - lvfCurrentRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentRPM << ", Unopt:" << GetRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 546);
        CGS_ASSERT_STREAM_AT(IsZero(mAttribs.GetGearDownRPM() - lvfCurrentAttribsGearDownRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentAttribsGearDownRPM << ", Unopt:" << mAttribs.GetGearDownRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 547);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 548);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 549);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeDownGear == lbCurrentAllowToChangeDownGear, "Mismatch: Opt:" << lbCurrentAllowToChangeDownGear << ", Unopt:" << mbAllowToChangeDownGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 550);
        CGS_ASSERT_STREAM_AT(mu8CurrentGear == static_cast<uint8_t>(liCurrentGear), "Mismatch: Opt:" << static_cast<uint8_t>(liCurrentGear) << ", Unopt:" << mu8CurrentGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 551);

        // :555..:584 Unopt: the gear box.
        if (mu8CurrentGear == ku8ReverseGear && lfBrake > 0.1f && lfVehicleSpeedMPS > -5.0f)
        {
            mu8CurrentGear = ku8FirstGear;
            SetCurrentGearChangeTime(0.0f);
        }
        else if (mu8CurrentGear == ku8FirstGear && lbAllowReverseGear && lfBrake > 0.6f && lfGas * lfBrake < 0.1f)
        {
            mu8CurrentGear = ku8ReverseGear;
            SetCurrentGearChangeTime(0.0f);
            if (!lbHandbrake)
            {
                SetClutchFactor(1.0f);
            }
        }
        else if (IsZero(GetClutchFactor()))
        {
            if (lfGearChangeRPM > mAttribs.GetGearUpRPM(mu8CurrentGear) * 0.25f && !lbHandbrake)
            {
                SetClutchFactor(1.0f);
            }
        }
        else if (lfGearChangeRPM > mAttribs.GetGearUpRPM(mu8CurrentGear) && mu8CurrentGear < ku8HighestGear
                 && mu8CurrentGear > ku8ReverseGear && mbAllowToChangeUpGear)
        {
            mu8CurrentGear++;
            SetCurrentGearChangeTime(0.0f);
        }
        else if (lfGearChangeRPM < mAttribs.GetGearDownRPM() && mu8CurrentGear > ku8FirstGear && mbAllowToChangeDownGear)
        {
            mu8CurrentGear--;
            SetCurrentGearChangeTime(0.0f);
        }

        SetEngineDrive(lfTorque * GetClutchFactor() * mAttribs.GetGearRatio(mu8CurrentGear) * mAttribs.GetDifferential());

        // :629..:640 Opt.
        MaskScalar lvbBranchCase0 = And(lvbInReverseGear, And(lvbPassedBrakeThreshold, CompGreaterThan(lfVehicleSpeedMPS, KVF_REVERSING_POWER_THROUGH_THESHOLD)));
        MaskScalar lvbBranchCase1 = And(lvbInFirstGear, And(CompGreaterThan(lfBrake, KVF_START_REVERSING_BRAKE_THRESHOLD), CompLessThan(lfBrake * lfGas, KVF_START_REVERSING_GASBRAKE_THRESHOLD)));
        MaskScalar lvbBranchCase2 = CompLessThan(Abs(lvfCurrentClutchFactor), CgsNumeric::GetVecFloat_Epsilon());
        MaskScalar lvbBranchCase3 = CompGreaterThan(lvfGearChangeRPM, mAttribs.GetGearUpRPM(liCurrentGear));
        MaskScalar lvbBranchCase4 = CompLessThan(lvfGearChangeRPM, lvfCurrentAttribsGearDownRPM);

        MaskScalar lvbHandbrakeZero(!lbHandbrake);

        if (lvbBranchCase0.GetBool())
        {
            liCurrentGear = ku8FirstGear;
            lvfCurrentGearChangeTime = lvfZero;
        }
        else if (lvbBranchCase1.GetBool() && lbAllowReverseGear)
        {
            liCurrentGear = ku8ReverseGear;
            lvfCurrentGearChangeTime = lvfZero;
            lvfCurrentClutchFactor = Select(lvbHandbrakeZero, lvfOne, lvfCurrentClutchFactor);
        }
        else if (lvbBranchCase2.GetBool())
        {
            MaskScalar lvbPastRPM = CompGreaterThan(lvfGearChangeRPM, CgsNumeric::GetVecFloat_Quarter() * mAttribs.GetGearUpRPM(liCurrentGear));   // :666
            lvfCurrentClutchFactor = Select(And(lvbHandbrakeZero, lvbPastRPM), lvfOne, lvfCurrentClutchFactor);
        }
        else if (lvbBranchCase3.GetBool() && liCurrentGear >= ku8FirstGear && liCurrentGear < ku8HighestGear && lbCurrentAllowToChangeUpGear)
        {
            liCurrentGear++;
            lvfCurrentGearChangeTime = lvfZero;
        }
        else if (lvbBranchCase4.GetBool() && liCurrentGear > ku8FirstGear && lbCurrentAllowToChangeDownGear)
        {
            liCurrentGear--;
            lvfCurrentGearChangeTime = lvfZero;
        }

        lvfCurrentEngineDrive = lvfTorque * lvfCurrentClutchFactor * mAttribs.GetGearRatio(liCurrentGear) * mAttribs.GetDifferential();

        CGS_ASSERT_STREAM_AT(IsZero(GetCurrentGearChangeTime() - lvfCurrentGearChangeTime, 0.01f), "Mismatch: Opt:" << lvfCurrentGearChangeTime << ", Unopt:" << GetCurrentGearChangeTime() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 691);
        CGS_ASSERT_STREAM_AT(IsZero(GetClutchFactor() - lvfCurrentClutchFactor, 0.01f), "Mismatch: Opt:" << lvfCurrentClutchFactor << ", Unopt:" << GetClutchFactor() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 692);
        CGS_ASSERT_STREAM_AT(IsZero(GetFlyWheelAngularVelocity() - lvfCurrentFlyWheelAngularVelocity, 0.01f), "Mismatch: Opt:" << lvfCurrentFlyWheelAngularVelocity << ", Unopt:" << GetFlyWheelAngularVelocity() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 693);
        CGS_ASSERT_STREAM_AT(IsZero(GetEngineDrive() - lvfCurrentEngineDrive, 0.01f), "Mismatch: Opt:" << lvfCurrentEngineDrive << ", Unopt:" << GetEngineDrive() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 694);
        CGS_ASSERT_STREAM_AT(IsZero(GetRPM() - lvfCurrentRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentRPM << ", Unopt:" << GetRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 695);
        CGS_ASSERT_STREAM_AT(IsZero(mAttribs.GetGearDownRPM() - lvfCurrentAttribsGearDownRPM, 0.01f), "Mismatch: Opt:" << lvfCurrentAttribsGearDownRPM << ", Unopt:" << mAttribs.GetGearDownRPM() << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 696);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 697);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeUpGear == lbCurrentAllowToChangeUpGear, "Mismatch: Opt:" << lbCurrentAllowToChangeUpGear << ", Unopt:" << mbAllowToChangeUpGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 698);
        CGS_ASSERT_STREAM_AT(mbAllowToChangeDownGear == lbCurrentAllowToChangeDownGear, "Mismatch: Opt:" << lbCurrentAllowToChangeDownGear << ", Unopt:" << mbAllowToChangeDownGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 699);
        CGS_ASSERT_STREAM_AT(mu8CurrentGear == static_cast<uint8_t>(liCurrentGear), "Mismatch: Opt:" << static_cast<uint8_t>(liCurrentGear) << ", Unopt:" << mu8CurrentGear << "\n", BRN_ENGINE_CPP_ARTIST_FILE, 700);

        // :703..:712 the Opt leg's results become the state (ARTIST 0x825CEFAC..0x825CEFF0, in this order).
        mu8CurrentGear = static_cast<uint8_t>(liCurrentGear);
        mbAllowToChangeDownGear = lbCurrentAllowToChangeDownGear;
        mAttribs.SetGearDownRPM(lvfCurrentAttribsGearDownRPM);
        SetRPM(lvfCurrentRPM);
        SetEngineDrive(lvfCurrentEngineDrive);
        SetFlyWheelAngularVelocity(lvfCurrentFlyWheelAngularVelocity);
        SetClutchFactor(lvfCurrentClutchFactor);
        SetCurrentGearChangeTime(lvfCurrentGearChangeTime);
    }
}
}
