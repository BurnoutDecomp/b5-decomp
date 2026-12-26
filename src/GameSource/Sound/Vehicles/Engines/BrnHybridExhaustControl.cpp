#include "GameSource/Sound/Vehicles/Engines/BrnHybridExhaustControl.h"
#include <cstdlib>
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnShiftControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnClutchControl.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint ([engvol] witness)

#include <algorithm>
#include <cmath>
#define CGS_ARTIST_BRNHYBRIDEXHAUSTCONTROL_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnHybridEngineControl.cpp"
extern s32 KI_DEBUG_PRINT_ENGINE_INFO; // X360 dword_82FFB854
extern s32 gDebugAIDriverPlayer;       // DWARF BrnSoundLogicModule.cpp:84, ARTIST .bss 0x82FFB81C

// =============================================================================
// BrnSound::Vehicles::Engines::HybridExhaustControl -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnHybridExhaustControl.h for the
// base rationale + opaque-crossfade-span FLAG. Recon'd function set:
//   Create(bool)                   @ 0x826B34E0  (the RTTI factory hook)
//   HybridExhaustControl()         @ 0x826AF938  (field-init ctor)
//   `vector deleting destructor'   @ 0x826AFA60  (-> ~HybridExhaustControl anchor)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
extern bool KI_DEBUG_PRINT_CLOSEST_AI_STATES; // X360 byte_82FFB812
extern s32 KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX;          // X360 dword_82F2CBD8
namespace Engines
{

// ARTIST menu storage shared with DebugComponent::OnActivate. These are live
// backing cells; the three zero-valued hard-code controls intentionally remain
// disabled until a developer sets one non-zero.
// DWARF BrnHybridEngineControl.cpp:25..49: plain tunables with external linkage, in declaration order (ARTIST
// keeps them in writable .data / .bss in that order and loads each from memory).
bool KB_DEBUG_PRINT_ENGINE_INFORMATION = false; // cpp:25, byte_82FFB86C
f32 KF_GINSU_SHIFT_ATTACK_PUNCH = 0.7f;    // cpp:26, flt_82F2CC5C (read by UpdateDeltaRPM 0x826B365C when a shift-up engages)
f32 KF_DECEL_GINSU_FADE_OUT = 0.05f;       // cpp:28, unk_82F2CC60; no ARTIST consumer xref
f32 KF_DECEL_GINSU_FADE_IN = 0.05f;        // cpp:29, flt_82F2CC64
f32 KF_THROTTLE_THRESHOLD = 1.0f;          // cpp:31, flt_82F2CC68
f32 KF_DELTA_RPM_OFFSET = 6.0f;            // cpp:33, flt_82F2CC6C
f32 KF_AI_DELTA_RPM_OFFSET = 15.0f;        // cpp:34, flt_82F2CC70
f32 KF_SMOOTHNESS_FACTOR = 0.2f;           // cpp:36, flt_82F2CC74
f32 KF_LOW_PASS_SMOOTHING_FACTOR = 6000.0f; // cpp:38, flt_82F2CC78
f32 KF_DEBUG_ENGINE_VOLUME = 1.0f;         // cpp:41, flt_82F2CC7C
f32 KF_DEBUG_EXHAUST_VOLUME = 1.0f;        // cpp:42, flt_82F2CC80
f32 KF_DEBUG_ACCEL_GINSU_VOL = 0.0f;       // cpp:45, flt_82FFB870
f32 KF_DEBUG_DECEL_GINSU_VOL = 0.0f;       // cpp:46, flt_82FFB874
f32 KF_DEBUG_LOOP_VOL = 0.0f;              // cpp:47, flt_82FFB878
f32 KF_DEBUG_IDLE_RPM_INTERPOLATION = 2000.0f; // cpp:49, flt_82F2CC84; player idle-volume blend ceiling

namespace
{
f32 Clamp01(f32 lfValue)
{
    return (std::max)(0.0f, (std::min)(1.0f, lfValue));
}

f32 Lerp(f32 lfStart, f32 lfFinish, f32 lfAmount)
{
    return lfStart + (lfFinish - lfStart) * lfAmount;
}
}

// ---------------------------------------------------------------------------
// HybridExhaustControl::HybridExhaustControl  @ 0x826AF938  (field-init ctor)
//
// The BrnEffectControl dual-base sub-object (both vptr stores + the base bookkeeping
// clears) is emitted by the base default ctor; this leaf then wires the declared
// members: the two vehicleengine attribute instances (constructed empty/unbound), the
// Average<3,f32> / three DataPoint<f32> (default-zeroed), the Graph over its embedded
// Vector2[6] table, the two EngineMix values, and the mfPercentOf* thresholds.
// ---------------------------------------------------------------------------
CgsSound::Logic::EffectControl* HybridExhaustControl::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) HybridExhaustControl();
    else
        return new (sTypeInfo.typeName, true) HybridExhaustControl();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* HybridExhaustControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* HybridExhaustControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* HybridExhaustControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

