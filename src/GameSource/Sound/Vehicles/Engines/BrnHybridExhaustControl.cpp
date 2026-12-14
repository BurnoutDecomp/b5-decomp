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
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82F2CC5C (a plain file-scope float, read by
// UpdateDeltaRPM at 0x826B365C when a shift-up engages).
f32 KF_SHIFT_UP_DELTA_RPM_SCALE = 0.7f;
f32 KF_DEBUG_ACCEL_GINSU_VOL = 0.0f;   // X360 flt_82FFB870
f32 KF_DEBUG_DECEL_GINSU_VOL = 0.0f;   // X360 flt_82FFB874
f32 KF_DEBUG_LOOP_VOL = 0.0f;         // X360 flt_82FFB878
f32 KF_DEBUG_ENGINE_VOLUME = 1.0f;    // X360 flt_82F2CC7C
f32 KF_DEBUG_EXHAUST_VOLUME = 1.0f;   // X360 flt_82F2CC80
f32 KF_DECEL_GINSU_FADE_OUT = 0.05f;  // X360 unk_82F2CC60; no ARTIST consumer xref
f32 KF_DEBUG_IDLE_RPM_INTERPOLATION = 2000.0f; // X360 flt_82F2CC84; player idle-volume blend ceiling
f32 KF_DECEL_GINSU_FADE_IN = 0.05f;   // X360 flt_82F2CC64

// DWARF BrnHybridEngineControl.cpp:31..38: plain float32_t tunables with external linkage (ARTIST
// keeps them in writable .data and loads each from memory).
f32 KF_THROTTLE_THRESHOLD = 1.0f;          // cpp:31, flt_82F2CC68
f32 KF_DELTA_RPM_OFFSET = 6.0f;            // cpp:33, flt_82F2CC6C
f32 KF_AI_DELTA_RPM_OFFSET = 15.0f;        // cpp:34, flt_82F2CC70
f32 KF_SMOOTHNESS_FACTOR = 0.2f;           // cpp:36, flt_82F2CC74
f32 KF_LOW_PASS_SMOOTHING_FACTOR = 6000.0f; // cpp:38, flt_82F2CC78

namespace
{
const f32 KF_GINSU_CUTOFF = 25000.0f;      // flt_820B3D08

f32 Clamp01(f32 lfValue)
{
    return (std::max)(0.0f, (std::min)(1.0f, lfValue));
}

f32 Lerp(f32 lfStart, f32 lfFinish, f32 lfAmount)
{
    return lfStart + (lfFinish - lfStart) * lfAmount;
}

f32 SmoothTowards(f32 lfCurrent, f32 lfTarget, f32 lfStep)
{
    const f32 lfDelta = lfTarget - lfCurrent;
    if (std::fabs(lfDelta) <= lfStep)
        return lfTarget;
    return lfCurrent + (lfDelta < 0.0f ? -lfStep : lfStep);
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
// ARTIST 0x82F2F5A8: {0x10050, "HybridExhaustControl", BrnEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> HybridExhaustControl::sTypeInfo(
    0x10050, "HybridExhaustControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &HybridExhaustControl::CreateObject);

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
                rw::math::vpu::Abs<f32>(mPhysicsDeltaRpm.GetCurrent() * KF_SHIFT_UP_DELTA_RPM_SCALE));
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
    const f32 lfFinalStretchedRPM = vpu::Lerp(vpu::VecFloat(mVehicleEngineAttributes.IdleRpm()),
                                              vpu::VecFloat(mVehicleEngineAttributes.MaxRpm()),
                                              vpu::VecFloat(lfUnityRpm));
    mGinsuRpm.Update(lfFinalStretchedRPM);
}

void HybridExhaustControl::UpdateIdleVolume(f32& arfVolume)
{
    // ARTIST 0x82699AF0 only applies the idle-gain blend to state 1 (the player).
    if (mpEngineControl->GetStateId() != 1)
        return;

    const f32 lfRpm = mpEngineControl->GetAudioRPM().GetCurrent();
    const f32 lfIdleBlend = Clamp01(
        (lfRpm - 1000.0f) / (KF_DEBUG_IDLE_RPM_INTERPOLATION - 1000.0f));
    arfVolume *= Lerp(mVehicleEngineAttributes.IdleGain(), 1.0f, lfIdleBlend);
}

void HybridExhaustControl::UpdateRpmVolume(f32& arfVolume)
{
    const f32 lfRpm = mpEngineControl->GetAudioRPM().GetCurrent();
    const f32 lfUnityRpm = (lfRpm - 1000.0f) * (1.0f / 9000.0f);
    const f32 lfUnityRpm2 = lfUnityRpm * lfUnityRpm;
    const Matrix44 lVolumeCurve = mVehicleEngineAttributes.VolumeOverRPM();
    const f32 lfRpmVolume =
        lVolumeCurve.xAxis.Y() * (lfUnityRpm2 * lfUnityRpm) +
        lVolumeCurve.yAxis.Y() * lfUnityRpm2 +
        lVolumeCurve.zAxis.Y() * lfUnityRpm +
        lVolumeCurve.wAxis.Y();
    arfVolume *= lfRpmVolume;
}

void HybridExhaustControl::UpdateRotationVolume(f32& arfVolume)
{
    if ((GetId() & 0xFF0000) != 0x10000)
        return;

    // DWARF locals (BrnHybridEngineControl.cpp:842 / :843 / :851 / :853 / :859): the mixes are inverted for
    // effect id 6; lfRotation is PhysicsData::mfRotation (ARTIST 0x210, the float before mDrifting). Left: ARTIST
    // multiplies the mix scale in before it evaluates the volume Lerp (0x82699AD4) and stores once; the XDK
    // reassociates this product whatever the spelling (three forms tried).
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
    arfVolume *= lfRotationMixScale * lfrotationVolScale;
}

void HybridExhaustControl::UpdateMix(f32 /*afTimeStep*/)
{
    if (!mpEngineControl || !mpShiftControl || !mpClutchControl)
        return;

    const f32 lfThrottleMix = Clamp01(
        mpEngineControl->GetAudioThrottle().GetCurrent() / KF_THROTTLE_THRESHOLD);
    const f32 lfDeltaOffset = GetStateId() == 1
        ? KF_DELTA_RPM_OFFSET : KF_AI_DELTA_RPM_OFFSET;
    const f32 lfDeltaRpm = std::fabs(
        lfDeltaOffset + mAverageDeltaRPM.GetAverage());

    const f32 lfAccelThreshold =
        mVehicleEngineAttributes.AccelDeltaRpmThreshold();
    const f32 lfDecelThreshold =
        mVehicleEngineAttributes.DecelDeltaRpmThreshold();
    mfPercentOfAccelThreshold = lfAccelThreshold != 0.0f
        ? Clamp01(lfDeltaRpm / lfAccelThreshold) : 0.0f;
    mfPercentOfDecelThreshold = lfDecelThreshold != 0.0f
        ? Clamp01(lfDeltaRpm / lfDecelThreshold) : 0.0f;

    EngineMix lAccelMix;
    lAccelMix.Loop = Lerp(
        mVehicleEngineAttributes.LoopModelAccelSmallRpmGain(),
        mVehicleEngineAttributes.LoopModelAccelLargeRpmGain(),
        mfPercentOfAccelThreshold);
    lAccelMix.AccelGinsu = Lerp(
        mVehicleEngineAttributes.GinsuAccelSmallRpmGain(),
        mVehicleEngineAttributes.GinsuAccelLargeRpmGain(),
        mfPercentOfAccelThreshold);
    lAccelMix.DecelGinsu = 0.0f;
    lAccelMix.Cutoff = KF_GINSU_CUTOFF;

    EngineMix lDecelMix;
    lDecelMix.Loop = Lerp(
        mVehicleEngineAttributes.LoopModelDecelSmallRpmGain(),
        mVehicleEngineAttributes.LoopModelDecelLargeRpmGain(),
        mfPercentOfDecelThreshold);
    lDecelMix.AccelGinsu = Lerp(
        mVehicleEngineAttributes.GinsuAccelNegSmallRpmGain(),
        mVehicleEngineAttributes.GinsuAccelNegLargeRpmGain(),
        mfPercentOfDecelThreshold);
    lDecelMix.DecelGinsu = Lerp(
        mVehicleEngineAttributes.GinsuDecelSmallRpmGain(),
        mVehicleEngineAttributes.GinsuDecelLargeRpmGain(),
        mfPercentOfDecelThreshold);
    lDecelMix.Cutoff = KF_GINSU_CUTOFF;

    const f32 lfDecelCrossfade = mDecelCrossfadeMix.GetYValue(
        mGinsuRpm.GetCurrent());
    lDecelMix.Loop = lfDecelCrossfade * lDecelMix.Loop +
                     (1.0f - lfDecelCrossfade);
    lDecelMix.DecelGinsu *= lfDecelCrossfade;

    EngineMix lNewMix;
    lNewMix.Loop = Lerp(lDecelMix.Loop, lAccelMix.Loop, lfThrottleMix);
    lNewMix.AccelGinsu = Lerp(
        lDecelMix.AccelGinsu, lAccelMix.AccelGinsu, lfThrottleMix);
    lNewMix.DecelGinsu = Lerp(
        lDecelMix.DecelGinsu, lAccelMix.DecelGinsu, lfThrottleMix);
    lNewMix.Cutoff = Lerp(lDecelMix.Cutoff, lAccelMix.Cutoff, lfThrottleMix);

    const bool lbUseSmoothing =
        mpClutchControl->GetClutchState() ==
            ClutchControl::E_CLUTCH_STATE_ATTACK_UPDATE &&
        mpShiftControl->GetShiftingState() != ShiftControl::E_SHFT_UP_ENGAGING;
    if (lbUseSmoothing)
    {
        mFinalEngineMix.Loop = SmoothTowards(
            mFinalEngineMix.Loop, lNewMix.Loop, KF_SMOOTHNESS_FACTOR);
        mFinalEngineMix.AccelGinsu = SmoothTowards(
            mFinalEngineMix.AccelGinsu, lNewMix.AccelGinsu,
            KF_SMOOTHNESS_FACTOR);
        mFinalEngineMix.DecelGinsu = SmoothTowards(
            mFinalEngineMix.DecelGinsu, lNewMix.DecelGinsu,
            KF_SMOOTHNESS_FACTOR);
        mFinalEngineMix.Cutoff = SmoothTowards(
            mFinalEngineMix.Cutoff, lNewMix.Cutoff,
            KF_LOW_PASS_SMOOTHING_FACTOR);
    }
    else
    {
        mFinalEngineMix = lNewMix;
    }

    const f32 lfAudioVolume = mpEngineControl->GetAudioEngVolume().GetCurrent();
    const f32 lfLoopGain = Lerp(
        mVehicleEngineAttributes.LoopModelDecelGain(),
        mVehicleEngineAttributes.LoopModelAccelGain(),
        lfThrottleMix);

    EngineMix lNewVolume;
    lNewVolume.Loop = mFinalEngineMix.Loop * lfLoopGain * lfAudioVolume;
    lNewVolume.AccelGinsu = mFinalEngineMix.AccelGinsu *
        mVehicleEngineAttributes.GinsuAccelGain() * lfAudioVolume;
    lNewVolume.DecelGinsu = mFinalEngineMix.DecelGinsu *
        mVehicleEngineAttributes.GinsuDecelGain() * lfAudioVolume;
    lNewVolume.Cutoff = KF_GINSU_CUTOFF;

    f32 lfMasterGain = mVehicleEngineAttributes.MasterGain() *
        mMasterVehicleEngineComponentAttributes.MasterCarVolume();
    UpdateIdleVolume(lfMasterGain);
    UpdateRpmVolume(lfMasterGain);
    UpdateRotationVolume(lfMasterGain);
    lNewVolume.Loop *= lfMasterGain;
    lNewVolume.AccelGinsu *= lfMasterGain;
    lNewVolume.DecelGinsu *= lfMasterGain;

    // ARTIST 0x826CC878: any non-zero hard-code Ginsu/loop value replaces all
    // three computed component gains before the per-engine/per-exhaust scalar.
    if (KF_DEBUG_ACCEL_GINSU_VOL != 0.0f ||
        KF_DEBUG_DECEL_GINSU_VOL != 0.0f ||
        KF_DEBUG_LOOP_VOL != 0.0f)
    {
        lNewVolume.AccelGinsu = KF_DEBUG_ACCEL_GINSU_VOL;
        lNewVolume.DecelGinsu = KF_DEBUG_DECEL_GINSU_VOL;
        lNewVolume.Loop = KF_DEBUG_LOOP_VOL;
    }
    if (GetEffectID() == 6)
    {
        lNewVolume.AccelGinsu *= KF_DEBUG_ENGINE_VOLUME;
        lNewVolume.DecelGinsu *= KF_DEBUG_ENGINE_VOLUME;
        lNewVolume.Loop *= KF_DEBUG_ENGINE_VOLUME;
    }
    else if (GetEffectID() == 5)
    {
        lNewVolume.AccelGinsu *= KF_DEBUG_EXHAUST_VOLUME;
        lNewVolume.DecelGinsu *= KF_DEBUG_EXHAUST_VOLUME;
        lNewVolume.Loop *= KF_DEBUG_EXHAUST_VOLUME;
    }

    if (lbUseSmoothing)
    {
        mFinalEngineVolume.Loop = SmoothTowards(
            mFinalEngineVolume.Loop, lNewVolume.Loop, KF_SMOOTHNESS_FACTOR);
        mFinalEngineVolume.AccelGinsu = SmoothTowards(
            mFinalEngineVolume.AccelGinsu, lNewVolume.AccelGinsu,
            KF_SMOOTHNESS_FACTOR);
        mFinalEngineVolume.DecelGinsu = SmoothTowards(
            mFinalEngineVolume.DecelGinsu, lNewVolume.DecelGinsu,
            KF_SMOOTHNESS_FACTOR);
        mFinalEngineVolume.Cutoff = SmoothTowards(
            mFinalEngineVolume.Cutoff, lNewVolume.Cutoff,
            KF_LOW_PASS_SMOOTHING_FACTOR);
    }
    else
    {
        mFinalEngineVolume = lNewVolume;
    }

    // ARTIST @0x826CC878 writes the engine-info line after setting mixer input 0.
    // Player Engine Info and the closest-AI diagnostic are independent gates.
    const bool lbPlayerEngineInfo = KI_DEBUG_PRINT_ENGINE_INFO != 0 &&
        (GetId() & 0xFF0000) == 0x10000;
    const bool lbClosestAIEngineInfo = KI_DEBUG_PRINT_CLOSEST_AI_STATES &&
        (GetId() & 0xFF0000) == 0x20000 &&
        GetInstanceId() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX;
    if (lbPlayerEngineInfo || lbClosestAIEngineInfo)
    {
        const PhysicsControl::PhysicsData& lrPhysics =
            mpPhysicsControl->GetPhysicsData();
        const BrnSound::Vehicles::VehicleData& lrRawPhysics =
            *mpPhysicsControl->GetRawPhysicsData();
        CgsDev::Log::LogCombined& lrLog =
            BrnSound::Debug::DebugComponent::mLogCombined;

        lrLog << ((GetId() & 0x7F0) == 0x60 ? "[Eng]" : "[Exh]");
        if (GetStateId() == 2 && GetInstanceId() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX)
            lrLog << "[AI Inst] " << GetInstanceId() << " ";
        lrLog << "[raw_rpm] " << lrRawPhysics.mfRPM
              << "[phys_rpm] " << lrPhysics.mNormalizedRpm.GetCurrent()
              << "[aud_rpm]" << mpEngineControl->GetAudioRPM().GetCurrent()
              << "[gear]" << lrPhysics.mGear.GetCurrent()
              << "[vel]" << lrPhysics.mSpeedMPH.GetCurrent()
              << "[throttle]" << mpEngineControl->GetAudioThrottle().GetCurrent()
              << "[delta_rpm]" << GetDeltaRPM()
              << "[ginA]" << mFinalEngineVolume.AccelGinsu
              << "[ginD]" << mFinalEngineVolume.DecelGinsu
              << "[Loop]" << mFinalEngineVolume.Loop
              << "[eng_vol]" << mpEngineControl->GetAudioEngVolume().GetCurrent()
              << "[drift]" << lrPhysics.mDrifting.GetCurrent()
              << "[drift_t]" << lrRawPhysics.mfTimeDrifting
              << "[boost]" << (lrPhysics.IsBoosting.GetCurrent() ? "true" : "false")
              << "[pch]" << mpEngineControl->GetAudioPitch()
              << "[Dist]" << mpEngineControl->mAudioDistortion.GetValueFloat()
              << "\n";
    }

    // [DIAG] NOT IN THE X360 BINARY (BRN_ENGINE_GAIN_DIAG=1, the same variable [enggain]
    // uses so the two lines interleave). THE DRIFT STALL (owner, 2026-09-16: "when we drift,
    // the engine kinda stalls and doesn't make the noise it should"). Every engine voice's
    // gain is a PRODUCT, so exactly one factor going to zero silences all three and they are
    // indistinguishable from outside:
    //   audioVol  = EngineControl::GetAudioEngVolume().GetCurrent()   (multiplies all three)
    //   masterGain= MasterGain() * MasterCarVolume()                  (multiplies all three)
    //   thrMix    = the accel/decel crossfade position
    //   mix.*     = mFinalEngineMix after the clutch/shift smoothing
    //   clutch/shift = the two states that select smoothing, and the pair a drift disturbs
    // One line per ~1 s of attached time.

    const f32 lfAccelDecelMix = Lerp(
        mfPercentOfDecelThreshold, mfPercentOfAccelThreshold, lfThrottleMix);
    SetMixerInputValue(0, static_cast<s32>(lfAccelDecelMix * 32767.0f));
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