HybridExhaustControl::HybridExhaustControl()
    : mVehicleEngineAttributes()                 // vehicleengine(this+0x48,0,0)
    , mMasterVehicleEngineComponentAttributes()  // vehicleengine(this+0x58,0,0)
    // mAverageDeltaRPM: Average<3,f32> default ctor zeroes maPoints/muNextPoint/mfAverage
    // mPhysicsDeltaRpm / mAudioDeltaRpm / mGinsuRpm: DataPoint<f32> default -> {0,0}
    , mDecelCrossfadeMix(maCrossFadesPoints, 6)
    // mFinalEngineMix / mFinalEngineVolume: EngineMix default ctor -> all 0.0f
    // DWARF BrnHybridEngineControl.h:226 declares a bare constructor: the four controller pointers and the
    // two mfPercentOf* thresholds are not initialised (ARTIST 0x826AF938 stores none of them, and the PS3
    // CreateObject 0x84BF90 builds the object the same way), and Vector2's default construction emits no code.
{
}

// ---------------------------------------------------------------------------
// ~HybridExhaustControl  @ 0x826AFA60  (anchor for the X360 `vector deleting destructor').
// The observable member teardown is the inherited ~BrnEffectControl dual-base chain
// plus the two vehicleengine sub-object dtors (compiler-synthesised from the declared
// members), so this leaf body is empty. The (a2 & 1) allocator-free tail is
// re-synthesised by the host toolchain (off_82FFB954 not homed here).
// ---------------------------------------------------------------------------
HybridExhaustControl::~HybridExhaustControl()
{
}

s32 HybridExhaustControl::GetController(s32 aiSlot)
{
    // ARTIST 0x826849B0: a switch over the controller slot; slot 4 (the hybrid engine control,
    // 12) exists only for state manager 1.
    switch (aiSlot)
    {
    case 0:
        return 0;
    case 1:
        return 4;
    case 2:
        return 2;
    case 3:
        return 3;
    case 4:
        if (GetStateId() == 1)
            return 12;
        break;
    }
    return -1;
}

void HybridExhaustControl::AttachController(CgsSound::Logic::EffectBase* apController)
{
    switch (apController->GetEffectID())
    {
    case 0: mpPhysicsControl = static_cast<PhysicsControl*>(apController); break;
    case 4: mpEngineControl = static_cast<EngineControl*>(apController); break;
    case 2: mpShiftControl = static_cast<ShiftControl*>(apController); break;
    case 3: mpClutchControl = static_cast<ClutchControl*>(apController); break;
    // ARTIST 0x82684A2C compares the effect id against 12 and its jump table (0x82684A4C) holds a slot for every id 0..12,
    // the ids with no control sharing the final `blr` (0x82684AAC). The PS3 line table orders the bodies 0, 4, 2, 3
    // (:396 / :403 / :409 / :416). An empty label that `break`s joins the default and drops out of the table (measured:
    // the table shrinks to ids 0..4, 59.4 -> 68.8); a `return;` label keeps its slot, which is ARTIST's table.
    case 1: return;
    case 5: return;
    case 6: return;
    case 7: return;
    case 8: return;
    case 9: return;
    case 10: return;
    case 11: return;
    case 12: return;
    }
}

bool HybridExhaustControl::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    // DWARF local lKey (:113); PS3 :115 tests the effect id against 6 and each arm asks the physics control for its component
    // key (ARTIST 0x826997E0..0x826997F0 selects the argument and shares one call); no null test (ARTIST 0x826997DC);
    // vehicleengine.h:37 ChangeWithDefault(Key) feeds both attribute instances (PS3 0x83F38C / 0x83F3AC, ARTIST 0x82699810 /
    // 0x82699838: FindCollectionWithDefault then Instance::Change, twice).
    Attribute::Key lKey;
    if (GetEffectID() == 6)
        lKey = mpPhysicsControl->GetEngineComponentKey(BrnSound::Vehicles::VehicleState::E_ENGINE);
    else
        lKey = mpPhysicsControl->GetEngineComponentKey(BrnSound::Vehicles::VehicleState::E_EXHAUST);
    mVehicleEngineAttributes.ChangeWithDefault(lKey);
    mMasterVehicleEngineComponentAttributes.ChangeWithDefault(lKey);
    CGS_ASSERT_AT(mVehicleEngineAttributes.LoopModel() != 0,
               "mVehicleEngineAttributes.LoopModel()", CGS_ARTIST_BRNHYBRIDEXHAUSTCONTROL_FILE, 197);
    CGS_ASSERT_AT(mVehicleEngineAttributes.GinsuFileAccel() != 0,
               "mVehicleEngineAttributes.GinsuFileAccel()", CGS_ARTIST_BRNHYBRIDEXHAUSTCONTROL_FILE, 198);
    CGS_ASSERT_AT(mVehicleEngineAttributes.GinsuFileDecel() != 0,
               "mVehicleEngineAttributes.GinsuFileDecel()", CGS_ARTIST_BRNHYBRIDEXHAUSTCONTROL_FILE, 199);

    // DWARF local lfMaxMinDifference (:204) and the Vector2 aggregates of PS3 :206..:211 (maCrossFadesPoints[0..5]): the decel
    // Ginsu voice is silent below idle, fully present from idle + 200 (200.0 at 0x820AA50C) up to the top of the decel band
    // less KF_DECEL_GINSU_FADE_IN of its width (0x82F2CC64), and silent again at the band's top and at the engine's maximum.
    // ARTIST 0x82699934..0x826999E0 reads the accessors where they are used.
    f32 lfMaxMinDifference = mVehicleEngineAttributes.DecelMaxRpm() - mVehicleEngineAttributes.DecelMinRpm();
    maCrossFadesPoints[0] = Vector2(0.0f, 0.0f);
    maCrossFadesPoints[1] = Vector2(mVehicleEngineAttributes.IdleRpm(), 0.0f);
    // 200.0 is 0x820AA50C
    maCrossFadesPoints[2] = Vector2(mVehicleEngineAttributes.IdleRpm() + 200.0f, 1.0f);
    maCrossFadesPoints[3] = Vector2(mVehicleEngineAttributes.DecelMaxRpm() - lfMaxMinDifference * KF_DECEL_GINSU_FADE_IN, 1.0f);
    maCrossFadesPoints[4] = Vector2(mVehicleEngineAttributes.DecelMaxRpm(), 0.0f);
    maCrossFadesPoints[5] = Vector2(mVehicleEngineAttributes.MaxRpm(), 0.0f);

    // The function ends here in ARTIST (0x826999E4 restores the frame; PS3 :211 -> :214): the PC-era Flush of the two delta
    // lines and the Ginsu rpm is not in the console's Attach.
    return true;
}

void HybridExhaustControl::UpdateParams(f32 afTimeStep)
{
    // No null test of mpPhysicsControl: ARTIST 0x826E3DE0 goes straight to the three asserts.
    CGS_ASSERT_AT(mVehicleEngineAttributes.LoopModel() != 0,
               "mVehicleEngineAttributes.LoopModel()", CGS_ARTIST_BRNHYBRIDEXHAUSTCONTROL_FILE, 263);
    CGS_ASSERT_AT(mVehicleEngineAttributes.GinsuFileAccel() != 0,
               "mVehicleEngineAttributes.GinsuFileAccel()", CGS_ARTIST_BRNHYBRIDEXHAUSTCONTROL_FILE, 264);
    CGS_ASSERT_AT(mVehicleEngineAttributes.GinsuFileDecel() != 0,
               "mVehicleEngineAttributes.GinsuFileDecel()", CGS_ARTIST_BRNHYBRIDEXHAUSTCONTROL_FILE, 265);

    // ARTIST @ 0x826E3DE0: delta tracking, the virtual Ginsu-RPM mapping, then
    // the data-driven source mix.  The previous interim body skipped the middle
    // controller and fed normalized 1k..10k RPM directly to the Ginsu voices.
    UpdateDeltaRPM();
    UpdateGinsuRPM();
    UpdateMix(afTimeStep);
}

void HybridExhaustControl::UpdateDeltaRPM()
{
    // No pointer asserts or early returns: ARTIST 0x826B3548 reads the three controls directly.
    const PhysicsControl::PhysicsData& lrPhysics = mpPhysicsControl->GetPhysicsData();
    mPhysicsDeltaRpm.Update(lrPhysics.mNormalizedRpm.GetCurrent() -
                            lrPhysics.mNormalizedRpm.GetPrevious());

    const f32 lfAudioDelta = mpEngineControl->GetAudioRPM().GetCurrent() -
                             mpEngineControl->GetAudioRPM().GetPrevious();
    mAudioDeltaRpm.Update(lfAudioDelta);

    const ClutchControl::EClutchState leClutchState =
        mpClutchControl->GetClutchState();
    if (leClutchState == ClutchControl::E_CLUTCH_STATE_ATTACK_UPDATE)
    {
        mAverageDeltaRPM.Flush(mPhysicsDeltaRpm.GetCurrent());
    }
    else if (leClutchState == ClutchControl::E_CLUTCH_STATE_IDLE_REVING)
    {
        mAverageDeltaRPM.Record(mAudioDeltaRpm.GetCurrent());
    }
    else if (mpShiftControl->IsActive())
    {
        const ShiftControl::EShiftStage leShiftState =
            mpShiftControl->GetShiftingState();
        if (leShiftState == ShiftControl::E_SHFT_DOWN_ENGAGING_RISE)
        {
            mAverageDeltaRPM.Flush(mAudioDeltaRpm.GetCurrent());
        }
        else if (mpShiftControl->GetShiftingStateChange() ==
                 ShiftControl::E_SHFT_UP_ENGAGING)
        {
            mAverageDeltaRPM.Flush(
                rw::math::vpu::Abs<f32>(mPhysicsDeltaRpm.GetCurrent() * KF_GINSU_SHIFT_ATTACK_PUNCH));
        }
        else if (leShiftState == ShiftControl::E_SHFT_UP_ENGAGING ||
                 leShiftState == ShiftControl::E_SHFT_UP_LFO)
        {
            mAverageDeltaRPM.Record(rw::math::vpu::Abs<f32>(mAudioDeltaRpm.GetCurrent()));
        }
        else
        {
            mAverageDeltaRPM.Record(mAudioDeltaRpm.GetCurrent());
        }
    }
    else if (mpEngineControl->GetClutchState())
    {
        mAverageDeltaRPM.Record(mAudioDeltaRpm.GetCurrent());
    }
    else
    {
        mAverageDeltaRPM.Record(mPhysicsDeltaRpm.GetCurrent());
    }
}

void HybridExhaustControl::UpdateGinsuRPM()
{
    namespace vpu = rw::math::vpu;
    // DWARF: local lfFinalStretchedRPM (BrnHybridEngineControl.cpp:235); calls Clamp, Lerp, three VecFloat
    // constructors, DataPoint::Update and VecFloat::operator float. ARTIST 0x826999F0 has no null test of
    // mpEngineControl; the audio rpm is clamped to 1000..10000 (fsel pair), normalised by 1/9000 and drives a
    // VMX Lerp between the idle and max rpm. Left (46.4): ARTIST loads the max rpm lane (lvlx 0x18c) before the idle
    // one, ours the reverse; named VecFloat locals in either order do not change it.
    const f32 lfUnityRpm = (vpu::Clamp(mpEngineControl->GetAudioRPM().GetCurrent(), 1000.0f, 10000.0f) - 1000.0f)
                         * (1.0f / 9000.0f);
    const f32 lfFinalStretchedRPM = vpu::Lerp(mVehicleEngineAttributes.IdleRpm(),
                                              mVehicleEngineAttributes.MaxRpm(),
                                              lfUnityRpm);
    mGinsuRpm.Update(lfFinalStretchedRPM);
}

void HybridExhaustControl::UpdateIdleVolume(f32& arfVolume)
{
    // Only in gear 1: ARTIST 0x82699AF0 `lwz r11,0x38(this)`, `lwz r11,0x44(r11)`, `cmpwi 1` (the physics control and the
    // current gear, mGear at +0x44); PS3 BrnHybridEngineControl.cpp:882 tests the same word.
    if (mpPhysicsControl->GetPhysicsData().mGear.GetCurrent() != 1)
        return;

    // DWARF locals lfAudioRpm (:887) and lfFactor (:889), calls vpu::Clamp, vpu::Lerp and operator*=(float&, VecFloat).
    f32 lfAudioRpm = mpEngineControl->GetAudioRPM().GetCurrent();
    f32 lfFactor = rw::math::vpu::Clamp((KF_DEBUG_IDLE_RPM_INTERPOLATION - lfAudioRpm) / (KF_DEBUG_IDLE_RPM_INTERPOLATION - 1000.0f), 0.0f, 1.0f);
    arfVolume *= rw::math::vpu::Lerp(1.0f, mVehicleEngineAttributes.IdleGain(), lfFactor);
}

void HybridExhaustControl::UpdateRpmVolume(f32& arfVolume)
{
    f32 lfRpmNormalized = (mpEngineControl->GetAudioRPM().GetCurrent() - 1000.0f) * (1.0f / 9000.0f);   // DWARF :818
    // ARTIST 0x826CCE7C..0x826CCEF8 (expanded in UpdateMix): the curve's Y lane at the normalised rpm, the same
    // CgsSound::Utils::GetValueFromSpline the shift control uses (the vector {t^3, t^2, t} through the curve matrix).
    arfVolume *= CgsSound::Utils::GetValueFromSpline(lfRpmNormalized, mVehicleEngineAttributes.VolumeOverRPM());
}

void HybridExhaustControl::UpdateRotationVolume(f32& arfVolume)
{
    if ((GetId() & 0xFF0000) != 0x10000)
        return;

    // DWARF locals (BrnHybridEngineControl.cpp:842 / :843 / :851 / :853 / :859): the mixes are inverted for
    // effect id 6; lfRotation is PhysicsData::mfRotation (ARTIST 0x210, the float before mDrifting). ARTIST
    // multiplies the mix scale into the volume before it evaluates the volume Lerp (0x82699AD4): the two scales
    // are applied by two compound assignments (one product expression is reassociated differently).
    f32 lfRotationMixFront = mMasterVehicleEngineComponentAttributes.RotationMixFront();
    f32 lfRotationMixRear = mMasterVehicleEngineComponentAttributes.RotationMixRear();
    if (GetEffectID() == 6)
    {
        lfRotationMixFront = 1.0f - lfRotationMixFront;
        lfRotationMixRear = 1.0f - lfRotationMixRear;
    }
    const f32 lfRotation = mpPhysicsControl->GetPhysicsData().mfRotation;   // ARTIST 0x82699AC4 `lfs 0x210(physics)`
    const f32 lfRotationMixScale = Lerp(lfRotationMixRear, lfRotationMixFront, lfRotation);
    const f32 lfrotationVolScale = Lerp(
        mMasterVehicleEngineComponentAttributes.RotationVolRear(),
        mMasterVehicleEngineComponentAttributes.RotationVolFront(),
        lfRotation);
    arfVolume *= lfRotationMixScale;
    arfVolume *= lfrotationVolScale;
}

void HybridExhaustControl::UpdateMix(f32 lfDeltaTime)
{
    namespace vpu = rw::math::vpu;
    // DWARF BrnHybridEngineControl.cpp:539..:800 (locals :554 mThrottleThreshold, :556 mfAccelDecelMix, :558 / :559 lAccelMix /
    // lDecelMix, :561 lfTempDeltaRPM, :589 lbUseSmoothing, :644 newmix, :671 lfTempLoopVol, :674 lTempEngineVolumes, :691
    // lfMasterGain, :751 lfDeltaRpm). ARTIST 0x826CC878 has no null test of the three controls, and none of the PS3 build's
    // six maCrossFadesPoints stores (:546..:551): the console body reads the points only through the Graph.
    // DWARF :544, PS3 +0x214 minus +0x210. Only those stores read it, so ARTIST keeps no code for it.
    f32 lfMaxMinDifference = mVehicleEngineAttributes.DecelMaxRpm() - mVehicleEngineAttributes.DecelMinRpm();
    // The throttle is mapped through DWARF's Slope(0, KF_THROTTLE_THRESHOLD, 0, 1) (0x82001CC0 = 0.0, 0x82F2CC68 = the
    // threshold, 0x82001C98 = 1.0; the 0x820AD47C span guard is the Slope constructor's).
    CgsSound::Utils::Slope mThrottleThreshold(0.0f, KF_THROTTLE_THRESHOLD, 0.0f, 1.0f);
    f32 mfAccelDecelMix = mThrottleThreshold.GetValue(mpEngineControl->GetAudioThrottle().GetCurrent());
    EngineMix lAccelMix;
    EngineMix lDecelMix;

    // PS3 :561 / :563 / :570 / :575: the average delta rpm plus the player offset (KF_DELTA_RPM_OFFSET 0x82F2CC6C) or the
    // AI offset (KF_AI_DELTA_RPM_OFFSET 0x82F2CC70); the player offset is only used while gDebugAIDriverPlayer (0x82FFB81C) is 0.
    f32 lfTempDeltaRPM = mAverageDeltaRPM.GetAverage();
    if (GetStateId() == 1 && gDebugAIDriverPlayer == 0)
        lfTempDeltaRPM += KF_DELTA_RPM_OFFSET;
    else
        lfTempDeltaRPM += KF_AI_DELTA_RPM_OFFSET;

    // PS3 :581..:585: how far into each threshold the delta rpm is, clamped to 0..1.
    mfPercentOfAccelThreshold = 1.0f - (mVehicleEngineAttributes.AccelDeltaRpmThreshold() - vpu::Abs<f32>(lfTempDeltaRPM)) /
                                       mVehicleEngineAttributes.AccelDeltaRpmThreshold();
    mfPercentOfAccelThreshold = vpu::Clamp(mfPercentOfAccelThreshold, 0.0f, 1.0f);
    mfPercentOfDecelThreshold = 1.0f - (mVehicleEngineAttributes.DecelDeltaRpmThreshold() - vpu::Abs<f32>(lfTempDeltaRPM)) /
                                       mVehicleEngineAttributes.DecelDeltaRpmThreshold();
    mfPercentOfDecelThreshold = vpu::Clamp(mfPercentOfDecelThreshold, 0.0f, 1.0f);

    // PS3 :591 / :595: smoothing is off while up-shifting (ARTIST 0x826CC9EC..0x826CCA2C: the shift stage 2) and while the
    // clutch is not in its attack-update state (stage 2 of the clutch, 0x60(clutch)).
    bool lbUseSmoothing = true;
    if (mpShiftControl->IsActive() && mpShiftControl->GetShiftingState() == ShiftControl::E_SHFT_UP_ENGAGING)
        lbUseSmoothing = false;
    else if (mpClutchControl->GetClutchState() != ClutchControl::E_CLUTCH_STATE_ATTACK_UPDATE)
        lbUseSmoothing = false;

    // The acceleration mix: the loop and acceleration Ginsu weights between their small and large rpm-delta gains; the
    // deceleration Ginsu weight stays at EngineMix's zero, and the low-pass cutoff is 25000.0 (0x820B3D08).
    lAccelMix.Loop = vpu::Lerp(mVehicleEngineAttributes.LoopModelAccelSmallRpmGain(),
                               mVehicleEngineAttributes.LoopModelAccelLargeRpmGain(),
                               mfPercentOfAccelThreshold);
    lAccelMix.AccelGinsu = vpu::Lerp(mVehicleEngineAttributes.GinsuAccelSmallRpmGain(),
                                     mVehicleEngineAttributes.GinsuAccelLargeRpmGain(),
                                     mfPercentOfAccelThreshold);
    lAccelMix.DecelGinsu = 0.0f;                                                            // :612
    // The low-pass cutoff, 25000.0 at 0x820B3D08.
    lAccelMix.Cutoff = 25000.0f;                                                            // :613

    lDecelMix.Loop = vpu::Lerp(mVehicleEngineAttributes.LoopModelDecelSmallRpmGain(),
                               mVehicleEngineAttributes.LoopModelDecelLargeRpmGain(),
                               mfPercentOfDecelThreshold);
    lDecelMix.AccelGinsu = vpu::Lerp(mVehicleEngineAttributes.GinsuAccelNegSmallRpmGain(),
                                     mVehicleEngineAttributes.GinsuAccelNegLargeRpmGain(),
                                     mfPercentOfDecelThreshold);
    lDecelMix.DecelGinsu = vpu::Lerp(mVehicleEngineAttributes.GinsuDecelSmallRpmGain(),
                                     mVehicleEngineAttributes.GinsuDecelLargeRpmGain(),
                                     mfPercentOfDecelThreshold);

    // PS3 :634 / :635: the deceleration loop weight is crossfaded in by the Graph at the Ginsu rpm (three reads of it, ARTIST
    // 0x826CCB58 / 0x826CCB6C / 0x826CCB88), the deceleration Ginsu weight scaled by it.
    lDecelMix.Loop = mDecelCrossfadeMix.GetYValue(mGinsuRpm.GetCurrent()) * lDecelMix.Loop +
                     (1.0f - mDecelCrossfadeMix.GetYValue(mGinsuRpm.GetCurrent()));
    lDecelMix.DecelGinsu = mDecelCrossfadeMix.GetYValue(mGinsuRpm.GetCurrent()) * lDecelMix.DecelGinsu;
    // 25000.0 at 0x820B3D08.
    lDecelMix.Cutoff = 25000.0f;                                                            // :638

    EngineMix newmix;
    newmix.Loop = vpu::Lerp(lDecelMix.Loop, lAccelMix.Loop, mfAccelDecelMix);
    newmix.DecelGinsu = vpu::Lerp(lDecelMix.DecelGinsu, lAccelMix.DecelGinsu,
                                  mfAccelDecelMix);
    newmix.AccelGinsu = vpu::Lerp(lDecelMix.AccelGinsu, lAccelMix.AccelGinsu,
                                  mfAccelDecelMix);
    newmix.Cutoff = vpu::Lerp(lDecelMix.Cutoff, lAccelMix.Cutoff, mfAccelDecelMix);

    // PS3 :653..:658: each component follows its target by at most KF_SMOOTHNESS_FACTOR (0x82F2CC74) per update, the cutoff
    // by KF_LOW_PASS_SMOOTHING_FACTOR (0x82F2CC78); fpu::Sgn<float> is DWARF's step direction (ARTIST 0x826CCCC0: zero, else
    // the fsel of +1.0 / -1.0, 0x82001C98 / 0x820037C8).
    if (lbUseSmoothing)
    {
        mFinalEngineMix.Loop = vpu::Abs<f32>(newmix.Loop - mFinalEngineMix.Loop) > KF_SMOOTHNESS_FACTOR ? mFinalEngineMix.Loop + rw::math::fpu::Sgn<f32>(newmix.Loop - mFinalEngineMix.Loop) * KF_SMOOTHNESS_FACTOR : newmix.Loop;
        mFinalEngineMix.AccelGinsu = vpu::Abs<f32>(newmix.AccelGinsu - mFinalEngineMix.AccelGinsu) > KF_SMOOTHNESS_FACTOR ? mFinalEngineMix.AccelGinsu + rw::math::fpu::Sgn<f32>(newmix.AccelGinsu - mFinalEngineMix.AccelGinsu) * KF_SMOOTHNESS_FACTOR : newmix.AccelGinsu;
        mFinalEngineMix.DecelGinsu = vpu::Abs<f32>(newmix.DecelGinsu - mFinalEngineMix.DecelGinsu) > KF_SMOOTHNESS_FACTOR ? mFinalEngineMix.DecelGinsu + rw::math::fpu::Sgn<f32>(newmix.DecelGinsu - mFinalEngineMix.DecelGinsu) * KF_SMOOTHNESS_FACTOR : newmix.DecelGinsu;
        mFinalEngineMix.Cutoff = vpu::Abs<f32>(newmix.Cutoff - mFinalEngineMix.Cutoff) > KF_LOW_PASS_SMOOTHING_FACTOR ? mFinalEngineMix.Cutoff + rw::math::fpu::Sgn<f32>(newmix.Cutoff - mFinalEngineMix.Cutoff) * KF_LOW_PASS_SMOOTHING_FACTOR : newmix.Cutoff;
    }
    else
    {
        mFinalEngineMix = newmix;
    }

    // PS3 :671..:695: the loop gain between its deceleration and acceleration values by the throttle mix, times the audio
    // engine volume; each Ginsu weight times its own gain and the volume; all three times the master gain, which the three
    // volume helpers shape (UpdateIdleVolume 0x82699AF0 is out of line, UpdateRpmVolume is expanded in place, as ARTIST does).
    f32 lfTempLoopVol = vpu::Lerp(mVehicleEngineAttributes.LoopModelDecelGain(),
                                  mVehicleEngineAttributes.LoopModelAccelGain(),
                                  mfAccelDecelMix);
    EngineMix lTempEngineVolumes;
    lTempEngineVolumes.Loop = mFinalEngineMix.Loop * (lfTempLoopVol * mpEngineControl->GetAudioEngVolume().GetCurrent());
    lTempEngineVolumes.AccelGinsu = mVehicleEngineAttributes.GinsuAccelGain() * mFinalEngineMix.AccelGinsu *
                                    mpEngineControl->GetAudioEngVolume().GetCurrent();
    lTempEngineVolumes.DecelGinsu = mVehicleEngineAttributes.GinsuDecelGain() * mFinalEngineMix.DecelGinsu *
                                    mpEngineControl->GetAudioEngVolume().GetCurrent();
    // 25000.0 at 0x820B3D08.
    lTempEngineVolumes.Cutoff = 25000.0f;

    f32 lfMasterGain = mVehicleEngineAttributes.MasterGain();                               // :691
    lfMasterGain *= mMasterVehicleEngineComponentAttributes.MasterCarVolume();              // :692
    UpdateIdleVolume(lfMasterGain);
    UpdateRpmVolume(lfMasterGain);
    UpdateRotationVolume(lfMasterGain);
    lTempEngineVolumes.AccelGinsu = lfMasterGain * lTempEngineVolumes.AccelGinsu;
    lTempEngineVolumes.DecelGinsu = lfMasterGain * lTempEngineVolumes.DecelGinsu;
    lTempEngineVolumes.Loop = lfMasterGain * lTempEngineVolumes.Loop;

    // ARTIST 0x826CCF24..0x826CCF60: any non-zero hard-code Ginsu / loop value replaces all three computed volumes, then
    // the engine (effect 6) or exhaust (effect 5) scalar multiplies them.
    if (KF_DEBUG_ACCEL_GINSU_VOL != 0.0f || KF_DEBUG_DECEL_GINSU_VOL != 0.0f || KF_DEBUG_LOOP_VOL != 0.0f)
    {
        lTempEngineVolumes.AccelGinsu = KF_DEBUG_ACCEL_GINSU_VOL;
        lTempEngineVolumes.DecelGinsu = KF_DEBUG_DECEL_GINSU_VOL;
        lTempEngineVolumes.Loop = KF_DEBUG_LOOP_VOL;
    }
    if (GetEffectID() == 6)
    {
        lTempEngineVolumes.AccelGinsu *= KF_DEBUG_ENGINE_VOLUME;
        lTempEngineVolumes.DecelGinsu *= KF_DEBUG_ENGINE_VOLUME;
        lTempEngineVolumes.Loop *= KF_DEBUG_ENGINE_VOLUME;
    }
    else if (GetEffectID() == 5)
    {
        lTempEngineVolumes.AccelGinsu *= KF_DEBUG_EXHAUST_VOLUME;
        lTempEngineVolumes.DecelGinsu *= KF_DEBUG_EXHAUST_VOLUME;
        lTempEngineVolumes.Loop *= KF_DEBUG_EXHAUST_VOLUME;
    }

    if (lbUseSmoothing)
    {
        mFinalEngineVolume.Loop = vpu::Abs<f32>(lTempEngineVolumes.Loop - mFinalEngineVolume.Loop) > KF_SMOOTHNESS_FACTOR ? mFinalEngineVolume.Loop + rw::math::fpu::Sgn<f32>(lTempEngineVolumes.Loop - mFinalEngineVolume.Loop) * KF_SMOOTHNESS_FACTOR : lTempEngineVolumes.Loop;
        mFinalEngineVolume.AccelGinsu = vpu::Abs<f32>(lTempEngineVolumes.AccelGinsu - mFinalEngineVolume.AccelGinsu) > KF_SMOOTHNESS_FACTOR ? mFinalEngineVolume.AccelGinsu + rw::math::fpu::Sgn<f32>(lTempEngineVolumes.AccelGinsu - mFinalEngineVolume.AccelGinsu) * KF_SMOOTHNESS_FACTOR : lTempEngineVolumes.AccelGinsu;
        mFinalEngineVolume.DecelGinsu = vpu::Abs<f32>(lTempEngineVolumes.DecelGinsu - mFinalEngineVolume.DecelGinsu) > KF_SMOOTHNESS_FACTOR ? mFinalEngineVolume.DecelGinsu + rw::math::fpu::Sgn<f32>(lTempEngineVolumes.DecelGinsu - mFinalEngineVolume.DecelGinsu) * KF_SMOOTHNESS_FACTOR : lTempEngineVolumes.DecelGinsu;
        mFinalEngineVolume.Cutoff = vpu::Abs<f32>(lTempEngineVolumes.Cutoff - mFinalEngineVolume.Cutoff) > KF_LOW_PASS_SMOOTHING_FACTOR ? mFinalEngineVolume.Cutoff + rw::math::fpu::Sgn<f32>(lTempEngineVolumes.Cutoff - mFinalEngineVolume.Cutoff) * KF_LOW_PASS_SMOOTHING_FACTOR : lTempEngineVolumes.Cutoff;
    }
    else
    {
        mFinalEngineVolume = lTempEngineVolumes;
    }

    f32 lfDeltaRpm = mAverageDeltaRPM.GetAverage();   // DWARF :751; no reader (the log line takes the average itself, PS3 CgsSoundUtils.h:937 at :781)

    // ARTIST 0x826CD0CC..0x826CD120: mixer input 0 is the percentage pair blended by the throttle mix, scaled to 32767
    // (0x820AD310), written before the engine-info line.
    SetMixerInputValue(0, static_cast<s32>(static_cast<f32>(vpu::Lerp(mfPercentOfDecelThreshold, mfPercentOfAccelThreshold,
                                                                      mfAccelDecelMix)) * 32767.0f));

    // PS3 :746..:781: the player engine-info line, or the closest-AI line (ARTIST 0x826CD124..0x826CD184).
    if ((KI_DEBUG_PRINT_ENGINE_INFO != 0 && (GetId() & 0xFF0000) == 0x10000) ||
        (KI_DEBUG_PRINT_CLOSEST_AI_STATES && (GetId() & 0xFF0000) == 0x20000 &&
         GetStateBase()->GetInstanceID() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX))
    {
        if ((GetId() & 0x7F0) == 0x60)                                                      // :767 / :773
            BrnSound::Debug::DebugComponent::mLogCombined << "[Eng]";
        else
            BrnSound::Debug::DebugComponent::mLogCombined << "[Exh]";
        if (GetStateId() == 2 && GetStateBase()->GetInstanceID() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX)
            BrnSound::Debug::DebugComponent::mLogCombined << "[AI Inst] " << GetStateBase()->GetInstanceID() << " ";
        BrnSound::Debug::DebugComponent::mLogCombined
              << "[raw_rpm] " << mpPhysicsControl->GetRawPhysicsData()->mfRPM
              << "[phys_rpm] " << mpPhysicsControl->GetPhysicsData().mNormalizedRpm.GetCurrent()
              << "[aud_rpm]" << mpEngineControl->GetAudioRPM().GetCurrent()
              << "[gear]" << mpPhysicsControl->GetPhysicsData().mGear.GetCurrent()
              << "[vel]" << mpPhysicsControl->GetPhysicsData().mSpeedMPH.GetCurrent()
              << "[throttle]" << mpEngineControl->GetAudioThrottle().GetCurrent()
              << "[delta_rpm]" << mAverageDeltaRPM.GetAverage()
              << "[ginA]" << mFinalEngineVolume.AccelGinsu
              << "[ginD]" << mFinalEngineVolume.DecelGinsu
              << "[Loop]" << mFinalEngineVolume.Loop
              << "[eng_vol]" << mpEngineControl->GetAudioEngVolume().GetCurrent()
              << "[drift]" << mpPhysicsControl->GetPhysicsData().mDrifting.GetCurrent()
              << "[drift_t]" << mpPhysicsControl->GetRawPhysicsData()->mfTimeDrifting
              << "[boost]" << mpPhysicsControl->GetPhysicsData().IsBoosting.GetCurrent()
              << "[pch]" << mpEngineControl->GetAudioPitch()
              << "[Dist]" << mpEngineControl->mAudioDistortion.GetValueFloat()
              << "\n";
    }
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
